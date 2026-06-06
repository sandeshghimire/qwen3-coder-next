#include <benchmark/benchmark.h>
#include "kvstore/kvstore_service.h"
#include "kvstore/client.h"
#include <grpcpp/create_channel.h>
#include <grpcpp/server.h>
#include <grpcpp/server_builder.h>
#include <memory>
#include <chrono>
#include <thread>
#include <atomic>

using namespace kvstore;

// ============================================================================
// Unary Latency Benchmark
// ============================================================================

class UnaryLatencyFixture : public ::benchmark::Fixture {
public:
    UnaryLatencyFixture() : port_(0) {
        // Start server
        grpc::ServerBuilder builder;
        builder.AddListeningPort("127.0.0.1:0", grpc::InsecureServerCredentials(), &port_);
        
        service_ = std::make_unique<KVStoreServiceImpl>();
        builder.RegisterService(service_.get());
        
        server_ = builder.BuildAndStart();
        
        // Create client
        std::string target = "127.0.0.1:" + std::to_string(port_);
        channel_ = grpc::CreateChannel(target, grpc::InsecureChannelCredentials());
        stub_ = KVStore::NewStub(channel_);
        
        // Wait for server to be ready
        while (channel_->GetState(true) != GRPC_CHANNEL_READY) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        
        // Warm-up: set some values
        for (int i = 0; i < 100; i++) {
            grpc::ClientContext context;
            SetRequest request;
            request.set_key("warmup_" + std::to_string(i));
            request.set_value("warmup_value");
            SetResponse response;
            stub_->Set(&context, request, &response);
        }
    }
    
    ~UnaryLatencyFixture() override {
        if (server_) {
            server_->Shutdown();
        }
    }
    
    int port_;
    std::unique_ptr<grpc::Server> server_;
    std::unique_ptr<KVStoreServiceImpl> service_;
    std::shared_ptr<grpc::Channel> channel_;
    std::unique_ptr<KVStore::Stub> stub_;
};

BENCHMARK_F(UnaryLatencyFixture, GetLatency)(benchmark::State& state) {
    // Warm-up
    for (int i = 0; i < 10; i++) {
        grpc::ClientContext context;
        GetRequest request;
        request.set_key("warmup_0");
        GetResponse response;
        stub_->Get(&context, request, &response);
    }
    
    // Benchmark
    for (auto _ : state) {
        grpc::ClientContext context;
        GetRequest request;
        request.set_key("warmup_0");
        GetResponse response;
        
        auto start = std::chrono::high_resolution_clock::now();
        stub_->Get(&context, request, &response);
        auto end = std::chrono::high_resolution_clock::now();
        
        auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
        state.SetIterationTime(static_cast<double>(elapsed) / 1e9);
    }
    
    state.SetItemsProcessed(state.iterations());
}

BENCHMARK_F(UnaryLatencyFixture, SetLatency)(benchmark::State& state) {
    // Warm-up
    for (int i = 0; i < 10; i++) {
        grpc::ClientContext context;
        SetRequest request;
        request.set_key("set_warmup_" + std::to_string(i));
        request.set_value("set_warmup_value");
        SetResponse response;
        stub_->Set(&context, request, &response);
    }
    
    // Benchmark
    for (auto _ : state) {
        grpc::ClientContext context;
        SetRequest request;
        static int key_counter = 0;
        request.set_key("set_" + std::to_string(key_counter++));
        request.set_value("set_value");
        SetResponse response;
        
        auto start = std::chrono::high_resolution_clock::now();
        stub_->Set(&context, request, &response);
        auto end = std::chrono::high_resolution_clock::now();
        
        auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
        state.SetIterationTime(static_cast<double>(elapsed) / 1e9);
    }
    
    state.SetItemsProcessed(state.iterations());
}

// ============================================================================
// Server Streaming Latency Benchmark
// ============================================================================

BENCHMARK_F(UnaryLatencyFixture, SubscribeFirstMessageLatency)(benchmark::State& state) {
    // Warm-up
    {
        std::atomic<bool> running(true);
        std::thread subscriber([&]() {
            grpc::ClientContext context;
            SubscribeRequest request;
            request.set_topic("latency_warmup");
            auto reader = stub_->Subscribe(&context, request);
            SubscriptionUpdate update;
            while (running && reader->Read(&update)) {}
        });
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        
        grpc::ClientContext pub_context;
        PublishRequest pub_req;
        pub_req.set_topic("latency_warmup");
        pub_req.set_message("warmup");
        PublishResponse pub_resp;
        stub_->Publish(&pub_context, pub_req, &pub_resp);
        
        running = false;
        subscriber.join();
    }
    
    // Benchmark
    for (auto _ : state) {
        std::atomic<bool> running(true);
        std::atomic<bool> received(false);
        std::chrono::nanoseconds latency;
        
        std::thread subscriber([&]() {
            grpc::ClientContext context;
            SubscribeRequest request;
            request.set_topic("latency_test");
            auto reader = stub_->Subscribe(&context, request);
            SubscriptionUpdate update;
            if (reader->Read(&update)) {
                received = true;
            }
        });
        
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        
        auto start = std::chrono::high_resolution_clock::now();
        grpc::ClientContext pub_context;
        PublishRequest pub_req;
        pub_req.set_topic("latency_test");
        pub_req.set_message("latency_message");
        PublishResponse pub_resp;
        stub_->Publish(&pub_context, pub_req, &pub_resp);
        auto end = std::chrono::high_resolution_clock::now();
        
        latency = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start);
        
        running = false;
        subscriber.join();
        
        state.SetIterationTime(static_cast<double>(latency.count()) / 1e9);
    }
    
    state.SetItemsProcessed(state.iterations());
}

BENCHMARK_MAIN();

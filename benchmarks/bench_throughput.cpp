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
// Throughput Benchmark
// ============================================================================

class ThroughputFixture : public ::benchmark::Fixture {
public:
    ThroughputFixture() : port_(0) {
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
    }
    
    ~ThroughputFixture() override {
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

BENCHMARK_F(ThroughputFixture, UnaryThroughput)(benchmark::State& state) {
    // Warm-up
    for (int i = 0; i < 100; i++) {
        grpc::ClientContext context;
        SetRequest request;
        request.set_key("warmup_" + std::to_string(i));
        request.set_value("warmup_value");
        SetResponse response;
        stub_->Set(&context, request, &response);
    }
    
    // Benchmark
    int ops = 0;
    auto start = std::chrono::high_resolution_clock::now();
    
    for (auto _ : state) {
        grpc::ClientContext context;
        SetRequest request;
        request.set_key("throughput_" + std::to_string(ops++));
        request.set_value("throughput_value");
        SetResponse response;
        stub_->Set(&context, request, &response);
        
        if (ops >= 10000) {
            break;
        }
    }
    
    auto end = std::chrono::high_resolution_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
    
    double throughput = (ops * 1000.0) / elapsed;
    state.SetItemsProcessed(ops);
    state.SetBytesProcessed(ops * 50); // Approximate bytes per operation
    
    state.SetLabel("Throughput: " + std::to_string(throughput) + " ops/sec");
}

BENCHMARK_F(ThroughputFixture, ServerStreamingThroughput)(benchmark::State& state) {
    const int num_messages = 1000;
    
    // Warm-up
    {
        std::atomic<bool> running(true);
        std::atomic<int> count(0);
        
        std::thread subscriber([&]() {
            grpc::ClientContext context;
            SubscribeRequest request;
            request.set_topic("stream_warmup");
            auto reader = stub_->Subscribe(&context, request);
            SubscriptionUpdate update;
            while (running && reader->Read(&update)) {
                count++;
            }
        });
        
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        
        for (int i = 0; i < 100; i++) {
            grpc::ClientContext pub_context;
            PublishRequest pub_req;
            pub_req.set_topic("stream_warmup");
            pub_req.set_message("warmup_" + std::to_string(i));
            PublishResponse pub_resp;
            stub_->Publish(&pub_context, pub_req, &pub_resp);
        }
        
        running = false;
        subscriber.join();
    }
    
    // Benchmark
    std::atomic<bool> running(true);
    std::atomic<int> received(0);
    
    std::thread subscriber([&]() {
        grpc::ClientContext context;
        SubscribeRequest request;
        request.set_topic("stream_throughput");
        auto reader = stub_->Subscribe(&context, request);
        SubscriptionUpdate update;
        while (running && reader->Read(&update)) {
            received++;
        }
    });
    
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    auto start = std::chrono::high_resolution_clock::now();
    
    for (int i = 0; i < num_messages; i++) {
        grpc::ClientContext pub_context;
        PublishRequest pub_req;
        pub_req.set_topic("stream_throughput");
        pub_req.set_message("message_" + std::to_string(i));
        PublishResponse pub_resp;
        stub_->Publish(&pub_context, pub_req, &pub_resp);
    }
    
    // Wait for all messages to be received
    while (received < num_messages) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    auto end = std::chrono::high_resolution_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
    
    running = false;
    subscriber.join();
    
    double throughput = (num_messages * 1000.0) / elapsed;
    state.SetItemsProcessed(num_messages);
    state.SetBytesProcessed(num_messages * 100); // Approximate bytes per message
    
    state.SetLabel("Throughput: " + std::to_string(throughput) + " msgs/sec");
}

BENCHMARK_F(ThroughputFixture, ClientStreamingThroughput)(benchmark::State& state) {
    const int num_items = 1000;
    
    // Warm-up
    {
        auto writer = stub_->BulkSet(&context);
        for (int i = 0; i < 100; i++) {
            BulkSetRequest req;
            req.set_key("bulk_warmup_" + std::to_string(i));
            req.set_value("bulk_warmup_value");
            writer->Write(req);
        }
        writer->WritesDone();
        BulkSetResponse response;
        writer->Finish();
    }
    
    // Benchmark
    auto start = std::chrono::high_resolution_clock::now();
    
    grpc::ClientContext context;
    auto writer = stub_->BulkSet(&context);
    
    for (int i = 0; i < num_items; i++) {
        BulkSetRequest req;
        req.set_key("bulk_throughput_" + std::to_string(i));
        req.set_value("bulk_throughput_value");
        writer->Write(req);
    }
    
    writer->WritesDone();
    BulkSetResponse response;
    writer->Finish();
    
    auto end = std::chrono::high_resolution_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
    
    double throughput = (num_items * 1000.0) / elapsed;
    state.SetItemsProcessed(num_items);
    state.SetBytesProcessed(num_items * 100);
    
    state.SetLabel("Throughput: " + std::to_string(throughput) + " items/sec");
}

BENCHMARK_MAIN();

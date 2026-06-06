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
#include <vector>

using namespace kvstore;

// ============================================================================
// Pub/Sub Scaling Benchmark
// ============================================================================

class PubSubScalingFixture : public ::benchmark::Fixture {
public:
    PubSubScalingFixture() : port_(0) {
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
    
    ~PubSubScalingFixture() override {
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

static void BM_PubSubScaling(benchmark::State& state, int num_subscribers) {
    const int num_messages = 100;
    
    // Start subscribers
    std::vector<std::thread> subscribers;
    std::atomic<bool> running(true);
    std::atomic<int> total_received(0);
    
    for (int i = 0; i < num_subscribers; i++) {
        subscribers.emplace_back([&]() {
            grpc::ClientContext context;
            SubscribeRequest request;
            request.set_topic("scaling_topic");
            auto reader = stub_->Subscribe(&context, request);
            SubscriptionUpdate update;
            while (running && reader->Read(&update)) {
                total_received++;
            }
        });
    }
    
    // Wait for subscribers to connect
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    // Benchmark
    for (auto _ : state) {
        auto start = std::chrono::high_resolution_clock::now();
        
        for (int i = 0; i < num_messages; i++) {
            grpc::ClientContext pub_context;
            PublishRequest pub_req;
            pub_req.set_topic("scaling_topic");
            pub_req.set_message("message_" + std::to_string(i));
            PublishResponse pub_resp;
            stub_->Publish(&pub_context, pub_req, &pub_resp);
        }
        
        // Wait for all messages to be received
        int expected = num_subscribers * num_messages;
        while (total_received < expected) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        
        auto end = std::chrono::high_resolution_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
        
        double latency_us = static_cast<double>(elapsed) / num_messages;
        state.SetIterationTime(latency_us / 1e6);
        
        // Reset for next iteration
        total_received = 0;
    }
    
    running = false;
    for (auto& sub : subscribers) {
        sub.join();
    }
    
    state.SetItemsProcessed(num_messages * num_subscribers * state.iterations());
    state.SetLabel("Subscribers: " + std::to_string(num_subscribers));
}

// Run with different subscriber counts
static void BM_PubSubScaling_1(benchmark::State& state) {
    BM_PubSubScaling(state, 1);
}
BENCHMARK(BM_PubSubScaling_1);

static void BM_PubSubScaling_10(benchmark::State& state) {
    BM_PubSubScaling(state, 10);
}
BENCHMARK(BM_PubSubScaling_10);

static void BM_PubSubScaling_100(benchmark::State& state) {
    BM_PubSubScaling(state, 100);
}
BENCHMARK(BM_PubSubScaling_100);

static void BM_PubSubScaling_1000(benchmark::State& state) {
    BM_PubSubScaling(state, 1000);
}
BENCHMARK(BM_PubSubScaling_1000);

BENCHMARK_MAIN();

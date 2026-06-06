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
// Concurrency Scaling Benchmark
// ============================================================================

class ConcurrencyScalingFixture : public ::benchmark::Fixture {
public:
    ConcurrencyScalingFixture() : port_(0) {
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
    
    ~ConcurrencyScalingFixture() override {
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

static void BM_ConcurrencyScaling(benchmark::State& state, int num_clients) {
    const int ops_per_client = 1000;
    
    // Warm-up with single client
    {
        grpc::ClientContext context;
        SetRequest request;
        request.set_key("warmup");
        request.set_value("warmup_value");
        SetResponse response;
        stub_->Set(&context, request, &response);
    }
    
    // Benchmark
    std::vector<std::thread> clients;
    std::atomic<int> total_ops(0);
    
    auto start = std::chrono::high_resolution_clock::now();
    
    for (int c = 0; c < num_clients; c++) {
        clients.emplace_back([&, c]() {
            // Each client creates its own channel to avoid connection issues
            std::string target = "127.0.0.1:" + std::to_string(state.range(0));
            auto channel = grpc::CreateChannel(target, grpc::InsecureChannelCredentials());
            auto stub = KVStore::NewStub(channel);
            
            for (int i = 0; i < ops_per_client / num_clients; i++) {
                grpc::ClientContext context;
                SetRequest request;
                request.set_key("concurrent_" + std::to_string(c) + "_" + std::to_string(i));
                request.set_value("value");
                SetResponse response;
                stub_->Set(&context, request, &response);
                total_ops++;
            }
        });
    }
    
    for (auto& client : clients) {
        client.join();
    }
    
    auto end = std::chrono::high_resolution_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
    
    double throughput = (total_ops * 1000.0) / elapsed;
    state.SetItemsProcessed(total_ops);
    state.SetBytesProcessed(total_ops * 50);
    
    state.SetLabel("Clients: " + std::to_string(num_clients) + ", Throughput: " + 
                   std::to_string(throughput) + " ops/sec");
}

// Run with different client counts
static void BM_ConcurrencyScaling_1(benchmark::State& state) {
    BM_ConcurrencyScaling(state, 1);
}
BENCHMARK(BM_ConcurrencyScaling_1);

static void BM_ConcurrencyScaling_8(benchmark::State& state) {
    BM_ConcurrencyScaling(state, 8);
}
BENCHMARK(BM_ConcurrencyScaling_8);

static void BM_ConcurrencyScaling_64(benchmark::State& state) {
    BM_ConcurrencyScaling(state, 64);
}
BENCHMARK(BM_ConcurrencyScaling_64);

static void BM_ConcurrencyScaling_256(benchmark::State& state) {
    BM_ConcurrencyScaling(state, 256);
}
BENCHMARK(BM_ConcurrencyScaling_256);

BENCHMARK_MAIN();

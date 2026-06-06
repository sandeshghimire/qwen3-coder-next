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
// Payload Size Benchmark
// ============================================================================

class PayloadSizeFixture : public ::benchmark::Fixture {
public:
    PayloadSizeFixture() : port_(0) {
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
    
    ~PayloadSizeFixture() override {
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

static void BM_PayloadSize(benchmark::State& state, size_t payload_size) {
    const int num_ops = 1000;
    
    // Generate payload
    std::string payload(payload_size, 'x');
    
    // Warm-up
    {
        grpc::ClientContext context;
        SetRequest request;
        request.set_key("warmup");
        request.set_value(payload);
        SetResponse response;
        stub_->Set(&context, request, &response);
    }
    
    // Benchmark
    auto start = std::chrono::high_resolution_clock::now();
    
    for (int i = 0; i < num_ops; i++) {
        grpc::ClientContext context;
        SetRequest request;
        request.set_key("payload_" + std::to_string(i));
        request.set_value(payload);
        SetResponse response;
        stub_->Set(&context, request, &response);
    }
    
    auto end = std::chrono::high_resolution_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
    
    double throughput = (num_ops * 1000.0) / elapsed;
    size_t bytes_per_op = payload_size + 50; // Include key and metadata overhead
    
    state.SetItemsProcessed(num_ops);
    state.SetBytesProcessed(num_ops * bytes_per_op);
    
    state.SetLabel("Payload: " + std::to_string(payload_size) + " bytes, " +
                   "Throughput: " + std::to_string(throughput) + " ops/sec");
}

// Run with different payload sizes
static void BM_PayloadSize_64(benchmark::State& state) {
    BM_PayloadSize(state, 64);
}
BENCHMARK(BM_PayloadSize_64);

static void BM_PayloadSize_256(benchmark::State& state) {
    BM_PayloadSize(state, 256);
}
BENCHMARK(BM_PayloadSize_256);

static void BM_PayloadSize_1024(benchmark::State& state) {
    BM_PayloadSize(state, 1024);
}
BENCHMARK(BM_PayloadSize_1024);

static void BM_PayloadSize_4096(benchmark::State& state) {
    BM_PayloadSize(state, 4096);
}
BENCHMARK(BM_PayloadSize_4096);

static void BM_PayloadSize_16384(benchmark::State& state) {
    BM_PayloadSize(state, 16384);
}
BENCHMARK(BM_PayloadSize_16384);

BENCHMARK_MAIN();

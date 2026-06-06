#include <grpcpp/grpcpp.h>
#include <grpcpp/health_check_service_interface.h>
#include <grpcpp/ext/proto_server_reflection_plugin.h>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <atomic>
#include <signal.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>

#include "kvstore/kvstore_service.h"

namespace kvstore {

class Server {
public:
    Server() : port_(0) {
        // Enable reflection API
        grpc::ServerBuilder builder;
        
        // Listen on any available port
        builder.AddListeningPort("0.0.0.0:0", grpc::InsecureServerCredentials(), &port_);
        
        // Register service
        service_ = std::make_unique<KVStoreServiceImpl>();
        builder.RegisterService(service_.get());
        
        // Add health check
        health_check_service_ = grpc::HealthCheckServiceInterface::Create(&health_status_);
        builder.RegisterService(health_check_service_.get());
        
        // Build and start server
        server_ = builder.BuildAndStart();
        
        if (!server_) {
            throw std::runtime_error("Failed to start server");
        }
    }
    
    ~Server() {
        Shutdown();
    }
    
    // Disable copy and move
    Server(const Server&) = delete;
    Server& operator=(const Server&) = delete;
    Server(Server&&) = delete;
    Server& operator=(Server&&) = delete;
    
    void Shutdown() {
        if (server_) {
            server_->Shutdown();
            server_.reset();
        }
    }
    
    int getPort() const { return port_; }
    
    bool isRunning() const {
        return server_ && health_status_ == "SERVING";
    }
    
    void waitForShutdown() {
        server_->Wait();
    }
    
    void setServing() {
        health_status_ = "SERVING";
    }
    
    void setNotServing() {
        health_status_ = "NOT_SERVING";
    }

private:
    std::unique_ptr<grpc::Server> server_;
    std::unique_ptr<KVStoreServiceImpl> service_;
    std::unique_ptr<grpc::HealthCheckServiceInterface> health_check_service_;
    std::string health_status_ = "SERVING";
    int port_;
};

} // namespace kvstore

// Global flag for graceful shutdown
static std::atomic<bool> g_shutdown_requested(false);

static void handleSignal(int signum) {
    (void)signum;
    g_shutdown_requested = true;
}

int main(int argc, char** argv) {
    // Set up signal handlers
    struct sigaction sa;
    sa.sa_handler = handleSignal;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGINT, &sa, nullptr);
    sigaction(SIGTERM, &sa, nullptr);
    
    std::cout << "Starting KVStore gRPC server..." << std::endl;
    
    try {
        kvstore::Server server;
        int port = server.getPort();
        
        std::cout << "Server started on port " << port << std::endl;
        std::cout << "Press Ctrl+C to stop the server." << std::endl;
        
        server.setServing();
        
        // Run server until shutdown requested
        while (!g_shutdown_requested) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        
        std::cout << "Shutting down server..." << std::endl;
        server.setNotServing();
        server.Shutdown();
        
        std::cout << "Server stopped." << std::endl;
        
    } catch (const std::exception& e) {
        std::cerr << "Server error: " << e.what() << std::endl;
        return 1;
    }
    
    return 0;
}

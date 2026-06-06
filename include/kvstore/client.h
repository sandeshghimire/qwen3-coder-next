#ifndef KVSTORE_CLIENT_H
#define KVSTORE_CLIENT_H

#include <grpcpp/grpcpp.h>
#include <string>
#include <memory>
#include <iostream>
#include <thread>
#include <chrono>
#include <atomic>
#include <mutex>
#include <condition_variable>

#include "kvstore.grpc.pb.h"

namespace kvstore {

/**
 * @brief gRPC client for KVStore service.
 * 
 * Provides methods to exercise all four gRPC patterns:
 * - Unary: Get, Set, Delete, Publish
 * - Server streaming: Subscribe
 * - Client streaming: BulkSet
 * - Bidirectional streaming: Session
 */
class Client {
public:
    Client(const std::string& host, int port);
    ~Client();
    
    // Disable copy and move
    Client(const Client&) = delete;
    Client& operator=(const Client&) = delete;
    Client(Client&&) = delete;
    Client& operator=(Client&&) = delete;
    
    // Unary operations
    bool get(const std::string& key, std::string& value);
    bool set(const std::string& key, const std::string& value);
    bool del(const std::string& key);
    bool publish(const std::string& topic, const std::string& message);
    
    // Server streaming: Subscribe
    void subscribe(const std::string& topic, 
                   std::function<void(const SubscriptionUpdate&)> callback,
                   std::atomic<bool>& running);
    
    // Client streaming: BulkSet
    bool bulkSet(const std::vector<std::pair<std::string, std::string>>& items,
                 int& total, int& successful, int& failed);
    
    // Bidirectional streaming: Session
    void session(std::function<void(const SessionResponse&)> response_callback,
                 std::atomic<bool>& running);
    
    void sessionSendSubscribe(ClientSessionStream* stream, const std::string& topic);
    void sessionSendUnsubscribe(ClientSessionStream* stream, const std::string& topic);
    void sessionSendSet(ClientSessionStream* stream, const std::string& key, const std::string& value);
    void sessionSendGet(ClientSessionStream* stream, const std::string& key);
    
    bool isConnected() const { return channel_ && channel_->GetState(false) == GRPC_CHANNEL_READY; }

private:
    std::shared_ptr<grpc::Channel> channel_;
    std::unique_ptr<KVStore::Stub> stub_;
    
    // Session stream wrapper
    class ClientSessionStream {
    public:
        ClientSessionStream(std::unique_ptr<grpc::ClientReaderWriter<SessionRequest, SessionResponse>> stream)
            : stream_(std::move(stream)) {}
        
        bool write(const SessionRequest& request) {
            return stream_->Write(request);
        }
        
        bool read(SessionResponse* response) {
            return stream_->Read(response);
        }
        
    private:
        std::unique_ptr<grpc::ClientReaderWriter<SessionRequest, SessionResponse>> stream_;
    };
};

} // namespace kvstore

#endif // KVSTORE_CLIENT_H

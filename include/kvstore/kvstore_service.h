#ifndef KVSTORE_KVSTORE_SERVICE_H
#define KVSTORE_KVSTORE_SERVICE_H

#include <grpcpp/grpcpp.h>
#include <grpcpp/health_check_service_interface.h>
#include <memory>
#include "kvstore.pb.h"
#include "kvstore.h"
#include "subscriber_registry.h"

namespace kvstore {

/**
 * @brief Implementation of the KVStore gRPC service.
 * 
 * Handles all four gRPC communication patterns:
 * - Unary: Get
 * - Server streaming: Subscribe
 * - Client streaming: BulkSet
 * - Bidirectional streaming: Session
 * 
 * Also provides Publish for pub/sub operations.
 */
class KVStoreServiceImpl final : public KVStore::Service {
public:
    KVStoreServiceImpl();
    ~KVStoreServiceImpl() override = default;

    // Disable copy and move
    KVStoreServiceImpl(const KVStoreServiceImpl&) = delete;
    KVStoreServiceImpl& operator=(const KVStoreServiceImpl&) = delete;
    KVStoreServiceImpl(KVStoreServiceImpl&&) = delete;
    KVStoreServiceImpl& operator=(KVStoreServiceImpl&&) = delete;

    // gRPC service methods
    grpc::Status Get(grpc::ServerContext* context,
                     const GetRequest* request,
                     GetResponse* response) override;
    
    grpc::Status Subscribe(grpc::ServerContext* context,
                           const SubscribeRequest* request,
                           grpc::ServerWriter<SubscriptionUpdate>* writer) override;
    
    grpc::Status BulkSet(grpc::ServerContext* context,
                         grpc::ServerReader<BulkSetRequest>* reader,
                         BulkSetResponse* response) override;
    
    grpc::Status Session(grpc::ServerContext* context,
                         grpc::ServerReaderWriter<SessionResponse, SessionRequest>* stream) override;
    
    grpc::Status Publish(grpc::ServerContext* context,
                         const PublishRequest* request,
                         PublishResponse* response) override;

    // Utility methods
    void shutdown();
    bool isRunning() const { return running_; }

private:
    KeyValueStore store_;
    SubscriberRegistry registry_;
    bool running_;
};

} // namespace kvstore

#endif // KVSTORE_KVSTORE_SERVICE_H

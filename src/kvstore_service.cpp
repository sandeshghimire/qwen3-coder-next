#include "kvstore/kvstore_service.h"
#include <thread>
#include <atomic>

namespace kvstore {

KVStoreServiceImpl::KVStoreServiceImpl() : running_(true) {}

grpc::Status KVStoreServiceImpl::Get(grpc::ServerContext* context,
                                      const GetRequest* request,
                                      GetResponse* response) {
    (void)context; // Unused in this implementation
    
    std::string value;
    if (store_.get(request->key(), value)) {
        response->set_value(value);
        response->set_found(true);
    } else {
        response->set_found(false);
    }
    
    return grpc::Status::OK;
}

grpc::Status KVStoreServiceImpl::Subscribe(grpc::ServerContext* context,
                                            const SubscribeRequest* request,
                                            grpc::ServerWriter<SubscriptionUpdate>* writer) {
    (void)context; // Unused in this implementation
    
    const std::string& topic = request->topic();
    
    // Add subscriber to registry
    auto writer_ptr = std::shared_ptr<grpc::ServerWriter<SubscriptionUpdate>>(writer,
        [this, topic](grpc::ServerWriter<SubscriptionUpdate>* w) {
            // Custom deleter that removes subscriber when stream closes
            registry_.removeSubscriber(topic, std::shared_ptr<grpc::ServerWriter<SubscriptionUpdate>>(w));
        });
    
    registry_.addSubscriber(topic, writer_ptr);
    
    // Keep the stream open - subscribers will receive messages via publish
    // The stream closes when the client disconnects or server shuts down
    // We wait for the client to disconnect by waiting on the context
    
    while (running_ && !context->IsCancelled()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    
    return grpc::Status::OK;
}

grpc::Status KVStoreServiceImpl::BulkSet(grpc::ServerContext* context,
                                          grpc::ServerReader<BulkSetRequest>* reader,
                                          BulkSetResponse* response) {
    (void)context; // Unused in this implementation
    
    BulkSetRequest bulk_request;
    int total = 0;
    int successful = 0;
    int failed = 0;
    
    while (reader->Read(&bulk_request)) {
        total++;
        if (store_.set(bulk_request.key(), bulk_request.value())) {
            successful++;
        } else {
            failed++;
        }
    }
    
    response->set_total_keys(total);
    response->set_successful_sets(successful);
    response->set_failed_sets(failed);
    
    return grpc::Status::OK;
}

grpc::Status KVStoreServiceImpl::Session(grpc::ServerContext* context,
                                          grpc::ServerReaderWriter<SessionResponse, SessionRequest>* stream) {
    (void)context; // Unused in this implementation
    
    SessionRequest request;
    
    while (running_ && !context->IsCancelled() && stream->Read(&request)) {
        SessionResponse response;
        
        // Handle different command types
        if (request.has_subscribe_topic()) {
            // Subscribe to a topic - this is a simplified version
            // In a full implementation, we'd track subscriptions per session
            response.set_error("Subscribe not fully implemented in Session - use Subscribe RPC");
        } else if (request.has_unsubscribe_topic()) {
            response.set_error("Unsubscribe not implemented in Session");
        } else if (request.has_set_key()) {
            // For simplicity, we use a default value or extract from key
            // A better design would have separate fields
            store_.set(request.set_key(), "session_value");
            response.mutable_set_response()->set_success(true);
        } else if (request.has_get_key()) {
            std::string value;
            if (store_.get(request.get_key(), value)) {
                response.mutable_get_response()->set_value(value);
                response.mutable_get_response()->set_found(true);
            } else {
                response.mutable_get_response()->set_found(false);
            }
        } else {
            response.set_error("Unknown command");
        }
        
        if (!stream->Write(response)) {
            break; // Client disconnected
        }
    }
    
    return grpc::Status::OK;
}

grpc::Status KVStoreServiceImpl::Publish(grpc::ServerContext* context,
                                          const PublishRequest* request,
                                          PublishResponse* response) {
    (void)context; // Unused in this implementation
    
    int subscribers_notified = registry_.publish(request->topic(), request->message());
    
    response->set_success(true);
    response->set_subscribers_notified(subscribers_notified);
    
    return grpc::Status::OK;
}

void KVStoreServiceImpl::shutdown() {
    running_ = false;
}

} // namespace kvstore

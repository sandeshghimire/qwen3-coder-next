#include "kvstore/client.h"
#include <grpcpp/create_channel.h>
#include <grpcpp/channel.h>
#include <grpcpp/client_context.h>
#include <grpcpp/status.h>

namespace kvstore {

Client::Client(const std::string& host, int port) {
    std::string target = host + ":" + std::to_string(port);
    channel_ = grpc::CreateChannel(target, grpc::InsecureChannelCredentials());
    stub_ = KVStore::NewStub(channel_);
}

Client::~Client() {
    channel_.reset();
}

bool Client::get(const std::string& key, std::string& value) {
    grpc::ClientContext context;
    GetRequest request;
    request.set_key(key);
    GetResponse response;
    
    grpc::Status status = stub_->Get(&context, request, &response);
    
    if (status.ok()) {
        if (response.found()) {
            value = response.value();
        }
        return response.found();
    }
    
    std::cerr << "Get error: " << status.error_message() << std::endl;
    return false;
}

bool Client::set(const std::string& key, const std::string& value) {
    grpc::ClientContext context;
    SetRequest request;
    request.set_key(key);
    request.set_value(value);
    SetResponse response;
    
    grpc::Status status = stub_->Set(&context, request, &response);
    
    if (status.ok()) {
        return response.success();
    }
    
    std::cerr << "Set error: " << status.error_message() << std::endl;
    return false;
}

bool Client::del(const std::string& key) {
    grpc::ClientContext context;
    DeleteRequest request;
    request.set_key(key);
    DeleteResponse response;
    
    grpc::Status status = stub_->Delete(&context, request, &response);
    
    if (status.ok()) {
        return response.success();
    }
    
    std::cerr << "Delete error: " << status.error_message() << std::endl;
    return false;
}

bool Client::publish(const std::string& topic, const std::string& message) {
    grpc::ClientContext context;
    PublishRequest request;
    request.set_topic(topic);
    request.set_message(message);
    PublishResponse response;
    
    grpc::Status status = stub_->Publish(&context, request, &response);
    
    if (status.ok()) {
        std::cout << "Published to " << response.subscribers_notified() << " subscribers" << std::endl;
        return response.success();
    }
    
    std::cerr << "Publish error: " << status.error_message() << std::endl;
    return false;
}

void Client::subscribe(const std::string& topic,
                       std::function<void(const SubscriptionUpdate&)> callback,
                       std::atomic<bool>& running) {
    grpc::ClientContext context;
    SubscribeRequest request;
    request.set_topic(topic);
    
    std::unique_ptr<grpc::ClientReader<SubscriptionUpdate>> reader(
        stub_->Subscribe(&context, request));
    
    SubscriptionUpdate update;
    while (running && reader->Read(&update)) {
        callback(update);
    }
    
    grpc::Status status = reader->Finish();
    if (!status.ok()) {
        std::cerr << "Subscribe stream ended: " << status.error_message() << std::endl;
    }
}

bool Client::bulkSet(const std::vector<std::pair<std::string, std::string>>& items,
                     int& total, int& successful, int& failed) {
    grpc::ClientContext context;
    
    std::unique_ptr<grpc::ClientWriter<BulkSetRequest>> writer(
        stub_->BulkSet(&context, &response));
    
    total = 0;
    successful = 0;
    failed = 0;
    
    for (const auto& item : items) {
        BulkSetRequest req;
        req.set_key(item.first);
        req.set_value(item.second);
        if (!writer->Write(req)) {
            std::cerr << "Failed to write BulkSet request" << std::endl;
            failed++;
            total++;
            break;
        }
        total++;
    }
    
    writer->WritesDone();
    
    BulkSetResponse response;
    grpc::Status status = writer->Finish();
    
    if (status.ok()) {
        total = response.total_keys();
        successful = response.successful_sets();
        failed = response.failed_sets();
        return true;
    }
    
    std::cerr << "BulkSet error: " << status.error_message() << std::endl;
    return false;
}

void Client::session(std::function<void(const SessionResponse&)> response_callback,
                     std::atomic<bool>& running) {
    grpc::ClientContext context;
    
    auto stream = stub_->Session(&context);
    
    // Start reader thread
    std::thread reader_thread([this, &stream, &response_callback, &running]() {
        SessionResponse response;
        while (running && stream->Read(&response)) {
            response_callback(response);
        }
    });
    
    // Keep stream open for user to send messages
    // Reader thread will handle responses
    
    reader_thread.join();
}

void Client::sessionSendSubscribe(ClientSessionStream* stream, const std::string& topic) {
    SessionRequest request;
    request.set_subscribe_topic(topic);
    stream->write(request);
}

void Client::sessionSendUnsubscribe(ClientSessionStream* stream, const std::string& topic) {
    SessionRequest request;
    request.set_unsubscribe_topic(topic);
    stream->write(request);
}

void Client::sessionSendSet(ClientSessionStream* stream, const std::string& key, const std::string& value) {
    SessionRequest request;
    request.set_set_key(key);
    request.set_value(value);
    stream->write(request);
}

void Client::sessionSendGet(ClientSessionStream* stream, const std::string& key) {
    SessionRequest request;
    request.set_get_key(key);
    stream->write(request);
}

} // namespace kvstore

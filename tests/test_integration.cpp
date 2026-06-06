#include <gtest/gtest.h>
#include "kvstore/kvstore_service.h"
#include "kvstore/client.h"
#include <grpcpp/create_channel.h>
#include <grpcpp/server.h>
#include <grpcpp/server_builder.h>
#include <grpcpp/health_check_service_interface.h>
#include <thread>
#include <chrono>
#include <memory>
#include <atomic>

using namespace kvstore;

// Integration test base class
class IntegrationTest : public ::testing::Test {
protected:
    void SetUp() override {
        // Start server on a random available port
        grpc::ServerBuilder builder;
        builder.AddListeningPort("127.0.0.1:0", grpc::InsecureServerCredentials(), &port_);
        
        service_ = std::make_unique<KVStoreServiceImpl>();
        builder.RegisterService(service_.get());
        
        server_ = builder.BuildAndStart();
        ASSERT_NE(server_, nullptr);
        
        // Create client
        std::string target = "127.0.0.1:" + std::to_string(port_);
        channel_ = grpc::CreateChannel(target, grpc::InsecureChannelCredentials());
        stub_ = KVStore::NewStub(channel_);
        
        // Wait for server to be ready
        int max_attempts = 50;
        int attempts = 0;
        while (attempts < max_attempts) {
            auto state = channel_->GetState(true);
            if (state == GRPC_CHANNEL_READY) {
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            attempts++;
        }
        
        ASSERT_EQ(channel_->GetState(true), GRPC_CHANNEL_READY);
    }
    
    void TearDown() override {
        if (server_) {
            server_->Shutdown();
            server_.reset();
        }
    }
    
    int port_;
    std::unique_ptr<grpc::Server> server_;
    std::unique_ptr<KVStoreServiceImpl> service_;
    std::shared_ptr<grpc::Channel> channel_;
    std::unique_ptr<KVStore::Stub> stub_;
};

// Unary RPC tests
TEST_F(IntegrationTest, UnaryGet) {
    // Set a value
    grpc::ClientContext set_context;
    SetRequest set_req;
    set_req.set_key("test_key");
    set_req.set_value("test_value");
    SetResponse set_resp;
    
    auto status = stub_->Set(&set_context, set_req, &set_resp);
    ASSERT_TRUE(status.ok());
    ASSERT_TRUE(set_resp.success());
    
    // Get the value
    grpc::ClientContext get_context;
    GetRequest get_req;
    get_req.set_key("test_key");
    GetResponse get_resp;
    
    status = stub_->Get(&get_context, get_req, &get_resp);
    ASSERT_TRUE(status.ok());
    ASSERT_TRUE(get_resp.found());
    ASSERT_EQ(get_resp.value(), "test_value");
}

TEST_F(IntegrationTest, UnarySet) {
    grpc::ClientContext context;
    SetRequest request;
    request.set_key("key1");
    request.set_value("value1");
    SetResponse response;
    
    auto status = stub_->Set(&context, request, &response);
    ASSERT_TRUE(status.ok());
    ASSERT_TRUE(response.success());
}

TEST_F(IntegrationTest, UnaryDelete) {
    // First set a value
    grpc::ClientContext set_context;
    SetRequest set_req;
    set_req.set_key("delete_key");
    set_req.set_value("delete_value");
    SetResponse set_resp;
    stub_->Set(&set_context, set_req, &set_resp);
    
    // Delete it
    grpc::ClientContext del_context;
    DeleteRequest del_req;
    del_req.set_key("delete_key");
    DeleteResponse del_resp;
    
    auto status = stub_->Delete(&del_context, del_req, &del_resp);
    ASSERT_TRUE(status.ok());
    ASSERT_TRUE(del_resp.success());
    
    // Verify it's gone
    grpc::ClientContext get_context;
    GetRequest get_req;
    get_req.set_key("delete_key");
    GetResponse get_resp;
    
    status = stub_->Get(&get_context, get_req, &get_resp);
    ASSERT_TRUE(status.ok());
    ASSERT_FALSE(get_resp.found());
}

TEST_F(IntegrationTest, UnaryPublish) {
    grpc::ClientContext context;
    PublishRequest request;
    request.set_topic("test_topic");
    request.set_message("test_message");
    PublishResponse response;
    
    auto status = stub_->Publish(&context, request, &response);
    ASSERT_TRUE(status.ok());
    ASSERT_TRUE(response.success());
}

// Server streaming test
TEST_F(IntegrationTest, ServerStreamingSubscribe) {
    std::atomic<bool> running(true);
    std::atomic<int> message_count(0);
    
    // Start subscriber in a separate thread
    std::thread subscriber_thread([this, &running, &message_count]() {
        grpc::ClientContext context;
        SubscribeRequest request;
        request.set_topic("subscribe_topic");
        
        auto reader = stub_->Subscribe(&context, request);
        SubscriptionUpdate update;
        
        while (running && reader->Read(&update)) {
            message_count++;
        }
    });
    
    // Give subscriber time to connect
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    // Publish a message
    grpc::ClientContext pub_context;
    PublishRequest pub_req;
    pub_req.set_topic("subscribe_topic");
    pub_req.set_message("test_message");
    PublishResponse pub_resp;
    
    auto status = stub_->Publish(&pub_context, pub_req, &pub_resp);
    ASSERT_TRUE(status.ok());
    
    // Wait for message to be received
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    
    // Clean up
    running = false;
    if (subscriber_thread.joinable()) {
        subscriber_thread.join();
    }
    
    // We should have received at least one message
    EXPECT_GE(message_count, 1);
}

// Client streaming test
TEST_F(IntegrationTest, ClientStreamingBulkSet) {
    grpc::ClientContext context;
    
    auto writer = stub_->BulkSet(&context);
    
    // Send multiple requests
    BulkSetRequest req1, req2, req3;
    req1.set_key("bulk1");
    req1.set_value("val1");
    req2.set_key("bulk2");
    req2.set_value("val2");
    req3.set_key("bulk3");
    req3.set_value("val3");
    
    writer->Write(req1);
    writer->Write(req2);
    writer->Write(req3);
    writer->WritesDone();
    
    BulkSetResponse response;
    auto status = writer->Finish();
    
    ASSERT_TRUE(status.ok());
    EXPECT_EQ(response.total_keys(), 3);
    EXPECT_EQ(response.successful_sets(), 3);
}

// Bidirectional streaming test
TEST_F(IntegrationTest, BidirectionalStreamingSession) {
    grpc::ClientContext context;
    
    auto stream = stub_->Session(&context);
    
    // Send a request
    SessionRequest request;
    request.set_get_key("session_key");
    stream->Write(request);
    
    // Read response
    SessionResponse response;
    if (stream->Read(&response)) {
        // Response should have get_response field
        EXPECT_TRUE(response.has_get_response());
    }
    
    stream->WritesDone();
    auto status = stream->Finish();
    ASSERT_TRUE(status.ok());
}

// Pub/sub fan-out test
TEST_F(IntegrationTest, PubSubFanOut) {
    std::atomic<bool> running(true);
    std::atomic<int> subscriber1_count(0);
    std::atomic<int> subscriber2_count(0);
    
    // Start two subscribers
    std::thread subscriber1([this, &running, &subscriber1_count]() {
        grpc::ClientContext context;
        SubscribeRequest request;
        request.set_topic("fanout_topic");
        
        auto reader = stub_->Subscribe(&context, request);
        SubscriptionUpdate update;
        
        while (running && reader->Read(&update)) {
            subscriber1_count++;
        }
    });
    
    std::thread subscriber2([this, &running, &subscriber2_count]() {
        grpc::ClientContext context;
        SubscribeRequest request;
        request.set_topic("fanout_topic");
        
        auto reader = stub_->Subscribe(&context, request);
        SubscriptionUpdate update;
        
        while (running && reader->Read(&update)) {
            subscriber2_count++;
        }
    });
    
    // Give subscribers time to connect
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    // Publish a message
    grpc::ClientContext pub_context;
    PublishRequest pub_req;
    pub_req.set_topic("fanout_topic");
    pub_req.set_message("fanout_message");
    PublishResponse pub_resp;
    
    auto status = stub_->Publish(&pub_context, pub_req, &pub_resp);
    ASSERT_TRUE(status.ok());
    EXPECT_EQ(pub_resp.subscribers_notified(), 2);
    
    // Wait for messages to be received
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    
    // Clean up
    running = false;
    if (subscriber1.joinable()) subscriber1.join();
    if (subscriber2.joinable()) subscriber2.join();
    
    // Both subscribers should have received the message
    EXPECT_GE(subscriber1_count, 1);
    EXPECT_GE(subscriber2_count, 1);
}

// Cleanup test - subscriber disconnects
TEST_F(IntegrationTest, SubscriberCleanup) {
    std::atomic<bool> running(true);
    std::atomic<int> message_count(0);
    
    std::thread subscriber([this, &running, &message_count]() {
        grpc::ClientContext context;
        SubscribeRequest request;
        request.set_topic("cleanup_topic");
        
        auto reader = stub_->Subscribe(&context, request);
        SubscriptionUpdate update;
        
        while (running && reader->Read(&update)) {
            message_count++;
        }
    });
    
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    // Publish before disconnect
    grpc::ClientContext pub_context;
    PublishRequest pub_req;
    pub_req.set_topic("cleanup_topic");
    pub_req.set_message("before_disconnect");
    PublishResponse pub_resp;
    stub_->Publish(&pub_context, pub_req, &pub_resp);
    
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    // Disconnect subscriber
    running = false;
    subscriber.join();
    
    // Publish after disconnect - should not crash
    PublishRequest pub_req2;
    pub_req2.set_topic("cleanup_topic");
    pub_req2.set_message("after_disconnect");
    PublishResponse pub_resp2;
    
    auto status = stub_->Publish(&pub_context, pub_req2, &pub_resp2);
    ASSERT_TRUE(status.ok());
    
    // Registry should be cleaned up
    EXPECT_EQ(pub_resp2.subscribers_notified(), 0);
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}

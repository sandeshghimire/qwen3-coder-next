#include <gtest/gtest.h>
#include "kvstore/subscriber_registry.h"
#include <thread>
#include <chrono>
#include <memory>

using namespace kvstore;

// Mock writer class for testing
class MockWriter : public grpc::ServerWriter<SubscriptionUpdate> {
public:
    MockWriter() : write_count_(0) {}
    
    bool Write(const SubscriptionUpdate& msg) override {
        (void)msg;
        write_count_++;
        return true;
    }
    
    int getWriteCount() const { return write_count_; }
    void reset() { write_count_ = 0; }
    
private:
    int write_count_;
};

TEST(SubscriberRegistryTest, AddAndRemoveSubscriber) {
    SubscriberRegistry registry;
    auto writer = std::make_shared<MockWriter>();
    
    // Add subscriber
    EXPECT_TRUE(registry.addSubscriber("test-topic", writer));
    EXPECT_EQ(registry.getSubscriberCount("test-topic"), 1);
    EXPECT_EQ(registry.getTotalSubscriberCount(), 1);
    
    // Try to add same subscriber again (should fail)
    EXPECT_FALSE(registry.addSubscriber("test-topic", writer));
    
    // Remove subscriber
    registry.removeSubscriber("test-topic", writer);
    EXPECT_EQ(registry.getSubscriberCount("test-topic"), 0);
    EXPECT_EQ(registry.getTotalSubscriberCount(), 0);
}

TEST(SubscriberRegistryTest, MultipleSubscribers) {
    SubscriberRegistry registry;
    
    auto writer1 = std::make_shared<MockWriter>();
    auto writer2 = std::make_shared<MockWriter>();
    auto writer3 = std::make_shared<MockWriter>();
    
    // Add multiple subscribers
    registry.addSubscriber("topic1", writer1);
    registry.addSubscriber("topic1", writer2);
    registry.addSubscriber("topic2", writer3);
    
    EXPECT_EQ(registry.getSubscriberCount("topic1"), 2);
    EXPECT_EQ(registry.getSubscriberCount("topic2"), 1);
    EXPECT_EQ(registry.getTotalSubscriberCount(), 3);
    EXPECT_EQ(registry.getTopicCount(), 2);
}

TEST(SubscriberRegistryTest, PublishToSubscribers) {
    SubscriberRegistry registry;
    
    auto writer1 = std::make_shared<MockWriter>();
    auto writer2 = std::make_shared<MockWriter>();
    
    registry.addSubscriber("test-topic", writer1);
    registry.addSubscriber("test-topic", writer2);
    
    // Publish message
    int notified = registry.publish("test-topic", "test message");
    
    EXPECT_EQ(notified, 2);
    EXPECT_EQ(writer1->getWriteCount(), 1);
    EXPECT_EQ(writer2->getWriteCount(), 1);
}

TEST(SubscriberRegistryTest, PublishToMultipleTopics) {
    SubscriberRegistry registry;
    
    auto writer1 = std::make_shared<MockWriter>();
    auto writer2 = std::make_shared<MockWriter>();
    
    registry.addSubscriber("topic1", writer1);
    registry.addSubscriber("topic2", writer2);
    
    // Publish to topic1
    int notified1 = registry.publish("topic1", "message1");
    EXPECT_EQ(notified1, 1);
    EXPECT_EQ(writer1->getWriteCount(), 1);
    EXPECT_EQ(writer2->getWriteCount(), 0);
    
    // Publish to topic2
    int notified2 = registry.publish("topic2", "message2");
    EXPECT_EQ(notified2, 1);
    EXPECT_EQ(writer1->getWriteCount(), 1);
    EXPECT_EQ(writer2->getWriteCount(), 1);
}

TEST(SubscriberRegistryTest, CleanupOnRemove) {
    SubscriberRegistry registry;
    
    auto writer = std::make_shared<MockWriter>();
    
    registry.addSubscriber("topic", writer);
    EXPECT_EQ(registry.getTopicCount(), 1);
    
    registry.removeSubscriber("topic", writer);
    EXPECT_EQ(registry.getTopicCount(), 0);
}

TEST(SubscriberRegistryTest, ThreadSafety) {
    SubscriberRegistry registry;
    std::atomic<bool> stop(false);
    std::vector<std::thread> threads;
    
    // Multiple threads adding subscribers
    for (int i = 0; i < 4; i++) {
        threads.emplace_back([&registry, &stop, i]() {
            while (!stop) {
                auto writer = std::make_shared<MockWriter>();
                registry.addSubscriber("topic" + std::to_string(i), writer);
                std::this_thread::sleep_for(std::chrono::microseconds(10));
            }
        });
    }
    
    // Multiple threads publishing
    for (int i = 0; i < 4; i++) {
        threads.emplace_back([&registry, &stop, i]() {
            while (!stop) {
                registry.publish("topic" + std::to_string(i), "message");
                std::this_thread::sleep_for(std::chrono::microseconds(10));
            }
        });
    }
    
    // Let threads run for a bit
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    stop = true;
    
    for (auto& t : threads) {
        t.join();
    }
    
    // Should complete without deadlock or crash
    EXPECT_GT(registry.getTotalSubscriberCount(), 0);
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}

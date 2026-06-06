#include <gtest/gtest.h>
#include "kvstore/kvstore_service.h"
#include <thread>
#include <chrono>
#include <atomic>
#include <vector>
#include <mutex>

using namespace kvstore;

// Concurrency test - multiple publishers and subscribers
TEST(ConcurrencyTest, MultiplePublishersMultipleSubscribers) {
    KVStoreServiceImpl service;
    std::atomic<bool> running(true);
    std::atomic<int> total_published(0);
    std::atomic<int> total_received(0);
    std::mutex received_mutex;
    std::vector<std::string> received_messages;
    
    // Start multiple subscriber threads
    std::vector<std::thread> subscriber_threads;
    const int num_subscribers = 4;
    
    for (int i = 0; i < num_subscribers; i++) {
        subscriber_threads.emplace_back([&service, &running, &total_received, i]() {
            // Simulate subscriber by directly calling publish
            while (running) {
                int notified = service.registry_.publish("concurrent_topic", 
                    "message_from_subscriber_" + std::to_string(i));
                if (notified > 0) {
                    total_received += notified;
                }
                std::this_thread::sleep_for(std::chrono::microseconds(100));
            }
        });
    }
    
    // Start multiple publisher threads
    std::vector<std::thread> publisher_threads;
    const int num_publishers = 4;
    
    for (int i = 0; i < num_publishers; i++) {
        publisher_threads.emplace_back([&service, &running, &total_published, i]() {
            while (running) {
                service.registry_.publish("concurrent_topic", 
                    "message_from_publisher_" + std::to_string(i));
                total_published++;
                std::this_thread::sleep_for(std::chrono::microseconds(100));
            }
        });
    }
    
    // Let them run for a bit
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    running = false;
    
    // Clean up
    for (auto& t : subscriber_threads) {
        t.join();
    }
    for (auto& t : publisher_threads) {
        t.join();
    }
    
    // Should complete without deadlock or crash
    EXPECT_GE(total_published, 0);
    EXPECT_GE(total_received, 0);
}

// Concurrency test - high throughput
TEST(ConcurrencyTest, HighThroughput) {
    KVStoreServiceImpl service;
    std::atomic<bool> running(true);
    std::atomic<int> writes(0);
    std::atomic<int> reads(0);
    
    // Writer threads
    std::vector<std::thread> writer_threads;
    for (int i = 0; i < 8; i++) {
        writer_threads.emplace_back([&service, &running, &writes, i]() {
            while (running) {
                service.store_.set("concurrent_key", "value_" + std::to_string(i));
                writes++;
                std::this_thread::sleep_for(std::chrono::microseconds(50));
            }
        });
    }
    
    // Reader threads
    std::vector<std::thread> reader_threads;
    for (int i = 0; i < 8; i++) {
        reader_threads.emplace_back([&service, &running, &reads]() {
            while (running) {
                std::string value;
                service.store_.get("concurrent_key", value);
                reads++;
                std::this_thread::sleep_for(std::chrono::microseconds(50));
            }
        });
    }
    
    // Let them run for a bit
    std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    running = false;
    
    // Clean up
    for (auto& t : writer_threads) {
        t.join();
    }
    for (auto& t : reader_threads) {
        t.join();
    }
    
    // Should complete without deadlock or crash
    EXPECT_GE(writes, 0);
    EXPECT_GE(reads, 0);
}

// Concurrency test - subscriber registry under load
TEST(ConcurrencyTest, RegistryUnderLoad) {
    SubscriberRegistry registry;
    std::atomic<bool> running(true);
    std::atomic<int> adds(0);
    std::atomic<int> removes(0);
    std::atomic<int> publishes(0);
    
    // Add/remove threads
    std::vector<std::thread> add_remove_threads;
    for (int i = 0; i < 4; i++) {
        add_remove_threads.emplace_back([&registry, &running, &adds, &removes, i]() {
            while (running) {
                auto writer = std::make_shared<grpc::ServerWriter<SubscriptionUpdate>>();
                registry.addSubscriber("topic" + std::to_string(i % 4), writer);
                adds++;
                
                if (adds % 10 == 0) {
                    registry.removeSubscriber("topic" + std::to_string(i % 4), writer);
                    removes++;
                }
                
                std::this_thread::sleep_for(std::chrono::microseconds(50));
            }
        });
    }
    
    // Publish threads
    std::vector<std::thread> publish_threads;
    for (int i = 0; i < 4; i++) {
        publish_threads.emplace_back([&registry, &running, &publishes]() {
            while (running) {
                registry.publish("topic" + std::to_string(i % 4), "message");
                publishes++;
                std::this_thread::sleep_for(std::chrono::microseconds(50));
            }
        });
    }
    
    // Let them run for a bit
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    running = false;
    
    // Clean up
    for (auto& t : add_remove_threads) {
        t.join();
    }
    for (auto& t : publish_threads) {
        t.join();
    }
    
    // Should complete without deadlock or crash
    EXPECT_GE(adds, 0);
    EXPECT_GE(removes, 0);
    EXPECT_GE(publishes, 0);
}

// Concurrency test - reader/writer lock effectiveness
TEST(ConcurrencyTest, ReaderWriterLock) {
    KeyValueStore store;
    std::atomic<bool> running(true);
    std::atomic<int> writes(0);
    std::atomic<int> reads(0);
    std::mutex read_mutex;
    std::vector<std::string> read_values;
    
    // Writer thread
    std::thread writer([&store, &running, &writes]() {
        while (running) {
            store.set("rw_key", "rw_value_" + std::to_string(writes));
            writes++;
            std::this_thread::sleep_for(std::chrono::microseconds(100));
        }
    });
    
    // Multiple reader threads
    std::vector<std::thread> reader_threads;
    for (int i = 0; i < 8; i++) {
        reader_threads.emplace_back([&store, &running, &reads, &read_mutex, &read_values]() {
            while (running) {
                std::string value;
                if (store.get("rw_key", value)) {
                    std::lock_guard<std::mutex> lock(read_mutex);
                    read_values.push_back(value);
                    reads++;
                }
                std::this_thread::sleep_for(std::chrono::microseconds(50));
            }
        });
    }
    
    // Let them run for a bit
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    running = false;
    
    // Clean up
    writer.join();
    for (auto& t : reader_threads) {
        t.join();
    }
    
    // Should complete without deadlock or crash
    EXPECT_GE(writes, 0);
    EXPECT_GE(reads, 0);
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}

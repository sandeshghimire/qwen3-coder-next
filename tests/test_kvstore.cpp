#include <gtest/gtest.h>
#include "kvstore/kvstore.h"
#include <thread>
#include <chrono>

using namespace kvstore;

TEST(KeyValueStoreTest, BasicSetAndGet) {
    KeyValueStore store;
    
    EXPECT_TRUE(store.set("key1", "value1"));
    std::string value;
    EXPECT_TRUE(store.get("key1", value));
    EXPECT_EQ(value, "value1");
}

TEST(KeyValueStoreTest, GetNonExistentKey) {
    KeyValueStore store;
    
    std::string value;
    EXPECT_FALSE(store.get("nonexistent", value));
}

TEST(KeyValueStoreTest, DeleteKey) {
    KeyValueStore store;
    
    store.set("key1", "value1");
    EXPECT_TRUE(store.del("key1"));
    
    std::string value;
    EXPECT_FALSE(store.get("key1", value));
}

TEST(KeyValueStoreTest, DeleteNonExistentKey) {
    KeyValueStore store;
    
    EXPECT_FALSE(store.del("nonexistent"));
}

TEST(KeyValueStoreTest, Exists) {
    KeyValueStore store;
    
    EXPECT_FALSE(store.exists("key1"));
    store.set("key1", "value1");
    EXPECT_TRUE(store.exists("key1"));
}

TEST(KeyValueStoreTest, Size) {
    KeyValueStore store;
    
    EXPECT_EQ(store.size(), 0);
    store.set("key1", "value1");
    EXPECT_EQ(store.size(), 1);
    store.set("key2", "value2");
    EXPECT_EQ(store.size(), 2);
}

TEST(KeyValueStoreTest, UpdateValue) {
    KeyValueStore store;
    
    store.set("key1", "value1");
    store.set("key1", "value2");
    
    std::string value;
    store.get("key1", value);
    EXPECT_EQ(value, "value2");
}

TEST(KeyValueStoreTest, Clear) {
    KeyValueStore store;
    
    store.set("key1", "value1");
    store.set("key2", "value2");
    store.clear();
    
    EXPECT_EQ(store.size(), 0);
}

TEST(KeyValueStoreTest, ThreadSafety) {
    KeyValueStore store;
    std::atomic<bool> stop(false);
    std::vector<std::thread> threads;
    
    // Writer threads
    for (int i = 0; i < 4; i++) {
        threads.emplace_back([&store, &stop, i]() {
            while (!stop) {
                store.set("key" + std::to_string(i), "value" + std::to_string(i));
                std::this_thread::sleep_for(std::chrono::microseconds(10));
            }
        });
    }
    
    // Reader threads
    for (int i = 0; i < 4; i++) {
        threads.emplace_back([&store, &stop, i]() {
            while (!stop) {
                std::string value;
                store.get("key" + std::to_string(i), value);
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
    EXPECT_GT(store.size(), 0);
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}

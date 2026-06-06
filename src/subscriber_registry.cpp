#include "kvstore/subscriber_registry.h"
#include <algorithm>
#include <chrono>

namespace kvstore {

bool SubscriberRegistry::addSubscriber(const std::string& topic,
                                        std::shared_ptr<grpc::ServerWriter<SubscriptionUpdate>> writer) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    auto& subscribers = subscribers_[topic];
    
    // Check if this writer already exists
    for (const auto& weak_writer : subscribers) {
        if (auto shared = weak_writer.lock()) {
            if (shared == writer) {
                return false; // Already exists
            }
        }
    }
    
    subscribers.insert(writer);
    return true;
}

void SubscriberRegistry::removeSubscriber(const std::string& topic,
                                           std::shared_ptr<grpc::ServerWriter<SubscriptionUpdate>> writer) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    auto it = subscribers_.find(topic);
    if (it == subscribers_.end()) {
        return;
    }
    
    // Remove the specific writer
    it->second.erase(writer);
    
    // Clean up empty topics
    if (it->second.empty()) {
        subscribers_.erase(it);
    }
}

int SubscriberRegistry::publish(const std::string& topic, const std::string& message) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    auto it = subscribers_.find(topic);
    if (it == subscribers_.end()) {
        return 0;
    }
    
    // Create update message
    SubscriptionUpdate update;
    update.set_topic(topic);
    update.set_message(message);
    update.set_timestamp(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count());
    
    int notified = 0;
    auto& subscribers = it->second;
    
    // Iterate over a copy to avoid issues if a writer fails
    std::vector<std::shared_ptr<grpc::ServerWriter<SubscriptionUpdate>>> active_writers;
    for (const auto& weak_writer : subscribers) {
        if (auto shared = weak_writer.lock()) {
            active_writers.push_back(shared);
        }
    }
    
    // Write to all active writers
    for (auto& writer : active_writers) {
        if (writer->Write(update)) {
            notified++;
        }
    }
    
    return notified;
}

size_t SubscriberRegistry::getSubscriberCount(const std::string& topic) const {
    std::lock_guard<std::mutex> lock(mutex_);
    
    auto it = subscribers_.find(topic);
    if (it == subscribers_.end()) {
        return 0;
    }
    
    // Count only active (non-expired) subscribers
    size_t count = 0;
    for (const auto& weak_writer : it->second) {
        if (!weak_writer.expired()) {
            count++;
        }
    }
    return count;
}

size_t SubscriberRegistry::getTopicCount() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return subscribers_.size();
}

size_t SubscriberRegistry::getTotalSubscriberCount() const {
    std::lock_guard<std::mutex> lock(mutex_);
    
    size_t total = 0;
    for (const auto& [topic, subscribers] : subscribers_) {
        for (const auto& weak_writer : subscribers) {
            if (!weak_writer.expired()) {
                total++;
            }
        }
    }
    return total;
}

} // namespace kvstore

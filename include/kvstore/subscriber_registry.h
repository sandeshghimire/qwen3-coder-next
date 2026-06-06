#ifndef KVSTORE_SUBSCRIBER_REGISTRY_H
#define KVSTORE_SUBSCRIBER_REGISTRY_H

#include <map>
#include <set>
#include <string>
#include <mutex>
#include <memory>
#include <grpcpp/grpcpp.h>

namespace kvstore {

/**
 * @brief Thread-safe registry for managing pub/sub subscriptions.
 * 
 * Maintains a mapping of topics to active subscriber streams.
 * Supports concurrent access from publish path (multiple writers)
 * and subscribe/unsubscribe path (single writer).
 */
class SubscriberRegistry {
public:
    SubscriberRegistry() = default;
    ~SubscriberRegistry() = default;

    // Disable copy and move
    SubscriberRegistry(const SubscriberRegistry&) = delete;
    SubscriberRegistry& operator=(const SubscriberRegistry&) = delete;
    SubscriberRegistry(SubscriberRegistry&&) = delete;
    SubscriberRegistry& operator=(SubscriberRegistry&&) = delete;

    /**
     * @brief Add a subscriber to a topic.
     * @param topic The topic to subscribe to.
     * @param writer The gRPC stream writer for this subscriber.
     * @return true if subscription was added, false if already exists.
     */
    bool addSubscriber(const std::string& topic, 
                       std::shared_ptr<grpc::ServerWriter<SubscriptionUpdate>> writer);

    /**
     * @brief Remove a subscriber from a topic.
     * @param topic The topic.
     * @param writer The writer to remove.
     */
    void removeSubscriber(const std::string& topic,
                          std::shared_ptr<grpc::ServerWriter<SubscriptionUpdate>> writer);

    /**
     * @brief Publish a message to all subscribers of a topic.
     * @param topic The topic to publish to.
     * @param message The message to publish.
     * @return Number of subscribers that were notified.
     */
    int publish(const std::string& topic, const std::string& message);

    /**
     * @brief Get the number of subscribers for a topic.
     * @param topic The topic.
     * @return Number of subscribers.
     */
    size_t getSubscriberCount(const std::string& topic) const;

    /**
     * @brief Get total number of topics with subscribers.
     * @return Number of topics.
     */
    size_t getTopicCount() const;

    /**
     * @brief Get total number of active subscribers across all topics.
     * @return Total subscriber count.
     */
    size_t getTotalSubscriberCount() const;

private:
    // Map: topic -> set of subscriber writers
    using TopicSubscribers = std::map<std::string, 
                                       std::set<std::weak_ptr<grpc::ServerWriter<SubscriptionUpdate>>>>;
    
    TopicSubscribers subscribers_;
    mutable std::mutex mutex_;
};

} // namespace kvstore

#endif // KVSTORE_SUBSCRIBER_REGISTRY_H

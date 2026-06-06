#ifndef KVSTORE_KVSTORE_H
#define KVSTORE_KVSTORE_H

#include <string>
#include <map>
#include <mutex>
#include <shared_mutex>
#include <cstdint>
#include "subscriber_registry.h"

namespace kvstore {

/**
 * @brief Thread-safe in-memory key-value store.
 * 
 * Uses a shared_mutex for read-write locking to allow
 * concurrent reads while ensuring exclusive write access.
 */
class KeyValueStore {
public:
    KeyValueStore() = default;
    ~KeyValueStore() = default;

    // Disable copy and move
    KeyValueStore(const KeyValueStore&) = delete;
    KeyValueStore& operator=(const KeyValueStore&) = delete;
    KeyValueStore(KeyValueStore&&) = delete;
    KeyValueStore& operator=(KeyValueStore&&) = delete;

    /**
     * @brief Set a key-value pair.
     * @param key The key.
     * @param value The value.
     * @return true if the operation succeeded.
     */
    bool set(const std::string& key, const std::string& value);

    /**
     * @brief Get a value by key.
     * @param key The key to look up.
     * @param value Output parameter for the value if found.
     * @return true if the key was found.
     */
    bool get(const std::string& key, std::string& value) const;

    /**
     * @brief Delete a key.
     * @param key The key to delete.
     * @return true if the key existed and was deleted.
     */
    bool del(const std::string& key);

    /**
     * @brief Check if a key exists.
     * @param key The key to check.
     * @return true if the key exists.
     */
    bool exists(const std::string& key) const;

    /**
     * @brief Get the number of key-value pairs.
     * @return Number of pairs.
     */
    size_t size() const;

    /**
     * @brief Clear all data.
     */
    void clear();

private:
    std::map<std::string, std::string> data_;
    mutable std::shared_mutex mutex_;
};

} // namespace kvstore

#endif // KVSTORE_KVSTORE_H

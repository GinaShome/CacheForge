#pragma once

#include <chrono>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>

class KVStore {
public:
    bool set(const std::string& key, const std::string& value);
    std::optional<std::string> get(const std::string& key);
    bool del(const std::string& key);
    bool expire(const std::string& key, long long seconds);
    long long ttl(const std::string& key);

private:
    struct Entry {
        std::string value;
        std::optional<std::chrono::steady_clock::time_point> expires_at;
    };

    bool isExpiredLocked(const std::string& key, const Entry& entry) const;
    bool removeIfExpiredLocked(const std::string& key);

    std::unordered_map<std::string, Entry> data_;
    mutable std::mutex mutex_;
};

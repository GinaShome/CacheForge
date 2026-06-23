#include "kv_store.h"

bool KVStore::set(const std::string& key, const std::string& value) {
    std::lock_guard<std::mutex> lock(mutex_);
    data_[key] = Entry{value, std::nullopt};
    return true;
}

std::optional<std::string> KVStore::get(const std::string& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (removeIfExpiredLocked(key)) {
        return std::nullopt;
    }

    auto it = data_.find(key);
    if (it == data_.end()) {
        return std::nullopt;
    }
    return it->second.value;
}

bool KVStore::del(const std::string& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (removeIfExpiredLocked(key)) {
        return false;
    }
    return data_.erase(key) > 0;
}

bool KVStore::expire(const std::string& key, long long seconds) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (seconds < 0 || removeIfExpiredLocked(key)) {
        return false;
    }

    auto it = data_.find(key);
    if (it == data_.end()) {
        return false;
    }

    it->second.expires_at = std::chrono::steady_clock::now() + std::chrono::seconds(seconds);
    return true;
}

long long KVStore::ttl(const std::string& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (removeIfExpiredLocked(key)) {
        return -2;
    }

    auto it = data_.find(key);
    if (it == data_.end()) {
        return -2;
    }
    if (!it->second.expires_at) {
        return -1;
    }

    auto remaining = std::chrono::duration_cast<std::chrono::seconds>(
        *it->second.expires_at - std::chrono::steady_clock::now());
    return remaining.count() < 0 ? -2 : remaining.count();
}

bool KVStore::isExpiredLocked(const std::string&, const Entry& entry) const {
    return entry.expires_at && std::chrono::steady_clock::now() >= *entry.expires_at;
}

bool KVStore::removeIfExpiredLocked(const std::string& key) {
    auto it = data_.find(key);
    if (it != data_.end() && isExpiredLocked(key, it->second)) {
        data_.erase(it);
        return true;
    }
    return false;
}

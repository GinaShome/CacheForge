#pragma once

#include "kv_store.h"

#include <mutex>
#include <string>

class Persistence {
public:
    explicit Persistence(std::string path);

    bool replay(KVStore& store, std::string& error);
    bool appendSet(const std::string& key, const std::string& value, std::string& error);
    bool appendDel(const std::string& key, std::string& error);
    bool appendExpire(const std::string& key, long long seconds, std::string& error);

private:
    bool appendLine(const std::string& line, std::string& error);
    static std::string escape(const std::string& value);
    static std::string unescape(const std::string& value);

    std::string path_;
    std::mutex mutex_;
};

#include "kv_store.h"
#include "persistence.h"
#include "server.h"

#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {

int parsePort(const char* value) {
    try {
        int port = std::stoi(value);
        if (port <= 0 || port > 65535) {
            throw std::out_of_range("port");
        }
        return port;
    } catch (...) {
        throw std::runtime_error("port must be an integer from 1 to 65535");
    }
}

} // namespace

int main(int argc, char* argv[]) {
    int port = 6379;
    std::string log_path = "mini_redis.aof";

    try {
        if (argc >= 2) {
            port = parsePort(argv[1]);
        }
        if (argc >= 3) {
            log_path = argv[2];
        }
        if (argc > 3) {
            std::cerr << "usage: " << argv[0] << " [port] [append_only_log]\n";
            return 1;
        }
    } catch (const std::exception& ex) {
        std::cerr << "configuration error: " << ex.what() << '\n';
        return 1;
    }

    KVStore store;
    Persistence persistence(log_path);
    std::string replay_error;
    if (!persistence.replay(store, replay_error)) {
        std::cerr << "failed to replay append-only log: " << replay_error << '\n';
        return 1;
    }

    Server server(port, store, persistence);
    return server.run() ? 0 : 1;
}

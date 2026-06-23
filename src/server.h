#pragma once

#include "command_parser.h"
#include "kv_store.h"
#include "persistence.h"

#include <atomic>
#include <mutex>
#include <string>

class Server {
public:
    Server(int port, KVStore& store, Persistence& persistence);

    bool run();
    void stop();

private:
    void acceptLoop(int listen_fd);
    void handleClient(int client_fd);
    std::string execute(const Command& command, bool& should_quit);
    static bool sendAll(int fd, const std::string& data);
    static bool readLine(int fd, std::string& line);

    int port_;
    KVStore& store_;
    Persistence& persistence_;
    CommandParser parser_;
    std::mutex write_mutex_;
    std::atomic<bool> running_{false};
};

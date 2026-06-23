#include "server.h"

#include <arpa/inet.h>
#include <cerrno>
#include <csignal>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <limits>
#include <netinet/in.h>
#include <stdexcept>
#include <string>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>

Server::Server(int port, KVStore& store, Persistence& persistence)
    : port_(port), store_(store), persistence_(persistence) {}

bool Server::run() {
    int listen_fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (listen_fd < 0) {
        std::cerr << "socket failed: " << std::strerror(errno) << '\n';
        return false;
    }

    int opt = 1;
    if (::setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        std::cerr << "setsockopt failed: " << std::strerror(errno) << '\n';
        ::close(listen_fd);
        return false;
    }

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(static_cast<uint16_t>(port_));

    if (::bind(listen_fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) < 0) {
        std::cerr << "bind failed: " << std::strerror(errno) << '\n';
        ::close(listen_fd);
        return false;
    }

    if (::listen(listen_fd, SOMAXCONN) < 0) {
        std::cerr << "listen failed: " << std::strerror(errno) << '\n';
        ::close(listen_fd);
        return false;
    }

    running_ = true;
    std::cout << "mini-redis listening on port " << port_ << '\n';
    acceptLoop(listen_fd);
    ::close(listen_fd);
    return true;
}

void Server::stop() {
    running_ = false;
}

void Server::acceptLoop(int listen_fd) {
    while (running_) {
        sockaddr_in client_address{};
        socklen_t client_len = sizeof(client_address);
        int client_fd = ::accept(listen_fd, reinterpret_cast<sockaddr*>(&client_address), &client_len);
        if (client_fd < 0) {
            if (errno == EINTR) {
                continue;
            }
            std::cerr << "accept failed: " << std::strerror(errno) << '\n';
            continue;
        }

        std::thread(&Server::handleClient, this, client_fd).detach();
    }
}

void Server::handleClient(int client_fd) {
    sendAll(client_fd, "OK mini-redis ready\r\n");

    bool should_quit = false;
    std::string line;
    while (!should_quit && readLine(client_fd, line)) {
        Command command = parser_.parse(line);
        std::string response = execute(command, should_quit);
        if (!sendAll(client_fd, response + "\r\n")) {
            break;
        }
    }

    ::close(client_fd);
}

std::string Server::execute(const Command& command, bool& should_quit) {
    if (command.type == CommandType::Invalid) {
        return command.error.empty() ? "ERR invalid command" : command.error;
    }

    try {
        switch (command.type) {
            case CommandType::Set: {
                std::lock_guard<std::mutex> lock(write_mutex_);
                std::string error;
                if (!persistence_.appendSet(command.args[0], command.args[1], error)) {
                    return error;
                }
                store_.set(command.args[0], command.args[1]);
                return "OK";
            }
            case CommandType::Get: {
                auto value = store_.get(command.args[0]);
                return value ? *value : "nil";
            }
            case CommandType::Del: {
                std::lock_guard<std::mutex> lock(write_mutex_);
                if (!store_.get(command.args[0])) {
                    return "0";
                }
                std::string error;
                if (!persistence_.appendDel(command.args[0], error)) {
                    return error;
                }
                return store_.del(command.args[0]) ? "1" : "0";
            }
            case CommandType::Expire: {
                long long seconds = std::stoll(command.args[1]);
                if (seconds < 0) {
                    return "ERR seconds must be non-negative";
                }
                std::lock_guard<std::mutex> lock(write_mutex_);
                if (!store_.get(command.args[0])) {
                    return "0";
                }
                std::string error;
                if (!persistence_.appendExpire(command.args[0], seconds, error)) {
                    return error;
                }
                return store_.expire(command.args[0], seconds) ? "1" : "0";
            }
            case CommandType::Ttl:
                return std::to_string(store_.ttl(command.args[0]));
            case CommandType::Ping:
                return "PONG";
            case CommandType::Quit:
                should_quit = true;
                return "OK";
            case CommandType::Invalid:
                break;
        }
    } catch (const std::invalid_argument&) {
        return "ERR invalid integer";
    } catch (const std::out_of_range&) {
        return "ERR integer out of range";
    }

    return "ERR invalid command";
}

bool Server::sendAll(int fd, const std::string& data) {
    const char* buffer = data.data();
    std::size_t remaining = data.size();

    while (remaining > 0) {
        ssize_t sent = ::send(fd, buffer, remaining, MSG_NOSIGNAL);
        if (sent < 0) {
            if (errno == EINTR) {
                continue;
            }
            return false;
        }
        buffer += sent;
        remaining -= static_cast<std::size_t>(sent);
    }
    return true;
}

bool Server::readLine(int fd, std::string& line) {
    line.clear();
    char ch = '\0';
    while (true) {
        ssize_t received = ::recv(fd, &ch, 1, 0);
        if (received == 0) {
            return !line.empty();
        }
        if (received < 0) {
            if (errno == EINTR) {
                continue;
            }
            return false;
        }
        if (ch == '\n') {
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
            return true;
        }
        if (line.size() >= 4096) {
            line.clear();
            return true;
        }
        line.push_back(ch);
    }
}

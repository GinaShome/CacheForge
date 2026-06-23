#include <atomic>
#include <arpa/inet.h>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <functional>
#include <iostream>
#include <netinet/in.h>
#include <string>
#include <stdexcept>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>
#include <vector>

namespace {

bool sendAll(int fd, const std::string& data) {
    const char* buffer = data.data();
    std::size_t remaining = data.size();
    while (remaining > 0) {
        ssize_t sent = ::send(fd, buffer, remaining, MSG_NOSIGNAL);
        if (sent <= 0) {
            return false;
        }
        buffer += sent;
        remaining -= static_cast<std::size_t>(sent);
    }
    return true;
}

bool readLine(int fd, std::string& line) {
    line.clear();
    char ch = '\0';
    while (true) {
        ssize_t received = ::recv(fd, &ch, 1, 0);
        if (received <= 0) {
            return false;
        }
        if (ch == '\n') {
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
            return true;
        }
        line.push_back(ch);
    }
}

int connectToServer(const std::string& host, int port) {
    int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        return -1;
    }

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(static_cast<uint16_t>(port));
    if (::inet_pton(AF_INET, host.c_str(), &address.sin_addr) != 1) {
        ::close(fd);
        return -1;
    }

    if (::connect(fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) < 0) {
        ::close(fd);
        return -1;
    }
    return fd;
}

void worker(int id, const std::string& host, int port, int operations, std::atomic<int>& failures) {
    int fd = connectToServer(host, port);
    if (fd < 0) {
        ++failures;
        return;
    }

    std::string response;
    readLine(fd, response);

    for (int i = 0; i < operations; ++i) {
        std::string key = "bench:" + std::to_string(id) + ":" + std::to_string(i);
        std::string value = "value-" + std::to_string(i);

        if (!sendAll(fd, "SET " + key + " " + value + "\n") || !readLine(fd, response) || response != "OK") {
            ++failures;
            break;
        }
        if (!sendAll(fd, "GET " + key + "\n") || !readLine(fd, response) || response != value) {
            ++failures;
            break;
        }
    }

    sendAll(fd, "QUIT\n");
    readLine(fd, response);
    ::close(fd);
}

} // namespace

int main(int argc, char* argv[]) {
    std::string host = "127.0.0.1";
    int port = 6379;
    int clients = 8;
    int operations = 1000;

    if (argc > 1) {
        port = std::stoi(argv[1]);
    }
    if (argc > 2) {
        clients = std::stoi(argv[2]);
    }
    if (argc > 3) {
        operations = std::stoi(argv[3]);
    }

    std::atomic<int> failures{0};
    std::vector<std::thread> threads;
    auto start = std::chrono::steady_clock::now();

    for (int i = 0; i < clients; ++i) {
        threads.emplace_back(worker, i, std::cref(host), port, operations, std::ref(failures));
    }
    for (auto& thread : threads) {
        thread.join();
    }

    auto elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    int total_commands = clients * operations * 2;
    double throughput = elapsed > 0 ? total_commands / elapsed : 0.0;

    std::cout << "clients=" << clients
              << " operations_per_client=" << operations
              << " total_commands=" << total_commands
              << " elapsed_seconds=" << elapsed
              << " throughput_cmds_per_sec=" << static_cast<long long>(throughput)
              << " failures=" << failures.load() << '\n';

    return failures.load() == 0 ? 0 : 1;
}

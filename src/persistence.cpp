#include "persistence.h"

#include "command_parser.h"

#include <fstream>
#include <sstream>
#include <utility>

Persistence::Persistence(std::string path) : path_(std::move(path)) {}

bool Persistence::replay(KVStore& store, std::string& error) {
    std::ifstream input(path_);
    if (!input.good()) {
        return true;
    }

    CommandParser parser;
    std::string line;
    std::size_t line_number = 0;
    while (std::getline(input, line)) {
        ++line_number;
        Command command = parser.parse(unescape(line));
        switch (command.type) {
            case CommandType::Set:
                store.set(command.args[0], command.args[1]);
                break;
            case CommandType::Del:
                store.del(command.args[0]);
                break;
            case CommandType::Expire: {
                try {
                    store.expire(command.args[0], std::stoll(command.args[1]));
                } catch (...) {
                    error = "invalid EXPIRE value in log at line " + std::to_string(line_number);
                    return false;
                }
                break;
            }
            default:
                error = "invalid command in log at line " + std::to_string(line_number);
                return false;
        }
    }

    if (input.bad()) {
        error = "failed while reading append-only log";
        return false;
    }
    return true;
}

bool Persistence::appendSet(const std::string& key, const std::string& value, std::string& error) {
    return appendLine("SET " + key + " " + value, error);
}

bool Persistence::appendDel(const std::string& key, std::string& error) {
    return appendLine("DEL " + key, error);
}

bool Persistence::appendExpire(const std::string& key, long long seconds, std::string& error) {
    return appendLine("EXPIRE " + key + " " + std::to_string(seconds), error);
}

bool Persistence::appendLine(const std::string& line, std::string& error) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::ofstream output(path_, std::ios::app);
    if (!output) {
        error = "ERR could not open append-only log";
        return false;
    }

    output << escape(line) << '\n';
    if (!output) {
        error = "ERR could not write append-only log";
        return false;
    }
    return true;
}

std::string Persistence::escape(const std::string& value) {
    std::ostringstream output;
    for (char c : value) {
        switch (c) {
            case '\\':
                output << "\\\\";
                break;
            case '\n':
                output << "\\n";
                break;
            case '\r':
                output << "\\r";
                break;
            default:
                output << c;
                break;
        }
    }
    return output.str();
}

std::string Persistence::unescape(const std::string& value) {
    std::string output;
    output.reserve(value.size());
    for (std::size_t i = 0; i < value.size(); ++i) {
        if (value[i] != '\\' || i + 1 >= value.size()) {
            output.push_back(value[i]);
            continue;
        }

        char next = value[++i];
        if (next == 'n') {
            output.push_back('\n');
        } else if (next == 'r') {
            output.push_back('\r');
        } else {
            output.push_back(next);
        }
    }
    return output;
}

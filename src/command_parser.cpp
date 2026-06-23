#include "command_parser.h"

#include <algorithm>
#include <cctype>
#include <sstream>
#include <utility>

Command CommandParser::parse(const std::string& line) const {
    auto tokens = split(line);
    Command command;

    if (tokens.empty()) {
        command.error = "ERR empty command";
        return command;
    }

    const std::string name = uppercase(tokens[0]);
    tokens.erase(tokens.begin());

    if (name == "SET") {
        if (tokens.size() < 2) {
            command.error = "ERR SET requires key and value";
            return command;
        }
        command.type = CommandType::Set;
        command.args.push_back(tokens[0]);
        std::string value = tokens[1];
        for (std::size_t i = 2; i < tokens.size(); ++i) {
            value += " " + tokens[i];
        }
        command.args.push_back(value);
        return command;
    }

    if (name == "GET" || name == "DEL" || name == "TTL") {
        if (tokens.size() != 1) {
            command.error = "ERR " + name + " requires exactly one key";
            return command;
        }
        command.type = name == "GET" ? CommandType::Get :
                       name == "DEL" ? CommandType::Del : CommandType::Ttl;
        command.args = std::move(tokens);
        return command;
    }

    if (name == "EXPIRE") {
        if (tokens.size() != 2) {
            command.error = "ERR EXPIRE requires key and seconds";
            return command;
        }
        command.type = CommandType::Expire;
        command.args = std::move(tokens);
        return command;
    }

    if (name == "PING") {
        if (!tokens.empty()) {
            command.error = "ERR PING takes no arguments";
            return command;
        }
        command.type = CommandType::Ping;
        return command;
    }

    if (name == "QUIT") {
        if (!tokens.empty()) {
            command.error = "ERR QUIT takes no arguments";
            return command;
        }
        command.type = CommandType::Quit;
        return command;
    }

    command.error = "ERR unknown command";
    return command;
}

std::vector<std::string> CommandParser::split(const std::string& line) {
    std::istringstream stream(line);
    std::vector<std::string> tokens;
    std::string token;
    while (stream >> token) {
        tokens.push_back(token);
    }
    return tokens;
}

std::string CommandParser::uppercase(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return static_cast<char>(std::toupper(c));
    });
    return value;
}

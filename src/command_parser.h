#pragma once

#include <string>
#include <vector>

enum class CommandType {
    Set,
    Get,
    Del,
    Expire,
    Ttl,
    Ping,
    Quit,
    Invalid
};

struct Command {
    CommandType type = CommandType::Invalid;
    std::vector<std::string> args;
    std::string error;
};

class CommandParser {
public:
    Command parse(const std::string& line) const;

private:
    static std::vector<std::string> split(const std::string& line);
    static std::string uppercase(std::string value);
};

#pragma once
#include "book.hpp"
#include <optional>
#include <string>
#include <vector>

struct Command {
    std::string op;
    std::vector<std::string> args;
    Changes fields;
    std::optional<int> number;
};

class Parser {
    static bool number(const std::string& s, std::optional<int>& result);
    static bool option(const std::string& token, Changes& fields);
public:
    std::optional<Command> parse(const std::string& line) const;
};
#include "parser.hpp"

bool Parser::number(const std::string& s, std::optional<int>& result) {
    if (s.empty() || s.size() > 10) return false;
    long long n = 0;
    for (char c : s) {
        if (c < '0' || c > '9') return false;
        n = n * 10 + (c - '0');
    }
    if (n > 2147483647LL) return false;
    result = static_cast<int>(n);
    return true;
}

bool Parser::option(const std::string& token, Changes& fields) {
    auto pos = token.find('=');
    if (pos == std::string::npos) return false;
    auto name = token.substr(0, pos);
    auto value = token.substr(pos + 1);
    Field f;
    if (name == "-ISBN") f = Field::ISBN;
    else if (name == "-name") f = Field::Name;
    else if (name == "-author") f = Field::Author;
    else if (name == "-keyword") f = Field::Keyword;
    else if (name == "-price") f = Field::Price;
    else return false;

    if (f == Field::Name || f == Field::Author || f == Field::Keyword) {
        if (value.size() < 3 || value.front() != '"' || value.back() != '"') return false;
        value = value.substr(1, value.size() - 2);
        if (value.find('"') != std::string::npos) return false;
    }
    if (value.empty()) return false;
    fields.emplace_back(f, value);
    return true;
}

std::optional<Command> Parser::parse(const std::string& line) const {
    Command c;
    for (unsigned char ch : line)
        if (ch < 32 || ch > 126) return std::nullopt;
    std::vector<std::string> words;
    std::size_t i = 0;
    while (i < line.size()) {
        if (line[i] == ' ') { ++i; continue; }
        std::size_t start = i;
        while (i < line.size() && line[i] != ' ') ++i;
        if (words.size() == 6) return std::nullopt;
        words.push_back(line.substr(start, i - start));
    }
    if (words.empty()) return c;

    c.op = words[0];
    std::size_t first = 1;
    if (c.op == "show" && words.size() > 1 && words[1] == "finance") {
        c.op = "show finance";
        first = 2;
    } else if (c.op == "report") {
        if (words.size() != 2 || (words[1] != "finance" && words[1] != "employee")) return std::nullopt;
        c.op += " " + words[1];
        first = 2;
    }
    c.args.assign(words.begin() + first, words.end());
    const auto& a = c.args;
    const auto n = a.size();
    const auto& op = c.op;

    if (op == "quit" || op == "exit" || op == "logout" || op == "log" || op == "report finance" || op == "report employee") {
        if (n != 0) return std::nullopt;
    } else if (op == "su") {
        if (n != 1 && n != 2) return std::nullopt;
    } else if (op == "register") {
        if (n != 3) return std::nullopt;
    } else if (op == "passwd") {
        if (n != 2 && n != 3) return std::nullopt;
    } else if (op == "useradd") {
        if (n != 4 || a[2].size() != 1 || !number(a[2], c.number))
            return std::nullopt;
    } else if (op == "delete" || op == "select") {
        if (n != 1) return std::nullopt;
    } else if (op == "buy" || op == "import") {
        if (n != 2 || !number(a[op == "buy" ? 1 : 0], c.number) || *c.number == 0) return std::nullopt;
    } else if (op == "show finance") {
        if (n > 1 || (n == 1 && !number(a[0], c.number)))
            return std::nullopt;
    } else if (op == "show") {
        if (n > 1) return std::nullopt;
        if (n == 1 && (!option(a[0], c.fields) ||
                       c.fields[0].first == Field::Price))
            return std::nullopt;
    } else if (op == "modify") {
        if (n == 0) return std::nullopt;
        for (const auto& token : a)
            if (!option(token, c.fields)) return std::nullopt;
    } else {
        return std::nullopt;
    }
    return c;
}
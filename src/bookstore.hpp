#pragma once
#include "parser.hpp"
#include "journal.hpp"
#include <istream>
#include <ostream>

class Bookstore {
    SessionStack sessions;
    AccountService accounts{sessions};
    BookService books{sessions};
    Journal journal{sessions};
    Parser parser;

    bool execute(const Command& cmd, std::ostream& out);

public:
    void run(std::istream& in, std::ostream& out);
};
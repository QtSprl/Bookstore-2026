#pragma once
#include "account.hpp"
#include <ostream>
#include <string>
#include <utility>
#include <vector>

enum class Field { All, ISBN, Name, Author, Keyword, Price };
using Changes = std::vector<std::pair<Field, std::string>>;

class Journal;

class BookService {
    using Secondary = BlockIndex<FieldKey, BookId>;
    SessionStack& sessions;
    RecordFile<Book> books{"books.dat"};
    BlockIndex<ISBNKey, BookId> isbn{"isbn"};
    Secondary names{"name"}, authors{"author"}, words{"keyword"};

    void print(BookId id, std::ostream& out);
    void sync(const Book& oldBook, const Book& newBook, BookId id);

public:
    explicit BookService(SessionStack& s) : sessions(s) {}
    bool select(const std::string& code);
    bool modify(const Changes& changes);
    bool show(std::ostream& out, Field f = Field::All, const std::string& text = "");
    bool buy(const std::string& code, int qty, Journal& j, std::ostream& out);
    bool restock(int qty, const std::string& cost, Journal& j);
    bool modifyLogged(const Changes& changes, Journal& j);
};
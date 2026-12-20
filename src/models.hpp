#pragma once
#include <cstring>
#include <string>

using BookId = int;
using Money = __int128;
constexpr BookId NoBook = -1;

struct UserKey {
    char id[31]{};
    bool operator<(const UserKey& rhs) const {
        return std::strcmp(id, rhs.id) < 0;
    }
};

struct User {
    char password[31]{};
    char username[31]{};
    int privilege;
};

struct Session {
    std::string userId;
    int privilege;
    BookId selected = NoBook;
};

struct Book {
    char isbn[21]{};
    char name[61]{};
    char author[61]{};
    char keywords[61]{};
    long long price = 0;
    long long stock = 0;
};

struct ISBNKey {
    char isbn[21]{};
    bool operator<(const ISBNKey& r) const {
        return std::strcmp(isbn, r.isbn) < 0;
    }
};

struct FieldKey {
    char text[61]{};
    char isbn[21]{};
    bool operator<(const FieldKey& r) const {
        int c = std::strcmp(text, r.text);
        return c < 0 || (c == 0 && std::strcmp(isbn, r.isbn) < 0);
    }
};

struct Trade {
    char isbn[21]{};
    char user[31]{};
    int quantity = 0;
    bool sale = false;
    Money amount = 0;
    Money income = 0;
    Money expense = 0;
};

struct Audit {
    char user[31]{};
    int level = 0;
    char action[16]{};
    char target[300]{};
    int tradeId = -1;
};
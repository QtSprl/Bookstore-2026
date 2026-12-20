#include "book.hpp"
#include "journal.hpp"
#include <cstring>
#include <set>
#include <stdexcept>

namespace {
bool valid(const std::string& s, bool isISBN = false) {
    if (s.empty() || s.size() > (isISBN ? 20u : 60u)) return false;
    for (unsigned char c : s)
        if (c < 33 || c > 126 || (!isISBN && c == '"')) return false;
    return true;
}

template<size_t N>
void put(char (&dest)[N], const std::string& s) {
    if (s.size() >= N) throw std::length_error("field too long");
    std::memset(dest, 0, N);
    std::memcpy(dest, s.data(), s.size());
}

ISBNKey primaryKey(const std::string& code) {
    ISBNKey k{};
    put(k.isbn, code);
    return k;
}

FieldKey fieldKey(const std::string& text, const std::string& code) {
    FieldKey k{};
    put(k.text, text);
    put(k.isbn, code);
    return k;
}

bool splitWords(const std::string& s, std::set<std::string>& result) {
    if (s.empty()) return true;
    std::size_t start = 0;
    while (true) {
        auto end = s.find('|', start);
        auto w = s.substr(start, end - start);
        if (w.empty() || !result.insert(w).second) return false;
        if (end == std::string::npos) return true;
        start = end + 1;
    }
}

bool parsePrice(const std::string& s, long long& cents) {
    if (s.empty() || s.size() > 13) return false;
    auto digit = [](char c) { return c >= '0' && c <= '9'; };
    std::size_t i = 0;
    long long yuan = 0;
    while (i < s.size() && digit(s[i])) {
        yuan = yuan * 10 + (s[i] - '0');
        ++i;
    }
    if (i == 0) return false;
    int fraction = 0;
    if (i < s.size()) {
        if (s[i] != '.') return false;
        ++i;
        const auto len = s.size() - i;
        if (len < 1 || len > 2) return false;
        if (!digit(s[i])) return false;
        fraction = (s[i] - '0') * 10;
        if (len == 2) {
            if (!digit(s[i + 1])) return false;
            fraction += (s[i + 1] - '0');
        }
    }
    cents = yuan * 100 + fraction;
    return true;
}

std::string priceText(long long cents) {
    if (cents < 0) throw std::runtime_error("negative stored price");
    int fraction = static_cast<int>(cents % 100);
    return std::to_string(cents / 100) + "." + (fraction < 10 ? "0" : "") + std::to_string(fraction);
}

void requireIndex(bool ok) {
    if (!ok) throw std::runtime_error("inconsistent book index");
}
}

bool BookService::select(const std::string& code) {
    if (sessions.privilege() < 3 || !valid(code, true)) return false;
    auto k = primaryKey(code);
    BookId id;
    if (!isbn.find(k, id)) {
        Book b{};
        put(b.isbn, code);
        id = books.append(b);
        requireIndex(isbn.insert(k, id));
    }
    return sessions.selectBook(id);
}

void BookService::print(BookId id, std::ostream& out) {
    Book b; books.read(id, b);
    out << b.isbn << '\t' << b.name << '\t' << b.author << '\t'
        << b.keywords << '\t' << priceText(b.price) << '\t'
        << b.stock << '\n';
}

bool BookService::show(std::ostream& out, Field f, const std::string& text) {
    if (sessions.privilege() < 1) return false;
    bool found = false;
    auto emit = [&](BookId id) {
        print(id, out);
        found = true;
    };
    if (f == Field::All) {
        if (!text.empty()) return false;
        isbn.scanFrom(ISBNKey{}, [&](const ISBNKey&, BookId id) {
            emit(id);
            return true;
        });
    } else if (f == Field::ISBN) {
        if (!valid(text, true)) return false;
        BookId id;
        if (isbn.find(primaryKey(text), id)) emit(id);
    } else {
        if (!valid(text)) return false;
        Secondary* idx = nullptr;
        if (f == Field::Name) idx = &names;
        else if (f == Field::Author) idx = &authors;
        else if (f == Field::Keyword && text.find('|') == std::string::npos) idx = &words;
        else return false;
        idx->scanFrom(fieldKey(text, ""), [&](const FieldKey& k, BookId id) {
            if (text != k.text) return false;
            emit(id);
            return true;
        });
    }
    if (!found) out << '\n';
    return true;
}


bool BookService::modify(const Changes& changes) {
    BookId id = sessions.selected();
    if (sessions.privilege() < 3 || id == NoBook || changes.empty()) return false;
    Book old; books.read(id, old);
    Book next = old;
    std::set<Field> seen;
    for (const auto& [f, s] : changes) {
        if (!seen.insert(f).second) return false;
        switch (f) {
        case Field::ISBN : {
            if (!valid(s, true) || s == old.isbn) return false;
            BookId other;
            if (isbn.find(primaryKey(s), other)) return false;
            put(next.isbn, s);
            break;
        }
        case Field::Name : 
            if (!valid(s)) return false;
            put(next.name, s);
            break;
        case Field::Author :
            if (!valid(s)) return false;
            put(next.author, s);
            break;
        case Field::Keyword : {
            std::set<std::string> parts;
            if (!valid(s) || !splitWords(s, parts)) return false;
            put(next.keywords, s);
            break;
        }
        case Field::Price :
            if (!parsePrice(s, next.price)) return false;
            break;
        default :
            return false;
        }
    }
    sync(old, next, id);
    books.write(id, next);
    return true;
}

void BookService::sync(const Book& a, const Book& b, BookId id) {
    bool changed = std::strcmp(a.isbn, b.isbn) != 0;
    if (changed) {
        requireIndex(isbn.erase(primaryKey(a.isbn)));
        requireIndex(isbn.insert(primaryKey(b.isbn), id));
    }

    auto replace = [&](Secondary& idx, const std::string& x, const std::string& y) {
        if (!changed && x == y) return;
        if (!x.empty()) requireIndex(idx.erase(fieldKey(x, a.isbn)));
        if (!y.empty()) requireIndex(idx.insert(fieldKey(y, b.isbn), id));
    };
    replace(names, a.name, b.name);
    replace(authors, a.author, b.author);

    std::set<std::string> before, after;
    requireIndex(splitWords(a.keywords, before));
    requireIndex(splitWords(b.keywords, after));
    for (const auto& w : before) 
        if (changed || !after.count(w))
            requireIndex(words.erase(fieldKey(w, a.isbn)));
    for (const auto& w : after)
        if (changed || !before.count(w))
            requireIndex(words.insert(fieldKey(w, b.isbn), id));
}

bool BookService::buy(const std::string& code, int qty, Journal& j, std::ostream& out) {
    if (sessions.privilege() < 1 || !valid(code, true) || qty <= 0) return false;
    BookId id;
    if (!isbn.find(primaryKey(code), id)) return false;
    Book b; books.read(id, b);
    if (b.stock < qty) return false;
    Money total = static_cast<Money>(b.price) * qty;
    b.stock -= qty;
    books.write(id, b);
    j.commit(b, qty, true, total);
    out << moneyText(total) << '\n';
    return true;
}

bool BookService::restock(int qty, const std::string& cost, Journal& j) {
    BookId id = sessions.selected();
    if (sessions.privilege() < 3 || id == NoBook || qty <= 0) return false;
    long long cents;
    if (!parsePrice(cost, cents) || cents <= 0) return false;
    Book b; books.read(id, b);
    if (b.stock > std::numeric_limits<long long>::max() - qty) return false;
    b.stock += qty;
    books.write(id, b);
    j.commit(b, qty, false, cents);
    return true;
}

bool BookService::modifyLogged(const Changes& changes, Journal& j) {
    BookId id = sessions.selected();
    if (sessions.privilege() < 3 || id == NoBook || changes.empty()) return false;
    Book before;
    books.read(id, before);
    if (!modify(changes)) return false;
    j.recordModify(before.isbn, changes);
    return true;
}
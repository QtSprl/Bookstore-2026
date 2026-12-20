#include "journal.hpp"
#include <algorithm>
#include <cstring>
#include <optional>
#include <stdexcept>

namespace {
template<std::size_t N>
void copyField(char (&dst)[N], const std::string& s) {
    if (s.size() >= N) throw std::length_error("log field too long");
    std::memcpy(dst, s.c_str(), s.size() + 1);
}
}

std::string moneyText(Money cents) {
    bool negative = cents < 0;
    if (negative) cents = -cents;
    std::string digits;
    do {
        digits.push_back('0' + cents % 10);
        cents /= 10;
    } while (cents);
    while (digits.size() < 3) digits.push_back('0');
    std::reverse(digits.begin(), digits.end());
    digits.insert(digits.size() - 2, ".");
    if (negative) digits.insert(0, "-");
    return digits;
}

Trade Journal::prefix(int count) {
    Trade t{};
    if (count > 0) trades.read(count - 1, t);
    return t;
}

void Journal::appendAudit(const Actor& who, const std::string& action, const Args& args, int tradeId) {
    Audit a{};
    std::string target;
    for (const auto& arg : args) {
        if (arg.empty()) throw std::invalid_argument("empty audit argument");
        for (unsigned char ch : arg)
            if (ch < 33 || ch > 126)
                throw std::invalid_argument("invalid audit argument");
        if (!target.empty()) target.push_back(' ');
        target += arg;
    }
    copyField(a.user, who.id);
    a.level = who.level;
    copyField(a.action, action);
    copyField(a.target, target);
    a.tradeId = tradeId;
    audits.append(a);
}

void Journal::record(const Actor& who, const std::string& action, Args args) {
    const auto n = args.size();
    auto check = [](bool ok) {
        if (!ok) throw std::invalid_argument("wrong audit arguments");
    };
    if (action == "su") {
        check(n == 1 || n == 2);
        if (n == 2) args[1] = "***";
    } else if (action == "logout") {
        check(n == 0);
        args.push_back(who.id);
    } else if (action == "register") {
        check(n == 3);
        args[1] = "***";
    } else if (action == "useradd") {
        check(n == 4);
        args[1] = "***";
    } else if (action == "passwd") {
        check(n == 2 || n == 3);
        for (std::size_t i = 1; i < n; ++i) args[i] = "***";
    } else if (action == "select" || action == "delete") {
        check(n == 1);
    } else if (action == "show" || action == "show finance") {
        check(n <= 1);
    } else if (action == "report finance" || action == "report employee" || action == "log") {
        check(n == 0);
    } else {
        throw std::invalid_argument("use the dedicated audit method");
    }
    appendAudit(who, action, args, -1);
}

void Journal::recordModify(const std::string& oldISBN, const Changes& changes) {
    Args args{oldISBN};
    for (const auto& [f, value] : changes) {
        switch (f) {
        case Field::ISBN : args.push_back("-ISBN=" + value); break;
        case Field::Name : args.push_back("-name=\"" + value + "\""); break;
        case Field::Author : args.push_back("-author=\"" + value + "\""); break;
        case Field::Keyword : args.push_back("-keyword=\"" + value + "\""); break;
        case Field::Price : args.push_back("-price=" + value); break;
        default : throw std::invalid_argument("bad modify field");
        }
    }
    appendAudit(actor(), "modify", args, -1);
}

void Journal::commit(const Book& b, int qty, bool sale, Money amount) {
    Trade last = prefix(trades.size());
    Trade t{};
    copyField(t.user, sessions.userId());
    copyField(t.isbn, b.isbn);
    t.quantity = qty;
    t.sale = sale;
    t.amount = amount;
    t.income  = last.income + (sale ? amount : 0);
    t.expense = last.expense + (sale ? 0 : amount);
    int id = trades.append(t);
    Args args{b.isbn, std::to_string(qty)};
    if (!sale) args.push_back(moneyText(amount));
    appendAudit(actor(), sale ? "buy" : "import", args, id);
}

bool Journal::finance(std::ostream& out, std::optional<int> count) {
    if (sessions.privilege() != 7) return false;
    int n = trades.size();
    if (count && (*count < 0 || *count > n)) return false;
    if (count && *count == 0) {
        out << '\n';
        return true;
    }
    Trade end = prefix(n);
    Trade start = prefix(n - count.value_or(n));
    out << "+ " << moneyText(end.income - start.income) 
        << " - " << moneyText(end.expense - start.expense) << '\n';
    return true;
}

bool Journal::reportFinance(std::ostream& out) {
    if (sessions.privilege() != 7) return false;
    out << "No.\tType\tUser\tISBN\tQty\tUnit\tTotal\n";
    for (int i = 0; i < trades.size(); ++i) {
        Trade t;
        trades.read(i, t);
        Money unit = (t.amount + t.quantity / 2) / t.quantity;
        out << i + 1 << '\t' << (t.sale ? "SALE" : "IMPORT") << '\t'
            << t.user << '\t' << t.isbn << '\t' << t.quantity << '\t'
            << moneyText(unit) << '\t' << moneyText(t.amount) << '\n';
    }
    Trade t = prefix(trades.size());
    out << "Income " << moneyText(t.income)
        << "  Expense " << moneyText(t.expense)
        << "  Profit " << moneyText(t.income - t.expense) << '\n';
    return true;
}

bool Journal::reportEmployee(std::ostream& out) {
    if (sessions.privilege() != 7) return false;
    out << "No.\tEmployee\tAction\tTarget\n";
    for (int i = 0; i < audits.size(); ++i) {
        Audit a;
        audits.read(i, a);
        if (a.level == 3)
            out << i + 1 << '\t' << a.user << '\t' << a.action
                << '\t' << a.target << '\n';
    }
    return true;
}

bool Journal::log(std::ostream& out) {
    if (sessions.privilege() != 7) return false;
    out << "No.\tUser\tLevel\tAction\tTarget\tTrade\n";
    for (int i = 0; i < audits.size(); ++i) {
        Audit a;
        audits.read(i, a);
        out << i + 1 << '\t' << (a.user[0] ? a.user : "<guest>")
            << '\t' << a.level << '\t' << a.action << '\t' << a.target << '\t';
        if (a.tradeId >= 0) {
            Trade t;
            trades.read(a.tradeId, t);
            out << '#' << a.tradeId + 1 << " qty=" << t.quantity
                << (t.sale ? " +" : " -") << moneyText(t.amount);
        } else out << '-';
        out << '\n';
    }
    return true;
}
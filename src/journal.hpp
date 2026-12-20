#pragma once
#include "book.hpp"
#include <vector>
#include <optional>
#include <ostream>

std::string moneyText(Money cents);

struct Actor {
    std::string id;
    int level;
};

class Journal {
    using Args = std::vector<std::string>;
    void appendAudit(const Actor& who, const std::string& action, const Args& args, int tradeId);
    SessionStack& sessions;
    RecordFile<Trade> trades{"trades.dat"};
    RecordFile<Audit> audits{"audits.dat"};
    Trade prefix(int count);
public:
    explicit Journal(SessionStack& s) : sessions(s) {}
    Actor actor() const { return {sessions.userId(), sessions.privilege()}; }
    void record(const Actor& who, const std::string& action, Args args = {});
    void recordModify(const std::string& oldISBN, const Changes& changes);
    void commit(const Book& b, int qty, bool sale, Money amount);
    bool finance(std::ostream& out, std::optional<int> count = std::nullopt);
    bool reportFinance(std::ostream& out);
    bool reportEmployee(std::ostream& out);
    bool log(std::ostream& out);
};
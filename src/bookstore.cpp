#include "bookstore.hpp"

bool Bookstore::execute(const Command& cmd, std::ostream& out) {
    const auto& op = cmd.op;
    const auto& a = cmd.args;
    
    // 涉及交易的部分先直接写入日志
    if (op == "buy") return books.buy(a[0], *cmd.number, journal, out);
    if (op == "import") return books.restock(*cmd.number, a[1], journal);
    if (op == "modify") return books.modifyLogged(cmd.fields, journal);

    Actor who = journal.actor();
    bool ok = false;
    if (op == "su") {
        ok = a.size() == 1 ? accounts.su(a[0]) : accounts.su(a[0], a[1]);
    } else if (op == "logout") {
        ok = accounts.logout();
    } else if (op == "register") {
        ok = accounts.registerUser(a[0], a[1], a[2]);
    } else if (op == "passwd") {
        ok = a.size() == 2 ? accounts.passwd(a[0], std::nullopt, a[1]) : accounts.passwd(a[0], a[1], a[2]);
    } else if (op == "useradd") {
        ok = accounts.useradd(a[0], a[1], *cmd.number, a[3]);
    } else if (op == "delete") {
        ok = accounts.remove(a[0]);
    } else if (op == "select") {
        ok = books.select(a[0]);
    } else if (op == "show") {
        if (cmd.fields.empty()) ok = books.show(out);
        else {
            const auto& [field, value] = cmd.fields.front();
            ok = books.show(out, field, value);
        }
    } else if (op == "show finance") {
        ok = journal.finance(out, cmd.number);
    } else if (op == "report finance") {
        ok = journal.reportFinance(out);
    } else if (op == "report employee") {
        ok = journal.reportEmployee(out);
    } else if (op == "log") {
        ok = journal.log(out);
    }

    if (ok) journal.record(who, op, a);
    return ok;
}

void Bookstore::run(std::istream& in, std::ostream& out) {
    std::string line;
    auto process = [&]() -> bool {
        auto cmd = parser.parse(line);
        if (!cmd) {
            out << "Invalid\n";
            return true;
        }
        if (cmd->op.empty()) return true;
        if (cmd->op == "quit" || cmd->op == "exit") return false;
        if (!execute(*cmd, out)) out << "Invalid\n";
        return true;
    };

    char ch;
    while (in.get(ch)) {
        if (ch == '\n' || ch == '\r') {
            if (!process()) return;
            line.clear();
        } else {
            line.push_back(ch);
        }
    }
    if (!line.empty()) process();
}
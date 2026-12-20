#include "account.hpp"
#include <stdexcept>

namespace {
bool validToken(const std::string& s) {
    if (s.empty() || s.size() > 30) return false;
    for (unsigned char c : s) {
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_')) return false;
    }
    return true;
}

bool validName(const std::string& s) {
    if (s.empty() || s.size() > 30) return false;
    for (unsigned char c : s)
        if (c < 33 || c > 126) return false;
    return true;
}
}

int SessionStack::privilege() const {
    return frames.empty() ? 0 : frames.back().privilege;
}

std::string SessionStack::userId() const {
    return frames.empty() ? "" : frames.back().userId;
}

BookId SessionStack::selected() const {
    return frames.empty() ? NoBook : frames.back().selected;
}

bool SessionStack::contains(const std::string& id) const {
    return online.find(id) != online.end();
}

bool SessionStack::selectBook(BookId id) {
    if (privilege() < 3 || id < 0 || frames.empty()) return false;
    frames.back().selected = id;
    return true;
}

void SessionStack::push(const std::string& id, int level) {
    frames.push_back({id, level, NoBook});
    ++online[id];
}

bool SessionStack::pop() {
    if (frames.empty()) return false;
    auto it = online.find(frames.back().userId);
    if (--it->second == 0) online.erase(it);
    frames.pop_back();
    return true;
}

UserKey AccountService::makeKey(const std::string& id) {
    UserKey k{};
    std::strcpy(k.id, id.c_str());
    return k;
}

AccountService::AccountService(SessionStack& stack, const std::string& base) : users(base), sessions(stack) {
    User root{};
    if (!users.find(makeKey("root"), root)) {
        if (!create("root", "sjtu", 7, "root")) throw std::runtime_error("cannot initialize root");
    }
}

bool AccountService::create(const std::string& id, const std::string& pw, int level, const std::string& name) {
    if (!validToken(id) || !validToken(pw) || !validName(name)) return false;
    User u{};
    std::strcpy(u.password, pw.c_str());
    std::strcpy(u.username, name.c_str());
    u.privilege = level;
    return users.insert(makeKey(id), u);
}

bool AccountService::registerUser(const std::string& id, const std::string& pw, const std::string& name) {
    return create(id, pw, 1, name);
}

bool AccountService::su(const std::string& id, const std::optional<std::string>& pw) {
    if (!validToken(id)) return false;
    User u{};
    if (!users.find(makeKey(id), u)) return false;
    if (pw) {
        if (!validToken(*pw) || *pw != u.password) return false;
    } else if (sessions.privilege() <= u.privilege) {
        return false;
    }
    sessions.push(id, u.privilege);
    return true;
}

bool AccountService::logout() {
    return sessions.pop();
}

bool AccountService::useradd(const std::string& id, const std::string& pw, int level, const std::string& name) {
    int current = sessions.privilege();
    if (current < 3 || (level != 1 && level != 3) || level >= current) return false;
    return create(id, pw, level, name);
}

bool AccountService::passwd(const std::string& id, const std::optional<std::string>& oldPw, const std::string& newPw) {
    if (sessions.privilege() < 1 || !validToken(id) || !validToken(newPw)) return false;
    UserKey key = makeKey(id);
    User u{};
    if (!users.find(key, u)) return false;
    if (oldPw) {
        if (!validToken(*oldPw) || *oldPw != u.password) return false;
    } else if (sessions.privilege() != 7) {
        return false;
    }
    std::memset(u.password, 0, sizeof u.password);
    std::strcpy(u.password, newPw.c_str());
    return users.update(key, u);
}

bool AccountService::remove(const std::string& id) {
    if (sessions.privilege() != 7 || !validToken(id) || sessions.contains(id)) return false;
    return users.erase(makeKey(id));
}
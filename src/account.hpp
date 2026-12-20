#pragma once
#include "models.hpp"
#include "storage/block_index.hpp"
#include <optional>
#include <unordered_map>
#include <vector>

class SessionStack {
    std::vector<Session> frames;
    std::unordered_map<std::string, int> online;
public:
    int privilege() const;
    std::string userId() const;
    BookId selected() const;
    bool contains(const std::string& id) const;
    bool selectBook(BookId id);
    void push(const std::string& id, int level);
    bool pop();
};

class AccountService {
    BlockIndex<UserKey, User> users;
    SessionStack& sessions;

    static UserKey makeKey(const std::string &id);
    bool create(const std::string& id, const std::string& pw, int level, const std::string& name);

public:
    explicit AccountService(SessionStack& stack, const std::string& base = "users");
    bool su(const std::string& id, const std::optional<std::string>& pw = std::nullopt);
    bool logout();
    bool registerUser(const std::string& id, const std::string& pw, const std::string& name);
    bool useradd(const std::string& id, const std::string& pw, int level, const std::string& name);
    bool passwd(const std::string& id, const std::optional<std::string>& oldPw, const std::string& newPw);
    bool remove(const std::string& id);
};
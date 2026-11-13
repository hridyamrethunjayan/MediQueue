#pragma once
#include "database.h"
#include <string>
#include <unordered_map>
#include <mutex>
#include <chrono>

struct Session { int userId = 0; int doctorId = 0; std::string username; std::string role; std::chrono::steady_clock::time_point expires; };
class AuthService {
public:
    explicit AuthService(Database& db) : db_(db) {}
    void bootstrap(const std::string& adminPassword, const std::string& demoPassword);
    std::string login(const std::string& username, const std::string& password);
    bool authenticate(const std::string& token, Session& session);
    void logout(const std::string& token);
    static std::string hashPassword(const std::string& password);
    static bool verifyPassword(const std::string& password, const std::string& encoded);
private:
    Database& db_;
    std::unordered_map<std::string, Session> sessions_;
    std::mutex sessionsMutex_;
};

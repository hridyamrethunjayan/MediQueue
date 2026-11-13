#pragma once
#include <sqlite3.h>
#include <string>
#include <vector>
#include <mutex>
#include <stdexcept>

class Database {
public:
    explicit Database(const std::string& path);
    ~Database();
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;
    sqlite3* handle() const { return db_; }
    std::mutex& mutex() { return mutex_; }
    void initialize(const std::string& schemaPath);
    void execute(const std::string& sql);
private:
    sqlite3* db_ = nullptr;
    std::mutex mutex_;
};

class Statement {
public:
    Statement(sqlite3* db, const std::string& sql);
    ~Statement();
    Statement(const Statement&) = delete;
    Statement& operator=(const Statement&) = delete;
    void bind(int index, const std::string& value);
    void bind(int index, int value);
    bool step();
    std::string text(int column) const;
    int integer(int column) const;
    sqlite3_stmt* get() const { return stmt_; }
private:
    sqlite3_stmt* stmt_ = nullptr;
};
std::string jsonEscape(const std::string& value);

#include "database.h"
#include <fstream>
#include <sstream>

Database::Database(const std::string& path) {
    if (sqlite3_open_v2(path.c_str(), &db_, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX, nullptr) != SQLITE_OK) {
        std::string message = db_ ? sqlite3_errmsg(db_) : "Unable to open database";
        if (db_) sqlite3_close(db_);
        db_ = nullptr;
        throw std::runtime_error(message);
    }
    sqlite3_busy_timeout(db_, 5000);
    execute("PRAGMA foreign_keys=ON;");
    execute("PRAGMA journal_mode=WAL;");
}
Database::~Database() { if (db_) sqlite3_close(db_); }
void Database::execute(const std::string& sql) {
    char* error = nullptr;
    if (sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &error) != SQLITE_OK) {
        std::string message = error ? error : sqlite3_errmsg(db_);
        sqlite3_free(error);
        throw std::runtime_error(message);
    }
}
void Database::initialize(const std::string& schemaPath) {
    std::ifstream file(schemaPath);
    if (!file) throw std::runtime_error("Cannot open schema: " + schemaPath);
    std::ostringstream buffer; buffer << file.rdbuf();
    std::lock_guard<std::mutex> lock(mutex_);
    execute(buffer.str());
}
Statement::Statement(sqlite3* db, const std::string& sql) {
    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt_, nullptr) != SQLITE_OK) throw std::runtime_error(sqlite3_errmsg(db));
}
Statement::~Statement() { if (stmt_) sqlite3_finalize(stmt_); }
void Statement::bind(int index, const std::string& value) {
    if (sqlite3_bind_text(stmt_, index, value.c_str(), static_cast<int>(value.size()), SQLITE_TRANSIENT) != SQLITE_OK) throw std::runtime_error("SQLite bind failed");
}
void Statement::bind(int index, int value) { if (sqlite3_bind_int(stmt_, index, value) != SQLITE_OK) throw std::runtime_error("SQLite bind failed"); }
bool Statement::step() {
    int rc = sqlite3_step(stmt_);
    if (rc == SQLITE_ROW) return true;
    if (rc == SQLITE_DONE) return false;
    throw std::runtime_error(sqlite3_errmsg(sqlite3_db_handle(stmt_)));
}
std::string Statement::text(int column) const {
    const unsigned char* value = sqlite3_column_text(stmt_, column);
    return value ? reinterpret_cast<const char*>(value) : "";
}
int Statement::integer(int column) const { return sqlite3_column_int(stmt_, column); }
std::string jsonEscape(const std::string& value) {
    std::string out = "\"";
    for (unsigned char c : value) {
        switch (c) {
            case '"': out += "\\\""; break; case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break; case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break; case '\r': out += "\\r"; break; case '\t': out += "\\t"; break;
            default: if (c < 0x20) { const char* hex = "0123456789abcdef"; out += "\\u00"; out += hex[c >> 4]; out += hex[c & 15]; } else out += static_cast<char>(c);
        }
    }
    return out + "\"";
}

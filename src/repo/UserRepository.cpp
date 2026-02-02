#include "repo/UserRepository.h"
#include <iostream>

namespace http::repo {

UserRepository::UserRepository(db::Db* db) : db_(db) {}

bool UserRepository::createUser(const std::string& username, const std::string& password) {
    if (!db_) {
        std::cerr << "[Repo] ERROR: Db pointer is null!" << std::endl;
        return false;
    }
    std::string sql = "INSERT INTO users (username, password_hash) VALUES ('" + username + "', '" + password + "')";
    std::cerr << "[Repo] Executing: " << sql << std::endl;
    return db_->execute(sql);
}

bool UserRepository::exists(const std::string& username) {
    if (!db_) return false;
    std::string sql = "SELECT count(*) FROM users WHERE username = '" + username + "'";
    std::cerr << "[Repo] Querying: " << sql << std::endl;
    auto res = db_->query(sql);
    if (!res) {
        std::cerr << "[Repo] Result is null (Query failed)" << std::endl;
        return false;
    }
    if (res->next()) {
        int count = res->getInt(0);
        std::cerr << "[Repo] Exists count: " << count << std::endl;
        return count > 0;
    }
    return false;
}

bool UserRepository::validateUser(const std::string& username, const std::string& password) {
    if (!db_) return false;
    std::string sql = "SELECT password_hash FROM users WHERE username = '" + username + "'";
    std::cerr << "[Repo] Validating: " << sql << std::endl;
    auto res = db_->query(sql);
    if (!res) {
        std::cerr << "[Repo] Query failed (null result)" << std::endl;
        return false;
    }
    if (res->next()) {
        std::string dbPass = res->getString(0);
        std::cerr << "[Repo] Found user, checking password..." << std::endl;
        return dbPass == password;
    }
    std::cerr << "[Repo] User not found in DB" << std::endl;
    return false;
}

} // namespace http::repo

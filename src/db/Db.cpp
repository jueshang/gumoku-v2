#include "db/Db.h"
#include <iostream>
#include <cstdlib>

#include <mysql_driver.h>
#include <mysql_connection.h>
#include <cppconn/driver.h>
#include <cppconn/exception.h>
#include <cppconn/resultset.h>
#include <cppconn/statement.h>

namespace http::db {

// ✅ 核心修复：MysqlResult 需要持有 Statement 的所有权
class MysqlResult : public DbResult {
    std::unique_ptr<sql::Statement> stmt_; // 只有活着，rs_ 才有效
    std::unique_ptr<sql::ResultSet> rs_;
public:
    // 接管 stmt 的所有权
    MysqlResult(std::unique_ptr<sql::Statement> stmt, sql::ResultSet* rs) 
        : stmt_(std::move(stmt)), rs_(rs) {}
    
    bool next() override {
        return rs_->next();
    }
    
    std::string getString(int index) override {
        try {
            return rs_->getString(index + 1);
        } catch (...) { return ""; }
    }
    
    int getInt(int index) override {
        try {
            return rs_->getInt(index + 1);
        } catch (...) { return 0; }
    }
};

struct Db::Impl {
    sql::mysql::MySQL_Driver* driver = nullptr;
    std::unique_ptr<sql::Connection> con;
    std::string schema;
};

Db::Db(const std::string& host, const std::string& user, const std::string& pass, const std::string& schema) 
    : impl_(std::make_unique<Impl>()) {
    try {
        impl_->driver = sql::mysql::get_mysql_driver_instance();
        impl_->con.reset(impl_->driver->connect(host, user, pass));
        impl_->schema = schema;
        impl_->con->setSchema(schema);
        std::cout << "[DB] Connected to " << host << " schema=" << schema << std::endl;
    } catch (sql::SQLException &e) {
        std::cerr << "[DB] Connect error: " << e.what() << std::endl;
        impl_->con.reset();
    }
}

Db::~Db() = default;

bool Db::ok() const {
    return impl_->con && !impl_->con->isClosed();
}

bool Db::execute(const std::string& sql) {
    if (!ok()) return false;
    try {
        std::unique_ptr<sql::Statement> stmt(impl_->con->createStatement());
        stmt->execute(sql);
        return true;
    } catch (sql::SQLException &e) {
        std::cerr << "[DB] Execute error: " << e.what() << "\nSQL: " << sql << std::endl;
        return false;
    }
}

std::unique_ptr<DbResult> Db::query(const std::string& sql) {
    if (!ok()) return nullptr;
    try {
        std::unique_ptr<sql::Statement> stmt(impl_->con->createStatement());
        sql::ResultSet* rs = stmt->executeQuery(sql);
        // ✅ 修复：将 stmt 的所有权移交给 MysqlResult，防止提前析构
        return std::make_unique<MysqlResult>(std::move(stmt), rs);
    } catch (sql::SQLException &e) {
        std::cerr << "[DB] Query error: " << e.what() << "\nSQL: " << sql << std::endl;
        return nullptr;
    }
}

std::unique_ptr<Db> Db::fromEnv() {
    auto get = [](const char* k, const char* d) {
        const char* v = std::getenv(k);
        return v ? std::string(v) : std::string(d);
    };
    
    std::string host = get("HTTP_DB_HOST", "tcp://127.0.0.1:3306");
    std::string user = get("HTTP_DB_USER", "httpuser");
    std::string pass = get("HTTP_DB_PASS", "httppass");
    std::string schema = get("HTTP_DB_SCHEMA", "httpdb");
    
    return std::make_unique<Db>(host, user, pass, schema);
}

} // namespace http::db

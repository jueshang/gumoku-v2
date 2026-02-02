#pragma once
#include <string>
#include "db/Db.h"

namespace http::repo {

class UserRepository {
public:
    explicit UserRepository(db::Db* db);
    
    // 创建用户
    bool createUser(const std::string& username, const std::string& password);
    
    // 检查用户是否存在 (统一用 exists)
    bool exists(const std::string& username);
    
    // 验证账号密码
    bool validateUser(const std::string& username, const std::string& password);

private:
    db::Db* db_;
};

} // namespace http::repo

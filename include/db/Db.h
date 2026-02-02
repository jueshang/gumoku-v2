#pragma once
#include <string>
#include <memory>
#include <optional>

namespace http::db {

// 结果集封装 (屏蔽底层具体库的差异)
class DbResult {
public:
    virtual ~DbResult() = default;
    // 移动游标到下一行
    virtual bool next() = 0;
    // 获取字符串 (0-based index)
    virtual std::string getString(int index) = 0;
    // 获取整数 (0-based index)
    virtual int getInt(int index) = 0;
};

class Db {
public:
    // 从环境变量创建实例
    static std::unique_ptr<Db> fromEnv();

    Db(const std::string& host, const std::string& user, const std::string& pass, const std::string& schema);
    ~Db();

    // 检查连接是否正常
    bool ok() const;

    // 执行非查询语句 (INSERT, UPDATE, DELETE)
    bool execute(const std::string& sql);

    // 执行查询语句 (SELECT)
    std::unique_ptr<DbResult> query(const std::string& sql);

private:
    struct Impl; // PIMPL 模式，隐藏 MySQL 具体头文件依赖
    std::unique_ptr<Impl> impl_;
};

} // namespace http::db

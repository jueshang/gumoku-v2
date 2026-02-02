#include "session/SessionManager.h"

#include <iomanip>
#include <random>
#include <sstream>
#include <iostream>

namespace http::session {

SessionManager& SessionManager::instance() {
  static SessionManager inst;
  return inst;
}

std::string SessionManager::randomTokenHex(size_t bytes) {
  std::random_device rd;
  std::mt19937_64 gen(rd());
  std::uniform_int_distribution<int> dist(0, 255);

  std::ostringstream out;
  out << std::hex << std::setfill('0');
  for (size_t i = 0; i < bytes; ++i) {
    int v = dist(gen);
    out << std::setw(2) << v;
  }
  return out.str();
}

std::string SessionManager::createToken(const std::string& username, int ttlSeconds) {
  // 先清理所有过期的
  cleanupExpired();

  std::string token = randomTokenHex(32); 
  auto now = std::chrono::steady_clock::now();

  Entry e;
  e.username = username;
  e.expireAt = now + std::chrono::seconds(ttlSeconds);

  {
    std::lock_guard<std::mutex> lk(mu_);
    
    // ✅ 新增逻辑：互顶机制 (Kick-out logic)
    // 遍历当前所有 Token，如果发现同名用户，直接删除旧 Token
    for (auto it = tokens_.begin(); it != tokens_.end(); ) {
        if (it->second.username == username) {
            std::cerr << "[Session] Kicking out old session for user: " << username << "\n";
            it = tokens_.erase(it); // 删除并更新迭代器
        } else {
            ++it;
        }
    }

    // 插入新 Token
    tokens_[token] = std::move(e);
  }

  std::cerr << "[Session] createToken user=" << username << " token=" << token.substr(0,12) << "...\n";
  return token;
}

std::optional<std::string> SessionManager::validate(const std::string& token) {
  auto now = std::chrono::steady_clock::now();
  std::lock_guard<std::mutex> lk(mu_);

  auto it = tokens_.find(token);
  // 减少日志刷屏，仅在失败时或关键时刻打印
  // std::cerr << "[Session] validate " << token.substr(0,8) << "... hit=" << (it!=tokens_.end()) << "\n";

  if (it == tokens_.end()) return std::nullopt;
  if (now > it->second.expireAt) {
    tokens_.erase(it);
    return std::nullopt;
  }
  return it->second.username;
}

void SessionManager::revoke(const std::string& token) {
  std::lock_guard<std::mutex> lk(mu_);
  tokens_.erase(token);
}

void SessionManager::cleanupExpired() {
  auto now = std::chrono::steady_clock::now();
  std::lock_guard<std::mutex> lk(mu_);
  for (auto it = tokens_.begin(); it != tokens_.end(); ) {
    if (now > it->second.expireAt) it = tokens_.erase(it);
    else ++it;
  }
}

} // namespace http::session

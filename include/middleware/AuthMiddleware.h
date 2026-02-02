#pragma once
#include "middleware/Middleware.h"
#include "session/SessionManager.h"
#include "utils/JsonResp.h"
#include <iostream>

namespace http::middleware {

class AuthMiddleware : public Middleware {
public:
  bool handle(const HttpRequest& req, HttpResponse* resp) override {
    // 1. 白名单放行
    std::string path = req.path();
    if (path.find("/login") != std::string::npos || 
        path.find("/register") != std::string::npos) {
      return true; 
    }
    if (req.method() == HttpRequest::Method::kOptions) {
      return true;
    }

    // 2. 获取 Token
    std::string token = req.getHeader("Authorization");
    std::string cookieRaw = req.getHeader("Cookie"); // 调试用
    std::string cookieSid = req.getCookie("sid");

    if (token.empty()) {
      token = cookieSid;
    }
    if (token.size() > 7 && token.substr(0, 7) == "Bearer ") {
      token = token.substr(7);
    }

    // 3. 调试日志 (只在 AI 接口打印，减少刷屏)
    if (path.find("/ai/new") != std::string::npos) {
        std::cerr << "--- [Auth Debug] ---\n"
                  << "Path: " << path << "\n"
                  << "Header[Cookie]: " << (cookieRaw.empty() ? "(empty)" : cookieRaw) << "\n"
                  << "Parsed[sid]: " << (cookieSid.empty() ? "(empty)" : cookieSid) << "\n"
                  << "FinalToken: " << (token.empty() ? "(empty)" : token) << "\n"
                  << "--------------------\n";
    }

    // 4. 校验
    auto user = session::SessionManager::instance().validate(token);
    if (!user) {
      http::utils::writeJson(resp, 401, 401, "Unauthorized: Please login first");
      return false;
    }

    req.setAttr("username", *user);
    return true;
  }
};

} // namespace http::middleware

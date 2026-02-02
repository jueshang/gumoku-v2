#pragma once
#include "router/RouterHandler.h"
#include "repo/UserRepository.h"
#include "session/SessionManager.h"
#include "utils/JsonResp.h"
#include "utils/JsonUtil.h"
#include <iostream>

namespace http::user {

using http::utils::json;

// (删除了 toLowerInPlace 辅助函数)

class UserRegisterHandler : public router::RouterHandler {
public:
    repo::UserRepository* repo_;
    explicit UserRegisterHandler(repo::UserRepository* r) : repo_(r) {}

    void handle(const HttpRequest& req, HttpResponse* resp) override {
        json body;
        std::string err;
        if (!utils::tryParseJson(req.body(), &body, &err)) {
            return utils::writeJson(resp, 400, 1001, "无效的数据格式");
        }

        std::string username = body.value("username", "");
        std::string password = body.value("password", "");

        if (username.empty() || password.empty()) {
            return utils::writeJson(resp, 400, 1002, "用户名或密码不能为空");
        }

        // ✅ 移除强制小写：保持用户输入的原始形式
        // toLowerInPlace(username);

        if (!repo_) return utils::writeJson(resp, 500, 5001, "服务器错误");

        if (repo_->exists(username)) {
            return utils::writeJson(resp, 409, 1003, "用户名已存在");
        }

        if (repo_->createUser(username, password)) {
            utils::writeJson(resp, 200, 0, "注册成功");
        } else {
            utils::writeJson(resp, 500, 5000, "数据库错误");
        }
    }
};

class UserLoginHandler : public router::RouterHandler {
public:
    repo::UserRepository* repo_;
    explicit UserLoginHandler(repo::UserRepository* r) : repo_(r) {}

    void handle(const HttpRequest& req, HttpResponse* resp) override {
        json body;
        std::string err;
        if (!utils::tryParseJson(req.body(), &body, &err)) {
            return utils::writeJson(resp, 400, 1001, "无效的数据格式");
        }

        std::string username = body.value("username", "");
        std::string password = body.value("password", "");

        // ✅ 移除强制小写：保持用户输入的原始形式
        // toLowerInPlace(username);

        if (!repo_) return utils::writeJson(resp, 500, 5001, "服务器错误");

        if (!repo_->exists(username)) {
            return utils::writeJson(resp, 404, 1005, "用户不存在");
        }

        if (repo_->validateUser(username, password)) {
            std::string token = session::SessionManager::instance().createToken(username);
            resp->addHeader("Authorization", "Bearer " + token);
            std::string cookie = "sid=" + token + "; Path=/; SameSite=Lax; Max-Age=86400";
            resp->addHeader("Set-Cookie", cookie);

            utils::writeJson(resp, 200, 0, "登录成功", json{
                {"token", token},
                {"username", username}
            });
        } else {
            utils::writeJson(resp, 401, 1004, "密码错误");
        }
    }
};

class UserLogoutHandler : public router::RouterHandler {
public:
    void handle(const HttpRequest& req, HttpResponse* resp) override {
        std::string token = req.getHeader("Authorization");
        if (token.empty()) token = req.getCookie("sid");
        if (token.size() > 7 && token.substr(0,7) == "Bearer ") token = token.substr(7);

        if (!token.empty()) {
            session::SessionManager::instance().revoke(token);
        }
        resp->addHeader("Set-Cookie", "sid=; Path=/; Max-Age=0");
        utils::writeJson(resp, 200, 0, "Logout success");
    }
};

class UserMeHandler : public router::RouterHandler {
public:
    void handle(const HttpRequest& req, HttpResponse* resp) override {
        std::string username = req.getAttr("username");
        if (username.empty()) return utils::writeJson(resp, 401, 401, "Unauthorized");
        utils::writeJson(resp, 200, 0, "ok", json{{"username", username},{"id", 0}});
    }
};

} // namespace http::user

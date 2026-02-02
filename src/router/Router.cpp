#include "router/Router.h"
#include <iostream>
#include <algorithm>

namespace http::router {

// 辅助函数：将枚举转为字符串
static std::string methodToString(HttpRequest::Method m) {
  switch (m) {
    case HttpRequest::Method::kGet: return "GET";
    case HttpRequest::Method::kPost: return "POST";
    case HttpRequest::Method::kPut: return "PUT";
    case HttpRequest::Method::kDelete: return "DELETE";
    case HttpRequest::Method::kOptions: return "OPTIONS";
    default: return "";
  }
}

// 辅助函数：剥离前缀 (例如 /user/login, prefix=/user -> /login)
static std::string stripPrefixToSubPath(const std::string& path, const std::string& prefix) {
  if (path.size() < prefix.size()) return path;
  if (path.compare(0, prefix.size(), prefix) != 0) return path; // 不匹配

  std::string sub = path.substr(prefix.size());
  if (sub.empty()) return "/";
  if (sub[0] != '/') sub = "/" + sub; // 确保以 / 开头
  return sub;
}

void Router::add(const std::string& method, const std::string& path, std::shared_ptr<RouterHandler> h) {
  exactMatch_[path].handlers[method] = std::move(h);
}

void Router::get(const std::string& path, std::shared_ptr<RouterHandler> h) { add("GET", path, std::move(h)); }
void Router::post(const std::string& path, std::shared_ptr<RouterHandler> h) { add("POST", path, std::move(h)); }
void Router::put(const std::string& path, std::shared_ptr<RouterHandler> h) { add("PUT", path, std::move(h)); }
void Router::del(const std::string& path, std::shared_ptr<RouterHandler> h) { add("DELETE", path, std::move(h)); }
void Router::options(const std::string& path, std::shared_ptr<RouterHandler> h) { add("OPTIONS", path, std::move(h)); }

void Router::mount(const std::string& prefix, std::shared_ptr<Router> sub) {
  subRouters_.push_back({prefix, std::move(sub)});
}

Router::RouteResult Router::route(const HttpRequest& req, HttpResponse* resp) {
  const std::string& p = req.path();

  // 1. 精确匹配 (Exact Match)
  auto it = exactMatch_.find(p);
  if (it != exactMatch_.end()) {
    auto& map = it->second.handlers;
    std::string methodStr = methodToString(req.method());
    auto it2 = map.find(methodStr);
    if (it2 != map.end()) {
      it2->second->handle(req, resp);
      return {true};
    }
  }

  // 2. 前缀匹配（子路由）
  for (const auto& sub : subRouters_) {
    if (p.rfind(sub.prefix, 0) == 0) { // starts_with
       // ✅ 核心修复：复制 Request 并剥离路径前缀
       // 例如：原始 /user/login -> 子路由看到的是 /login
       HttpRequest childReq = req;
       childReq.setPathOnly(stripPrefixToSubPath(p, sub.prefix));

       auto rr = sub.router->route(childReq, resp);
       if (rr.handled) return {true};
    }
  }

  // 3. 兜底处理 (Fallback / Static Files)
  if (notFoundHandler_) {
      notFoundHandler_->handle(req, resp);
      return {true};
  }

  return {false};
}

} // namespace http::router

#pragma once
#include "http/http_request.h"
#include "http/http_response.h"
#include "router/RouterHandler.h"
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace http::router {

class Router {
public:
  struct RouteResult {
    bool handled;
  };

  void get(const std::string& path, std::shared_ptr<RouterHandler> h);
  void post(const std::string& path, std::shared_ptr<RouterHandler> h);
  void put(const std::string& path, std::shared_ptr<RouterHandler> h);
  void del(const std::string& path, std::shared_ptr<RouterHandler> h);
  void options(const std::string& path, std::shared_ptr<RouterHandler> h);

  // 挂载子路由（前缀匹配）
  void mount(const std::string& prefix, std::shared_ptr<Router> sub);

  // ✅ 新增：设置“未找到”时的兜底处理器 (Fallback)
  void setNotFoundHandler(std::shared_ptr<RouterHandler> h) {
    notFoundHandler_ = h;
  }

  RouteResult route(const HttpRequest& req, HttpResponse* resp);

private:
  void add(const std::string& method, const std::string& path, std::shared_ptr<RouterHandler> h);

  struct Node {
    std::unordered_map<std::string, std::shared_ptr<RouterHandler>> handlers; 
  };
  std::unordered_map<std::string, Node> exactMatch_;

  struct Sub {
    std::string prefix;
    std::shared_ptr<Router> router;
  };
  std::vector<Sub> subRouters_;

  // ✅ 兜底处理器
  std::shared_ptr<RouterHandler> notFoundHandler_;
};

} // namespace http::router

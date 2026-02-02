#pragma once
#include "router/Router.h"
#include <memory>
#include <string>

namespace http::app {

class App {
public:
  App();
  std::shared_ptr<http::router::Router> router() const { return router_; }

  // 挂载业务模块（子 Router）
  void mount(std::string prefix, std::shared_ptr<http::router::Router> sub);

  // 让 App 也能像 server.Get("/") 一样注册根路由（透传到内部 router_）
  void get(const std::string& path, std::shared_ptr<http::router::RouterHandler> h) {
    router_->get(path, std::move(h));
  }
  void post(const std::string& path, std::shared_ptr<http::router::RouterHandler> h) {
    router_->post(path, std::move(h));
  }
  void put(const std::string& path, std::shared_ptr<http::router::RouterHandler> h) {
    router_->put(path, std::move(h));
  }
  void del(const std::string& path, std::shared_ptr<http::router::RouterHandler> h) {
    router_->del(path, std::move(h));
  }
  void options(const std::string& path, std::shared_ptr<http::router::RouterHandler> h) {
    router_->options(path, std::move(h));
  }

private:
  std::shared_ptr<http::router::Router> router_;
};

} // namespace http::app

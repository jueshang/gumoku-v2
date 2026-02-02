#pragma once
#include "middleware/Middleware.h"

namespace http::middleware {

class CorsMiddleware : public Middleware {
public:
  bool handle(const HttpRequest& req, HttpResponse* resp) override {
    // 允许所有来源 (生产环境建议指定具体域名)
    resp->addHeader("Access-Control-Allow-Origin", "*");
    resp->addHeader("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
    resp->addHeader("Access-Control-Allow-Headers", "Content-Type, Authorization, X-Requested-With");
    resp->addHeader("Access-Control-Max-Age", "86400");

    // 如果是 OPTIONS 预检请求，直接返回成功，不再继续传递给 Router
    if (req.method() == HttpRequest::Method::kOptions) {
      resp->setStatusCode(HttpResponse::k204NoContent);
      return false; // 中断链条，直接响应
    }

    return true; // 继续下一个中间件/路由
  }
};

} // namespace http::middleware

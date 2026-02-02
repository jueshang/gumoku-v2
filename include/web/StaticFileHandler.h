#pragma once
#include "router/RouterHandler.h"
#include <string>

namespace http::web {

// 把 / 或 /assets/... 映射到磁盘目录（比如 ./web）
// - 防目录穿越：拒绝 ".."
// - 自动 Content-Type：html/js/css/png/jpg/svg/json
class StaticFileHandler : public http::router::RouterHandler {
public:
  StaticFileHandler(std::string baseDir, std::string defaultFile = "index.html")
    : baseDir_(std::move(baseDir)), defaultFile_(std::move(defaultFile)) {}

  void handle(const http::HttpRequest& req, http::HttpResponse* resp) override;

private:
  std::string baseDir_;
  std::string defaultFile_;
};

} // namespace http::web

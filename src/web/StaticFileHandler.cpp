#include "web/StaticFileHandler.h"
#include "http/http_response.h"
#include "utils/JsonResp.h" // ✅ 引入 JSON 工具
#include <fstream>
#include <sstream>
#include <filesystem>

namespace http::web {

static std::string mimeOf(const std::string& p) {
  std::string e = std::filesystem::path(p).extension().string();
  if (e == ".html" || e == ".htm") return "text/html; charset=utf-8";
  if (e == ".js")   return "application/javascript; charset=utf-8";
  if (e == ".css")  return "text/css; charset=utf-8";
  if (e == ".json") return "application/json; charset=utf-8";
  if (e == ".png")  return "image/png";
  if (e == ".jpg" || e == ".jpeg") return "image/jpeg";
  return "application/octet-stream";
}

void StaticFileHandler::handle(const http::HttpRequest& req, http::HttpResponse* resp) {
  std::string path = req.path();
  if (path == "/" || path.empty()) path = "/index.html";

  // 1. 安全检查
  if (path.find("..") != std::string::npos) {
    http::utils::writeJson(resp, 403, 403, "Forbidden: Invalid path"); // ✅ JSON 错误
    return;
  }

  // 2. 物理路径拼接
  std::filesystem::path fullPath = std::filesystem::path(baseDir_) / path.substr(1);

  // 3. 文件检查
  if (!std::filesystem::exists(fullPath) || !std::filesystem::is_regular_file(fullPath)) {
    http::utils::writeJson(resp, 404, 404, "Resource not found"); // ✅ JSON 错误
    return;
  }

  // 4. 读取文件
  std::ifstream ifs(fullPath, std::ios::binary);
  if (!ifs) {
    http::utils::writeJson(resp, 500, 500, "Internal Server Error"); // ✅ JSON 错误
    return;
  }

  std::stringstream ss;
  ss << ifs.rdbuf();
  std::string content = ss.str();

  // 5. 成功返回
  resp->setStatusCode(http::HttpResponse::k200Ok);
  resp->addHeader("Content-Type", mimeOf(fullPath.string()));
  
  // 对于静态文件，通常不加 Cache-Control: no-store，
  // 但开发阶段为了避免缓存问题，可以保留。生产环境建议去掉或设置 max-age。
  resp->addHeader("Cache-Control", "no-cache"); 
  
  resp->setBody(std::move(content));
}

} // namespace http::web

#include "http/http_request.h"
#include <algorithm>
#include <cctype>

namespace http {

static std::string toLower(std::string s) {
  std::transform(s.begin(), s.end(), s.begin(),
                 [](unsigned char c){ return std::tolower(c); });
  return s;
}

void HttpRequest::addHeader(std::string k, std::string v) {
  headers_[toLower(std::move(k))] = std::move(v);
}

std::string HttpRequest::getHeader(const std::string& k) const {
  auto it = headers_.find(toLower(k));
  if (it == headers_.end()) return {};
  return it->second;
}

HttpRequest::Method HttpRequest::parseMethod(const std::string& s) {
  if (s == "GET") return Method::kGet;
  if (s == "POST") return Method::kPost;
  if (s == "PUT") return Method::kPut;
  if (s == "DELETE") return Method::kDelete;
  if (s == "OPTIONS") return Method::kOptions;
  return Method::kUnknown;
}

// ✅ 核心修复：去除首尾空格、制表符、回车换行
static inline std::string trim(std::string s) {
  if (s.empty()) return s;
  // 去除尾部
  while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r' || s.back() == '\n')) s.pop_back();
  // 去除头部
  size_t i = 0;
  while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\r' || s[i] == '\n')) i++;
  return s.substr(i);
}

std::string HttpRequest::getCookie(const std::string& name) const {
  std::string cookie = getHeader("Cookie");
  if (cookie.empty()) return {};

  size_t start = 0;
  while (start < cookie.size()) {
    size_t end = cookie.find(';', start);
    std::string part = (end == std::string::npos)
      ? cookie.substr(start)
      : cookie.substr(start, end - start);

    // ✅ 关键：解析前先 trim，去掉分号后的空格
    // 例如 " sid=abc" -> "sid=abc"
    part = trim(part);
    
    size_t eq = part.find('=');
    if (eq != std::string::npos) {
      std::string k = trim(part.substr(0, eq));
      std::string v = trim(part.substr(eq + 1));
      if (k == name) return v;
    }

    if (end == std::string::npos) break;
    start = end + 1;
  }
  return {};
}

// --- query parse helpers ---
static int hexVal(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  c = (char)std::tolower((unsigned char)c);
  if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
  return -1;
}

static std::string urlDecode(const std::string& s) {
  std::string out;
  out.reserve(s.size());
  for (size_t i = 0; i < s.size(); ++i) {
    char c = s[i];
    if (c == '+') { out.push_back(' '); continue; }
    if (c == '%' && i + 2 < s.size()) {
      int hi = hexVal(s[i + 1]);
      int lo = hexVal(s[i + 2]);
      if (hi >= 0 && lo >= 0) {
        out.push_back((char)((hi << 4) | lo));
        i += 2;
        continue;
      }
    }
    out.push_back(c);
  }
  return out;
}

static std::string normalizePath(std::string p) {
  if (p.empty()) return "/";
  if (p[0] != '/') p = "/" + p;
  std::string out; 
  out.reserve(p.size());
  bool prevSlash = false;
  for (char c : p) {
    if (c == '/') {
      if (!prevSlash) out.push_back('/');
      prevSlash = true;
    } else {
      out.push_back(c);
      prevSlash = false;
    }
  }
  while (out.size() > 1 && out.back() == '/') out.pop_back();
  if (out.empty()) out = "/";
  return out;
}

void HttpRequest::setPath(std::string target) {
  query_.clear();
  target = trim(target); // 防止尾部 \r 干扰路径匹配

  auto qpos = target.find("?");
  if (qpos == std::string::npos) {
    path_ = std::move(target);
    return;
  }
  path_ = target.substr(0, qpos);
  std::string qs = target.substr(qpos + 1);
  size_t i = 0;
  while (i < qs.size()) {
    size_t amp = qs.find("&", i);
    if (amp == std::string::npos) amp = qs.size();
    auto part = qs.substr(i, amp - i);
    size_t eq = part.find("=");
    if (eq == std::string::npos) {
      if (!part.empty()) query_[part] = "";
    } else {
      query_[part.substr(0, eq)] = part.substr(eq + 1);
    }
    i = amp + 1;
  }
}

} // namespace http

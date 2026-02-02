#include "server/http_server.h"
#include "utils/JsonResp.h"
#include "http/http_parser.h"
#include "http/http_request.h"
#include "http/http_response.h"
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#include <cerrno>
#include <iostream>

namespace http::server {

HttpServer::HttpServer(int port) : port_(port), stop_(false) {}

HttpServer::~HttpServer() {
    {
        std::unique_lock<std::mutex> lock(queue_mutex_);
        stop_ = true;
    }
    condition_.notify_all();
    for (std::thread &worker : workers_) {
        if (worker.joinable()) worker.join();
    }
}

void HttpServer::setRouter(std::shared_ptr<http::router::Router> router) {
    router_ = std::move(router);
}

void HttpServer::use(std::shared_ptr<http::middleware::Middleware> m) {
    middleware_.use(std::move(m));
}

void HttpServer::use(std::string prefix, std::shared_ptr<http::middleware::Middleware> m) {
    middleware_.use(std::move(prefix), std::move(m));
}

int HttpServer::createListenSocket(int port) {
    int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    int on = 1;
    ::setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on));
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(static_cast<uint16_t>(port));
    if (::bind(fd, (sockaddr*)&addr, sizeof(addr)) < 0) { ::close(fd); return -1; }
    if (::listen(fd, 128) < 0) { ::close(fd); return -1; }
    return fd;
}

static int parseContentLength(const std::string& headerText) {
    const std::string key = "Content-Length:";
    auto pos = headerText.find(key);
    if (pos == std::string::npos) return 0;
    pos += key.size();
    while (pos < headerText.size() && (headerText[pos] == ' ' || headerText[pos] == '\t')) ++pos;
    int v = 0;
    while (pos < headerText.size() && headerText[pos] >= '0' && headerText[pos] <= '9') {
        v = v * 10 + (headerText[pos] - '0');
        ++pos;
    }
    return v;
}

bool HttpServer::recvHttpMessage(int fd, std::string* outRaw) {
    outRaw->clear();
    const std::string sep = "\r\n\r\n";
    char buf[4096];
    bool headerReady = false;
    size_t headerEnd = std::string::npos;
    int contentLen = 0;
    while (true) {
        ssize_t n = ::recv(fd, buf, sizeof(buf), 0);
        if (n <= 0) return false;
        outRaw->append(buf, n);
        if (!headerReady) {
            headerEnd = outRaw->find(sep);
            if (headerEnd != std::string::npos) {
                headerReady = true;
                contentLen = parseContentLength(outRaw->substr(0, headerEnd + sep.size()));
            }
        }
        if (headerReady && contentLen == 0) return true;
        if (headerReady && contentLen > 0) {
            size_t bodyStart = headerEnd + sep.size();
            if (outRaw->size() - bodyStart >= (size_t)contentLen) return true;
        }
    }
}

void HttpServer::handleClient(int connFd) {
    std::string raw;
    http::HttpResponse resp;
    if (!recvHttpMessage(connFd, &raw)) {
        http::utils::writeJson(&resp, 400, 400, "bad request");
    } else {
        http::HttpRequest req;
        if (!http::parseHttpRequest(raw, &req)) {
            http::utils::writeJson(&resp, 400, 400, "bad request");
        } else {
            middleware_.run(req, &resp, [&](const http::HttpRequest& r, http::HttpResponse* p) {
                try {
                    auto rr = router_->route(r, p);
                    if (!rr.handled) http::utils::writeJson(p, 404, 404, "not found");
                } catch (...) {
                    http::utils::writeJson(p, 500, 500, "internal error");
                }
                return true;
            });
        }
    }
    std::string out = resp.toString();
    ::send(connFd, out.data(), out.size(), 0);
    ::close(connFd);
}

int HttpServer::run() {
    if (!router_) return 2;
    int listenFd = createListenSocket(port_);
    if (listenFd < 0) return 1;

    // 启动线程池：8个并发办事员
    for (int i = 0; i < 8; ++i) {
        workers_.emplace_back([this] {
            while (true) {
                std::function<void()> task;
                {
                    std::unique_lock<std::mutex> lock(this->queue_mutex_);
                    this->condition_.wait(lock, [this] { 
                        return this->stop_ || !this->tasks_.empty(); 
                    });
                    if (this->stop_ && this->tasks_.empty()) return;
                    task = std::move(this->tasks_.front());
                    this->tasks_.pop();
                }
                task(); 
            }
        });
    }

    std::cout << "[OK] Thread-pool Server listening on " << port_ << "\n";

    while (true) {
        int connFd = ::accept(listenFd, nullptr, nullptr);
        if (connFd < 0) continue;
        {
            std::lock_guard<std::mutex> lock(queue_mutex_);
            tasks_.push([this, connFd] { handleClient(connFd); });
        }
        condition_.notify_one(); 
    }
    return 0;
}

} // namespace http::server

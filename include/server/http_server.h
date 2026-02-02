#ifndef HTTP_SERVER_H
#define HTTP_SERVER_H

#include "router/Router.h"
#include "middleware/MiddlewareChain.h"
#include <memory>
#include <string>
#include <vector>
#include <queue>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <functional>

namespace http::server {

class HttpServer {
public:
    explicit HttpServer(int port);
    ~HttpServer(); // 析构函数：确保服务器关闭时优雅停止所有线程

    void setRouter(std::shared_ptr<http::router::Router> router);
    void use(std::shared_ptr<http::middleware::Middleware> m);
    void use(std::string prefix, std::shared_ptr<http::middleware::Middleware> m);

    int run();

private:
    int createListenSocket(int port);
    bool recvHttpMessage(int fd, std::string* outRaw);
    
    // 逻辑剥离：每个线程负责处理的具体请求流程
    void handleClient(int connFd);

    int port_;
    std::shared_ptr<http::router::Router> router_;
    http::middleware::MiddlewareChain middleware_;

    // 线程池组件
    std::vector<std::thread> workers_;
    std::queue<std::function<void()>> tasks_;
    std::mutex queue_mutex_;
    std::condition_variable condition_;
    bool stop_;
};

} // namespace http::server

#endif

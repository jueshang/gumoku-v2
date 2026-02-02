#include "server/http_server.h"
#include "app/app.h"
#include "db/Db.h"
#include "repo/UserRepository.h"
#include "user/user_router.h"
#include "gomoku/gomoku_router.h"
#include "web/StaticFileHandler.h"
#include "middleware/CorsMiddleware.h"
#include "middleware/AuthMiddleware.h"
#include "middleware/LoggingMiddleware.h"
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <filesystem>
#include <thread>
#include <chrono>

using namespace http;

int main(int argc, char* argv[]) {
  int port = 8080;
  if (argc > 1) port = std::atoi(argv[1]);

  // 1. 初始化数据库
  auto db = db::Db::fromEnv();
  if (!db || !db->ok()) {
    std::cerr << "[ERR] DB init failed\n";
    return 1;
  }

  // 2. 初始化服务
  auto gomokuSvc = std::make_shared<gomoku::GomokuService>();
  auto userRepo = new repo::UserRepository(db.get());

  // 后台清理线程
  std::thread cleanupThread([gomokuSvc]() {
    while (true) {
        std::this_thread::sleep_for(std::chrono::seconds(60));
        gomokuSvc->cleanup(1800);
    }
  });
  cleanupThread.detach();

  // 3. 构建应用与路由
  app::App app;
  
  // 静态资源
  std::string staticPath = "./web";
  if (!std::filesystem::exists(staticPath) && std::filesystem::exists("../web")) {
      staticPath = "../web";
  }
  auto staticHandler = std::make_shared<web::StaticFileHandler>(staticPath);
  app.get("/", staticHandler);
  app.get("/index.html", staticHandler);
  app.get("/favicon.ico", staticHandler);
  // 通用静态资源处理
  app.router()->setNotFoundHandler(staticHandler);

  // 挂载业务模块
  app.mount("/user",  user::buildUserRouter(userRepo));
  app.mount("/gomoku", gomoku::buildGomokuRouter(gomokuSvc.get()));

  // 4. 启动服务器配置
  server::HttpServer server(port);
  server.setRouter(app.router());

  // ✅ 中间件注册 (顺序很重要!)
  // 1. 先打印日志，确保所有请求都能看到
  server.use(std::make_shared<middleware::LoggingMiddleware>());
  
  // 2. 处理跨域
  server.use(std::make_shared<middleware::CorsMiddleware>());
  
  // 3. 权限校验 (User和Gomoku模块启用，AuthMiddleware内部会自动放行login/register)
  server.use("/user",  std::make_shared<middleware::AuthMiddleware>());
  server.use("/gomoku", std::make_shared<middleware::AuthMiddleware>());

  std::cout << "[INFO] Server starting at port " << port << std::endl;
  return server.run();
}

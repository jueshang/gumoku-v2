#include "gomoku/gomoku_router.h"

#include "router/RouterHandler.h"
#include "utils/JsonResp.h"
#include "utils/JsonUtil.h"

namespace http::gomoku {
using http::utils::json;

static std::string currentUser(const http::HttpRequest& req) {
  return req.getAttr("username");
}

struct PingHandler : public http::router::RouterHandler {
  void handle(const http::HttpRequest&, http::HttpResponse* resp) override {
    http::utils::writeJson(resp, 200, 0, "ok", json{{"pong", true}});
  }
};

struct MeHandler : public http::router::RouterHandler {
  GomokuService* svc; explicit MeHandler(GomokuService* s): svc(s) {}
  void handle(const http::HttpRequest& req, http::HttpResponse* resp) override {
    auto user = currentUser(req);
    if (user.empty()) return http::utils::writeJson(resp, 401, 401, "unauthorized");
    auto out = svc->myStatus(user);
    http::utils::writeJson(resp, 200, 0, "ok", out);
  }
};

struct LeaveGameHandler : public http::router::RouterHandler {
  GomokuService* svc; explicit LeaveGameHandler(GomokuService* s): svc(s) {}
  void handle(const http::HttpRequest& req, http::HttpResponse* resp) override {
    auto user = currentUser(req);
    if (user.empty()) return http::utils::writeJson(resp, 401, 401, "unauthorized");
    auto out = svc->leaveGame(user);
    http::utils::writeJson(resp, 200, 0, "ok", out);
  }
};

struct AiNewHandler : public http::router::RouterHandler {
  GomokuService* svc;
  explicit AiNewHandler(GomokuService* s): svc(s) {}
  void handle(const http::HttpRequest& req, http::HttpResponse* resp) override {
    auto user = currentUser(req);
    if (user.empty()) return http::utils::writeJson(resp, 401, 401, "unauthorized");

    json body; std::string err;
    if (!http::utils::tryParseJson(req.body(), &body, &err))
      return http::utils::writeJson(resp, 400, 400, "bad json", json{{"err", err}});

    int youColor = body.value("youColor", 1); // 1黑 2白
    if (youColor != 1 && youColor != 2) youColor = 1;

    auto gameId = svc->createAiGame(user, youColor);
    // ✅ 修复：状态码改为 200，避免前端误判
    http::utils::writeJson(resp, 200, 0, "created", json{{"gameId", gameId}});
  }
};

struct PvpJoinHandler : public http::router::RouterHandler {
  GomokuService* svc;
  explicit PvpJoinHandler(GomokuService* s): svc(s) {}
  void handle(const http::HttpRequest& req, http::HttpResponse* resp) override {
    auto user = currentUser(req);
    if (user.empty()) return http::utils::writeJson(resp, 401, 401, "unauthorized");
    auto out = svc->pvpJoinQueue(user);
    http::utils::writeJson(resp, 200, 0, "ok", out);
  }
};

struct PvpPollHandler : public http::router::RouterHandler {
  GomokuService* svc;
  explicit PvpPollHandler(GomokuService* s): svc(s) {}
  void handle(const http::HttpRequest& req, http::HttpResponse* resp) override {
    auto user = currentUser(req);
    if (user.empty()) return http::utils::writeJson(resp, 401, 401, "unauthorized");
    auto out = svc->pvpPollMatch(user);
    http::utils::writeJson(resp, 200, 0, "ok", out);
  }
};

struct PvpLeaveHandler : public http::router::RouterHandler {
  GomokuService* svc;
  explicit PvpLeaveHandler(GomokuService* s): svc(s) {}
  void handle(const http::HttpRequest& req, http::HttpResponse* resp) override {
    auto user = currentUser(req);
    if (user.empty()) return http::utils::writeJson(resp, 401, 401, "unauthorized");
    auto out = svc->pvpLeaveQueue(user);
    http::utils::writeJson(resp, 200, 0, "ok", out);
  }
};

struct MoveHandler : public http::router::RouterHandler {
  GomokuService* svc;
  explicit MoveHandler(GomokuService* s): svc(s) {}
  void handle(const http::HttpRequest& req, http::HttpResponse* resp) override {
    auto user = currentUser(req);
    if (user.empty()) return http::utils::writeJson(resp, 401, 401, "unauthorized");

    json body; std::string err;
    if (!http::utils::tryParseJson(req.body(), &body, &err))
      return http::utils::writeJson(resp, 400, 400, "bad json", json{{"err", err}});

    std::string gameId = body.value("gameId", "");
    if (gameId.empty()) gameId = req.query("gameId");

    int x = body.value("x", -1);
    int y = body.value("y", -1);

    if (gameId.empty()) {
      auto st = svc->myStatus(user);
      if (st.contains("gameId")) gameId = st["gameId"].get<std::string>();
    }

    if (gameId.empty()) return http::utils::writeJson(resp, 400, 400, "missing gameId");

    auto out = svc->makeMove(user, gameId, x, y);

    if (out.contains("error")) {
      auto msg = out["error"].get<std::string>();
      int httpStatus = 400;
      if (msg == "forbidden") httpStatus = 403;
      else if (msg == "not your turn") httpStatus = 409;
      return http::utils::writeJson(resp, httpStatus, httpStatus, msg);
    }

    http::utils::writeJson(resp, 200, 0, "ok", out);
  }
};

struct StateHandler : public http::router::RouterHandler {
  GomokuService* svc;
  explicit StateHandler(GomokuService* s): svc(s) {}
  void handle(const http::HttpRequest& req, http::HttpResponse* resp) override {
    auto user = currentUser(req);
    if (user.empty()) return http::utils::writeJson(resp, 401, 401, "unauthorized");

    auto gameId = req.query("gameId");
    if (gameId.empty()) return http::utils::writeJson(resp, 400, 400, "missing gameId");

    auto out = svc->getState(user, gameId);
    if (out.contains("error")) return http::utils::writeJson(resp, 403, 403, out["error"].get<std::string>());
    http::utils::writeJson(resp, 200, 0, "ok", out);
  }
};

std::shared_ptr<http::router::Router> buildGomokuRouter(GomokuService* svc) {
  auto r = std::make_shared<http::router::Router>();

  r->get("/ping", std::make_shared<PingHandler>());
  r->get("/my_status", std::make_shared<MeHandler>(svc)); // 保持这个修复
  r->post("/game/leave", std::make_shared<LeaveGameHandler>(svc));

  r->post("/ai/new", std::make_shared<AiNewHandler>(svc));

  r->post("/pvp/queue/join", std::make_shared<PvpJoinHandler>(svc));
  r->get ("/pvp/match",      std::make_shared<PvpPollHandler>(svc));
  r->post("/pvp/queue/leave", std::make_shared<PvpLeaveHandler>(svc));

  r->post("/move", std::make_shared<MoveHandler>(svc));
  r->get ("/state", std::make_shared<StateHandler>(svc));

  return r;
}

} // namespace http::gomoku

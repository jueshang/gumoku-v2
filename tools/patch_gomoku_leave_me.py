#!/usr/bin/env python3
from __future__ import annotations
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
H = ROOT / "include/gomoku/gomoku_service.h"
CPP = ROOT / "src/gomoku/gomoku_service.cpp"
R = ROOT / "src/gomoku/gomoku_router.cpp"

def die(msg: str):
    raise SystemExit("[ERR] " + msg)

for p in (H, CPP, R):
    if not p.exists():
        die(f"missing file: {p}")

def patch_service_h(s: str) -> str:
    if "leaveGame(" in s and "myStatus(" in s:
        return s

    m = re.search(r"class\s+GomokuService\s*\{.*?\npublic:\n", s, flags=re.S)
    if not m:
        die("cannot find 'class GomokuService { ... public:'")

    insert = (
        "  // ====== Lobby / Mode Switch ======\n"
        "  nlohmann::json myStatus(const std::string& user);\n"
        "  nlohmann::json leaveGame(const std::string& user);\n\n"
    )
    pos = m.end()
    return s[:pos] + insert + s[pos:]


def patch_service_cpp(s: str) -> str:
    if "GomokuService::myStatus" in s and "GomokuService::leaveGame" in s:
        return s

    end = re.search(r"\}\s*//\s*namespace\s+http::gomoku\s*$", s, flags=re.M)
    if not end:
        die("cannot find namespace end")

    impl = r'''
// ====== Lobby / Mode Switch ======
nlohmann::json GomokuService::myStatus(const std::string& user) {
  nlohmann::json out;
  std::lock_guard<std::mutex> lk(mu_);

  bool queued = false;
  for (const auto& u : pvpQueue_) {
    if (u == user) { queued = true; break; }
  }

  auto itg = user2game_.find(user);
  bool inGame = (itg != user2game_.end());

  out["queued"] = queued;
  out["inGame"] = inGame;
  if (inGame) out["gameId"] = itg->second;

  auto itm = pendingMatch_.find(user);
  out["matched"] = (itm != pendingMatch_.end());
  if (itm != pendingMatch_.end()) out.update(itm->second);
  return out;
}

nlohmann::json GomokuService::leaveGame(const std::string& user) {
  std::lock_guard<std::mutex> lk(mu_);
  nlohmann::json out;

  // remove from queue
  if (!pvpQueue_.empty()) {
    std::vector<std::string> tmp;
    for (auto& u : pvpQueue_) if (u != user) tmp.push_back(u);
    pvpQueue_.swap(tmp);
  }

  pendingMatch_.erase(user);

  auto itg = user2game_.find(user);
  if (itg == user2game_.end()) {
    out["left"] = true;
    out["inGame"] = false;
    out["queued"] = false;
    return out;
  }

  std::string gameId = itg->second;
  user2game_.erase(itg);

  auto it = games_.find(gameId);
  if (it != games_.end()) {
    auto& g = it->second;
    if (!g.finished && !g.hasAI) {
      std::string opp = (g.black == user ? g.white : g.black);
      if (!opp.empty()) {
        g.finished = true;
        if (opp == g.black) g.winner = 1;
        else if (opp == g.white) g.winner = 2;
      }
    }
  }

  out["left"] = true;
  out["gameId"] = gameId;
  out["inGame"] = false;
  out["queued"] = false;
  return out;
}
'''
    return s[:end.start()] + impl + "\n" + s[end.start():]


def patch_router_cpp(s: str) -> str:
    if "/gomoku/me" in s and "/gomoku/game/leave" in s:
        return s

    m = re.search(r"(buildGomokuRouter\s*\(.*?\)\s*\{)", s)
    if not m:
        die("cannot find buildGomokuRouter")

    pos = m.start()
    handlers = r'''
// ====== Lobby / Mode Switch ======
struct MeHandler : public http::router::RouterHandler {
  GomokuService* svc;
  explicit MeHandler(GomokuService* s): svc(s) {}
  void handle(const http::HttpRequest& req, http::HttpResponse* resp) override {
    auto user = currentUser(req);
    if (user.empty()) return http::utils::writeJson(resp, 401, 2001, "unauthorized");
    auto out = svc->myStatus(user);
    http::utils::writeJson(resp, 200, 0, "ok", out);
  }
};

struct LeaveHandler : public http::router::RouterHandler {
  GomokuService* svc;
  explicit LeaveHandler(GomokuService* s): svc(s) {}
  void handle(const http::HttpRequest& req, http::HttpResponse* resp) override {
    auto user = currentUser(req);
    if (user.empty()) return http::utils::writeJson(resp, 401, 2001, "unauthorized");
    auto out = svc->leaveGame(user);
    http::utils::writeJson(resp, 200, 0, "ok", out);
  }
};
'''
    s2 = s[:pos] + handlers + "\n" + s[pos:]

    ping = re.search(r'r->get\(\s*"/ping"\s*,', s2)
    if ping:
        e = s2.find(";", ping.start()) + 1
        add = '\n  r->get("/me", std::make_shared<MeHandler>(svc));\n  r->post("/game/leave", std::make_shared<LeaveHandler>(svc));\n'
        return s2[:e] + add + s2[e:]

    rr = re.search(r'auto\s+r\s*=\s*std::make_shared<http::router::Router>', s2)
    e = s2.find(";", rr.start()) + 1
    add = '\n  r->get("/me", std::make_shared<MeHandler>(svc));\n  r->post("/game/leave", std::make_shared<LeaveHandler>(svc));\n'
    return s2[:e] + add + s2[e:]


H.write_text(patch_service_h(H.read_text()), encoding="utf-8")
CPP.write_text(patch_service_cpp(CPP.read_text()), encoding="utf-8")
R.write_text(patch_router_cpp(R.read_text()), encoding="utf-8")

print("[OK] patched gomoku: leave + me")

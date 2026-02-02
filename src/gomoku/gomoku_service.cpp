#include "gomoku/gomoku_service.h"
#include <chrono>
#include <random>
#include <vector>
#include <algorithm>
#include <iostream>

namespace http::gomoku {

nlohmann::json GomokuService::gameToState(const Game& g) {
    nlohmann::json j;
    j["gameId"] = g.id;
    j["black"] = g.black;
    j["white"] = g.white;
    j["hasAI"] = g.hasAI;
    j["turn"] = g.turn;
    j["winner"] = g.winner;
    j["finished"] = g.finished;
    j["size"] = g.size;
    j["lastMove"] = {{"x", g.lastX}, {"y", g.lastY}};

    nlohmann::json rows = nlohmann::json::array();
    for (int y = 0; y < g.size; ++y) {
        nlohmann::json row = nlohmann::json::array();
        for (int x = 0; x < g.size; ++x) row.push_back(g.board[y * g.size + x]);
        rows.push_back(row);
    }
    j["board"] = rows;
    return j;
}

std::string GomokuService::genGameId_() {
    auto now = std::chrono::high_resolution_clock::now().time_since_epoch().count();
    static thread_local std::mt19937_64 rng{std::random_device{}()};
    auto r = rng();
    return std::to_string(now) + "_" + std::to_string(r);
}

int GomokuService::evaluatePoint(const Game& g, int x, int y, int color) {
    int score = 0;
    const int n = g.size;
    int dirs[4][2] = {{1,0},{0,1},{1,1},{1,-1}};
    for(auto& d : dirs) {
        int count = 1; int emptyEnds = 0; int i = 1;
        while(true) {
            int nx = x + d[0]*i; int ny = y + d[1]*i;
            if (nx < 0 || nx >= n || ny < 0 || ny >= n) break;
            int v = g.board[ny*n + nx];
            if (v == color) { count++; i++; } else { if (v == 0) emptyEnds++; break; }
        }
        int j = 1;
        while(true) {
            int nx = x - d[0]*j; int ny = y - d[1]*j;
            if (nx < 0 || nx >= n || ny < 0 || ny >= n) break;
            int v = g.board[ny*n + nx];
            if (v == color) { count++; j++; } else { if (v == 0) emptyEnds++; break; }
        }
        if (count >= 5) score += 100000;
        else if (count == 4) { if (emptyEnds == 2) score += 10000; else if (emptyEnds == 1) score += 1000; }
        else if (count == 3) { if (emptyEnds == 2) score += 1000; else if (emptyEnds == 1) score += 100; }
        else if (count == 2 && emptyEnds == 2) score += 100;
    }
    return score;
}

std::optional<std::pair<int,int>> GomokuService::aiPickMove_(const Game& g) {
    if (g.board[idx(7, 7, g.size)] == 0) {
        bool empty = true; for(int v : g.board) if(v!=0) { empty = false; break; }
        if (empty) return std::make_pair(7, 7);
    }
    std::vector<std::pair<int, std::pair<int, int>>> moves;
    int myColor = (g.black == "AI" ? 1 : 2);
    int oppColor = (myColor == 1 ? 2 : 1);
    for (int y = 0; y < g.size; ++y) {
        for (int x = 0; x < g.size; ++x) {
            if (g.board[idx(x,y,g.size)] == 0) {
                int attack = evaluatePoint(g, x, y, myColor);
                int defense = evaluatePoint(g, x, y, oppColor);
                int total = attack + defense;
                if (attack >= 100000) total = 999999;
                moves.push_back({total, {x, y}});
            }
        }
    }
    if (moves.empty()) return std::nullopt;
    std::sort(moves.begin(), moves.end(), [](const auto& a, const auto& b){ return a.first > b.first; });
    return moves[0].second;
}

bool GomokuService::checkWin(const Game& g, int x, int y, int color) {
    const int n = g.size;
    auto at = [&](int xx, int yy) -> int {
        if (!inRange(xx,yy,n)) return -1; return g.board[idx(xx,yy,n)];
    };
    const int dirs[4][2] = {{1,0},{0,1},{1,1},{1,-1}};
    for (auto& d : dirs) {
        int cnt = 1;
        for (int s=1; s<5; ++s) if (at(x + d[0]*s, y + d[1]*s) == color) cnt++; else break;
        for (int s=1; s<5; ++s) if (at(x - d[0]*s, y - d[1]*s) == color) cnt++; else break;
        if (cnt >= 5) return true;
    }
    return false;
}

std::string GomokuService::createAiGame(const std::string& username, int youColor) {
    std::lock_guard<std::mutex> lk(mu_);
    auto itOld = user2game_.find(username);
    if (itOld != user2game_.end()) {
        auto gid = itOld->second;
        auto itg = games_.find(gid);
        if (itg != games_.end() && !itg->second.finished) return gid;
        user2game_.erase(itOld);
        if (itg != games_.end()) games_.erase(itg);
    }
    Game g;
    g.id = genGameId_(); g.size = 15; g.board.assign(g.size * g.size, 0); g.hasAI = true; g.finished = false; g.winner = 0;
    if (youColor == 1) { g.black = username; g.white = "AI"; g.turn = 1; }
    else { g.black = "AI"; g.white = username; g.board[idx(7, 7, 15)] = 1; g.lastX = 7; g.lastY = 7; g.turn = 2; }
    g.lastActive = std::chrono::steady_clock::now();
    games_[g.id] = g; user2game_[username] = g.id;
    return g.id;
}

nlohmann::json GomokuService::pvpJoinQueue(const std::string& username) {
    std::lock_guard<std::mutex> lk(mu_);
    
    // 1. 如果已经在匹配成功列表中，直接返回
    auto itp = pendingMatch_.find(username);
    if (itp != pendingMatch_.end()) return itp->second;

    // 2. ✅ 核心修复：如果已经在游戏中，强制退出旧游戏，以便开始新匹配
    auto itg = user2game_.find(username);
    if (itg != user2game_.end()) {
        std::string gid = itg->second;
        user2game_.erase(itg);
        auto itGame = games_.find(gid);
        if (itGame != games_.end()) {
            // 如果是 AI 局，直接删
            if (itGame->second.hasAI) {
                games_.erase(itGame);
            } else {
                // 如果是 PVP 局，判负（视为逃跑），防止对手卡死
                itGame->second.finished = true;
                std::string opp = (itGame->second.black == username ? itGame->second.white : itGame->second.black);
                itGame->second.winner = (opp == itGame->second.black ? 1 : 2);
                // 对手下次轮询 state 时会看到胜利
            }
        }
    }

    // 3. 匹配逻辑
    if (!matchQueue_.empty()) {
        auto other = matchQueue_.front();
        matchQueue_.pop();
        if (other == username) { 
            matchQueue_.push(username); 
            return {{"queued", true}}; 
        }
        
        Game g;
        g.id = genGameId_();
        g.board.assign(15 * 15, 0);
        g.turn = 1;
        static thread_local std::mt19937_64 rng{std::random_device{}()};
        if (rng() & 1) { g.black = other; g.white = username; }
        else { g.black = username; g.white = other; }
        g.lastActive = std::chrono::steady_clock::now();
        
        games_[g.id] = g;
        user2game_[other] = g.id; 
        user2game_[username] = g.id;
        
        auto pack = [&](const std::string& you, const std::string& opp) {
            int c = (g.black == you ? 1 : 2);
            return nlohmann::json{
                {"matched", true}, {"gameId", g.id}, {"youColor", c},
                {"youAre", (c==1?"black":"white")}, {"opponent", opp}
            };
        };
        
        pendingMatch_[other] = pack(other, username);
        pendingMatch_[username] = pack(username, other);
        return pendingMatch_[username];
    }
    
    matchQueue_.push(username);
    return {{"queued", true}};
}

nlohmann::json GomokuService::pvpPollMatch(const std::string& username) {
    std::lock_guard<std::mutex> lk(mu_);
    auto it = pendingMatch_.find(username);
    if (it == pendingMatch_.end()) return {{"matched", false}};
    auto out = it->second;
    pendingMatch_.erase(it);
    return out;
}

nlohmann::json GomokuService::pvpLeaveQueue(const std::string& username) {
    std::lock_guard<std::mutex> lk(mu_);
    std::queue<std::string> q; bool removed = false;
    while (!matchQueue_.empty()) {
        auto u = matchQueue_.front(); matchQueue_.pop();
        if (u == username) removed = true; else q.push(u);
    }
    matchQueue_ = std::move(q);
    return {{"left", removed}};
}

nlohmann::json GomokuService::getState(const std::string& username, const std::string& gameId) {
    std::lock_guard<std::mutex> lk(mu_);
    auto it = games_.find(gameId);
    if (it == games_.end()) return {{"error", "game not found"}};
    it->second.lastActive = std::chrono::steady_clock::now();
    return gameToState(it->second);
}

nlohmann::json GomokuService::makeMove(const std::string& username, const std::string& gameId, int x, int y) {
    std::lock_guard<std::mutex> lk(mu_);
    auto it = games_.find(gameId);
    if (it == games_.end()) return {{"error", "game not found"}};
    auto& g = it->second;
    g.lastActive = std::chrono::steady_clock::now();
    if (g.finished || !inRange(x,y,g.size) || g.board[idx(x,y,g.size)] != 0) return {{"error", "invalid"}};
    int myColor = (g.black == username ? 1 : (g.white == username ? 2 : 0));
    if (myColor == 0 || g.turn != myColor) return {{"error", "forbidden"}};

    g.board[idx(x,y,g.size)] = myColor;
    g.lastX = x; g.lastY = y;
    if (checkWin(g, x, y, myColor)) { g.finished = true; g.winner = myColor; return gameToState(g); }
    g.turn = (g.turn == 1 ? 2 : 1);

    if (g.hasAI && !g.finished) {
        int aiColor = (g.black == "AI" ? 1 : 2);
        auto mv = aiPickMove_(g);
        if (mv) {
            g.board[idx(mv->first, mv->second, g.size)] = aiColor;
            g.lastX = mv->first; g.lastY = mv->second;
            if (checkWin(g, g.lastX, g.lastY, aiColor)) { g.finished = true; g.winner = aiColor; }
            else { g.turn = (g.turn == 1 ? 2 : 1); }
        }
    }
    return gameToState(g);
}

nlohmann::json GomokuService::myStatus(const std::string& username) {
    std::lock_guard<std::mutex> lk(mu_);
    auto itg = user2game_.find(username);
    nlohmann::json out = {{"queued", false}, {"inGame", itg != user2game_.end()}};
    if (itg != user2game_.end()) {
        out["gameId"] = itg->second;
        auto it = games_.find(itg->second);
        if (it != games_.end()) {
            const auto& g = it->second;
            out["opponent"] = (g.black == username ? g.white : g.black);
            out["state"] = gameToState(g);
        }
    }
    return out;
}

nlohmann::json GomokuService::leaveGame(const std::string& username) {
    std::lock_guard<std::mutex> lk(mu_);
    auto itg = user2game_.find(username);
    if (itg != user2game_.end()) {
        std::string gid = itg->second;
        user2game_.erase(itg);
        auto it = games_.find(gid);
        if (it != games_.end()) {
            if (it->second.hasAI) games_.erase(it);
            else {
                it->second.finished = true;
                std::string opp = (it->second.black == username ? it->second.white : it->second.black);
                it->second.winner = (opp == it->second.black ? 1 : 2);
                if (!opp.empty() && opp != "AI") {
                    // 仅移除自己，对手保留 user2game 映射以便 getState 获取结果
                }
            }
        }
    }
    return {{"status", "ok"}};
}

void GomokuService::cleanup(int maxIdleSeconds) {
    std::lock_guard<std::mutex> lk(mu_);
    auto now = std::chrono::steady_clock::now();
    for (auto it = games_.begin(); it != games_.end(); ) {
        auto diff = std::chrono::duration_cast<std::chrono::seconds>(now - it->second.lastActive).count();
        if (diff > maxIdleSeconds) {
            std::cout << "[Cleanup] Removing idle game: " << it->first << std::endl;
            user2game_.erase(it->second.black);
            user2game_.erase(it->second.white);
            it = games_.erase(it);
        } else { ++it; }
    }
}

} // namespace http::gomoku

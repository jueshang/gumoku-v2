#pragma once
#include <nlohmann/json.hpp>
#include <mutex>
#include <optional>
#include <queue>
#include <string>
#include <unordered_map>
#include <vector>
#include <chrono>

namespace http::gomoku {

class GomokuService {
public:
  GomokuService() = default;

  std::string createAiGame(const std::string& username, int youColor);
  nlohmann::json pvpJoinQueue(const std::string& username);
  nlohmann::json pvpPollMatch(const std::string& username);
  nlohmann::json pvpLeaveQueue(const std::string& username);
  nlohmann::json myStatus(const std::string& username);
  nlohmann::json leaveGame(const std::string& username);
  nlohmann::json makeMove(const std::string& username, const std::string& gameId, int x, int y);
  nlohmann::json getState(const std::string& username, const std::string& gameId);
  
  // ✅ 新增：清理超过一定时间未活跃的对局（例如 30 分钟）
  void cleanup(int maxIdleSeconds = 1800);

private:
  struct Game {
    std::string id;
    std::string black;
    std::string white;
    bool hasAI{false};
    int turn{1};
    int winner{0};
    bool finished{false};
    int size{15};
    std::vector<int> board;
    int lastX{-1}, lastY{-1};
    // ✅ 新增：记录最后活跃时间
    std::chrono::steady_clock::time_point lastActive = std::chrono::steady_clock::now();
  };

  static nlohmann::json gameToState(const Game& g);
  static bool inRange(int x, int y, int n) { return x >= 0 && x < n && y >= 0 && y < n; }
  static int idx(int x, int y, int n) { return y * n + x; }
  static bool checkWin(const Game& g, int x, int y, int color);
  static int evaluatePoint(const Game& g, int x, int y, int color);
  std::string genGameId_();
  std::optional<std::pair<int,int>> aiPickMove_(const Game& g);

private:
  std::mutex mu_;
  std::unordered_map<std::string, Game> games_;
  std::unordered_map<std::string, std::string> user2game_;
  std::queue<std::string> matchQueue_;
  std::unordered_map<std::string, nlohmann::json> pendingMatch_;
};

} // namespace http::gomoku

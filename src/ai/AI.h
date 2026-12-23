#pragma once
// SHARED AI header. Keep public signatures stable; members edit only their .cpp (see README).
#include "core/GameState.h"
#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <random>
#include <vector>

using Clock = std::chrono::steady_clock;
struct SearchStats { long long nodes = 0; int depth = 0; };

struct Player {
    virtual ~Player() = default;
    // history: earlier positions of this game. Return before the deadline.
    virtual Move chooseMove(GameState s, const std::vector<GameState>& history, Clock::time_point deadline) = 0;
};
enum class Level { Random, Easy, Medium, Hard };
std::unique_ptr<Player> makePlayer(Level level);

namespace Evaluator {
constexpr int WIN = 1000000;
int evaluate(const GameState& s, int player);   // higher is better for player
}

// ---- MEMBER 5: speed-ups (used by Search.cpp) ----
namespace Zobrist { std::uint64_t hash(const GameState& s); }
enum class Bound { Exact, Lower, Upper };
struct TTEntry { std::uint64_t key = 0; int depth = -1, score = 0; Bound bound = Bound::Exact; Move best; };
class TranspositionTable {
public:
    std::optional<TTEntry> probe(std::uint64_t key) const;
    void store(const TTEntry& e);
private:
    std::vector<TTEntry> entries = std::vector<TTEntry>(1 << 20);
};
class MoveOrderer {
public:
    void order(const GameState& s, std::vector<Move>& moves, std::optional<Move> tableMove, int ply);
    void recordCutoff(const Move& m, int depth, int ply);
private:
    Move killers[64][2] = {};
    bool killerValid[64][2] = {};
    int history[3][9][9] = {};
};
namespace CandidateWalls { std::vector<Move> generate(const GameState& s); }

// ---- Player types ----
struct RandomPlayer : Player {   // M3
    Move chooseMove(GameState, const std::vector<GameState>&, Clock::time_point) override;
    std::mt19937 rng{std::random_device{}()};
};
struct GreedyPlayer : Player {   // M3
    Move chooseMove(GameState, const std::vector<GameState>&, Clock::time_point) override;
};
struct MinimaxPlayer : Player {  // M4
    Move chooseMove(GameState, const std::vector<GameState>&, Clock::time_point) override;
    SearchStats stats;
    int depth = 3;
};
struct HardPlayer : Player {     // M4
    Move chooseMove(GameState, const std::vector<GameState>&, Clock::time_point) override;
    SearchStats stats;
    bool useTable = true, useCandidateWalls = true;
    int maxDepth = 64;
private:
    int alphaBeta(GameState& s, int depth, int ply, int alpha, int beta, Clock::time_point deadline);
    TranspositionTable table;
    MoveOrderer orderer;
};

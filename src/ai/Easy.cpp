#include "AI.h"
#include "rules/Rules.h"
#include <algorithm>
#include <limits>

namespace {
constexpr int W_DIST = 100;   // shortest-path lead
constexpr int W_WALLS = 20;   // walls in hand
constexpr int W_MOBILITY = 5; // pawn move options
constexpr int W_TEMPO = 50;   // side to move

int mobility(GameState s, int player) {
    s.turn = player;
    return static_cast<int>(Rules::pawnMoves(s).size());
}
}

int Evaluator::evaluate(const GameState& s, int player) {
    const int w = s.winner();
    if (w >= 0) return w == player ? WIN : -WIN;

    const int opp = 1 - player;
    return W_DIST * (PathFinder::distance(s, opp) - PathFinder::distance(s, player))
         + W_WALLS * (s.wallsLeft[player] - s.wallsLeft[opp])
         + W_MOBILITY * (mobility(s, player) - mobility(s, opp))
         + (s.turn == player ? W_TEMPO : -W_TEMPO);
}

Move RandomPlayer::chooseMove(GameState s, const std::vector<GameState>&, Clock::time_point) {
    const auto moves = Rules::legalMoves(s);
    std::uniform_int_distribution<std::size_t> pick(0, moves.size() - 1);
    return moves[pick(rng)];
}

Move GreedyPlayer::chooseMove(GameState s, const std::vector<GameState>& history, Clock::time_point) {
        const int me = s.turn;
    auto moves = Rules::pawnMoves(s);
    if (moves.empty()) moves = Rules::legalMoves(s);

    std::vector<Move> best;
    int bestScore = std::numeric_limits<int>::max();
    for (const Move& m : moves) {
        const Undo u = s.apply(m);
        const int dist = PathFinder::distance(s, me);
        const auto visits = std::count_if(history.begin(), history.end(), [&](const GameState& h) {
            return h.row[me] == s.row[me] && h.col[me] == s.col[me];
        });
        s.undo(u);
        const int score = dist * 1000 + static_cast<int>(std::min<long long>(visits, 999));
        if (score < bestScore) { bestScore = score; best.clear(); }
        if (score == bestScore) best.push_back(m);
    }
    static thread_local std::mt19937 rng{42};
    std::uniform_int_distribution<std::size_t> pick(0, best.size() - 1);
    return best[pick(rng)];
}

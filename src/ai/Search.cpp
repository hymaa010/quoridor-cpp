// MEMBER 4: minimax and hard (alpha-beta) search.
// Edit only this file for M4 work. Uses Evaluator + M5 speed-ups via AI.h.
#include "AI.h"
#include "rules/Rules.h"
#include <algorithm>
#include <cstdint>
#include <optional>
#include <vector>

namespace {

constexpr int INF = Evaluator::WIN + 100000;
constexpr int MATE_THRESHOLD = Evaluator::WIN - 1000;

struct SearchTimeout {};

struct UndoGuard {
    GameState& s;
    Undo u;
    ~UndoGuard() { s.undo(u); }
};

int terminalScoreFor(int winner, int viewer, int ply) {
    return winner == viewer ? (Evaluator::WIN - ply) : -(Evaluator::WIN - ply);
}

int toTTScore(int score, int ply) {
    if (score > MATE_THRESHOLD) return score + ply;
    if (score < -MATE_THRESHOLD) return score - ply;
    return score;
}

int fromTTScore(int score, int ply) {
    if (score > MATE_THRESHOLD) return score - ply;
    if (score < -MATE_THRESHOLD) return score + ply;
    return score;
}

std::vector<Move> generateMoves(const GameState& s, bool useCandidateWalls) {
    auto moves = Rules::pawnMoves(s);
    if (s.wallsLeft[s.turn] > 0) {
        auto walls = useCandidateWalls ? CandidateWalls::generate(s) : Rules::wallMoves(s);
        moves.insert(moves.end(), walls.begin(), walls.end());
    }
    if (moves.empty()) {
        moves = Rules::legalMoves(s);
    }
    return moves;
}

int countRepeats(const std::vector<std::uint64_t>& historyHashes, std::uint64_t key) {
    int count = 0;
    for (std::uint64_t h : historyHashes) {
        if (h == key) ++count;
    }
    return count;
}

int minimax(GameState& s, int depth, int ply, int rootPlayer, long long& nodes) {
    ++nodes;
    const int winner = s.winner();
    if (winner >= 0) {
        return terminalScoreFor(winner, rootPlayer, ply);
    }
    if (depth <= 0) {
        return Evaluator::evaluate(s, rootPlayer);
    }

    auto moves = Rules::legalMoves(s);
    if (moves.empty()) {
        return Evaluator::evaluate(s, rootPlayer);
    }

    const bool maximizing = (s.turn == rootPlayer);
    int best = maximizing ? -INF : INF;

    for (const Move& m : moves) {
        UndoGuard guard{s, s.apply(m)};
        const int score = minimax(s, depth - 1, ply + 1, rootPlayer, nodes);
        if (maximizing) {
            if (score > best) best = score;
        } else {
            if (score < best) best = score;
        }
    }
    return best;
}

} // namespace

Move MinimaxPlayer::chooseMove(GameState s, const std::vector<GameState>&, Clock::time_point) {
    stats = SearchStats{};
    if (s.winner() >= 0) return Move{};
    const int rootPlayer = s.turn;
    auto moves = Rules::legalMoves(s);
    if (moves.empty()) return Move{};

    const int searchDepth = std::max(0, depth);
    stats.depth = searchDepth;
    ++stats.nodes;

    if (searchDepth == 0) {
        return moves.front();
    }

    Move bestMove = moves.front();
    int bestScore = -INF;

    for (const Move& m : moves) {
        UndoGuard guard{s, s.apply(m)};
        const int score = minimax(s, searchDepth - 1, 1, rootPlayer, stats.nodes);
        if (score > bestScore) {
            bestScore = score;
            bestMove = m;
        }
    }
    return bestMove;
}

Move HardPlayer::chooseMove(GameState s, const std::vector<GameState>& history, Clock::time_point deadline) {
    stats = SearchStats{};
    if (s.winner() >= 0) return Move{};

    auto rootMoves = generateMoves(s, useCandidateWalls);
    if (rootMoves.empty()) return Move{};
    if (rootMoves.size() == 1) {
        stats.depth = 1;
        stats.nodes = 1;
        return rootMoves.front();
    }

    std::vector<std::uint64_t> historyHashes;
    historyHashes.reserve(history.size());
    for (const GameState& prev : history) {
        historyHashes.push_back(Zobrist::hash(prev));
    }

    Move bestMove = rootMoves.front();
    const int limitDepth = std::max(1, std::min(maxDepth, 63));
    const std::uint64_t rootKey = useTable ? Zobrist::hash(s) : 0;

    for (int d = 1; d <= limitDepth; ++d) {
        if (Clock::now() >= deadline) break;

        try {
            ++stats.nodes;
            std::optional<Move> hintMove = (d > 1) ? std::optional<Move>(bestMove) : std::nullopt;
            if (!hintMove && useTable) {
                if (auto entry = table.probe(rootKey)) {
                    hintMove = entry->best;
                }
            }
            orderer.order(s, rootMoves, hintMove, 0);
            if (hintMove) {
                auto it = std::find(rootMoves.begin(), rootMoves.end(), *hintMove);
                if (it != rootMoves.end() && it != rootMoves.begin()) {
                    std::iter_swap(rootMoves.begin(), it);
                }
            }

            int alpha = -INF;
            const int beta = INF;
            Move iterBestMove = rootMoves.front();
            int iterBestScore = -INF;
            bool anyRepeatPenalty = false;

            for (std::size_t i = 0; i < rootMoves.size(); ++i) {
                if (Clock::now() >= deadline) {
                    throw SearchTimeout{};
                }

                const Move& m = rootMoves[i];
                int score;
                {
                    UndoGuard guard{s, s.apply(m)};
                    int penalty = 0;
                    if (!historyHashes.empty()) {
                        const int repeats = countRepeats(historyHashes, Zobrist::hash(s));
                        if (repeats > 0) {
                            penalty = 50 * std::min(repeats, 4);
                            anyRepeatPenalty = true;
                        }
                    }

                    int rawScore;
                    if (i == 0) {
                        rawScore = -alphaBeta(s, d - 1, 1, -beta, -alpha, deadline);
                    } else {
                        const int searchAlpha = (penalty > 0 && alpha > -MATE_THRESHOLD && alpha < MATE_THRESHOLD)
                                                    ? std::min(alpha + penalty, MATE_THRESHOLD - 1)
                                                    : alpha;
                        rawScore = -alphaBeta(s, d - 1, 1, -searchAlpha - 1, -searchAlpha, deadline);
                        if (rawScore > searchAlpha && rawScore < beta) {
                            rawScore = -alphaBeta(s, d - 1, 1, -beta, -searchAlpha, deadline);
                        }
                    }

                    if (rawScore < MATE_THRESHOLD && rawScore > -MATE_THRESHOLD) {
                        score = rawScore - penalty;
                    } else {
                        score = rawScore;
                    }
                }

                if (score > iterBestScore) {
                    iterBestScore = score;
                    iterBestMove = m;
                }
                if (score > alpha) {
                    alpha = score;
                }
            }

            bestMove = iterBestMove;
            stats.depth = d;

            if (useTable && !anyRepeatPenalty) {
                table.store(TTEntry{rootKey, d, toTTScore(iterBestScore, 0), Bound::Exact, bestMove});
            }

            if (iterBestScore >= MATE_THRESHOLD) {
                break;
            }
        } catch (const SearchTimeout&) {
            break;
        }
    }

    return bestMove;
}

int HardPlayer::alphaBeta(GameState& s, int depth, int ply, int alpha, int beta, Clock::time_point deadline) {
    ++stats.nodes;
    if ((stats.nodes & 63) == 0 && Clock::now() >= deadline) {
        throw SearchTimeout{};
    }

    const int winner = s.winner();
    if (winner >= 0) {
        return terminalScoreFor(winner, s.turn, ply);
    }
    if (depth <= 0) {
        return Evaluator::evaluate(s, s.turn);
    }

    const int origAlpha = alpha;
    const std::uint64_t key = useTable ? Zobrist::hash(s) : 0;
    std::optional<Move> ttMove;

    if (useTable) {
        if (auto entry = table.probe(key)) {
            ttMove = entry->best;
            if (entry->depth >= depth) {
                const int ttScore = fromTTScore(entry->score, ply);
                if (entry->bound == Bound::Exact) return ttScore;
                if (entry->bound == Bound::Lower && ttScore >= beta) return ttScore;
                if (entry->bound == Bound::Upper && ttScore <= alpha) return ttScore;
            }
        }
    }

    auto moves = generateMoves(s, useCandidateWalls);
    if (moves.empty()) {
        return Evaluator::evaluate(s, s.turn);
    }

    const int safePly = std::min(ply, 63);
    orderer.order(s, moves, ttMove, safePly);

    Move bestMove = moves.front();
    int bestScore = -INF;
    bool anyReducedFailLow = false;

    for (std::size_t i = 0; i < moves.size(); ++i) {
        const Move& m = moves[i];
        int score;
        {
            UndoGuard guard{s, s.apply(m)};

            if (i == 0) {
                score = -alphaBeta(s, depth - 1, ply + 1, -beta, -alpha, deadline);
            } else {
                int reduction = 0;
                if (depth >= 3 && i >= 4 && m.type != MoveType::Pawn &&
                    alpha > -MATE_THRESHOLD && beta < MATE_THRESHOLD) {
                    reduction = (depth >= 6 && i >= 12) ? 2 : 1;
                }
                const int reducedDepth = std::max(1, depth - 1 - reduction);

                score = -alphaBeta(s, reducedDepth, ply + 1, -alpha - 1, -alpha, deadline);
                if (score > alpha && reduction > 0) {
                    score = -alphaBeta(s, depth - 1, ply + 1, -alpha - 1, -alpha, deadline);
                } else if (reduction > 0) {
                    anyReducedFailLow = true;
                }
                if (score > alpha && score < beta) {
                    score = -alphaBeta(s, depth - 1, ply + 1, -beta, -alpha, deadline);
                }
            }
        }

        if (score > bestScore) {
            bestScore = score;
            bestMove = m;
        }
        if (score > alpha) {
            alpha = score;
        }
        if (alpha >= beta) {
            orderer.recordCutoff(m, depth, safePly);
            break;
        }
    }

    if (useTable) {
        Bound bound = Bound::Exact;
        int ttStoreScore = bestScore;
        if (bestScore <= origAlpha) {
            bound = Bound::Upper;
            if (anyReducedFailLow) ttStoreScore = origAlpha;
        } else if (bestScore >= beta) {
            bound = Bound::Lower;
        }
        table.store(TTEntry{key, depth, toTTScore(ttStoreScore, ply), bound, bestMove});
    }

    return bestScore;
}

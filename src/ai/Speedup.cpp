// MEMBER 5: hashing, transposition table, move ordering, candidate walls.
// Edit only this file for M5 work.
#include "AI.h"
#include "rules/Rules.h"
#include <algorithm>
#include <array>
#include <random>
#include <utility>

namespace {

struct ZobristKeys {
    std::array<std::array<std::uint64_t, 81>, 2> pawns{};
    std::array<std::uint64_t, 64> horizontalWalls{};
    std::array<std::uint64_t, 64> verticalWalls{};
    std::array<std::array<std::uint64_t, 11>, 2> wallsLeft{};
    std::array<std::uint64_t, 2> turns{};
};

std::uint64_t mix(std::uint64_t value) {
    value += 0x9e3779b97f4a7c15ULL;
    value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ULL;
    value = (value ^ (value >> 27)) * 0x94d049bb133111ebULL;
    return value ^ (value >> 31);
}

const ZobristKeys& zobristKeys() {
    static const ZobristKeys keys = [] {
        ZobristKeys result;
        std::mt19937_64 random(0x514f5249444f52ULL);
        for (int player = 0; player < 2; ++player) {
            for (auto& key : result.pawns[player]) key = random();
            for (auto& key : result.wallsLeft[player]) key = random();
        }
        for (auto& key : result.horizontalWalls) key = random();
        for (auto& key : result.verticalWalls) key = random();
        for (auto& key : result.turns) key = random();
        return result;
    }();
    return keys;
}

bool validMoveIndex(const Move& move) {
    const int type = static_cast<int>(move.type);
    return type >= 0 && type < 3 &&
           move.row >= 0 && move.row < 9 &&
           move.col >= 0 && move.col < 9;
}

bool wallBlocksPath(const Move& wall, const Path& path) {
    for (std::size_t i = 1; i < path.size(); ++i) {
        const int r1 = path[i - 1] / 9;
        const int c1 = path[i - 1] % 9;
        const int r2 = path[i] / 9;
        const int c2 = path[i] % 9;
        if (wall.type == MoveType::HWall && c1 == c2 && r1 != r2) {
            const int row = (std::min)(r1, r2);
            if (wall.row == row && (wall.col == c1 || wall.col == c1 - 1))
                return true;
        } else if (wall.type == MoveType::VWall && r1 == r2 && c1 != c2) {
            const int col = (std::min)(c1, c2);
            if (wall.col == col && (wall.row == r1 || wall.row == r1 - 1))
                return true;
        }
    }
    return false;
}

using WallMask = std::array<std::array<bool, 8>, 8>;

void addWallCandidate(WallMask& horizontal, WallMask& vertical, MoveType type, int row, int col) {
    if (row < 0 || row >= 8 || col < 0 || col >= 8) return;
    (type == MoveType::HWall ? horizontal : vertical)[row][col] = true;
}

void addNearbyWallCandidates(WallMask& horizontal, WallMask& vertical,
                             int row, int col, int radius) {
    for (int r = row - radius; r <= row + radius; ++r) {
        for (int c = col - radius; c <= col + radius; ++c) {
            addWallCandidate(horizontal, vertical, MoveType::HWall, r, c);
            addWallCandidate(horizontal, vertical, MoveType::VWall, r, c);
        }
    }
}

void addPathWallCandidates(WallMask& horizontal, WallMask& vertical, const Path& path) {
    for (std::size_t i = 1; i < path.size(); ++i) {
        const int r1 = path[i - 1] / 9;
        const int c1 = path[i - 1] % 9;
        const int r2 = path[i] / 9;
        const int c2 = path[i] % 9;
        if (c1 == c2 && r1 != r2) {
            const int row = (std::min)(r1, r2);
            addWallCandidate(horizontal, vertical, MoveType::HWall, row, c1);
            addWallCandidate(horizontal, vertical, MoveType::HWall, row, c1 - 1);
        } else if (r1 == r2 && c1 != c2) {
            const int col = (std::min)(c1, c2);
            addWallCandidate(horizontal, vertical, MoveType::VWall, r1, col);
            addWallCandidate(horizontal, vertical, MoveType::VWall, r1 - 1, col);
        }
    }
}

} // namespace

std::uint64_t Zobrist::hash(const GameState& s) {
    const ZobristKeys& keys = zobristKeys();
    std::uint64_t result = 0;
    for (int player = 0; player < 2; ++player) {
        const int row = s.row[player];
        const int col = s.col[player];
        if (row >= 0 && row < 9 && col >= 0 && col < 9) {
            result ^= keys.pawns[player][row * 9 + col];
        } else {
            const auto encodedRow = static_cast<std::uint32_t>(row);
            const auto encodedCol = static_cast<std::uint32_t>(col);
            result ^= mix(0x7061776eULL ^ (static_cast<std::uint64_t>(player) << 48) ^
                          (static_cast<std::uint64_t>(encodedRow) << 16) ^ encodedCol);
        }

        const int walls = s.wallsLeft[player];
        if (walls >= 0 && walls <= 10)
            result ^= keys.wallsLeft[player][walls];
        else
            result ^= mix(0x77616c6cULL ^ (static_cast<std::uint64_t>(player) << 48) ^
                          static_cast<std::uint32_t>(walls));
    }
    for (int row = 0; row < 8; ++row) {
        for (int col = 0; col < 8; ++col) {
            const int index = row * 8 + col;
            if (s.hWalls[row][col]) result ^= keys.horizontalWalls[index];
            if (s.vWalls[row][col]) result ^= keys.verticalWalls[index];
        }
    }
    if (s.turn >= 0 && s.turn < 2)
        result ^= keys.turns[s.turn];
    else
        result ^= mix(0x7475726eULL ^ static_cast<std::uint32_t>(s.turn));
    return result;
}

std::optional<TTEntry> TranspositionTable::probe(std::uint64_t key) const {
    if (entries.empty()) return std::nullopt;
    const TTEntry& entry = entries[key % entries.size()];
    if (entry.depth < 0 || entry.key != key) return std::nullopt;
    return entry;
}

void TranspositionTable::store(const TTEntry& e) {
    if (entries.empty() || e.depth < 0) return;
    TTEntry& entry = entries[e.key % entries.size()];
    const bool sameKey = entry.key == e.key;
    const bool betterSameKey =
        e.depth > entry.depth ||
        (e.depth == entry.depth && e.bound == Bound::Exact && entry.bound != Bound::Exact);
    const bool replaceCollision =
        !sameKey && e.depth >= entry.depth;
    if (entry.depth < 0 || (sameKey ? betterSameKey : replaceCollision))
        entry = e;
}

void MoveOrderer::order(const GameState& s, std::vector<Move>& moves, std::optional<Move> tableMove, int ply) {
    const int safePly = (std::clamp)(ply, 0, 63);
    const Path ownPath = PathFinder::shortestPath(s, s.turn);
    const Path opponentPath = PathFinder::shortestPath(s, 1 - s.turn);

    struct RankedMove {
        Move move;
        long long score;
    };
    std::vector<RankedMove> ranked;
    ranked.reserve(moves.size());

    for (const Move& move : moves) {
        long long score = 0;
        if (validMoveIndex(move)) {
            score += history[static_cast<int>(move.type)][move.row][move.col];
            if (tableMove && move == *tableMove)
                score += 1LL << 60;
            for (int slot = 0; slot < 2; ++slot) {
                if (killerValid[safePly][slot] && move == killers[safePly][slot])
                    score += slot == 0 ? (1LL << 50) : (1LL << 49);
            }
        }

        if (move.type == MoveType::Pawn) {
            const int destination = move.row * 9 + move.col;
            const auto step = std::find(ownPath.begin(), ownPath.end(), destination);
            if (step != ownPath.end()) {
                const bool nextStep = ownPath.size() > 1 && step == ownPath.begin() + 1;
                score += nextStep ? 10000 : 1000;
            }
        } else if (wallBlocksPath(move, opponentPath)) {
            score += 6000;
            if (wallBlocksPath(move, ownPath)) score -= 12000;
        } else if (wallBlocksPath(move, ownPath)) {
            score -= 6000;
        }
        ranked.push_back({move, score});
    }

    std::stable_sort(ranked.begin(), ranked.end(),
                     [](const RankedMove& a, const RankedMove& b) { return a.score > b.score; });
    for (std::size_t i = 0; i < moves.size(); ++i)
        moves[i] = ranked[i].move;
}

void MoveOrderer::recordCutoff(const Move& m, int depth, int ply) {
    if (!validMoveIndex(m)) return;
    const long long bonus = (std::max)(1LL, static_cast<long long>(depth) * depth);
    int& value = history[static_cast<int>(m.type)][m.row][m.col];
    value = static_cast<int>((std::min)(1000000LL, value + bonus));
    if (ply < 0 || ply >= 64) return;
    if (killerValid[ply][0] && killers[ply][0] == m) return;
    if (killerValid[ply][1] && killers[ply][1] == m) {
        std::swap(killers[ply][0], killers[ply][1]);
        std::swap(killerValid[ply][0], killerValid[ply][1]);
        return;
    }
    killers[ply][1] = killers[ply][0];
    killerValid[ply][1] = killerValid[ply][0];
    killers[ply][0] = m;
    killerValid[ply][0] = true;
}

std::vector<Move> CandidateWalls::generate(const GameState& s) {
    std::vector<Move> out;
    if (s.winner() >= 0 || s.wallsLeft[s.turn] <= 0) return out;

    WallMask horizontal{};
    WallMask vertical{};
    Path paths[2];
    for (int player = 0; player < 2; ++player) {
        paths[player] = PathFinder::shortestPath(s, player);
        if (paths[player].empty()) return out;
        addPathWallCandidates(horizontal, vertical, paths[player]);
        addNearbyWallCandidates(horizontal, vertical, s.row[player], s.col[player], 1);
    }

    for (int row = 0; row < 8; ++row) {
        for (int col = 0; col < 8; ++col) {
            if (s.hWalls[row][col] || s.vWalls[row][col])
                addNearbyWallCandidates(horizontal, vertical, row, col, 1);
        }
    }

    for (int row = 0; row < 8; ++row) {
        for (int col = 0; col < 8; ++col) {
            const Move h{MoveType::HWall, row, col};
            const Move v{MoveType::VWall, row, col};
            if (horizontal[row][col] && Rules::isLegal(s, h)) out.push_back(h);
            if (vertical[row][col] && Rules::isLegal(s, v)) out.push_back(v);
        }
    }
    return out;
}

#include "Rules.h"
#include <array>
#include <queue>
#include <algorithm>
using namespace std;
namespace {
    bool inside(int r, int c) { return r >= 0 && r < 9 && c >= 0 && c < 9; }

    // A wall can block the edge between two neighboring squares.
    bool open(const GameState& s, int r, int c, int nr, int nc) {

    if (!inside(nr, nc)) return false;

    if(nr==r-1){
            return !((c<8&&s.hWalls[nr][c])||(c>0&&s.hWalls[nr][c-1]));
        }
    if(nr==r+1){
            return !((c<8&&s.hWalls[r][c])||(c>0&&s.hWalls[r][c-1]));
        }
    if(nc==c-1){
            return !((r<8&&s.vWalls[r][nc])||(r>0&&s.vWalls[r-1][nc]));
        }
    if(nc==c+1){
            return !((r<8&&s.vWalls[r][c])||(r>0&&s.vWalls[r-1][c]));
        }

    return false;
    }

    // Check whether a cached route still reaches the goal without crossing a wall.
    bool intact(const GameState& s, const Path& p, int who) {

    if(p.empty()||p.front()!=s.row[who]*9+s.col[who]||p.back()/9!=GameState::goalRow(who)) return false;
    for(size_t i=1;i<p.size();++i)if(!open(s,p[i-1]/9,p[i-1]%9,p[i]/9,p[i]%9)) return false;

    return true;
    }
    // Reject crossing walls and walls that share half their length.
    bool fits(const GameState& s, MoveType t, int r, int c) {

    if(s.hWalls[r][c]||s.vWalls[r][c])return false;

    if(t==MoveType::HWall){
        return !(c>0&&s.hWalls[r][c-1])&&!(c<7&&s.hWalls[r][c+1]);
    }

    return !(r>0&&s.vWalls[r-1][c])&&!(r<7&&s.vWalls[r+1][c]);
    }
}

vector<Move> Rules::pawnMoves(const GameState& s) {
    if (s.winner() != -1) return {};
    vector<Move> out;
    constexpr int dirs[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
    int p = s.turn, r = s.row[p], c = s.col[p];
    for (const auto& d : dirs) {
        int nr = r + d[0], nc = c + d[1];
        if (!open(s, r, c, nr, nc)) continue;

        if (nr != s.row[1 - p] || nc != s.col[1 - p]) {
            out.push_back({MoveType::Pawn, nr, nc});
            continue;
        }

        // The opponent is adjacent: jump straight, or go around if blocked.
        int jr = nr + d[0], jc = nc + d[1];
        if (open(s, nr, nc, jr, jc)) {
            out.push_back({MoveType::Pawn, jr, jc});
            continue;
        }
        for (const auto& side : dirs) if (side[0] * d[0] + side[1] * d[1] == 0) {
            int sr = nr + side[0], sc = nc + side[1];
            if (open(s, nr, nc, sr, sc)) out.push_back({MoveType::Pawn, sr, sc});
        }
    }
    return out;
}

vector<Move> Rules::wallMoves(const GameState& s) {
    vector<Move> out;
    if (s.winner() != -1 || s.wallsLeft[s.turn] <= 0) return out;

    // Compute missing paths once so every candidate can reuse them.
    for (int player = 0; player < 2; ++player)
        if (PathFinder::shortestPath(s, player).empty()) return out;
    for (int r = 0; r < 8; ++r) for (int c = 0; c < 8; ++c)
        for (MoveType t : {MoveType::HWall, MoveType::VWall}) {
        if (!fits(s, t, r, c)) continue;
        GameState next = s;
        (t == MoveType::HWall ? next.hWalls : next.vWalls)[r][c] = true;

        // A wall is legal only if both pawns retain a path to their goals.
        bool valid = true;
        for (int p = 0; p < 2; ++p) {
            if (!intact(next, next.paths[p], p) && PathFinder::shortestPath(next, p).empty()) {
                valid = false;
                break;
            }
        }
        if (valid) out.push_back({t, r, c});
    }
    return out;
}

vector<Move> Rules::legalMoves(const GameState& s) {
    auto moves = pawnMoves(s);
    for (const Move& m : wallMoves(s)) moves.push_back(m);
    return moves;
}

bool Rules::isLegal(const GameState& s, const Move& m) {
    if (s.winner() != -1) return false;
    if (m.type == MoveType::Pawn) {
        auto all = pawnMoves(s);
        return std::find(all.begin(), all.end(), m) != all.end();
    }
    if (m.type != MoveType::HWall && m.type != MoveType::VWall) return false;
    if (m.row < 0 || m.row >= 8 || m.col < 0 || m.col >= 8 ||
        s.wallsLeft[s.turn] <= 0 || !fits(s, m.type, m.row, m.col)) return false;

    GameState next = s;
    (m.type == MoveType::HWall ? next.hWalls : next.vWalls)[m.row][m.col] = true;
    return !PathFinder::shortestPath(next, 0).empty() &&
           !PathFinder::shortestPath(next, 1).empty();
}

Path PathFinder::shortestPath(const GameState& s, int player) {
    if (player < 0 || player > 1 || !inside(s.row[player], s.col[player])) return {};
    Path& cache = s.paths[player];
    if (intact(s, cache, player)) return cache;

    int start = s.row[player] * 9 + s.col[player];
    if (cache.size() > 1 && cache[1] == start) {
        cache.erase(cache.begin());
        if (intact(s, cache, player)) return cache;
    }

    // BFS visits positions in increasing distance from the starting square.
    array<int, 81> parent;
    parent.fill(-1);
    queue<int> q;
    q.push(start);
    parent[start] = start;
    constexpr int dirs[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
    while (!q.empty()) {
        int cell = q.front();
        q.pop();
        int r = cell / 9, c = cell % 9;
        if (r == GameState::goalRow(player)) {
            Path result;
            for (int at = cell; at != start; at = parent[at]) result.push_back(at);
            result.push_back(start);
            std::reverse(result.begin(), result.end());
            cache = result;
            return cache;
        }
        for (const auto& d : dirs) {
            int nr = r + d[0], nc = c + d[1];
            if (!open(s, r, c, nr, nc)) continue;
            int next = nr * 9 + nc;
            if (parent[next] == -1) {
                parent[next] = cell;
                q.push(next);
            }
        }
    }
    cache.clear();
    return {};
}

int PathFinder::distance(const GameState& s, int player) {
    Path p = shortestPath(s, player);
    return p.empty() ? -1 : static_cast<int>(p.size()) - 1;
}

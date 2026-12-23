#pragma once
// Legacy pawn-move approximation; active game rules are implemented in Rules.cpp.
#include "GameState.h"
#include <cstdlib>

inline std::vector<Move> stubPawnMoves(const GameState& s) {
    std::vector<Move> out;
    const int p = s.turn, d[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
    for (auto& x : d) {
        int r = s.row[p] + x[0], c = s.col[p] + x[1];
        if (r >= 0 && r < 9 && c >= 0 && c < 9 && !(r == s.row[1 - p] && c == s.col[1 - p]))
            out.push_back({MoveType::Pawn, r, c});
    }
    return out;
}

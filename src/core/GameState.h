#pragma once
// Board state and move undo data. Row 0 is the top.
#include <array>
#include <vector>

enum class MoveType { Pawn, HWall, VWall };
struct Move {   // Pawn: destination. Wall: top-left square, 0..7.
    MoveType type = MoveType::Pawn;
    int row = 0, col = 0;
    bool operator==(const Move& o) const { return type == o.type && row == o.row && col == o.col; }
};
using Path = std::vector<int>;   // cells as row*9+col, pawn first

struct Undo { Move move; int oldRow, oldCol; std::array<Path, 2> paths; };

struct GameState {
    int row[2] = {8, 0}, col[2] = {4, 4}, wallsLeft[2] = {10, 10}, turn = 0;
    bool hWalls[8][8] = {}, vWalls[8][8] = {};
    mutable std::array<Path, 2> paths;   // lazy path cache, owned by PathFinder

    static int goalRow(int p) { return p == 0 ? 0 : 8; }
    int winner() const { return row[0] == 0 ? 0 : row[1] == 8 ? 1 : -1; }

    Undo apply(const Move& m) {   // m must be legal
        Undo u{m, row[turn], col[turn], paths};
        if (m.type == MoveType::Pawn) { row[turn] = m.row; col[turn] = m.col; }
        else { (m.type == MoveType::HWall ? hWalls : vWalls)[m.row][m.col] = true; --wallsLeft[turn]; }
        turn = 1 - turn;
        return u;
    }
    void undo(const Undo& u) {
        turn = 1 - turn;
        const Move& m = u.move;
        if (m.type == MoveType::Pawn) { row[turn] = u.oldRow; col[turn] = u.oldCol; }
        else { (m.type == MoveType::HWall ? hWalls : vWalls)[m.row][m.col] = false; ++wallsLeft[turn]; }
        paths = u.paths;
    }
};

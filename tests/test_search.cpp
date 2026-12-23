// Search and hard-AI regression tests.
#include "ai/AI.h"
#include "rules/Rules.h"
#include <cassert>
#include <chrono>
#include <iostream>
#include <vector>

namespace {

Clock::time_point afterMs(int ms) {
    return Clock::now() + std::chrono::milliseconds(ms);
}

void testImmediateWin() {
    // Player 0 one step from row 0 (1-ply win beats any 3-ply win).
    GameState s0;
    s0.row[0] = 1;
    s0.col[0] = 4;
    s0.row[1] = 2;
    s0.col[1] = 0;
    s0.turn = 0;

    MinimaxPlayer mm;
    mm.depth = 3;
    Move m0 = mm.chooseMove(s0, {}, afterMs(2000));
    assert(Rules::isLegal(s0, m0));
    assert(m0 == (Move{MoveType::Pawn, 0, 4}));

    HardPlayer hp;
    hp.maxDepth = 6;
    Move h0 = hp.chooseMove(s0, {}, afterMs(2000));
    assert(Rules::isLegal(s0, h0));
    assert(h0 == (Move{MoveType::Pawn, 0, 4}));
    assert(hp.stats.depth == 1); // early stop on forced win

    // Same check with useTable = false
    HardPlayer hpNoTable;
    hpNoTable.useTable = false;
    hpNoTable.maxDepth = 6;
    Move h0nt = hpNoTable.chooseMove(s0, {}, afterMs(2000));
    assert(Rules::isLegal(s0, h0nt));
    assert(h0nt == (Move{MoveType::Pawn, 0, 4}));
    assert(hpNoTable.stats.depth == 1);

    // Player 1 one step from row 8
    GameState s1;
    s1.row[0] = 5;
    s1.col[0] = 0;
    s1.row[1] = 7;
    s1.col[1] = 4;
    s1.turn = 1;

    Move m1 = mm.chooseMove(s1, {}, afterMs(2000));
    assert(Rules::isLegal(s1, m1));
    assert(m1 == (Move{MoveType::Pawn, 8, 4}));

    Move h1 = hp.chooseMove(s1, {}, afterMs(2000));
    assert(Rules::isLegal(s1, h1));
    assert(h1 == (Move{MoveType::Pawn, 8, 4}));
    assert(hp.stats.depth == 1);
}

void testForcedThreePlyWin() {
    // Player 0 at (2, 4) can win in 3 plies only by stepping to (1, 4).
    GameState s;
    s.row[0] = 2;
    s.col[0] = 4;
    s.row[1] = 0;
    s.col[1] = 0;
    s.turn = 0;

    MinimaxPlayer mm;
    mm.depth = 3;
    Move m = mm.chooseMove(s, {}, afterMs(2000));
    assert(Rules::isLegal(s, m));
    assert(m == (Move{MoveType::Pawn, 1, 4}));

    HardPlayer hp;
    hp.maxDepth = 6;
    Move h = hp.chooseMove(s, {}, afterMs(2000));
    assert(Rules::isLegal(s, h));
    assert(h == (Move{MoveType::Pawn, 1, 4}));
    assert(hp.stats.depth == 3); // stops as soon as forced 3-ply win is found

    HardPlayer hpNoTable;
    hpNoTable.useTable = false;
    hpNoTable.maxDepth = 6;
    Move hnt = hpNoTable.chooseMove(s, {}, afterMs(2000));
    assert(Rules::isLegal(s, hnt));
    assert(hnt == (Move{MoveType::Pawn, 1, 4}));
    assert(hpNoTable.stats.depth == 3);
}

void testEdgeCasesAndStatsReset() {
    // Already-won state
    GameState won;
    won.row[0] = 0;
    won.col[0] = 4;
    assert(won.winner() == 0);

    MinimaxPlayer mm;
    mm.depth = 2;
    Move mw = mm.chooseMove(won, {}, afterMs(1000));
    assert(mw == (Move{}));
    assert(mm.stats.nodes == 0);

    HardPlayer hp;
    hp.maxDepth = 4;
    Move hw = hp.chooseMove(won, {}, afterMs(1000));
    assert(hw == (Move{}));
    assert(hp.stats.nodes == 0);

    // Minimax depth = 0
    GameState start;
    mm.depth = 0;
    Move m0 = mm.chooseMove(start, {}, afterMs(1000));
    assert(Rules::isLegal(start, m0));
    assert(mm.stats.depth == 0);
    assert(mm.stats.nodes == 1);

    // Stats reset across consecutive calls
    mm.depth = 2;
    mm.chooseMove(start, {}, afterMs(1000));
    long long firstNodes = mm.stats.nodes;
    mm.chooseMove(start, {}, afterMs(1000));
    assert(mm.stats.nodes == firstNodes);

    // HardPlayer maxDepth = 0 and maxDepth = 1
    hp.maxDepth = 0;
    Move h0 = hp.chooseMove(start, {}, afterMs(1000));
    assert(Rules::isLegal(start, h0));
    assert(hp.stats.depth == 1);

    hp.maxDepth = 1;
    Move h1 = hp.chooseMove(start, {}, afterMs(1000));
    assert(Rules::isLegal(start, h1));
    assert(hp.stats.depth == 1);

    const auto deepDeadlineStart = Clock::now();
    hp.chooseMove(start, {}, Clock::now() + std::chrono::seconds(60));
    assert(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - deepDeadlineStart).count() < 500);

    // Opponent occupying cell directly in front of goal row
    GameState blocked;
    blocked.row[0] = 1;
    blocked.col[0] = 4;
    blocked.row[1] = 0;
    blocked.col[1] = 4;
    blocked.turn = 0;
    blocked.hWalls[3][3] = true;
    blocked.vWalls[2][2] = true;

    mm.depth = 2;
    Move mb = mm.chooseMove(blocked, {}, afterMs(1000));
    assert(Rules::isLegal(blocked, mb));
    assert(!(mb == (Move{MoveType::Pawn, 0, 4})));

    hp.maxDepth = 3;
    Move hb = hp.chooseMove(blocked, {}, afterMs(1000));
    assert(Rules::isLegal(blocked, hb));
    assert(!(hb == (Move{MoveType::Pawn, 0, 4})));
}

void testStatsAndDepth() {
    GameState s;

    MinimaxPlayer mm1, mm2, mm3;
    mm1.depth = 1;
    mm2.depth = 2;
    mm3.depth = 3;

    Move m1 = mm1.chooseMove(s, {}, afterMs(2000));
    Move m2 = mm2.chooseMove(s, {}, afterMs(2000));
    Move m3 = mm3.chooseMove(s, {}, afterMs(2000));

    assert(Rules::isLegal(s, m1));
    assert(Rules::isLegal(s, m2));
    assert(Rules::isLegal(s, m3));
    assert(mm1.stats.depth == 1);
    assert(mm2.stats.depth == 2);
    assert(mm3.stats.depth == 3);
    assert(mm1.stats.nodes > 0);
    assert(mm2.stats.nodes > mm1.stats.nodes);
    assert(mm3.stats.nodes > mm2.stats.nodes);

    HardPlayer hp;
    hp.maxDepth = 3;
    Move h = hp.chooseMove(s, {}, afterMs(2000));
    assert(Rules::isLegal(s, h));
    assert(hp.stats.depth == 3);
    assert(hp.stats.nodes > 0);

    HardPlayer hpNoOpts;
    hpNoOpts.useTable = false;
    hpNoOpts.useCandidateWalls = false;
    hpNoOpts.maxDepth = 2;
    Move h2 = hpNoOpts.chooseMove(s, {}, afterMs(2000));
    assert(Rules::isLegal(s, h2));
    assert(hpNoOpts.stats.depth == 2);
    assert(hpNoOpts.stats.nodes > 0);
}

void testDeadlineAndHistory() {
    GameState s;
    std::vector<GameState> history;
    history.push_back(s);

    HardPlayer hp;
    hp.maxDepth = 64;

    // Expired deadline still returns a legal move immediately.
    Move expired = hp.chooseMove(s, history, Clock::now() - std::chrono::milliseconds(10));
    assert(Rules::isLegal(s, expired));

    // Short deadline returns a legal move promptly without hanging.
    auto start = Clock::now();
    Move timed = hp.chooseMove(s, history, afterMs(40));
    auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count();
    assert(Rules::isLegal(s, timed));
    assert(elapsedMs < 500);
}

void testFactory() {
    GameState s;
    auto med = makePlayer(Level::Medium);
    auto hard = makePlayer(Level::Hard);
    assert(med != nullptr);
    assert(hard != nullptr);

    Move mMed = med->chooseMove(s, {}, afterMs(1000));
    Move mHard = hard->chooseMove(s, {}, afterMs(1000));
    assert(Rules::isLegal(s, mMed));
    assert(Rules::isLegal(s, mHard));
}

} // namespace

int main() {
    testImmediateWin();
    testForcedThreePlyWin();
    testEdgeCasesAndStatsReset();
    testStatsAndDepth();
    testDeadlineAndHistory();
    testFactory();
    std::cout << "All search tests passed.\n";
    return 0;
}

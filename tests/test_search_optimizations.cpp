// Keep these checks active in the project's default Release build.
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "ai/AI.h"
#include "rules/Rules.h"
#include <algorithm>
#include <cassert>
#include <vector>

namespace {

void testZobristHash() {
    GameState state;
    const std::uint64_t original = Zobrist::hash(state);
    assert(Zobrist::hash(state) == original);

    GameState changed = state;
    changed.row[0] = 7;
    assert(Zobrist::hash(changed) != original);
    changed = state;
    changed.turn = 1;
    assert(Zobrist::hash(changed) != original);
    changed = state;
    --changed.wallsLeft[0];
    assert(Zobrist::hash(changed) != original);
    changed = state;
    changed.hWalls[3][4] = true;
    assert(Zobrist::hash(changed) != original);
    changed = state;
    changed.vWalls[3][4] = true;
    assert(Zobrist::hash(changed) != original);

    changed = state;
    changed.paths[0] = {72, 63, 54};
    assert(Zobrist::hash(changed) == original);
}

void testTranspositionTable() {
    TranspositionTable table;
    const Move firstMove{MoveType::Pawn, 7, 4};
    const Move secondMove{MoveType::HWall, 2, 3};
    constexpr std::uint64_t tableSize = 1U << 20;
    constexpr std::uint64_t firstKey = 17;
    constexpr std::uint64_t collidingKey = firstKey + tableSize;

    assert(!table.probe(firstKey));
    table.store({firstKey, 4, 120, Bound::Exact, firstMove});
    auto entry = table.probe(firstKey);
    assert(entry && entry->depth == 4 && entry->score == 120);
    assert(entry->best == firstMove && entry->bound == Bound::Exact);

    table.store({firstKey, 3, 40, Bound::Lower, secondMove});
    entry = table.probe(firstKey);
    assert(entry && entry->depth == 4 && entry->score == 120);

    table.store({collidingKey, 3, -20, Bound::Upper, secondMove});
    assert(table.probe(firstKey));
    assert(!table.probe(collidingKey));

    table.store({collidingKey, 5, -80, Bound::Exact, secondMove});
    assert(!table.probe(firstKey));
    entry = table.probe(collidingKey);
    assert(entry && entry->depth == 5 && entry->score == -80);
    assert(entry->best == secondMove);
}

void testMoveOrdering() {
    GameState state;
    const Move first{MoveType::HWall, 0, 0};
    const Move second{MoveType::VWall, 7, 7};
    assert(Rules::isLegal(state, first));
    assert(Rules::isLegal(state, second));

    MoveOrderer orderer;
    std::vector<Move> moves{first, second};
    orderer.order(state, moves, std::nullopt, 0);
    assert(moves.size() == 2);
    assert(moves[0] == first && moves[1] == second);

    orderer.recordCutoff(second, 4, 0);
    orderer.order(state, moves, std::nullopt, 0);
    assert(moves.front() == second);

    orderer.order(state, moves, first, 0);
    assert(moves.front() == first);
}

void testCandidateWalls() {
    GameState state;
    const auto allWalls = Rules::wallMoves(state);
    const auto candidates = CandidateWalls::generate(state);
    assert(!candidates.empty());
    assert(candidates.size() < allWalls.size());
    assert(std::find(candidates.begin(), candidates.end(), Move{MoveType::HWall, 0, 4}) != candidates.end());
    assert(std::find(candidates.begin(), candidates.end(), Move{MoveType::HWall, 7, 4}) != candidates.end());

    for (std::size_t i = 0; i < candidates.size(); ++i) {
        assert(candidates[i].type == MoveType::HWall || candidates[i].type == MoveType::VWall);
        assert(Rules::isLegal(state, candidates[i]));
        assert(std::find(candidates.begin(), candidates.begin() + i, candidates[i]) ==
               candidates.begin() + i);
    }

    state.wallsLeft[state.turn] = 0;
    assert(CandidateWalls::generate(state).empty());
}

} // namespace

int main() {
    testZobristHash();
    testTranspositionTable();
    testMoveOrdering();
    testCandidateWalls();
    return 0;
}

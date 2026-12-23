#undef NDEBUG 
#include "ai/AI.h"
#include "rules/Rules.h"
#include <cassert>

int main() {
    const std::vector<GameState> none;
    const auto deadline = Clock::now() + std::chrono::seconds(1);

    GameState start;
    assert(Evaluator::evaluate(start, 0) == -Evaluator::evaluate(start, 1));

    GameState won;
    won.row[0] = 0;
    assert(Evaluator::evaluate(won, 0) == Evaluator::WIN);
    assert(Evaluator::evaluate(won, 1) == -Evaluator::WIN);

    RandomPlayer random;
    random.rng.seed(1);
    for (int i = 0; i < 100; ++i)
        assert(Rules::isLegal(start, random.chooseMove(start, none, deadline)));

    GreedyPlayer greedy;
    GameState s;
    const int before = PathFinder::distance(s, 0);
    s.apply(greedy.chooseMove(s, none, deadline));
    assert(PathFinder::distance(s, 0) < before);

    GameState nearGoal;
    nearGoal.row[0] = 1;
    nearGoal.col[0] = 0;
    nearGoal.apply(greedy.chooseMove(nearGoal, none, deadline));
    assert(nearGoal.winner() == 0);
}

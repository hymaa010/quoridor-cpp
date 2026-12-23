#include "ai/AI.h"
#include "rules/Rules.h"
#include <algorithm>
#include <cstdlib>
#include <future>
#include <iostream>

namespace {
constexpr int TURN_CAP = 200;
constexpr int OPENING_PLIES = 4; // random moves before the AIs take over (2 each)
const char* NAMES[] = {"random", "easy", "medium", "hard"};

struct GameResult {
    int winner = -1;
    int turns = 0;
    int illegal = 0;
};

template <typename Work>
void parallelFor(int count, int workers, Work work) {
    const int workerCount = (std::min)(count, (std::max)(1, workers));
    std::vector<std::future<void>> tasks;
    tasks.reserve(workerCount);
    for (int worker = 0; worker < workerCount; ++worker) {
        tasks.push_back(std::async(std::launch::async, [&, worker] {
            for (int index = worker; index < count; index += workerCount)
                work(index);
        }));
    }
    for (auto& task : tasks) task.get();
}

void playOpening(GameState& s, std::vector<GameState>& history, unsigned seed) {
    std::mt19937 rng(seed);
    for (int i = 0; i < OPENING_PLIES && s.winner() < 0; ++i) {
        const auto moves = Rules::legalMoves(s);
        history.push_back(s);
        s.apply(moves[rng() % moves.size()]);
    }
}
GameResult play(Player& p0, Player& p1, std::chrono::milliseconds budget, unsigned opening) {
    GameState s;
    std::vector<GameState> history;
    playOpening(s, history, opening);
    int turns = 0;
    for (; turns < TURN_CAP && s.winner() < 0; ++turns) {
        Player& p = s.turn == 0 ? p0 : p1;
        const Move m = p.chooseMove(s, history, Clock::now() + budget);
        if (!Rules::isLegal(s, m)) return {1 - s.turn, turns, 1};
        history.push_back(s);
        s.apply(m);
    }
    return {s.winner(), turns, 0};
}

std::unique_ptr<Player> make(int level, unsigned seed) {
    auto p = makePlayer(static_cast<Level>(level));
    if (auto* r = dynamic_cast<RandomPlayer*>(p.get())) r->rng.seed(seed);
    return p;
}

std::vector<GameState> samplePositions(int n) {
    std::vector<GameState> out;
    std::mt19937 rng(7);
    while (static_cast<int>(out.size()) < n) {
        GameState s;
        const int plies = 4 + static_cast<int>(rng() % 12);
        for (int i = 0; i < plies && s.winner() < 0; ++i) {
            const auto moves = Rules::legalMoves(s);
            s.apply(moves[rng() % moves.size()]);
        }
        if (s.winner() < 0) out.push_back(s);
    }
    return out;
}
}
int main(int argc, char** argv) {
    const int games = (std::max)(0, argc > 1 ? std::atoi(argv[1]) : 50);
    const std::chrono::milliseconds budget((std::max)(0, argc > 2 ? std::atoi(argv[2]) : 200));
    const int workers = (std::max)(1, argc > 3 ? std::atoi(argv[3]) : 8);

    std::cout << "level_a,level_b,games,wins_a,wins_b,draws,avg_turns,illegal\n";
    for (int a = 0; a < 4; ++a)
        for (int b = a + 1; b < 4; ++b) {
            int winsA = 0, winsB = 0, draws = 0, illegal = 0;
            long long total = 0;
            std::vector<GameResult> results(games);
            parallelFor(games, workers, [&](int g) {
                auto pa = make(a, 2 * g), pb = make(b, 2 * g + 1);
                const int sideA = g % 2;
                const unsigned opening = g / 2;
                results[g] = sideA == 0 ? play(*pa, *pb, budget, opening)
                                        : play(*pb, *pa, budget, opening);
            });
            for (int g = 0; g < games; ++g) {
                const int sideA = g % 2;
                const GameResult& result = results[g];
                total += result.turns;
                illegal += result.illegal;
                if (result.winner < 0) ++draws;
                else if (result.winner == sideA) ++winsA;
                else ++winsB;
            }
            std::cout << NAMES[a] << ',' << NAMES[b] << ',' << games << ',' << winsA << ',' << winsB << ','
                      << draws << ',' << (games ? double(total) / games : 0) << ',' << illegal << '\n' << std::flush;
        }

    const auto positions = samplePositions(20);
    const std::vector<GameState> none;
    const auto far = [] { return Clock::now() + std::chrono::seconds(60); };

    std::cout << "\nposition,minimax_nodes,alphabeta_nodes,table_nodes\n";
    struct PositionMetrics {
        long long minimaxNodes = 0;
        long long alphaBetaNodes = 0;
        long long tableNodes = 0;
        int hardDepth = 0;
    };
    std::vector<PositionMetrics> metrics(positions.size());
    parallelFor(static_cast<int>(positions.size()), workers, [&](int index) {
        const GameState& position = positions[index];
        MinimaxPlayer mm;
        mm.chooseMove(position, none, far());
        PositionMetrics result;
        result.minimaxNodes = mm.stats.nodes;
        for (int t = 0; t < 2; ++t) {
            HardPlayer h;
            h.useTable = t == 1;
            h.useCandidateWalls = false;
            h.maxDepth = mm.depth;
            h.chooseMove(position, none, far());
            if (t == 0) result.alphaBetaNodes = h.stats.nodes;
            else result.tableNodes = h.stats.nodes;
        }
        HardPlayer h;
        h.chooseMove(position, none, Clock::now() + budget);
        result.hardDepth = h.stats.depth;
        metrics[index] = result;
    });

    int totalDepth = 0;
    for (std::size_t i = 0; i < metrics.size(); ++i) {
        const PositionMetrics& result = metrics[i];
        totalDepth += result.hardDepth;
        std::cout << i << ',' << result.minimaxNodes << ',' << result.alphaBetaNodes << ','
                  << result.tableNodes << '\n';
    }
    std::cout << "\nms_per_move,avg_hard_depth\n" << budget.count() << ','
              << (metrics.empty() ? 0.0 : static_cast<double>(totalDepth) / metrics.size()) << '\n';
}

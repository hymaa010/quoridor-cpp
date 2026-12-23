#include "ai/AI.h"
#include "rules/Rules.h"
#include <cstdlib>
#include <iostream>
namespace {
constexpr int TURN_CAP = 200;
constexpr int OPENING_PLIES = 4; // random moves before the AIs take over (2 each)
const char* NAMES[] = {"random", "easy", "medium", "hard"};

void playOpening(GameState& s, std::vector<GameState>& history, unsigned seed) {
    std::mt19937 rng(seed);
    for (int i = 0; i < OPENING_PLIES && s.winner() < 0; ++i) {
        const auto moves = Rules::legalMoves(s);
        history.push_back(s);
        s.apply(moves[rng() % moves.size()]);
    }
}
int play(Player& p0, Player& p1, std::chrono::milliseconds budget, unsigned opening, int& turns, int& illegal) {
    GameState s;
    std::vector<GameState> history;
    playOpening(s, history, opening);
    for (turns = 0; turns < TURN_CAP && s.winner() < 0; ++turns) {
        Player& p = s.turn == 0 ? p0 : p1;
        const Move m = p.chooseMove(s, history, Clock::now() + budget);
        if (!Rules::isLegal(s, m)) { ++illegal; return 1 - s.turn; }
        history.push_back(s);
        s.apply(m);
    }
    return s.winner();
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
    const int games = argc > 1 ? std::atoi(argv[1]) : 50;
    const std::chrono::milliseconds budget(argc > 2 ? std::atoi(argv[2]) : 200);

    std::cout << "level_a,level_b,games,wins_a,wins_b,draws,avg_turns,illegal\n";
    for (int a = 0; a < 4; ++a)
        for (int b = a + 1; b < 4; ++b) {
            int winsA = 0, winsB = 0, draws = 0, illegal = 0;
            long long total = 0;
            for (int g = 0; g < games; ++g) {
                auto pa = make(a, 2 * g), pb = make(b, 2 * g + 1);
                const int sideA = g % 2; 
                const unsigned opening = g / 2; 
                int turns = 0;
                const int w = sideA == 0 ? play(*pa, *pb, budget, opening, turns, illegal)
                                         : play(*pb, *pa, budget, opening, turns, illegal);
                total += turns;
                if (w < 0) ++draws; else if (w == sideA) ++winsA; else ++winsB;
            }
            std::cout << NAMES[a] << ',' << NAMES[b] << ',' << games << ',' << winsA << ',' << winsB << ','
                      << draws << ',' << (games ? double(total) / games : 0) << ',' << illegal << '\n' << std::flush;
        }

    const auto positions = samplePositions(20);
    const std::vector<GameState> none;
    const auto far = [] { return Clock::now() + std::chrono::seconds(60); };

    std::cout << "\nposition,minimax_nodes,alphabeta_nodes,table_nodes\n";
    for (std::size_t i = 0; i < positions.size(); ++i) {
        MinimaxPlayer mm;
        mm.chooseMove(positions[i], none, far());
        long long nodes[2];
        for (int t = 0; t < 2; ++t) {
            HardPlayer h;
            h.useTable = t == 1;
            h.useCandidateWalls = false; 
            h.maxDepth = mm.depth;
            h.chooseMove(positions[i], none, far());
            nodes[t] = h.stats.nodes;
        }
        std::cout << i << ',' << mm.stats.nodes << ',' << nodes[0] << ',' << nodes[1] << '\n' << std::flush;
    }

    double depth = 0;
    for (const auto& s : positions) {
        HardPlayer h;
        h.chooseMove(s, none, Clock::now() + budget);
        depth += h.stats.depth;
    }
    std::cout << "\nms_per_move,avg_hard_depth\n" << budget.count() << ',' << depth / positions.size() << '\n';
}

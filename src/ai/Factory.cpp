#include "AI.h"

std::unique_ptr<Player> makePlayer(Level l) {
    switch (l) {
        case Level::Random: return std::make_unique<RandomPlayer>();
        case Level::Easy: return std::make_unique<GreedyPlayer>();
        case Level::Medium: return std::make_unique<MinimaxPlayer>();
        default: return std::make_unique<HardPlayer>();
    }
}

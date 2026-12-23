# Quoridor

A C++17 implementation of Quoridor with a Qt 6 desktop interface, search-based AI opponents, and a command-line experiment runner.

## Project structure

| Path | Purpose |
| --- | --- |
| `src/core/GameState.h` | Board state, moves, and reversible move application |
| `src/rules/Rules.h`, `src/rules/Rules.cpp` | Move legality, pawn movement, wall placement, and shortest-path search |
| `src/ai/AI.h`, `src/ai/Factory.cpp` | AI interfaces, search data types, and player construction |
| `src/ai/Easy.cpp` | Random and greedy players, mobility, and position evaluation |
| `src/ai/Search.cpp` | Minimax and iterative-deepening alpha-beta search |
| `src/ai/Speedup.cpp` | Zobrist hashing, transposition-table support, move ordering, and candidate-wall generation |
| `src/gui/` | Qt board rendering, game controls, and background AI execution |
| `src/experiments/main.cpp` | AI match simulations and search benchmarks |
| `tests/` | CTest targets covering game rules, AI strategies, search, and search optimizations |

Hard search uses a transposition table, path-aware/killer/history move ordering, and a selective set of legal wall candidates. Set `HardPlayer::useTable` or `HardPlayer::useCandidateWalls` to `false` to disable the corresponding optimization.

## Requirements

- CMake 3.16 or later
- A C++17 compiler
- Qt 6 Widgets

## Build and test

```bash
cmake -S . -B build
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

If CMake cannot locate Qt 6, provide its installation prefix with `-DCMAKE_PREFIX_PATH=<Qt-prefix>`.

## Run

Launch the desktop application with `./build/quoridor` on Linux or `build/Release/quoridor.exe` on Windows. Run the experiment suite with:

```bash
./build/experiments [games-per-pairing] [move-budget-ms] [worker-count]
```

Defaults are `50` games per matchup, a `200` ms move budget, and `8` workers. For example, `./build/experiments 50 200 8` runs the full matchup set and search benchmarks with eight workers. Results are printed in CSV format; worker count bounds parallel game and position workloads.

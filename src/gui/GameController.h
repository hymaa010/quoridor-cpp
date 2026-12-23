#pragma once
// Coordinates turns and background AI requests.
#include "ai/AI.h"
#include <QObject>
#include <QThread>
#include <optional>

class GameController : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;
    ~GameController() override;
    const GameState& state() const { return current; }
    bool aiThinking() const { return ai && current.turn == 1 && current.winner() < 0; }
    void newGame(std::optional<Level> level);   // nullopt = human vs human
    bool humanMove(const Move& m);              // false if not allowed
signals:
    void changed();
private:
    void play(const Move& m);
    void startAi();
    GameState current;
    std::vector<GameState> history;
    std::shared_ptr<Player> ai;
    int game = 0;
};

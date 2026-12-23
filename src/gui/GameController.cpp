#include "GameController.h"
#include "rules/Rules.h"

GameController::~GameController() {
    for (QThread* t : findChildren<QThread*>()) t->wait();
}
void GameController::newGame(std::optional<Level> level) {
    ++game;
    current = GameState{};
    history.clear();
    ai = level ? std::shared_ptr<Player>(makePlayer(*level)) : nullptr;
    emit changed();
}
bool GameController::humanMove(const Move& m) {
    if (aiThinking() || current.winner() >= 0 || !Rules::isLegal(current, m)) return false;
    play(m);
    return true;
}
void GameController::play(const Move& m) {
    history.push_back(current);
    current.apply(m);
    emit changed();
    if (aiThinking()) startAi();
}
void GameController::startAi() {
    auto result = std::make_shared<Move>();
    auto deadline = Clock::now() + std::chrono::milliseconds(1800);
    QThread* t = QThread::create([result, deadline, player = ai, s = current, past = history] {
        *result = player->chooseMove(s, past, deadline);
    });
    t->setParent(this);
    connect(t, &QThread::finished, this, [this, t, result, id = game] {
        t->deleteLater();
        if (id != game) return;   // game was reset
        Move m = *result;
        if (!Rules::isLegal(current, m)) m = Rules::legalMoves(current).front();   // safety net
        play(m);
    });
    t->start();
}

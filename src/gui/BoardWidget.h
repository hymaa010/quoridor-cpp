#pragma once
// MEMBER 2
#include "GameController.h"
#include <QWidget>
#include <optional>
#include <vector>

class BoardWidget : public QWidget {
    Q_OBJECT
public:
    explicit BoardWidget(GameController* c, QWidget* parent = nullptr);
signals:
    void moveRejected(MoveType type);
protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void leaveEvent(QEvent*) override;
    void resizeEvent(QResizeEvent*) override;
private:
    bool canInteract() const;
    void refreshMoves();
    void updateWallOwners(const GameState& state);
    void clearPreview();

    GameController* controller;
    // Display metadata only. A wall already on the board at attachment has no known owner.
    struct WallMark {
        bool present = false;
        int player = -1;
    };
    WallMark horizontal[8][8], vertical[8][8];
    int previousTurn = -1;
    int previousStock[2] = {};
    std::vector<Move> pawnMoves;
    std::optional<std::vector<Move>> wallMoves = std::nullopt;
    std::optional<Move> preview = std::nullopt;
};

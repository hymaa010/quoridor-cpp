// MEMBER 2
#include "BoardWidget.h"
#include "rules/Rules.h"
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <algorithm>
#include <optional>

namespace {
constexpr int boardSize = 9;
const QColor players[] = {QColor(0, 103, 98), QColor(171, 52, 40)};

struct BoardGeometry {
    // Nine pitches plus one pitch shared between the two margins.
    constexpr BoardGeometry(int width, int height)
        : pitch((std::min)(width, height) / (boardSize + 1.0)),
          gap(pitch / 6.0), side(pitch - gap),
          left((width - boardSize * pitch + gap) / 2.0),
          top((height - boardSize * pitch + gap) / 2.0) {}

    constexpr QRectF cell(int row, int col) const {
        return {left + col * pitch, top + row * pitch, side, side};
    }

    // The anchor is the top-left cell of the four touching an intersection.
    constexpr QRectF wall(int row, int col, MoveType type) const {
        const QRectF anchor = cell(row, col);
        const qreal length = 2 * side + gap;
        if (type == MoveType::HWall)
            return {anchor.left(), anchor.bottom(), length, gap};
        return {anchor.right(), anchor.top(), gap, length};
    }

    constexpr std::optional<Move> moveAt(QPointF pos) const {
        const QRectF last = cell(boardSize - 1, boardSize - 1);
        if (pos.x() < left || pos.y() < top || pos.x() >= last.right() || pos.y() >= last.bottom())
            return std::nullopt;

        // Use the painted cell boundaries even when the pitch is fractional.
        int col = 0, row = 0;
        while (col + 1 < boardSize && pos.x() >= cell(0, col + 1).left())
            ++col;
        while (row + 1 < boardSize && pos.y() >= cell(row + 1, 0).top())
            ++row;

        const QRectF tile = cell(row, col);
        const bool vertical = pos.x() >= tile.right();
        const bool horizontal = pos.y() >= tile.bottom();
        if (vertical && horizontal)
            return std::nullopt;  // A crossing alone does not specify an orientation.
        if (!vertical && !horizontal)
            return Move{MoveType::Pawn, row, col};

        // Snap along the gap to the nearest intersection, including the outer half-tiles.
        if (horizontal) {
            const int anchor = pos.x() < tile.center().x() ? col - 1 : col;
            return Move{MoveType::HWall, row, std::clamp(anchor, 0, boardSize - 2)};
        }
        const int anchor = pos.y() < tile.center().y() ? row - 1 : row;
        return Move{MoveType::VWall, std::clamp(anchor, 0, boardSize - 2), col};
    }

    qreal pitch, gap, side, left, top;
};

// Check centering and the last legal wall anchors even in Release builds.
static_assert(BoardGeometry(800, 600).cell(4, 4).center() == QPointF(400, 300));
static_assert(BoardGeometry(600, 600).wall(7, 7, MoveType::HWall) == QRectF(455, 505, 110, 10));
static_assert(BoardGeometry(600, 600).wall(7, 7, MoveType::VWall) == QRectF(505, 455, 10, 110));

constexpr BoardGeometry testGrid(600, 600);
static_assert(!testGrid.moveAt({34, 60}) && !testGrid.moveAt({565, 60}));
static_assert(!testGrid.moveAt({90, 90}));
static_assert(testGrid.moveAt({300, 480})->type == MoveType::Pawn);
static_assert(testGrid.moveAt({560, 90})->type == MoveType::HWall);
static_assert(testGrid.moveAt({560, 90})->col == 7);
static_assert(testGrid.moveAt({90, 560})->type == MoveType::VWall);
static_assert(testGrid.moveAt({90, 560})->row == 7);

void drawGrid(QPainter& painter, const BoardGeometry& grid) {
    const QColor frame(39, 64, 80);
    const QColor channel(19, 39, 54);
    const QColor creamEdge(183, 157, 120);
    const QColor cream(244, 227, 195);
    const qreal rim = grid.gap * 1.8;
    const QRectF area(grid.cell(0, 0).topLeft(),
                      grid.cell(boardSize - 1, boardSize - 1).bottomRight());
    painter.setPen(Qt::NoPen);
    painter.setBrush(frame);
    painter.drawRoundedRect(area.adjusted(-rim, -rim, rim, rim), rim, rim);
    painter.setBrush(channel);
    painter.drawRoundedRect(area.adjusted(-grid.gap, -grid.gap, grid.gap, grid.gap),
                            grid.gap, grid.gap);

    const qreal radius = grid.gap * 0.55;
    // Base colors follow the opening position, even after both pawns move.
    static const GameState opening;
    for (int row = 0; row < boardSize; ++row) {
        QColor tileFace = cream;
        QColor tileEdge = creamEdge;
        for (int player = 0; player < 2; ++player) {
            if (row == opening.row[player]) {
                tileFace = QColor::fromHslF(players[player].hslHueF(),
                                            cream.hslSaturationF() * 0.6, cream.lightnessF());
                tileEdge = tileFace.darker(135);
            }
        }
        for (int col = 0; col < boardSize; ++col) {
            const QRectF tile = grid.cell(row, col);
            painter.setBrush(tileEdge);
            painter.drawRoundedRect(tile, radius, radius);
            painter.setBrush(tileFace);
            painter.drawRoundedRect(tile.adjusted(0, 0, 0, -grid.gap * 0.25), radius, radius);
        }
    }
}

void drawWall(QPainter& painter, const BoardGeometry& grid, const Move& wall, int player) {
    const QRectF bounds = grid.wall(wall.row, wall.col, wall.type);
    const qreal radius = grid.gap * 0.3;
    const qreal stroke = grid.gap * 0.14;
    if (player < 0) {
        painter.setPen(QPen(QColor(85, 50, 15), stroke));
        painter.setBrush(QColor(255, 185, 58));
    } else {
        // Light the narrow edge across the thickness of either orientation.
        const QColor face = players[player].lighter(player == 0 ? 155 : 135);
        QLinearGradient light(bounds.topLeft(), wall.type == MoveType::HWall
            ? bounds.bottomLeft() : bounds.topRight());
        light.setColorAt(0.15, face.lighter(125));
        light.setColorAt(0.38, face);
        light.setColorAt(0.7, face);
        light.setColorAt(1.0, players[player]);
        painter.setBrush(light);
        painter.setPen(QPen(players[player].darker(145), stroke));
    }
    // Keep the outline inside the gap so it never covers a tile.
    const qreal inset = stroke / 2;
    painter.drawRoundedRect(bounds.adjusted(inset, inset, -inset, -inset), radius, radius);
}

void drawDestinations(QPainter& painter, const BoardGeometry& grid,
                      const std::vector<Move>& moves, int player) {
    const qreal radius = grid.side * 0.16;
    painter.setPen(QPen(players[player], grid.side * 0.055));
    painter.setBrush(Qt::NoBrush);
    for (const Move& move : moves)
        painter.drawEllipse(grid.cell(move.row, move.col).center(), radius, radius);
}

void drawPreview(QPainter& painter, const BoardGeometry& grid, const Move& move, bool legal) {
    const QColor badge = legal ? QColor(0, 105, 84) : QColor(169, 37, 45);
    QPointF center = grid.cell(move.row, move.col).center();
    if (move.type != MoveType::Pawn) {
        const QRectF wall = grid.wall(move.row, move.col, move.type);
        center = wall.center();
        // The two round caps add the remaining gap width to the two-tile span.
        const QPointF offset = move.type == MoveType::HWall
            ? QPointF(grid.side, 0) : QPointF(0, grid.side);
        const QLineF span(center - offset, center + offset);
        painter.setPen(QPen(QColor(19, 39, 54), grid.gap, Qt::SolidLine, Qt::RoundCap));
        painter.drawLine(span);
        painter.setPen(QPen(legal ? QColor(89, 246, 196) : QColor(255, 135, 124),
                            grid.gap * 0.65, legal ? Qt::SolidLine : Qt::DashLine, Qt::RoundCap));
        painter.drawLine(span);
    }

    // The symbol stays readable even when the two preview colors look alike.
    const qreal radius = grid.side * 0.25;
    painter.setBrush(badge);
    painter.setPen(QPen(Qt::white, radius * 0.14));
    painter.drawEllipse(center, radius, radius);
    painter.setPen(QPen(Qt::white, radius * 0.2, Qt::SolidLine, Qt::RoundCap));
    if (legal) {
        const QPointF corner = center + QPointF(-0.14, 0.37) * radius;
        painter.drawLine(center + QPointF(-0.47, 0.02) * radius, corner);
        painter.drawLine(corner, center + QPointF(0.48, -0.35) * radius);
    } else {
        const qreal arm = radius * 0.37;
        painter.drawLine(center - QPointF(arm, arm), center + QPointF(arm, arm));
        painter.drawLine(center - QPointF(arm, -arm), center + QPointF(arm, -arm));
    }
}

void drawPawns(QPainter& painter, const BoardGeometry& grid, const GameState& state) {
    QFont font = painter.font();
    font.setBold(true);
    font.setPixelSize(qRound(grid.side * 0.4));
    painter.setFont(font);

    const qreal radius = grid.side * 0.39;
    for (int player = 0; player < 2; ++player) {
        const QRectF tile = grid.cell(state.row[player], state.col[player]);
        painter.setPen(Qt::NoPen);
        painter.setBrush(players[player].darker(155));
        painter.drawEllipse(tile.center() + QPointF(0, grid.gap * 0.25), radius, radius);
        painter.setBrush(players[player]);
        painter.drawEllipse(tile.center(), radius, radius);
        painter.setPen(Qt::white);
        painter.drawText(tile, Qt::AlignCenter, QString::number(player + 1));
    }
}
} // namespace

BoardWidget::BoardWidget(GameController* c, QWidget* parent) : QWidget(parent), controller(c) {
    // At 480 logical pixels a tile is 40 px wide and a wall gap is 8 px wide.
    setMinimumSize(480, 480);
    setMouseTracking(true);
    connect(controller, &GameController::changed, this, &BoardWidget::refreshMoves);
    refreshMoves();
}

bool BoardWidget::canInteract() const {
    return !controller->aiThinking() && controller->state().winner() < 0;
}

void BoardWidget::refreshMoves() {
    updateWallOwners(controller->state());
    preview.reset();
    wallMoves.reset();
    pawnMoves.clear();
    if (canInteract())
        pawnMoves = Rules::pawnMoves(controller->state());
    update();
}

void BoardWidget::updateWallOwners(const GameState& state) {
    // The controller notifies once after applying each accepted human or AI move.
    // Compare successive notifications here, since paints can combine several turns.
    WallMark* added = nullptr;
    int additions = 0;
    bool removed = false;
    auto observe = [&](WallMark& mark, bool present) {
        if (present == mark.present)
            return;
        mark = {present, -1};
        if (present) {
            added = &mark;
            ++additions;
        } else {
            removed = true;
        }
    };
    for (int row = 0; row < boardSize - 1; ++row) {
        for (int col = 0; col < boardSize - 1; ++col) {
            observe(horizontal[row][col], state.hWalls[row][col]);
            observe(vertical[row][col], state.vWalls[row][col]);
        }
    }
    // A reset clears every mark. Leave ambiguous additions in the neutral color.
    if (additions == 1 && !removed && previousTurn >= 0 && state.turn == 1 - previousTurn &&
        state.wallsLeft[previousTurn] == previousStock[previousTurn] - 1 &&
        state.wallsLeft[state.turn] == previousStock[state.turn]) {
        added->player = previousTurn;
    }
    previousTurn = state.turn;
    previousStock[0] = state.wallsLeft[0];
    previousStock[1] = state.wallsLeft[1];
}

void BoardWidget::paintEvent(QPaintEvent*) {
    const BoardGeometry grid(width(), height());
    const GameState& state = controller->state();
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.fillRect(rect(), QColor(13, 28, 40));
    drawGrid(painter, grid);
    for (int row = 0; row < boardSize - 1; ++row) {
        for (int col = 0; col < boardSize - 1; ++col) {
            if (state.hWalls[row][col])
                drawWall(painter, grid, {MoveType::HWall, row, col}, horizontal[row][col].player);
            if (state.vWalls[row][col])
                drawWall(painter, grid, {MoveType::VWall, row, col}, vertical[row][col].player);
        }
    }
    drawDestinations(painter, grid, pawnMoves, state.turn);
    if (preview) {
        const bool legal = preview->type == MoveType::Pawn ||
            (wallMoves && std::find(wallMoves->begin(), wallMoves->end(), *preview) != wallMoves->end());
        drawPreview(painter, grid, *preview, legal);
    }
    drawPawns(painter, grid, state);
}

void BoardWidget::mousePressEvent(QMouseEvent* e) {
    // QWidget can forward a double-click to this handler as a second press.
    if (e->type() != QEvent::MouseButtonPress || e->button() != Qt::LeftButton || !canInteract())
        return;

    const BoardGeometry grid(width(), height());
    const auto move = grid.moveAt(e->position());
    if (move && !controller->humanMove(*move))
        emit moveRejected(move->type);
}

void BoardWidget::mouseMoveEvent(QMouseEvent* e) {
    if (!canInteract())
        return;

    auto target = BoardGeometry(width(), height()).moveAt(e->position());
    if (target && target->type == MoveType::Pawn) {
        if (std::find(pawnMoves.begin(), pawnMoves.end(), *target) == pawnMoves.end())
            target.reset();
    } else if (target && !wallMoves) {
        // Wall enumeration may require path checks. Only request it once per position on demand.
        wallMoves = Rules::wallMoves(controller->state());
    }
    if (preview == target)
        return;
    preview = target;
    update();
}

void BoardWidget::clearPreview() {
    if (preview) {
        preview.reset();
        update();
    }
}

void BoardWidget::leaveEvent(QEvent* event) {
    clearPreview();
    QWidget::leaveEvent(event);
}

void BoardWidget::resizeEvent(QResizeEvent* event) {
    clearPreview();
    QWidget::resizeEvent(event);
}

// MEMBER 2. CTest links only core. Linking Qt Widgets and the GUI objects
// additionally exercises the real window and controller through mouse events.
#include "rules/Rules.h"
#include <algorithm>
#include <iostream>

#ifdef QT_WIDGETS_LIB
#include "gui/BoardWidget.h"
#include "gui/MainWindow.h"
#include <QApplication>
#include <QComboBox>
#include <QImage>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPushButton>
#endif

namespace {
// Keep checks active in the project's default Release build.
#define CHECK(condition) do { \
    if (!(condition)) { \
        std::cerr << "Member 2 check failed at line " << __LINE__ << ": " #condition << '\n'; \
        return false; \
    } \
} while (false)

bool checkBoardInputs() {
    GameState state;
    // Both players must have displayable targets and correctly oriented goals.
    for (int player = 0; player < 2; ++player) {
        CHECK(state.turn == player && state.winner() < 0);
        CHECK(state.wallsLeft[player] == 10);
        CHECK(GameState::goalRow(player) == (player == 0 ? 0 : 8));
        const auto pawns = Rules::pawnMoves(state);
        for (const Move& move : pawns) {
            CHECK(move.type == MoveType::Pawn);
            CHECK(move.row >= 0 && move.row < 9 && move.col >= 0 && move.col < 9);
        }
        for (const Move& move : Rules::wallMoves(state)) {
            CHECK(move.type == MoveType::HWall || move.type == MoveType::VWall);
            CHECK(move.row >= 0 && move.row < 8 && move.col >= 0 && move.col < 8);
        }
        const Move forward{MoveType::Pawn, player == 0 ? 7 : 1, 4};
        CHECK(std::find(pawns.begin(), pawns.end(), forward) != pawns.end());
        CHECK(Rules::isLegal(state, forward));
        state.apply(forward);
    }
    return true;
}

#ifdef QT_WIDGETS_LIB
bool checkTileColors(BoardWidget& board) {
    const QImage image = board.grab().toImage();
    CHECK(!image.isNull());
    // Sample the upper-left interior, clear of pawns, rings and rounded edges.
    const double pitch = (std::min)(image.width(), image.height()) / 10.0;
    const double offset = 0.29 * pitch;
    auto face = [&](int row, int col) {
        return image.pixelColor(qRound(image.width() / 2.0 + (col - 4) * pitch - offset),
                                qRound(image.height() / 2.0 + (row - 4) * pitch - offset));
    };
    const QColor top = face(0, 0);
    const QColor bottom = face(8, 0);
    const QColor cream(244, 227, 195);
    CHECK(top != cream && top.red() > top.green() && top.red() > top.blue());
    CHECK(bottom.green() > bottom.red() && bottom.blue() > bottom.red());
    for (int row = 0; row < 9; ++row) {
        const QColor expected = row == 0 ? top : row == 8 ? bottom : cream;
        for (int col = 0; col < 9; ++col)
            CHECK(face(row, col) == expected);
    }
    return true;
}

void click(BoardWidget& board, double row, double col) {
    const double pitch = (std::min)(board.width(), board.height()) / 10.0;
    const QPointF point(board.width() / 2.0 + (col - 4) * pitch,
                        board.height() / 2.0 + (row - 4) * pitch);
    const auto global = board.mapToGlobal(point);
    QMouseEvent press(QEvent::MouseButtonPress, point, global,
                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&board, &press);
    QMouseEvent release(QEvent::MouseButtonRelease, point, global,
                        Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(&board, &release);
}

bool checkWallColors(BoardWidget& board, GameController& controller) {
    const GameState& state = controller.state();
    if (Rules::wallMoves(state).empty()) {
        std::cout << "Placed-wall colors skipped: rules offer no opening walls.\n";
        return true;
    }
    // Sample the center of each wall in the captured image, including display scaling.
    auto colorAt = [](const QImage& image, int row, int col) {
        const double pitch = (std::min)(image.width(), image.height()) / 10.0;
        return image.pixelColor(qRound(image.width() / 2.0 + (col - 3.5) * pitch),
                                qRound(image.height() / 2.0 + (row - 3.5) * pitch));
    };
    // Exclude both the dark navy channel and the neutral gold fallback.
    auto teal = [](QColor c) { return c.green() > c.red() + 80 && c.blue() > c.red() + 80; };
    auto red = [](QColor c) { return c.red() > c.green() + 100 && c.red() > c.blue() + 100; };
    const QImage opening = board.grab().toImage();
    CHECK(!opening.isNull());
    const QColor gap = colorAt(opening, 2, 3);
    click(board, 2.5, 3.25);  // Player 1 horizontal
    click(board, 4.25, 5.5);  // Player 2 vertical
    CHECK(state.hWalls[2][3] && state.vWalls[4][5]);
    click(board, 7, 4);
    click(board, 1, 4);
    click(board, 6, 4);
    click(board, 2, 4);
    CHECK(state.row[0] == 6 && state.row[1] == 2);
    click(board, 5.25, 2.5);  // Player 1 vertical
    click(board, 5.5, 4.25);  // Player 2 horizontal
    CHECK(state.vWalls[5][2] && state.hWalls[5][4]);
    click(board, 5.5, 4.25);  // Rejected attempt to replace Player 2's wall
    CHECK(state.turn == 0 && state.wallsLeft[0] == 8 && state.wallsLeft[1] == 8);
    controller.changed();
    for (const QSize& size : {QSize(800, 500), QSize(1241, 741)}) {
        board.window()->resize(size.expandedTo(board.window()->minimumSizeHint()));
        QApplication::processEvents();
        const QImage image = board.grab().toImage();
        CHECK(!image.isNull());
        CHECK(teal(colorAt(image, 2, 3)) && teal(colorAt(image, 5, 2)));
        CHECK(red(colorAt(image, 4, 5)) && red(colorAt(image, 5, 4)));
    }
    controller.newGame(std::nullopt);
    CHECK(colorAt(board.grab().toImage(), 2, 3) == gap);
    click(board, 7, 4);
    click(board, 2.5, 3.25);  // Same anchor now belongs to Player 2
    CHECK(state.hWalls[2][3] && red(colorAt(board.grab().toImage(), 2, 3)));
    controller.newGame(std::nullopt);
    return true;
}

bool checkWindow() {
    MainWindow window;
    window.setAttribute(Qt::WA_DontShowOnScreen);
    window.show();
    auto* board = window.findChild<BoardWidget*>();
    auto* controller = window.findChild<GameController*>();
    auto* reset = window.findChild<QPushButton*>("newGame");
    auto* overlay = window.findChild<QWidget*>("resultOverlay");
    auto* card = window.findChild<QWidget*>("resultCard");
    auto* headline = window.findChild<QLabel*>("resultTitle");
    auto* play = window.findChild<QPushButton*>("playAgain");
    auto* view = window.findChild<QPushButton*>("viewBoard");
    auto* status = window.findChild<QLabel*>("status");
    auto* hint = window.findChild<QLabel*>("hint");
    const auto selectors = window.findChildren<QComboBox*>();
    CHECK(board && controller && reset && status && hint && selectors.size() == 2);
    CHECK(overlay && card && headline && play && view && overlay->isHidden());
    const GameState& state = controller->state();
    for (const QSize& size : {QSize(800, 500), QSize(1241, 741), QSize(951, 850)}) {
        window.resize(size.expandedTo(window.minimumSizeHint()));
        QApplication::processEvents();
        CHECK(window.rect().contains(reset->mapTo(&window, reset->rect().bottomRight())));
        CHECK(checkTileColors(*board));
        CHECK(hint->text().contains("top row"));
        click(*board, 4, 4);
        CHECK(state.turn == 0 && hint->text().contains("Invalid"));
        click(*board, 7, 4);
        CHECK(state.turn == 1 && state.row[0] == 7 && hint->text().contains("bottom row"));
        click(*board, 1, 4);
        CHECK(state.row[1] == 1);
        CHECK(checkTileColors(*board));
        reset->click();
        CHECK(state.turn == 0 && state.row[0] == 8);
    }

    // Click off-center in each gap to avoid the ambiguous crossing.
    for (MoveType type : {MoveType::HWall, MoveType::VWall}) {
        const bool horizontal = type == MoveType::HWall;
        const bool allowed = Rules::isLegal(state, {type, 3, 3});
        click(*board, horizontal ? 3.5 : 3.25, horizontal ? 3.25 : 3.5);
        CHECK(state.hWalls[3][3] == (horizontal && allowed));
        CHECK(state.vWalls[3][3] == (!horizontal && allowed));
        CHECK(state.wallsLeft[0] == (allowed ? 9 : 10));
        CHECK(allowed || hint->text().contains("wall"));
        reset->click();
    }

    CHECK(checkWallColors(*board, *controller));

    // Move Player 2 out of the way and finish a complete local game.
    auto finishAsPlayerOne = [board] {
        for (int row = 7; row >= 0; --row) {
            click(*board, row, 4);
            if (row > 0)
                click(*board, 0, row % 2 ? 3 : 2);
        }
    };
    finishAsPlayerOne();
    CHECK(state.winner() == 0 && status->text().contains("Player 1 wins"));
    CHECK(overlay->isVisible() && headline->text() == "Player 1 Wins!");
    CHECK(!reset->isEnabled() && !selectors[0]->isEnabled());
    window.resize(800, 500);
    QApplication::processEvents();
    CHECK((card->geometry().center() - board->geometry().center()).manhattanLength() <= 2);
    CHECK(overlay->size() == window.centralWidget()->size());
    view->click();
    CHECK(overlay->isHidden() && reset->isEnabled() && state.winner() == 0);
    controller->changed();
    CHECK(overlay->isHidden());
    CHECK(checkTileColors(*board));
    click(*board, 1, 3);
    CHECK(state.row[1] == 0);

    reset->click();
    for (int row = 1; row <= 8; ++row) {
        click(*board, 8, row % 2 ? 3 : 2);
        click(*board, row, 4);
    }
    CHECK(state.winner() == 1 && headline->text() == "Player 2 Wins!");
    CHECK(overlay->isVisible() && window.findChildren<QWidget*>("resultOverlay").size() == 1);
    QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    QApplication::sendEvent(play, &escape);
    CHECK(overlay->isHidden() && state.winner() == 1);

    // A pending computer selection must not relabel the current local match.
    reset->click();
    selectors[0]->setCurrentIndex(1);
    selectors[1]->setCurrentIndex(1);
    finishAsPlayerOne();
    CHECK(overlay->isVisible() && headline->text() == "Player 1 Wins!");
    int resets = 0;
    const auto connection = QObject::connect(controller, &GameController::changed, &window,
                                             [&resets] { ++resets; });
    play->click();
    QObject::disconnect(connection);
    CHECK(resets == 1 && overlay->isHidden() && selectors[1]->isEnabled());
    CHECK(state.winner() < 0 && status->text() == "Your turn");
    CHECK(state.turn == 0 && state.row[0] == 8 && state.row[1] == 0);
    CHECK(state.wallsLeft[0] == 10 && state.wallsLeft[1] == 10);
    CHECK(checkTileColors(*board));
    return true;
}
#endif
} // namespace

int main(int argc, char** argv) {
    if (!checkBoardInputs())
        return 1;
#ifdef QT_WIDGETS_LIB
    QApplication app(argc, argv);
    if (!checkWindow())
        return 1;
    std::cout << "Window interaction checks passed.\n";
#else
    (void)argc;
    (void)argv;
    std::cout << "Board input checks passed (core only).\n";
#endif
    return 0;
}

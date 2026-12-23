// MEMBER 2
#include "MainWindow.h"
#include "BoardWidget.h"
#include <QComboBox>
#include <QFrame>
#include <QGraphicsOpacityEffect>
#include <QGridLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QResizeEvent>
#include <QScreen>
#include <QStyle>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>

namespace {
const QColor pawnColors[] = {QColor(0, 103, 98), QColor(171, 52, 40)};

QIcon boardIcon() {
    QPixmap image(96, 96);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setPen(Qt::NoPen);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setBrush(QColor(244, 227, 195));
    for (int y : {0, 54})
        for (int x : {0, 54})
            painter.drawRoundedRect(x, y, 42, 42, 7, 7);
    painter.setBrush(QColor(255, 185, 58));
    painter.drawRoundedRect(44, 0, 8, 96, 4, 4);
    painter.setBrush(pawnColors[0]);
    painter.drawEllipse(8, 62, 26, 26);
    painter.setBrush(pawnColors[1]);
    painter.drawEllipse(62, 8, 26, 26);
    return QIcon(image);
}

QPixmap winnerCup(int winner, qreal scale) {
    QPixmap image(QSize(128, 80) * scale);
    image.setDevicePixelRatio(scale);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    const QColor gold(255, 185, 58);
    p.setPen(QPen(gold, 5, Qt::SolidLine, Qt::RoundCap));
    p.drawRoundedRect(27, 14, 74, 26, 13, 13);
    p.drawLine(64, 48, 64, 66);
    p.setPen(Qt::NoPen);
    p.setBrush(gold);
    p.drawRoundedRect(50, 64, 28, 6, 3, 3);
    p.drawRoundedRect(43, 69, 42, 6, 3, 3);
    QPainterPath bowl;
    bowl.moveTo(38, 7);
    bowl.cubicTo(38, 73, 90, 73, 90, 7);
    bowl.closeSubpath();
    QLinearGradient metal(38, 0, 90, 0);
    metal.setColorAt(0, gold);
    metal.setColorAt(0.35, QColor(255, 224, 138));
    metal.setColorAt(1, QColor(236, 151, 33));
    p.fillPath(bowl, metal);
    p.setBrush(QColor(255, 221, 131));
    p.drawRoundedRect(35, 4, 58, 6, 3, 3);
    p.setBrush(pawnColors[winner]);
    const QRect badge(50, 15, 28, 28);
    p.drawEllipse(badge);
    QFont number = p.font();
    number.setPixelSize(18);
    number.setBold(true);
    p.setFont(number);
    p.setPen(Qt::white);
    p.drawText(badge, Qt::AlignCenter, QString::number(winner + 1));
    return image;
}

void addDivider(QVBoxLayout* layout) {
    auto* line = new QFrame(layout->parentWidget());
    line->setFixedHeight(1);
    line->setStyleSheet("background: #375365;");
    layout->addWidget(line);
}
} // namespace

class MainWindow::ResultOverlay final : public QWidget {
public:
    ResultOverlay(MainWindow* window, QWidget* parent) : QWidget(parent) {
        setObjectName("resultOverlay");
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
        auto* center = new QVBoxLayout(this);
        card = new QFrame(this);
        card->setObjectName("resultCard");
        center->addWidget(card, 0, Qt::AlignCenter);
        const int body = (std::max)(12, font().pointSize());
        card->setStyleSheet(QStringLiteral(R"(
            #resultCard { background: #152d3d; border: 1px solid #537181; border-radius: 20px; }
            QLabel, QPushButton { font-size: %1pt; color: #c0d3dd; }
            #resultTitle { font-size: %2pt; font-weight: bold; color: #fff3da; }
            QPushButton { min-height: 42px; border-radius: 8px; border: 2px solid #567584;
                          color: #f5f8fa; background: #152d3d; }
            QPushButton:hover { background: #25475a; }
            QPushButton:pressed { background: #0d1c28; }
            #playAgain { background: #ffb93a; color: #122635; border-color: #ffb93a; font-weight: bold; }
            #playAgain:hover { background: #ffcd70; }
            #playAgain:pressed { background: #e8a227; }
            QPushButton:focus, #playAgain:focus { border-color: #fff3da; }
        )").arg(body).arg(qRound(body * 2.25)));
        auto* stack = new QVBoxLayout(card);
        stack->setContentsMargins(36, 28, 36, 30);
        stack->setSpacing(8);
        stack->addStrut(308);
        emblem = new QLabel(card);
        title = new QLabel(card);
        title->setObjectName("resultTitle");
        detail = new QLabel(card);
        for (auto* label : {emblem, title, detail}) {
            label->setAlignment(Qt::AlignCenter);
            stack->addWidget(label);
        }
        stack->addSpacing(14);
        replay = new QPushButton(tr("Play Again"), card);
        replay->setObjectName("playAgain");
        view = new QPushButton(tr("View Board"), card);
        view->setObjectName("viewBoard");
        stack->addWidget(replay);
        stack->addWidget(view);
        connect(replay, &QPushButton::clicked, window, &MainWindow::startGame);
        connect(view, &QPushButton::clicked, window, &MainWindow::dismissResult);

        auto* opacity = new QGraphicsOpacityEffect(this);
        setGraphicsEffect(opacity);
        fade = new QPropertyAnimation(opacity, "opacity", this);
        fade->setStartValue(0.0);
        fade->setEndValue(1.0);
        fade->setEasingCurve(QEasingCurve::OutCubic);
        hide();
    }

    void present(int winner, const QString& headline, const QString& message) {
        emblem->setPixmap(winnerCup(winner, devicePixelRatioF()));
        title->setText(headline);
        detail->setText(message);
        setAccessibleName(headline);
        replay->setAccessibleDescription(headline + " " + message);
        show();
        raise();
        replay->setFocus(Qt::OtherFocusReason);
        fade->setDuration(style()->styleHint(QStyle::SH_Widget_Animate) ? 220 : 0);
        fade->start();
    }

    void dismiss() {
        fade->stop();
        hide();
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        // Follow the sidebar's actual width, independent of sibling resize order.
        if (event->type() == QEvent::Resize)
            layout()->setContentsMargins(0, 0, static_cast<QResizeEvent*>(event)->size().width(), 0);
        return QWidget::eventFilter(watched, event);
    }

    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.fillRect(rect(), QColor(4, 15, 25, 172));
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 7, 14, 14));
        const QRect shadow = card->geometry().translated(0, 7);
        for (int spread = 2; spread <= 18; spread += 2)
            p.drawRoundedRect(shadow.adjusted(-spread, -spread, spread, spread),
                              20 + spread, 20 + spread);
    }

    void keyPressEvent(QKeyEvent* event) override {
        if (event->key() == Qt::Key_Escape)
            view->click();
        else if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
            (view->hasFocus() ? view : replay)->click();
        else
            QWidget::keyPressEvent(event);
    }

private:
    QFrame* card;
    QLabel* emblem;
    QLabel* title;
    QLabel* detail;
    QPushButton* replay;
    QPushButton* view;
    QPropertyAnimation* fade;
};

MainWindow::MainWindow() : controller(new GameController(this)), dismiss(new QTimer(this)) {
    setWindowTitle(tr("Quoridor"));
    setWindowIcon(boardIcon());
    auto* content = new QWidget(this);
    auto* layers = new QGridLayout(content);
    layers->setContentsMargins(0, 0, 0, 0);
    auto* layout = new QHBoxLayout;
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    auto* board = new BoardWidget(controller, content);
    board->setAccessibleName(tr("Game board"));
    layout->addWidget(board, 1);
    auto* panel = createPanel();
    layout->addWidget(panel);
    layers->addLayout(layout, 0, 0);
    result = new ResultOverlay(this, content);
    panel->installEventFilter(result);
    layers->addWidget(result, 0, 0);
    setCentralWidget(content);
    // Leave space for the window frame on small or scaled displays.
    const QSize available = screen()->availableGeometry().size() - QSize(32, 64);
    resize(QSize(992, 680).boundedTo(available).expandedTo(minimumSizeHint()));

    dismiss->setSingleShot(true);
    connect(dismiss, &QTimer::timeout, this, &MainWindow::refreshHint);
    connect(board, &BoardWidget::moveRejected, this, [this](MoveType type) {
        hint->setText(type == MoveType::Pawn
            ? tr("Invalid move. Choose a marked square.")
            : tr("You cannot place a wall here."));
        dismiss->start(2500);
    });
    connect(controller, &GameController::changed, this, &MainWindow::refreshStatus);
    startGame();
}

QWidget* MainWindow::createPanel() {
    auto* panel = new QWidget(this);
    panel->setObjectName("gamePanel");
    QFont body = font();
    body.setPointSizeF((std::max)(12.0, body.pointSizeF()));
    panel->setFont(body);
    panel->setStyleSheet(QStringLiteral(R"(
        #gamePanel { background: #152d3d; border-left: 1px solid #304b5c; }
        QLabel, QComboBox, QPushButton { font-size: %1pt; }
        QLabel { color: #f5f8fa; }
        QLabel#hint, QLabel#count { color: #c0d3dd; }
        QLabel#title { font-size: %2pt; font-weight: bold; }
        QLabel#status { color: #ffca66; font-size: %3pt; font-weight: bold; }
        QLabel#pawn1, QLabel#pawn2 {
            color: white; border: 1px solid #bfd4dc; border-radius: 18px; font-weight: bold;
        }
        QLabel#pawn1 { background: #006762; }
        QLabel#pawn2 { background: #ab3428; }
        QFrame#wall { background: #ffb93a; border-radius: 2px; }
        QFrame#wall:disabled { background: #405b6b; }
        QComboBox, QPushButton {
            min-height: 38px; padding: 0 10px; border-radius: 6px; border: 2px solid #567584;
        }
        QComboBox { color: #f5f8fa; background: #0d1c28; }
        QComboBox QAbstractItemView {
            color: #f5f8fa; background: #152d3d; selection-background-color: #006762;
        }
        QComboBox:hover { border-color: #90afbd; }
        QComboBox:disabled { color: #9db2bf; background: #203949; border-color: #365161; }
        QComboBox:focus { border-color: #ffca66; }
        QPushButton { color: #122635; background: #ffb93a; border-color: #ffb93a; font-weight: bold; }
        QPushButton:hover { background: #ffcd70; }
        QPushButton:pressed { background: #e8a227; }
        QPushButton:focus { border-color: white; }
    )").arg(body.pointSize()).arg(qRound(body.pointSizeF() * 1.8)).arg(qRound(body.pointSizeF() * 1.35)));

    auto* stack = new QVBoxLayout(panel);
    stack->setContentsMargins(24, 18, 24, 18);
    // Reserve room for the player name and inventory even before a computer game starts.
    stack->addStrut(qRound(264 * body.pointSizeF() / 12.0));
    stack->setSpacing(8);
    auto* heading = new QHBoxLayout;
    auto* icon = new QLabel(panel);
    icon->setPixmap(windowIcon().pixmap(QSize(36, 36), devicePixelRatioF()));
    auto* title = new QLabel(windowTitle(), panel);
    title->setObjectName("title");
    heading->addWidget(icon);
    heading->addWidget(title, 1);
    stack->addLayout(heading);
    addDivider(stack);
    stack->addStretch(1);

    status = new QLabel(panel);
    status->setObjectName("status");
    stack->addWidget(status);

    stack->addLayout(createPlayerRows(panel));
    hint = new QLabel(panel);
    hint->setObjectName("hint");
    hint->setWordWrap(true);
    hint->setMinimumHeight(2 * hint->fontMetrics().lineSpacing() + 4);
    stack->addWidget(hint);
    stack->addStretch(2);
    addDivider(stack);
    stack->addStretch(1);

    mode = new QComboBox(panel);
    mode->addItem(tr("Human vs Human"), false);
    mode->addItem(tr("Human vs Computer"), true);
    difficulty = new QComboBox(panel);
    difficulty->addItem(tr("Easy"), static_cast<int>(Level::Easy));
    difficulty->addItem(tr("Medium"), static_cast<int>(Level::Medium));
    difficulty->addItem(tr("Hard"), static_cast<int>(Level::Hard));
    difficulty->addItem(tr("Random"), static_cast<int>(Level::Random));
    difficulty->setEnabled(false);
    auto* modeLabel = new QLabel(tr("Game &mode"), panel);
    modeLabel->setBuddy(mode);
    auto* levelLabel = new QLabel(tr("&Difficulty"), panel);
    levelLabel->setBuddy(difficulty);
    stack->addWidget(modeLabel);
    stack->addWidget(mode);
    stack->addWidget(levelLabel);
    stack->addWidget(difficulty);
    reset = new QPushButton(tr("&New game"), panel);
    reset->setObjectName("newGame");
    stack->addWidget(reset);

    connect(mode, &QComboBox::currentIndexChanged, this, [this] {
        difficulty->setEnabled(mode->currentData().toBool());
        refreshHint();
    });
    connect(difficulty, &QComboBox::currentIndexChanged, this, &MainWindow::refreshHint);
    connect(reset, &QPushButton::clicked, this, &MainWindow::startGame);
    return panel;
}

QGridLayout* MainWindow::createPlayerRows(QWidget* panel) {
    auto* players = new QGridLayout;
    players->setHorizontalSpacing(10);
    players->setVerticalSpacing(6);
    players->setColumnStretch(1, 1);
    const GameState& initial = controller->state();
    for (int p = 0; p < 2; ++p) {
        const int row = p * 3;
        auto* pawn = new QLabel(QString::number(p + 1), panel);
        pawn->setObjectName(QStringLiteral("pawn%1").arg(p + 1));
        pawn->setFixedSize(36, 36);
        pawn->setAlignment(Qt::AlignCenter);
        names[p] = new QLabel(panel);
        counts[p] = new QLabel(panel);
        players->setRowMinimumHeight(row, panel->fontMetrics().height());
        counts[p]->setObjectName("count");
        players->addWidget(pawn, row, 0, 2, 1);
        players->addWidget(names[p], row, 1);
        players->addWidget(counts[p], row, 2, Qt::AlignRight);
        supplies[p] = new QHBoxLayout;
        supplies[p]->setSpacing(4);
        for (int i = 0; i < initial.wallsLeft[p]; ++i) {
            auto* wall = new QFrame(panel);
            wall->setObjectName("wall");
            wall->setFixedHeight(6);
            supplies[p]->addWidget(wall, 1);
        }
        players->addLayout(supplies[p], row + 1, 1, 1, 2);
    }
    players->setRowMinimumHeight(2, 10);
    return players;
}

std::optional<Level> MainWindow::selectedLevel() const {
    if (!mode->currentData().toBool())
        return std::nullopt;
    return static_cast<Level>(difficulty->currentData().toInt());
}

void MainWindow::startGame() {
    // changed() runs synchronously, so publish the applied selection first.
    activeLevel = selectedLevel();
    controller->newGame(activeLevel);
}

void MainWindow::dismissResult() {
    result->dismiss();
    mode->setEnabled(true);
    difficulty->setEnabled(mode->currentData().toBool());
    reset->setEnabled(true);
    reset->setFocus(Qt::OtherFocusReason);
}

void MainWindow::refreshStatus() {
    const GameState& state = controller->state();
    const int winner = state.winner();
    if (activeLevel && winner < 0) {
        // aiThinking() is false once the game ends. Remember the live assignment.
        computerSeat = controller->aiThinking() ? state.turn : 1 - state.turn;
        const int index = difficulty->findData(static_cast<int>(*activeLevel));
        names[1 - computerSeat]->setText(tr("You"));
        names[computerSeat]->setText(tr("Computer (%1)").arg(difficulty->itemText(index)));
    } else if (!activeLevel) {
        computerSeat = -1;
        names[0]->setText(tr("Player 1"));
        names[1]->setText(tr("Player 2"));
    }
    for (int p = 0; p < 2; ++p) {
        const int left = state.wallsLeft[p];
        counts[p]->setText(left == 1 ? tr("1 wall") : tr("%1 walls").arg(left));
        for (int i = 0; i < supplies[p]->count(); ++i)
            supplies[p]->itemAt(i)->widget()->setEnabled(i < left);
    }

    if (winner >= 0) {
        const bool lost = activeLevel && winner == computerSeat;
        status->setText(activeLevel ? (lost ? tr("Computer wins!") : tr("You win!"))
                                    : tr("Player %1 wins!").arg(winner + 1));
        // View Board keeps the match terminal, even if changed() fires again.
        if (!resultAnnounced) {
            resultAnnounced = true;
            mode->setEnabled(false);
            difficulty->setEnabled(false);
            reset->setEnabled(false);
            if (activeLevel) {
                result->present(winner, lost ? tr("Defeat!") : tr("Victory!"),
                                lost ? tr("The computer reached its goal first.")
                                     : tr("You defeated the computer."));
            } else {
                result->present(winner, tr("Player %1 Wins!").arg(winner + 1),
                                GameState::goalRow(winner) == 0 ? tr("First to the top row")
                                                               : tr("First to the bottom row"));
            }
        }
    } else {
        if (resultAnnounced) {
            resultAnnounced = false;
            dismissResult();
        }
        if (controller->aiThinking())
            status->setText(tr("Computer is thinking…"));
        else
            status->setText(activeLevel ? tr("Your turn") : tr("Player %1 to move").arg(state.turn + 1));
    }
    refreshHint();
}

void MainWindow::refreshHint() {
    dismiss->stop();
    if (selectedLevel() != activeLevel)
        hint->setText(tr("Choose New game to apply the new settings."));
    else if (controller->state().winner() >= 0)
        hint->setText(tr("Start a new game to play again."));
    else if (controller->aiThinking())
        hint->setText(tr("You play next. Your goal is the top row."));
    else {
        const GameState& state = controller->state();
        const QString goal = GameState::goalRow(state.turn) == 0
            ? tr("Click a ring. Aim for the top row.")
            : tr("Click a ring. Aim for the bottom row.");
        const QString walls = state.wallsLeft[state.turn] > 0
            ? tr("Click a gap to place a wall.") : tr("You have no walls left.");
        hint->setText(goal + QLatin1Char('\n') + walls);
    }
}

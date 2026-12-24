// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#include "localGameWindow.h"

#include <QDateTime>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QRandomGenerator>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <utility>

#include "../replayWindow/replayDialogs.h"
#include "../replayWindow/replayWindow.h"
#include "../utils/gameDisplay.hpp"
#include "core/bot.h"
#include "core/map.hpp"
#include "core/mapgen.hpp"
#include "core/player.hpp"
#include "ui/utils/surrenderConfirmDialog.hpp"

class LocalGameWindow::HumanPlayer final : public Player {
   public:
    explicit HumanPlayer(LocalGameWindow& window) : window(window) {}

    void init(index_t id, const GameConstantsPack&) noexcept override {
        playerId = id;
    }
    void requestMove(const BoardView& boardView,
                     const std::vector<RankItem>&) override {
        window.updateView(boardView);
    }
    using Player::surrender;
    index_t playerId = -1;

   private:
    LocalGameWindow& window;
};

LocalGameWindow::LocalGameWindow(QWidget* parent, const LocalGameConfig& config)
    : QDialog(parent), halfTurnDurationMs(500.0 / config.gameSpeed) {
    setWindowFlags(windowFlags() | Qt::WindowMaximizeButtonHint |
                   Qt::WindowMinimizeButtonHint);

    setWindowTitle("Local Game");
    QPalette pal = palette();
    pal.setColor(QPalette::Window, QColor(36, 36, 36));
    setPalette(pal);

    auto numPlayers = config.players.size();

    Board initialBoard;
    if (config.mapFilePath.isEmpty()) {
        const auto& map = config.randomMap;
        const quint64 seed =
            map.seed ? *map.seed : QRandomGenerator64::global()->generate();
        initialBoard = generateMap(config.mapWidth, config.mapHeight,
                                   numPlayers, seed, config.modifiers.cityState,
                                   map.placeSwamp, map.placeLookout,
                                   map.placeObservatory, map.mountainDensity);
    } else {
        QString errMsg;
        MapDocument mapDoc = openMap_v6(config.mapFilePath, errMsg);
        if (!errMsg.isEmpty()) {
            QMessageBox::critical(
                this, "Local Game",
                QString("Failed to load the selected map.\n%1").arg(errMsg));
            return;
        }
        initialBoard = std::move(mapDoc.board);
    }

    std::vector<Player*> players;
    std::vector<std::string> names;
    std::vector<ReplayPlayerKind> playerKinds;

    players.reserve(numPlayers);
    names.reserve(numPlayers);
    playerKinds.reserve(numPlayers);

    for (const QString& name : config.players) {
        names.push_back(name.toStdString());
        if (name == "Human") {
            humanPlayer = new HumanPlayer(*this);
            players.push_back(humanPlayer);
            playerKinds.push_back(ReplayPlayerKind::Human);
        } else {
            players.push_back(BotFactory::instance().create(names.back()));
            playerKinds.push_back(ReplayPlayerKind::Bot);
        }
    }

    game =
        std::make_unique<BasicGame>(std::move(players), std::move(names),
                                    std::move(initialBoard), config.modifiers);
    if (const int initResult = game->init()) {
        QString errMsg = "Failed to initialize local game.";
        if (initResult == 1) {
            errMsg = QString(
                         "The selected map does not have enough spawn points "
                         "or blank tiles to accommodate %1 players.")
                         .arg(numPlayers);
        }
        QMessageBox::critical(this, "Local Game", errMsg);
        return;
    }

    halfTurnTimer.setSingleShot(true);
    halfTurnTimer.setTimerType(Qt::PreciseTimer);
    connect(&halfTurnTimer, &QTimer::timeout, this,
            &LocalGameWindow::runHalfTurn);

    ReplayMetadata replayMeta;
    replayMeta.appVersion = QStringLiteral(APP_VERSION_STRING);
    replayMeta.recordedAt = QDateTime::currentDateTimeUtc();
    replayMeta.mapTitle = config.mapTitle.trimmed().isEmpty()
                              ? QStringLiteral("Random")
                              : config.mapTitle.trimmed();
    replayMeta.mapAuthor = config.mapAuthor.trimmed();
    replayMeta.initialSpeed =
        static_cast<uint32_t>(std::max(config.gameSpeed, 1));
    replayRecorder.begin(*game, std::move(replayMeta), std::move(playerKinds),
                         true, true);

    gameMap = new MapWidget(this, game->getBoard().getWidth(),
                            game->getBoard().getHeight());
    gameMap->installEventFilter(this);
    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(gameMap);

    turnBadge = new dark_ui::TurnBadge(this);

    chatBox = new ChatBoxWidget(this);
    chatBox->setInputEnabled(humanPlayer != nullptr);
    if (humanPlayer) {
        gameMap->bindMoveQueue(&humanPlayer->getMoveQueue());
        connect(chatBox, &ChatBoxWidget::messageSubmitted, this,
                [this](const QString& message) {
                    humanPlayer->sendMessage(message.toStdString());
                });
    }

    if (config.showAnalysis) {
        std::vector<QColor> colors;
        std::vector<QString> playerNames;
        for (index_t i = 0; i < game->getPlayerCount(); ++i) {
            colors.push_back(game_display::playerColor(i));
            playerNames.push_back(QString::fromStdString(game->getName(i)));
        }
        analysisChartWidget = new AnalysisChartWidget(
            this, game->getPlayerCount(), colors, playerNames);
    }

    setupPostGameBar();
    const bool showScores = !config.modifiers.silentWar;
    leaderboardWidget = new LeaderboardWidget(this);
    leaderboardWidget->setScoreVisibility(showScores, showScores);
    connect(leaderboardWidget, &LeaderboardWidget::preferredSizeChanged, this,
            &LocalGameWindow::positionFloatingWidgets);

    game->setEventCallback(
        [this](const GameEvent& event) { handleGameEvent(event); });
    updateLeaderboard(game->ranklist());
    resize(800, 600);
    positionFloatingWidgets();
    scheduleNextHalfTurn(0.0);
}

void LocalGameWindow::handleGameEvent(const GameEvent& event) {
    replayRecorder.recordEvent(event);
    chatBox->appendMessage(formatChatMessage(event));
}

ChatMessageEntry LocalGameWindow::formatChatMessage(
    const GameEvent& event) const {
    return game_display::formatGameEventMessage(
        event, [this](index_t id) { return playerDisplayName(id); });
}

QString LocalGameWindow::playerDisplayName(index_t playerId) const {
    return QString::fromStdString(game->getName(playerId));
}

void LocalGameWindow::updateView(const BoardView& boardView) {
    int height = gameMap->mapHeight();
    int width = gameMap->mapWidth();
    for (int r = 0; r < height; ++r) {
        for (int c = 0; c < width; ++c) {
            const TileView& tileView = boardView.tileAt(r + 1, c + 1);
            gameMap->tileAt(r, c) = game_display::toDisplayTile(tileView);
            if (tileView.type == TILE_GENERAL &&
                tileView.occupier == humanPlayer->playerId) {
                generalRow = r, generalCol = c;
            }
        }
    }
    gameMap->update();
}

void LocalGameWindow::runHalfTurn() {
    QElapsedTimer elapsedTimer;
    elapsedTimer.start();
    replayRecorder.recordBeforeStep(*game);
    game->step();
    replayRecorder.recordAfterStep(*game);
    const bool gameOver = game->isOver();
    if (gameOver || !humanPlayer || !game->isAlive(humanPlayer->playerId)) {
        gameMap->bindMoveQueue(nullptr);
        game_display::applyBoardView(*gameMap, game->fullView());
    }
    updateLeaderboard(game->ranklist());

    turnBadge->setText(game_display::formatTurnLabel(game->getCurTurn(),
                                                     game->getHalfTurnPhase()));

    double elapsedMs = static_cast<double>(elapsedTimer.nsecsElapsed()) / 1e6;

    if (gameOver) {
        gameMap->setFocusEnabled(false);
        postGameBar->show();
        positionFloatingWidgets();
        return;
    }

    scheduleNextHalfTurn(std::max(0.0, halfTurnDurationMs - elapsedMs));
}

void LocalGameWindow::scheduleNextHalfTurn(double delayMs) {
    halfTurnTimer.start(static_cast<int>(std::lround(delayMs)));
}

void LocalGameWindow::updateLeaderboard(const std::vector<RankItem>& rank) {
    if (analysisChartWidget != nullptr) {
        analysisChartWidget->updateAnalysis(rank);
    }
    leaderboardWidget->setRows(game_display::toLeaderboardRows(
        rank, [this](index_t id) { return playerDisplayName(id); }));
}

void LocalGameWindow::positionFloatingWidgets() {
    game_display::positionFloatingHud(
        {size(), turnBadge, postGameBar, leaderboardWidget, chatBox,
         analysisChartWidget, true, analysisChartWidget != nullptr});
}

void LocalGameWindow::setupPostGameBar() {
    QHBoxLayout* barLayout = nullptr;
    postGameBar = game_display::createFloatingToolbar(this, barLayout);

    btnWatchReplay = game_display::createHudButton("Watch Replay", postGameBar,
                                                   {}, false, true);
    connect(btnWatchReplay, &QPushButton::clicked, this,
            &LocalGameWindow::onWatchReplayRequested);
    barLayout->addWidget(btnWatchReplay);

    btnSaveReplay = game_display::createHudButton(
        "Save Replay", postGameBar, "Save replay file (.lgr) [Ctrl+S]");
    connect(btnSaveReplay, &QPushButton::clicked, this,
            &LocalGameWindow::onSaveReplayRequested);
    barLayout->addWidget(btnSaveReplay);

    postGameBar->hide();
}

void LocalGameWindow::onSaveReplayRequested() {
    const bool resumeTimer = halfTurnTimer.isActive();
    halfTurnTimer.stop();
    replayRecorder.updateFinalStateHash(*game);

    const QString savedPath =
        replay_dialogs::promptSaveReplay(this, replayRecorder.data());
    if (!savedPath.isEmpty()) {
        appendLocalSystemNotice(
            QString("Replay saved: %1").arg(QFileInfo(savedPath).fileName()));
    }

    if (resumeTimer) scheduleNextHalfTurn(halfTurnDurationMs);
}

void LocalGameWindow::onWatchReplayRequested() {
    replayRecorder.updateFinalStateHash(*game);

    ReplayWindow replayWindow(this, replayRecorder.buildReplay({true, true}));
    if (replayWindow.layout() == nullptr) return;
    replayWindow.setWindowIcon(this->windowIcon());
    replayWindow.exec();
}

void LocalGameWindow::appendLocalSystemNotice(const QString& text) {
    const GameEvent notice{game->getCurTurn(), game->getHalfTurnPhase(),
                           GameMessageText{-1, text.toStdString()}};
    chatBox->appendMessage(formatChatMessage(notice));
}

bool LocalGameWindow::eventFilter(QObject* watched, QEvent* event) {
    if (watched == gameMap && event->type() == QEvent::KeyPress) {
        QKeyEvent* keyEvent = static_cast<QKeyEvent*>(event);
        if ((keyEvent->modifiers() & Qt::ControlModifier) &&
            keyEvent->key() == Qt::Key_S) {
            onSaveReplayRequested();
            return true;
        }
        if (humanPlayer && (keyEvent->key() == Qt::Key_Return ||
                            keyEvent->key() == Qt::Key_Enter)) {
            chatBox->focusInput();
            return true;
        }
    }

    return QDialog::eventFilter(watched, event);
}

void LocalGameWindow::keyPressEvent(QKeyEvent* event) {
    if ((event->modifiers() & Qt::ControlModifier) &&
        event->key() == Qt::Key_S) {
        onSaveReplayRequested();
        return;
    }
    int key = event->key();
    if (humanPlayer && !game->isOver() &&
        game->isAlive(humanPlayer->playerId) && generalRow != -1) {
        if (key == Qt::Key_Escape) {
            SurrenderConfirmDialog dialog(this);
            const bool shouldSurrender = dialog.exec() == QDialog::Accepted;
            if (shouldSurrender && !game->isOver() &&
                game->isAlive(humanPlayer->playerId))
                humanPlayer->surrender();
            return;
        }
        if (key == Qt::Key_H) {
            gameMap->setFocusCell(generalRow, generalCol);
            return;
        }
        if (key == Qt::Key_G) {
            gameMap->centerOnCell(generalRow, generalCol);
            return;
        }
    }
    QDialog::keyPressEvent(event);
}

void LocalGameWindow::resizeEvent(QResizeEvent* event) {
    QDialog::resizeEvent(event);
    positionFloatingWidgets();
}

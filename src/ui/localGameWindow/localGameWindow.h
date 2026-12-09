// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QDialog>
#include <QEvent>
#include <QFrame>
#include <QKeyEvent>
#include <QPushButton>
#include <QResizeEvent>
#include <QString>
#include <QTimer>
#include <QWidget>
#include <vector>

#include "../analysisChartWidget/analysisChartWidget.h"
#include "../chatBoxWidget/chatBoxWidget.h"
#include "../leaderboardWidget/leaderboardWidget.h"
#include "../localGameDialog/localGameDialog.h"
#include "../mapWidget/mapWidget.h"
#include "../utils/darkWidgets.hpp"
#include "core/game.hpp"
#include "core/player.hpp"
#include "core/replay.hpp"

// Helper class
class HumanPlayer : public Player {
   public:
    void init(index_t playerId, const GameConstantsPack&) noexcept override {
        this->playerId = playerId;
    }
    void requestMove(const BoardView& boardView,
                     const std::vector<RankItem>&) override {
        if (boardViewHandler) {
            boardViewHandler(boardView);
        }
    }
    constexpr std::deque<Move>* getMoveQueue() noexcept { return &moveQueue; }
    void setBoardViewHandler(
        std::function<void(const BoardView&)> boardViewHandler) noexcept {
        this->boardViewHandler = std::move(boardViewHandler);
    }

    index_t playerId = -1;

   private:
    std::function<void(const BoardView&)> boardViewHandler;
};

class LocalGameWindow : public QDialog {
    Q_OBJECT

   public:
    explicit LocalGameWindow(QWidget* parent, const LocalGameConfig& config);
    ~LocalGameWindow() override;

   private:
    bool canHumanChat() const noexcept;
    void handleChatSubmission(const QString& message);
    void handleGameEvent(const GameEvent& event);
    ChatMessageEntry formatChatMessage(const GameEvent& event) const;
    QString playerDisplayName(index_t playerId) const;
    void updateView(const BoardView& boardView);
    void updateLeaderboard(const std::vector<RankItem>& rank);
    void runHalfTurn();
    void scheduleNextHalfTurn(double delayMs);
    void stopGameLoop();
    void positionFloatingWidgets();
    void setupPostGameBar();
    void onSaveReplayRequested();
    void onWatchReplayRequested();
    void appendLocalSystemNotice(const QString& text);

   protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

    MapWidget* gameMap = nullptr;
    ChatBoxWidget* chatBox = nullptr;
    LeaderboardWidget* leaderboardWidget = nullptr;
    AnalysisChartWidget* analysisChartWidget = nullptr;
    HumanPlayer* humanPlayer = nullptr;
    BasicGame* game = nullptr;
    QTimer* halfTurnTimer = nullptr;
    dark_ui::TurnBadge* turnBadge = nullptr;
    QFrame* postGameBar = nullptr;
    QPushButton* btnWatchReplay = nullptr;
    QPushButton* btnSaveReplay = nullptr;
    ReplayRecorder replayRecorder;
    bool gameRunning = false;
    double halfTurnDurationMs = 500.0;

    index_t humanPlayerId = -2;
    int generalRow = -1, generalCol = -1;
};

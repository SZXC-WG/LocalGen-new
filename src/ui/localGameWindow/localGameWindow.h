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
#include <memory>
#include <span>
#include <vector>

#include "../analysisChartWidget/analysisChartWidget.h"
#include "../chatBoxWidget/chatBoxWidget.h"
#include "../leaderboardWidget/leaderboardWidget.h"
#include "../localGameDialog/localGameDialog.h"
#include "../mapWidget/mapWidget.h"
#include "../utils/darkWidgets.hpp"
#include "core/game.hpp"
#include "core/replay.hpp"

class LocalGameWindow : public QDialog {
    Q_OBJECT

   public:
    explicit LocalGameWindow(QWidget* parent, const LocalGameConfig& config);

   private:
    class HumanPlayer;

    void handleGameEvent(const GameEvent& event);
    ChatMessageEntry formatChatMessage(const GameEvent& event) const;
    QString playerDisplayName(index_t playerId) const;
    void updateView(const BoardView& boardView);
    void updateLeaderboard(std::span<const RankItem> rank);
    void runHalfTurn();
    void scheduleNextHalfTurn(double delayMs);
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
    std::unique_ptr<BasicGame> game;
    QTimer halfTurnTimer;
    dark_ui::TurnBadge* turnBadge = nullptr;
    QFrame* postGameBar = nullptr;
    QPushButton* btnWatchReplay = nullptr;
    QPushButton* btnSaveReplay = nullptr;
    ReplayRecorder replayRecorder;
    const double halfTurnDurationMs;
    int generalRow = -1, generalCol = -1;
};

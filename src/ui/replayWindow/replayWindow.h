// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QComboBox>
#include <QDialog>
#include <QEvent>
#include <QFrame>
#include <QIcon>
#include <QKeyEvent>
#include <QLabel>
#include <QPushButton>
#include <QResizeEvent>
#include <QString>
#include <QTimer>
#include <QWidget>
#include <cstddef>
#include <cstdint>

#include "../analysisChartWidget/analysisChartWidget.h"
#include "../chatBoxWidget/chatBoxWidget.h"
#include "../leaderboardWidget/leaderboardWidget.h"
#include "../mapWidget/mapWidget.h"
#include "../utils/darkWidgets.hpp"
#include "core/replay.hpp"
#include "replayTimelineSlider.h"

/// Interactive replay viewer supporting playback speed controls, scrubbing with
/// event markers, per-player fog-of-war POV switching, analysis chart seeking,
/// and optional move-queue overlays.
class ReplayWindow : public QDialog {
    Q_OBJECT

   public:
    explicit ReplayWindow(QWidget* parent, ReplayData replay,
                          QString sourceFilePath = QString());
    ~ReplayWindow() override;

   protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

   private:
    bool applyLoadedReplay(ReplayData replay, const QString& sourceFilePath,
                           QString& errMsg);
    void setupUi();
    void rebuildDynamicWidgets();
    void updateWindowTitle();

    void startPlayback();
    void pausePlayback();
    void togglePlayback();
    void scheduleNextTick(double delayMs);
    void onPlaybackTick();
    void stepBy(int deltaHalfTurns);
    void seekToHalfTurn(turn_t targetHalfTurn);
    void adjustSpeedStep(int deltaIndex);
    void cyclePov();
    void setPovMask(uint16_t mask);
    void pruneDeadPovPlayers();
    uint16_t alivePlayersMask() const noexcept;

    void refreshDisplay();
    void refreshMapView();
    void refreshMoveOverlays();
    void refreshLeaderboard();
    void refreshChatEvents();
    void refreshTurnIndicators();
    void updatePlayButtonVisual();
    void positionFloatingWidgets();

    void showMatchInfoDialog();
    void warnIfIncompatible();
    void onSaveReplayClicked();
    void onOpenReplayClicked();

    QString playerDisplayName(index_t playerId) const;
    double currentHalfTurnDurationMs() const noexcept;

    ReplayEngine engine;
    QString currentFilePath;

    // Main viewport + floating HUD
    QWidget* viewportContainer = nullptr;
    MapWidget* gameMap = nullptr;
    dark_ui::TurnBadge* turnBadge = nullptr;
    QFrame* topToolbar = nullptr;
    QPushButton* btnToggleQueues = nullptr;
    QPushButton* btnInfo = nullptr;
    QPushButton* btnSave = nullptr;
    QPushButton* btnOpen = nullptr;
    LeaderboardWidget* leaderboardWidget = nullptr;
    ChatBoxWidget* chatBox = nullptr;
    AnalysisChartWidget* analysisChartWidget = nullptr;

    // Bottom playback control bar
    QFrame* controlBar = nullptr;
    QPushButton* btnJumpStart = nullptr;
    QPushButton* btnStepBack = nullptr;
    QPushButton* btnPlayPause = nullptr;
    QPushButton* btnStepForward = nullptr;
    QPushButton* btnJumpEnd = nullptr;
    ReplayTimelineSlider* timelineSlider = nullptr;
    QLabel* progressLabel = nullptr;
    QComboBox* speedCombo = nullptr;
    QPushButton* btnToggleChat = nullptr;
    QPushButton* btnToggleChart = nullptr;
    QIcon playIcon;
    QIcon pauseIcon;

    // Playback state
    QTimer* playbackTimer = nullptr;
    bool playing = false;
    bool wasPlayingBeforeScrub = false;
    uint16_t povMask = 0;  // 0 = Full Map; non-zero = union of checked players
    bool showMoveQueues = false;
    bool showChatPanel = true;
    bool showChartPanel = true;
    std::size_t displayedEventCount = 0;
};

// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#include "replayWindow.h"

#include <QElapsedTimer>
#include <QFileInfo>
#include <QFont>
#include <QHBoxLayout>
#include <QIcon>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QPolygonF>
#include <QStringList>
#include <QVBoxLayout>
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <utility>

#include "../utils/comboBoxPopupCompatibility.hpp"
#include "../utils/darkWidgets.hpp"
#include "../utils/gameDisplay.hpp"
#include "core/replayIO.hpp"
#include "replayDialogs.h"

namespace {

constexpr std::array<double, 8> kSpeedPresets = {0.5, 1.0,  2.0,  4.0,
                                                 8.0, 16.0, 32.0, 64.0};

enum class TransportIcon {
    JumpStart,
    StepBack,
    Play,
    Pause,
    StepForward,
    JumpEnd,
};

QIcon makeTransportIcon(TransportIcon kind, const QColor& color) {
    QPixmap pixmap(36, 36);
    pixmap.setDevicePixelRatio(2.0);
    pixmap.fill(Qt::transparent);

    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.scale(18.0 / 32.0, 18.0 / 32.0);
    p.setPen(Qt::NoPen);
    p.setBrush(color);

    auto drawTri = [&](QPointF a, QPointF b, QPointF c) {
        p.drawPolygon(QPolygonF{a, b, c});
    };

    switch (kind) {
        case TransportIcon::JumpStart:
            p.drawRoundedRect(QRectF(6, 7, 3.5, 18), 1.5, 1.5);
            drawTri({25, 7.5}, {11.5, 16}, {25, 24.5});
            break;
        case TransportIcon::StepBack:
            drawTri({22, 8}, {9, 16}, {22, 24});
            break;
        case TransportIcon::Play:
            drawTri({10, 6.5}, {25, 16}, {10, 25.5});
            break;
        case TransportIcon::Pause:
            p.drawRoundedRect(QRectF(9, 7, 5, 18), 1.8, 1.8);
            p.drawRoundedRect(QRectF(18, 7, 5, 18), 1.8, 1.8);
            break;
        case TransportIcon::StepForward:
            drawTri({10, 8}, {23, 16}, {10, 24});
            break;
        case TransportIcon::JumpEnd:
            drawTri({7, 7.5}, {20.5, 16}, {7, 24.5});
            p.drawRoundedRect(QRectF(22.5, 7, 3.5, 18), 1.5, 1.5);
            break;
    }
    return QIcon(pixmap);
}

QString formatSpeedLabel(double speed) {
    return (speed < 1.0
                ? QString::number(speed, 'g', 2)
                : QString::number(static_cast<int>(std::lround(speed)))) +
           "x";
}

}  // namespace

ReplayWindow::ReplayWindow(QWidget* parent, ReplayData replay,
                           QString sourceFilePath)
    : QDialog(parent) {
    setWindowFlags(windowFlags() | Qt::WindowMaximizeButtonHint |
                   Qt::WindowMinimizeButtonHint);

    QPalette pal = palette();
    pal.setColor(QPalette::Window, QColor(36, 36, 36));
    setPalette(pal);
    setFocusPolicy(Qt::StrongFocus);
    setMinimumSize(640, 480);

    QString errMsg;
    if (!engine.load(std::move(replay), errMsg)) {
        QMessageBox::critical(
            this, "Load Replay",
            QString("Failed to initialize replay.\n%1").arg(errMsg));
        return;
    }
    currentFilePath = std::move(sourceFilePath);

    setupUi();
    rebuildDynamicWidgets();
    updateWindowTitle();
    resize(1024, 720);
    positionFloatingWidgets();
    warnIfIncompatible();

    if (engine.totalHalfTurns() > 0) startPlayback();
}

ReplayWindow::~ReplayWindow() { pausePlayback(); }

void ReplayWindow::setupUi() {
    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    // 1. Viewport area (MapWidget + floating HUD panels)
    viewportContainer = new QWidget(this);
    viewportContainer->installEventFilter(this);
    auto* viewportLayout = new QVBoxLayout(viewportContainer);
    viewportLayout->setContentsMargins(0, 0, 0, 0);
    viewportLayout->setSpacing(0);

    const Board& initialBoard = engine.data().initialBoard;
    gameMap = new MapWidget(viewportContainer, initialBoard.getWidth(),
                            initialBoard.getHeight(), false, 48);
    viewportLayout->addWidget(gameMap);
    rootLayout->addWidget(viewportContainer, 1);

    turnBadge = new dark_ui::TurnBadge(viewportContainer);

    QHBoxLayout* toolbarLayout = nullptr;
    topToolbar =
        game_display::createFloatingToolbar(viewportContainer, toolbarLayout);

    btnToggleQueues = game_display::createHudButton(
        "Queues", topToolbar, "Toggle player move queue arrows [Q]", true);
    connect(btnToggleQueues, &QPushButton::toggled, this, [this](bool checked) {
        showMoveQueues = checked;
        refreshMoveOverlays();
    });
    btnInfo = game_display::createHudButton("Info", topToolbar,
                                            "View match details & modifiers");
    connect(btnInfo, &QPushButton::clicked, this,
            &ReplayWindow::showMatchInfoDialog);
    btnSave = game_display::createHudButton("Save", topToolbar,
                                            "Save replay file [Ctrl+S]");
    connect(btnSave, &QPushButton::clicked, this,
            &ReplayWindow::onSaveReplayClicked);
    btnOpen = game_display::createHudButton(
        "Open", topToolbar, "Open another replay file [Ctrl+O]");
    connect(btnOpen, &QPushButton::clicked, this,
            &ReplayWindow::onOpenReplayClicked);
    for (QPushButton* btn : {btnToggleQueues, btnInfo, btnSave, btnOpen}) {
        toolbarLayout->addWidget(btn);
    }

    leaderboardWidget = new LeaderboardWidget(viewportContainer);
    leaderboardWidget->setScoreVisibility(true, true);
    leaderboardWidget->setPovSelectionEnabled(true);
    connect(leaderboardWidget, &LeaderboardWidget::preferredSizeChanged, this,
            &ReplayWindow::positionFloatingWidgets);
    connect(leaderboardWidget, &LeaderboardWidget::povMaskChanged, this,
            [this](uint16_t mask) { setPovMask(mask); });

    chatBox = new ChatBoxWidget(viewportContainer);
    chatBox->setInputEnabled(false);

    analysisChartWidget = new AnalysisChartWidget(viewportContainer);
    analysisChartWidget->setSeekEnabled(true);
    connect(analysisChartWidget, &AnalysisChartWidget::stepSeekRequested, this,
            [this](int step) {
                seekToHalfTurn(static_cast<turn_t>(std::max(0, step)));
            });

    // 2. Bottom Playback Control Bar
    controlBar = new dark_ui::SurfaceFrame(
        dark_ui::theme::kBarBg, dark_ui::theme::kBorderSubtle, 0.0, true, this);
    controlBar->setObjectName("replayControlBar");
    controlBar->setFixedHeight(54);

    auto* controlLayout = new QHBoxLayout(controlBar);
    controlLayout->setContentsMargins(12, 8, 12, 8);
    controlLayout->setSpacing(6);

    playIcon = makeTransportIcon(TransportIcon::Play, Qt::white);
    pauseIcon = makeTransportIcon(TransportIcon::Pause, Qt::white);

    auto makeTransportBtn = [&](const QIcon& icon, const QString& tip,
                                int width = 34, bool primary = false) {
        auto* btn =
            game_display::createHudButton({}, controlBar, tip, false, primary);
        btn->setFixedSize(width, 34);
        btn->setIcon(icon);
        btn->setIconSize(QSize(18, 18));
        controlLayout->addWidget(btn);
        return btn;
    };

    const QColor iconTint(240, 244, 248);
    btnJumpStart =
        makeTransportBtn(makeTransportIcon(TransportIcon::JumpStart, iconTint),
                         "Jump to start [Home]");
    btnStepBack =
        makeTransportBtn(makeTransportIcon(TransportIcon::StepBack, iconTint),
                         "Step back 1 half-turn [Left] (Shift: 5 turns)");
    btnPlayPause = makeTransportBtn(playIcon, "Play / Pause [Space]", 42, true);
    btnStepForward = makeTransportBtn(
        makeTransportIcon(TransportIcon::StepForward, iconTint),
        "Step forward 1 half-turn [Right] (Shift: 5 turns)");
    btnJumpEnd =
        makeTransportBtn(makeTransportIcon(TransportIcon::JumpEnd, iconTint),
                         "Jump to end [End]");

    connect(btnJumpStart, &QPushButton::clicked, this, [this] {
        pausePlayback();
        seekToHalfTurn(0);
    });
    connect(btnStepBack, &QPushButton::clicked, this, [this] {
        pausePlayback();
        stepBy(-1);
    });
    connect(btnPlayPause, &QPushButton::clicked, this,
            &ReplayWindow::togglePlayback);
    connect(btnStepForward, &QPushButton::clicked, this, [this] {
        pausePlayback();
        stepBy(1);
    });
    connect(btnJumpEnd, &QPushButton::clicked, this, [this] {
        pausePlayback();
        seekToHalfTurn(engine.totalHalfTurns());
    });
    controlLayout->addSpacing(6);

    timelineSlider = new ReplayTimelineSlider(controlBar);
    connect(timelineSlider, &ReplayTimelineSlider::scrubStarted, this, [this] {
        wasPlayingBeforeScrub = playing;
        pausePlayback();
    });
    connect(timelineSlider, &ReplayTimelineSlider::seekRequested, this,
            [this](int val) { seekToHalfTurn(static_cast<turn_t>(val)); });
    connect(timelineSlider, &ReplayTimelineSlider::scrubFinished, this, [this] {
        if (wasPlayingBeforeScrub &&
            engine.currentHalfTurn() < engine.totalHalfTurns()) {
            startPlayback();
        }
        wasPlayingBeforeScrub = false;
    });
    controlLayout->addWidget(timelineSlider, 1);

    progressLabel = new QLabel("0 / 0", controlBar);
    progressLabel->setFont(QFont("Quicksand", 10, QFont::Bold));
    dark_ui::setLabelColor(progressLabel, QColor(224, 230, 236));
    progressLabel->setAlignment(Qt::AlignCenter);
    progressLabel->setMinimumWidth(86);
    controlLayout->addWidget(progressLabel);

    speedCombo = new dark_ui::DarkComboBox(controlBar);
    speedCombo->setFont(QFont("Quicksand", 10, QFont::Bold));
    speedCombo->setFixedWidth(74);
    speedCombo->setFocusPolicy(Qt::NoFocus);
    speedCombo->setToolTip("Playback speed [Up / Down]");
    ComboBoxPopupCompatibility::configureForManagedPopup(speedCombo, 10);
    for (double speed : kSpeedPresets) {
        speedCombo->addItem(formatSpeedLabel(speed), speed);
    }
    controlLayout->addWidget(speedCombo);

    btnToggleChat = game_display::createHudButton(
        "Chat", controlBar, "Show / hide chat & event log [M]", true);
    btnToggleChat->setChecked(true);
    connect(btnToggleChat, &QPushButton::toggled, this, [this](bool checked) {
        showChatPanel = checked;
        positionFloatingWidgets();
    });
    controlLayout->addWidget(btnToggleChat);

    btnToggleChart = game_display::createHudButton(
        "Chart", controlBar, "Show / hide analysis chart [A]", true);
    btnToggleChart->setChecked(true);
    connect(btnToggleChart, &QPushButton::toggled, this, [this](bool checked) {
        showChartPanel = checked;
        positionFloatingWidgets();
    });
    controlLayout->addWidget(btnToggleChart);

    rootLayout->addWidget(controlBar);
    setLayout(rootLayout);

    playbackTimer = new QTimer(this);
    playbackTimer->setSingleShot(true);
    playbackTimer->setTimerType(Qt::PreciseTimer);
    connect(playbackTimer, &QTimer::timeout, this,
            &ReplayWindow::onPlaybackTick);
}

void ReplayWindow::rebuildDynamicWidgets() {
    const ReplayData& data = engine.data();

    if (gameMap->mapWidth() != data.initialBoard.getWidth() ||
        gameMap->mapHeight() != data.initialBoard.getHeight()) {
        gameMap->realloc(data.initialBoard.getWidth(),
                         data.initialBoard.getHeight());
        gameMap->fitCenter();
    }

    povMask = 0;
    leaderboardWidget->setPovMask(0);

    const bool hasQueues = data.hasMoveQueues();
    btnToggleQueues->setVisible(hasQueues);
    btnToggleQueues->setEnabled(hasQueues);
    btnToggleQueues->blockSignals(true);
    showMoveQueues = hasQueues;
    btnToggleQueues->setChecked(hasQueues);
    btnToggleQueues->blockSignals(false);

    // Pick speed preset closest to recorded initialSpeed
    const double targetLog = std::log2(static_cast<double>(
        std::max<uint32_t>(data.metadata.initialSpeed, 1u)));
    const auto bestIt = std::ranges::min_element(
        kSpeedPresets, {},
        [&](double s) { return std::abs(std::log2(s) - targetLog); });
    speedCombo->setCurrentIndex(
        static_cast<int>(bestIt - kSpeedPresets.begin()));

    timelineSlider->setMaximum(static_cast<int>(engine.totalHalfTurns()));
    timelineSlider->setValue(0);

    std::vector<ReplayTimelineSlider::Marker> sliderMarkers;
    sliderMarkers.reserve(engine.markers().size());
    for (const ReplayTimelineMarker& m : engine.markers()) {
        const int pos = static_cast<int>(m.halfTurn);
        switch (m.kind) {
            case ReplayTimelineMarker::Kind::Capture:
                sliderMarkers.push_back(
                    {pos, game_display::playerColor(m.primaryPlayer),
                     QString("%1 captured %2")
                         .arg(playerDisplayName(m.primaryPlayer),
                              playerDisplayName(m.secondaryPlayer)),
                     1});
                break;
            case ReplayTimelineMarker::Kind::Surrender:
                sliderMarkers.push_back(
                    {pos, QColor(170, 178, 188),
                     QString("%1 surrendered")
                         .arg(playerDisplayName(m.primaryPlayer)),
                     0});
                break;
            case ReplayTimelineMarker::Kind::Win:
                sliderMarkers.push_back(
                    {pos, QColor(255, 209, 102),
                     QString("%1 wins!")
                         .arg(playerDisplayName(m.primaryPlayer)),
                     2});
                break;
        }
    }
    timelineSlider->setMarkers(std::move(sliderMarkers));

    std::vector<QColor> colors;
    std::vector<QString> playerNames;
    colors.reserve(static_cast<std::size_t>(data.playerCount()));
    playerNames.reserve(static_cast<std::size_t>(data.playerCount()));
    for (index_t i = 0; i < data.playerCount(); ++i) {
        colors.push_back(game_display::playerColor(i));
        playerNames.push_back(playerDisplayName(i));
    }
    analysisChartWidget->reset(static_cast<std::size_t>(data.playerCount()),
                               colors, playerNames);
    analysisChartWidget->loadHistory(engine.rankHistory());

    chatBox->clearMessages();
    displayedEventCount = 0;
    refreshDisplay();
    positionFloatingWidgets();
}

void ReplayWindow::updateWindowTitle() {
    const QString mapTitle = engine.data().metadata.mapTitle.trimmed();
    QString title = "Replay";
    if (!mapTitle.isEmpty()) {
        title += " - " + mapTitle;
    } else if (!currentFilePath.isEmpty()) {
        title += " - " + QFileInfo(currentFilePath).fileName();
    }
    setWindowTitle(title);
}

void ReplayWindow::startPlayback() {
    if (!engine.isLoaded() || engine.totalHalfTurns() == 0) return;
    if (engine.currentHalfTurn() >= engine.totalHalfTurns()) seekToHalfTurn(0);
    playing = true;
    updatePlayButtonVisual();
    scheduleNextTick(currentHalfTurnDurationMs());
}

void ReplayWindow::pausePlayback() {
    playing = false;
    if (playbackTimer != nullptr) playbackTimer->stop();
    updatePlayButtonVisual();
}

void ReplayWindow::togglePlayback() {
    playing ? pausePlayback() : startPlayback();
}

void ReplayWindow::scheduleNextTick(double delayMs) {
    if (!playing || playbackTimer == nullptr) return;
    playbackTimer->start(std::max(1, static_cast<int>(std::lround(delayMs))));
}

void ReplayWindow::onPlaybackTick() {
    if (!playing || !engine.isLoaded()) return;

    QElapsedTimer elapsed;
    elapsed.start();
    if (!engine.stepForward()) {
        pausePlayback();
        return;
    }
    refreshDisplay();
    if (engine.currentHalfTurn() >= engine.totalHalfTurns()) {
        pausePlayback();
        return;
    }

    const double elapsedMs = static_cast<double>(elapsed.nsecsElapsed()) / 1e6;
    scheduleNextTick(std::max(0.0, currentHalfTurnDurationMs() - elapsedMs));
}

void ReplayWindow::stepBy(int deltaHalfTurns) {
    if (!engine.isLoaded()) return;
    const int64_t next = std::clamp<int64_t>(
        static_cast<int64_t>(engine.currentHalfTurn()) + deltaHalfTurns, 0,
        static_cast<int64_t>(engine.totalHalfTurns()));
    seekToHalfTurn(static_cast<turn_t>(next));
}

void ReplayWindow::seekToHalfTurn(turn_t targetHalfTurn) {
    if (!engine.isLoaded()) return;
    engine.seekTo(targetHalfTurn);
    refreshDisplay();
    if (playing && engine.currentHalfTurn() >= engine.totalHalfTurns()) {
        pausePlayback();
    }
}

void ReplayWindow::adjustSpeedStep(int deltaIndex) {
    speedCombo->setCurrentIndex(std::clamp(
        speedCombo->currentIndex() + deltaIndex, 0, speedCombo->count() - 1));
}

uint16_t ReplayWindow::alivePlayersMask() const noexcept {
    if (!engine.isLoaded()) return 0;
    uint16_t mask = 0;
    for (index_t i = 0; i < engine.data().playerCount(); ++i) {
        if (engine.isAlive(i)) mask |= static_cast<uint16_t>(1u << i);
    }
    return mask;
}

void ReplayWindow::cyclePov() {
    const index_t count = engine.data().playerCount();
    if (count <= 0) return;

    index_t start = 0;
    if (povMask != 0) {
        if (!std::has_single_bit(povMask)) {
            setPovMask(0);
            return;
        }
        start = static_cast<index_t>(std::countr_zero(povMask)) + 1;
    }
    for (index_t p = start; p < count; ++p) {
        if (engine.isAlive(p)) {
            setPovMask(static_cast<uint16_t>(1u << p));
            return;
        }
    }
    setPovMask(0);
}

void ReplayWindow::setPovMask(uint16_t mask) {
    const uint16_t clamped = static_cast<uint16_t>(mask & alivePlayersMask());
    if (clamped == povMask) return;
    povMask = clamped;
    leaderboardWidget->setPovMask(povMask);
    refreshMapView();
    refreshMoveOverlays();
}

void ReplayWindow::pruneDeadPovPlayers() {
    const uint16_t nextMask =
        static_cast<uint16_t>(povMask & alivePlayersMask());
    if (nextMask != povMask) {
        povMask = nextMask;
        leaderboardWidget->setPovMask(povMask);
    }
}

void ReplayWindow::refreshDisplay() {
    pruneDeadPovPlayers();
    refreshMapView();
    refreshMoveOverlays();
    refreshLeaderboard();
    refreshChatEvents();
    refreshTurnIndicators();
}

void ReplayWindow::refreshMapView() {
    game_display::applyBoardView(*gameMap, engine.viewForMask(povMask));
}

void ReplayWindow::refreshMoveOverlays() {
    if (!showMoveQueues || !engine.data().hasMoveQueues()) {
        gameMap->clearMoveOverlays();
        return;
    }

    const QColor arrowColor =
        std::has_single_bit(povMask) ? Qt::white : QColor(255, 255, 255, 225);
    std::vector<MoveOverlay> overlays;
    for (const ReplayPlayerQueueEntry& pq : engine.currentMoveQueues()) {
        if (pq.queue.empty()) continue;
        if (povMask != 0 &&
            (pq.player < 0 || pq.player >= 16 ||
             (povMask & static_cast<uint16_t>(1u << pq.player)) == 0)) {
            continue;
        }
        overlays.push_back({arrowColor, pq.queue});
    }
    gameMap->setMoveOverlays(std::move(overlays));
}

void ReplayWindow::refreshLeaderboard() {
    leaderboardWidget->setRows(game_display::toLeaderboardRows(
        engine.currentRanklist(),
        [this](index_t id) { return playerDisplayName(id); }));
}

void ReplayWindow::refreshChatEvents() {
    const auto& events = engine.events();
    const std::size_t targetCount = static_cast<std::size_t>(
        std::ranges::upper_bound(events, engine.currentHalfTurn(), {},
                                 &ReplayTimelineEvent::visibleAtHalfTurn) -
        events.begin());
    if (targetCount == displayedEventCount) return;

    const std::size_t maxKeep =
        static_cast<std::size_t>(ChatBoxWidget::historyCapacity());
    const bool rebuild = targetCount < displayedEventCount ||
                         (targetCount - displayedEventCount) > maxKeep;
    const std::size_t startIdx =
        rebuild ? (targetCount > maxKeep ? targetCount - maxKeep : 0)
                : displayedEventCount;
    if (rebuild) chatBox->clearMessages();

    auto nameLookup = [this](index_t pid) { return playerDisplayName(pid); };
    for (std::size_t i = startIdx; i < targetCount; ++i) {
        chatBox->appendMessage(
            game_display::formatGameEventMessage(events[i].event, nameLookup));
    }
    displayedEventCount = targetCount;
}

void ReplayWindow::refreshTurnIndicators() {
    const QSize oldSize = turnBadge->size();
    turnBadge->setText(game_display::formatTurnLabel(
        engine.currentTurn(), engine.currentHalfTurnPhase()));
    if (turnBadge->size() != oldSize) {
        positionFloatingWidgets();
    }

    timelineSlider->setValue(static_cast<int>(engine.currentHalfTurn()));
    progressLabel->setText(QString("%1 / %2").arg(
        game_display::formatCompactTurn(engine.currentHalfTurn()),
        game_display::formatCompactTurn(engine.totalHalfTurns())));
    if (analysisChartWidget != nullptr) {
        analysisChartWidget->setCurrentStep(
            static_cast<int>(engine.currentHalfTurn()));
    }
}

void ReplayWindow::updatePlayButtonVisual() {
    if (btnPlayPause == nullptr) return;
    btnPlayPause->setIcon(playing ? pauseIcon : playIcon);
    btnPlayPause->setToolTip(playing ? "Pause [Space]" : "Play [Space]");
}

void ReplayWindow::positionFloatingWidgets() {
    if (viewportContainer == nullptr) return;
    game_display::positionFloatingHud(
        {viewportContainer->size(), turnBadge, topToolbar, leaderboardWidget,
         chatBox, analysisChartWidget, showChatPanel, showChartPanel});
}

void ReplayWindow::showMatchInfoDialog() {
    const bool wasPlaying = playing;
    pausePlayback();
    replay_dialogs::showReplayInfoDialog(this, engine.data(),
                                         engine.hasRulesVersionMismatch(),
                                         engine.hasStateHashMismatch());
    if (wasPlaying) startPlayback();
}

void ReplayWindow::warnIfIncompatible() {
    if (!engine.hasRulesVersionMismatch() && !engine.hasStateHashMismatch()) {
        return;
    }
    QStringList lines;
    if (engine.hasRulesVersionMismatch()) {
        lines << QString(
                     "This replay was recorded under rules v%1 (current "
                     "engine is v%2).")
                     .arg(engine.data().metadata.rulesVersion)
                     .arg(REPLAY_RULES_VERSION);
    }
    if (engine.hasStateHashMismatch()) {
        lines << QStringLiteral(
            "Final state checksum mismatch detected — simulation may have "
            "diverged from the original match.");
    }
    QMessageBox::warning(this, QStringLiteral("Replay Compatibility"),
                         lines.join('\n'));
}

void ReplayWindow::onSaveReplayClicked() {
    const bool wasPlaying = playing;
    pausePlayback();

    const QString savedPath = replay_dialogs::promptSaveReplay(
        this, engine.data(),
        {engine.data().hasChat(), engine.data().hasMoveQueues()});
    if (!savedPath.isEmpty()) {
        currentFilePath = savedPath;
        updateWindowTitle();
    }
    if (wasPlaying) startPlayback();
}

void ReplayWindow::onOpenReplayClicked() {
    const bool wasPlaying = playing;
    pausePlayback();

    const QString filename = replay_dialogs::promptOpenReplayFile(this);
    QString errMsg;
    if (!filename.isEmpty()) {
        ReplayData loaded = loadReplay(filename, errMsg);
        if (errMsg.isEmpty() &&
            applyLoadedReplay(std::move(loaded), filename, errMsg)) {
            if (engine.totalHalfTurns() > 0) startPlayback();
            return;
        }
        QMessageBox::critical(this, QStringLiteral("Load Replay"), errMsg);
    }
    if (wasPlaying) startPlayback();
}

bool ReplayWindow::applyLoadedReplay(ReplayData replay,
                                     const QString& sourceFilePath,
                                     QString& errMsg) {
    ReplayEngine nextEngine;
    if (!nextEngine.load(std::move(replay), errMsg)) return false;

    engine = std::move(nextEngine);
    currentFilePath = sourceFilePath;
    rebuildDynamicWidgets();
    updateWindowTitle();
    warnIfIncompatible();
    return true;
}

QString ReplayWindow::playerDisplayName(index_t playerId) const {
    const ReplayData& data = engine.data();
    return playerId >= 0 && playerId < data.playerCount()
               ? QString::fromStdString(data.players[playerId].name)
               : QString("Player %1").arg(playerId);
}

double ReplayWindow::currentHalfTurnDurationMs() const noexcept {
    const double speed =
        speedCombo != nullptr ? speedCombo->currentData().toDouble() : 1.0;
    return 500.0 / std::max(speed, 0.25);
}

bool ReplayWindow::eventFilter(QObject* watched, QEvent* event) {
    if (watched == viewportContainer && event->type() == QEvent::Resize) {
        positionFloatingWidgets();
    }
    return QDialog::eventFilter(watched, event);
}

void ReplayWindow::keyPressEvent(QKeyEvent* event) {
    const int key = event->key();
    const bool ctrl = (event->modifiers() & Qt::ControlModifier) != 0;
    const bool shift = (event->modifiers() & Qt::ShiftModifier) != 0;

    if (ctrl) {
        if (key == Qt::Key_S) {
            onSaveReplayClicked();
            return;
        }
        if (key == Qt::Key_O) {
            onOpenReplayClicked();
            return;
        }
    }

    switch (key) {
        case Qt::Key_Space: togglePlayback(); return;
        case Qt::Key_Left:
        case Qt::Key_Comma:
            pausePlayback();
            stepBy(shift ? -10 : -1);
            return;
        case Qt::Key_Right:
        case Qt::Key_Period:
            pausePlayback();
            stepBy(shift ? 10 : 1);
            return;
        case Qt::Key_Home:
            pausePlayback();
            seekToHalfTurn(0);
            return;
        case Qt::Key_End:
            pausePlayback();
            seekToHalfTurn(engine.totalHalfTurns());
            return;
        case Qt::Key_Up:
        case Qt::Key_BracketRight:
        case Qt::Key_Plus:
        case Qt::Key_Equal:        adjustSpeedStep(1); return;
        case Qt::Key_Down:
        case Qt::Key_BracketLeft:
        case Qt::Key_Minus:        adjustSpeedStep(-1); return;
        case Qt::Key_V:
        case Qt::Key_Tab:          cyclePov(); return;
        case Qt::Key_F:
        case Qt::Key_QuoteLeft:    setPovMask(0); return;
        case Qt::Key_G:
            if (std::has_single_bit(povMask)) {
                const Coord gen = engine.findGeneral(
                    static_cast<index_t>(std::countr_zero(povMask)));
                if (gen.x > 0 && gen.y > 0) {
                    gameMap->centerOnCell(gen.x - 1, gen.y - 1);
                }
            }
            return;
        case Qt::Key_C: gameMap->fitCenter(); return;
        case Qt::Key_0: gameMap->zoomIn(); return;
        case Qt::Key_9: gameMap->zoomOut(); return;
        case Qt::Key_Q:
            if (btnToggleQueues->isVisible()) btnToggleQueues->toggle();
            return;
        case Qt::Key_A: btnToggleChart->toggle(); return;
        case Qt::Key_M: btnToggleChat->toggle(); return;
        case Qt::Key_Escape:
            pausePlayback();
            close();
            return;
        default: break;
    }

    QDialog::keyPressEvent(event);
}

void ReplayWindow::resizeEvent(QResizeEvent* event) {
    QDialog::resizeEvent(event);
    positionFloatingWidgets();
}

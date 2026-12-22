// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

/**
 * @file replay.hpp
 *
 * LocalGen Module: core
 *
 * Replay Data Model, Live Match Recorder, and Keyframe-Indexed Playback Engine.
 * Binary `.lgr` file I/O lives in `replayIO.hpp`.
 */

#include <QByteArray>
#include <QCryptographicHash>
#include <QDataStream>
#include <QDateTime>
#include <QIODevice>
#include <QString>
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "board.hpp"
#include "game.hpp"
#include "message.hpp"
#include "modifiers.hpp"
#include "move.hpp"
#include "tile.hpp"
#include "utils.hpp"
#include "vision.hpp"

/// Current gameplay rules revision used to detect replay desyncs.
inline constexpr uint16_t REPLAY_RULES_VERSION = 1u;

/// 32-byte SHA-256 digest of a serialized `GameState` (all zeros = omitted).
using ReplayStateHash = std::array<uint8_t, 32>;

/// Independent optional data sections to include when saving a `.lgr` replay.
struct ReplaySaveOptions {
    bool includeChat = true;
    bool includeMoveQueues = false;
};

/// Participant classification stored in replay metadata.
enum class ReplayPlayerKind : uint8_t { Unknown = 0, Human = 1, Bot = 2 };

struct ReplayPlayerInfo {
    std::string name;
    ReplayPlayerKind kind = ReplayPlayerKind::Unknown;
};

struct ReplayMetadata {
    QString appVersion;
    QDateTime recordedAt;
    QString mapTitle;
    QString mapAuthor;
    uint32_t initialSpeed = 1;
    index_t winner = -1;
    uint16_t rulesVersion = REPLAY_RULES_VERSION;
    ReplayStateHash
        finalStateHash{};  ///< SHA-256 of final GameState (0 = none)

    bool hasFinalStateHash() const noexcept {
        return std::ranges::any_of(finalStateHash,
                                   [](uint8_t b) noexcept { return b != 0; });
    }
};

struct ReplayMoveEntry {
    index_t player = -1;
    Move move;
};

struct ReplayPlayerQueueEntry {
    index_t player = -1;
    std::vector<Move> queue;
};

struct ReplayChatMessage {
    turn_t halfTurn = 0;  ///< State half-turn at which the chat was sent
    index_t sender = -1;
    std::string text;
};

/// Complete in-memory representation of a recorded match.
struct ReplayData {
    ReplayMetadata metadata;
    Modifiers modifiers{};
    std::vector<ReplayPlayerInfo> players;
    Board initialBoard;  ///< Post-`initSpawn()` board at half-turn 0

    /// Required: executed moves per half-turn (`[k]` transitions k -> k+1).
    std::vector<std::vector<ReplayMoveEntry>> halfTurnMoves;

    /// Optional: player/bot chat messages sent during the match.
    bool includesChat = false;
    std::vector<ReplayChatMessage> chatMessages;

    /// Optional: pre-step move queues per half-turn.
    bool includesMoveQueues = false;
    std::vector<std::vector<ReplayPlayerQueueEntry>> halfTurnQueues;

    bool hasChat() const noexcept { return includesChat; }
    bool hasMoveQueues() const noexcept {
        return includesMoveQueues &&
               halfTurnQueues.size() == halfTurnMoves.size();
    }
    turn_t totalHalfTurns() const noexcept {
        return static_cast<turn_t>(halfTurnMoves.size());
    }
    index_t playerCount() const noexcept {
        return static_cast<index_t>(players.size());
    }

    /// Return a copy containing only the requested optional sections.
    ReplayData filtered(ReplaySaveOptions options) const {
        ReplayData copy = *this;
        if (!options.includeChat || !copy.includesChat) {
            copy.includesChat = false;
            copy.chatMessages.clear();
        }
        if (!options.includeMoveQueues || !copy.hasMoveQueues()) {
            copy.includesMoveQueues = false;
            copy.halfTurnQueues.clear();
        }
        return copy;
    }
};

namespace detail {

inline constexpr int MAX_REPLAY_BOARD_DIM = 512;
inline constexpr int MAX_REPLAY_PLAYERS = 16;
inline constexpr quint16 MAX_REPLAY_QUEUE_LENGTH = 4096u;

inline bool setReplayError(QString& errMsg, const QString& msg) {
    errMsg = msg;
    return false;
}

}  // namespace detail

/// Compute the canonical SHA-256 digest of `state` (big-endian) for detecting
/// gameplay rule desyncs when re-simulating a `.lgr` replay.
inline ReplayStateHash computeStateHash(const GameState& state) {
    const Board& board = state.getBoard();
    const index_t playerCount = state.getPlayerCount();

    QByteArray buf;
    buf.reserve(64 + static_cast<qsizetype>(board.getHeight()) *
                         board.getWidth() * 11);
    QDataStream ds(&buf, QIODevice::WriteOnly);
    ds.setVersion(QDataStream::Qt_6_7);
    ds.setByteOrder(QDataStream::BigEndian);

    ds << static_cast<quint32>(state.getCurTurn())
       << static_cast<quint8>(state.getHalfTurnPhase())
       << static_cast<quint8>(playerCount)
       << static_cast<quint32>(packModifiers(state.getModifiers()));

    // Hash ranklist in sorted rank order so elimination-order tiebreaks,
    // kill counts, and surrender countdown timers are all covered.
    for (const RankItem& item : state.ranklist()) {
        ds << static_cast<qint8>(item.player)
           << static_cast<quint8>(item.alive ? 1u : 0u)
           << static_cast<qint32>(item.killCount)
           << static_cast<quint32>(item.surrLeft);
    }

    ds << static_cast<quint16>(board.getWidth())
       << static_cast<quint16>(board.getHeight());
    board.forEachTile([&](const Tile& tile) {
        ds << static_cast<quint8>(tile.type)
           << static_cast<quint8>(tile.lit ? 1u : 0u)
           << static_cast<qint8>(tile.occupier)
           << static_cast<qint64>(tile.army);
    });

    const QByteArray digest =
        QCryptographicHash::hash(buf, QCryptographicHash::Sha256);
    ReplayStateHash out{};
    if (digest.size() == static_cast<qsizetype>(out.size())) {
        std::copy_n(reinterpret_cast<const uint8_t*>(digest.constData()),
                    out.size(), out.begin());
    }
    return out;
}

/// Records a live `BasicGame` match into an in-memory `ReplayData`.
class ReplayRecorder {
   public:
    /// Begin recording immediately after `game.init()` succeeds.
    void begin(const BasicGame& game, ReplayMetadata metadata,
               std::vector<ReplayPlayerKind> playerKinds = {},
               bool recordChat = true, bool recordMoveQueues = true) {
        data_ = ReplayData{};
        pendingQueues_.clear();
        inStep_ = false;
        data_.metadata = std::move(metadata);
        if (!data_.metadata.recordedAt.isValid()) {
            data_.metadata.recordedAt = QDateTime::currentDateTimeUtc();
        }
        data_.metadata.rulesVersion = REPLAY_RULES_VERSION;
        data_.metadata.finalStateHash = {};
        data_.modifiers = game.getModifiers();
        data_.initialBoard = game.getBoard();
        data_.includesChat = recordChat;
        data_.includesMoveQueues = recordMoveQueues;

        const index_t count = game.getPlayerCount();
        data_.players.resize(static_cast<std::size_t>(count));
        for (index_t i = 0; i < count; ++i) {
            data_.players[i].name = game.getName(i);
            data_.players[i].kind =
                static_cast<std::size_t>(i) < playerKinds.size()
                    ? playerKinds[i]
                    : ReplayPlayerKind::Unknown;
        }
        active_ = true;
    }

    /// Mark the start of `game.step()` and snapshot active players' move queues
    /// if queue recording is enabled.
    void recordBeforeStep(const BasicGame& game) {
        if (!active_) return;
        inStep_ = true;
        if (!data_.includesMoveQueues) return;
        pendingQueues_.clear();

        const index_t count = game.getPlayerCount();
        for (index_t i = 0; i < count; ++i) {
            if (!game.isAlive(i)) continue;
            const std::deque<Move>& queue = game.getPlayerMoveQueue(i);
            if (queue.empty()) continue;

            ReplayPlayerQueueEntry entry{i, {}};
            for (const Move& m : queue) {
                if (entry.queue.size() >= detail::MAX_REPLAY_QUEUE_LENGTH) {
                    break;
                }
                if (m.type == MoveType::MOVE_ARMY &&
                    (!data_.initialBoard.isValidPos(m.from) ||
                     !data_.initialBoard.isValidPos(m.to) ||
                     std::abs(m.from.x - m.to.x) +
                             std::abs(m.from.y - m.to.y) !=
                         1)) {
                    continue;
                }
                entry.queue.push_back(m);
            }
            if (!entry.queue.empty()) {
                pendingQueues_.push_back(std::move(entry));
            }
        }
    }

    /// Commit the executed moves (and captured queues) immediately after
    /// `game.step()`.
    void recordAfterStep(const BasicGame& game) {
        if (!active_) return;
        inStep_ = false;

        const std::vector<Move>& executedMoves = game.getLastMoves();
        std::vector<ReplayMoveEntry> moveEntries;
        for (index_t i = 0; i < static_cast<index_t>(executedMoves.size());
             ++i) {
            if (executedMoves[i].type != MoveType::EMPTY) {
                moveEntries.push_back({i, executedMoves[i]});
            }
        }
        data_.halfTurnMoves.push_back(std::move(moveEntries));

        if (data_.includesMoveQueues) {
            data_.halfTurnQueues.push_back(std::move(pendingQueues_));
            pendingQueues_.clear();
        }
        // Invalidate any previously computed hash now that state has advanced.
        data_.metadata.finalStateHash = {};
    }

    /// Compute and store the SHA-256 final state hash right before saving or
    /// exporting (avoids hashing on every half-turn during live gameplay).
    void updateFinalStateHash(const GameState& state) {
        if (!active_) return;
        data_.metadata.finalStateHash = computeStateHash(state);
    }

    void updateFinalStateHash(const BasicGame& game) {
        updateFinalStateHash(game.getState());
    }

    /// Hook for `BasicGame::setEventCallback`.
    void recordEvent(const GameEvent& event) {
        if (!active_) return;

        if (const auto* text = std::get_if<GameMessageText>(&event.data)) {
            if (data_.includesChat && text->sender >= 0) {
                turn_t halfTurn =
                    (event.turn << 1) | (event.halfTurnPhase & 1u);
                if (inStep_ && halfTurn == data_.totalHalfTurns()) {
                    ++halfTurn;
                }
                data_.chatMessages.push_back(
                    {halfTurn, text->sender, text->text});
            }
        } else if (const auto* win = std::get_if<GameMessageWin>(&event.data)) {
            if (data_.metadata.winner == -1) {
                data_.metadata.winner = win->winner;
            }
        }
    }

    bool isActive() const noexcept { return active_; }
    const ReplayData& data() const noexcept { return data_; }

    /// Build a replay snapshot containing the selected optional sections.
    ReplayData buildReplay(ReplaySaveOptions options = {true, true}) const {
        return data_.filtered(options);
    }

   private:
    ReplayData data_;
    std::vector<ReplayPlayerQueueEntry> pendingQueues_;
    bool active_ = false;
    bool inStep_ = false;
};

/// Game event placed on the replay timeline.
struct ReplayTimelineEvent {
    turn_t visibleAtHalfTurn = 0;
    GameEvent event;
};

/// Notable match event rendered as a marker on the replay scrubber.
struct ReplayTimelineMarker {
    enum class Kind : uint8_t { Capture, Surrender, Win };

    turn_t halfTurn = 0;
    Kind kind = Kind::Capture;
    index_t primaryPlayer = -1;
    index_t secondaryPlayer = -1;
};

/// Keyframe-indexed deterministic replay simulation engine built directly on
/// value-type `GameState` snapshots.
class ReplayEngine {
   public:
    bool load(ReplayData replay, QString& errMsg) {
        errMsg.clear();
        reset();

        const index_t count = replay.playerCount();
        if (count <= 0 || count > detail::MAX_REPLAY_PLAYERS)
            return detail::setReplayError(
                errMsg, "Replay has an invalid number of players.");
        if (replay.initialBoard.getWidth() <= 0 ||
            replay.initialBoard.getHeight() <= 0) {
            return detail::setReplayError(
                errMsg, "Replay has an empty or invalid board.");
        }
        if (!isValidModifiers(replay.modifiers))
            return detail::setReplayError(
                errMsg, "Replay has an invalid combination of modifiers.");

        GameState sim(replay.initialBoard, count, replay.modifiers);
        if (!sim.init(visionScratch_))
            return detail::setReplayError(
                errMsg, "Failed to initialize replay simulation engine.");

        const turn_t total = replay.totalHalfTurns();
        const std::size_t snapshotBytes = std::max<std::size_t>(
            1024, replay.initialBoard.tiles().size() * 32);
        const std::size_t maxSnapshots =
            std::max<std::size_t>(4, (32u * 1024u * 1024u) / snapshotBytes);
        snapshotInterval_ = std::max<turn_t>(
            50, total / 50 + 1 > maxSnapshots
                    ? static_cast<turn_t>(total / maxSnapshots + 1)
                    : 50);

        snapshots_.reserve(total / snapshotInterval_ + 2);
        rankHistory_.reserve(static_cast<std::size_t>(total) + 1);
        stepBuffer_.resize(static_cast<std::size_t>(count));

        snapshots_.push_back(sim);
        rankHistory_.push_back(sim.ranklist());

        turn_t activeStep = 0;
        bool winMarked = false;
        auto onEvent = [&](GameEvent ev) {
            const auto* txt = std::get_if<GameMessageText>(&ev.data);
            const turn_t visibleAt =
                (activeStep == 0 && txt != nullptr && txt->sender == -1)
                    ? 0
                    : activeStep + 1;

            if (const auto* cap = std::get_if<GameMessageCapture>(&ev.data)) {
                markers_.push_back({activeStep + 1,
                                    ReplayTimelineMarker::Kind::Capture,
                                    cap->capturer, cap->captured});
            } else if (const auto* surr =
                           std::get_if<GameMessageSurrender>(&ev.data)) {
                markers_.push_back({activeStep + 1,
                                    ReplayTimelineMarker::Kind::Surrender,
                                    surr->player, -1});
            } else if (const auto* win = std::get_if<GameMessageWin>(&ev.data);
                       win != nullptr && !winMarked) {
                winMarked = true;
                markers_.push_back({activeStep + 1,
                                    ReplayTimelineMarker::Kind::Win,
                                    win->winner, -1});
                if (replay.metadata.winner == -1) {
                    replay.metadata.winner = win->winner;
                }
            }

            events_.push_back({visibleAt, std::move(ev)});
        };

        for (turn_t h = 0; h < total; ++h) {
            activeStep = h;
            fillStepMoves(replay.halfTurnMoves[h]);
            sim.step(stepBuffer_, visionScratch_, onEvent);
            rankHistory_.push_back(sim.ranklist());
            if ((h + 1) % snapshotInterval_ == 0) {
                snapshots_.push_back(sim);
            }
        }

        if (replay.hasChat()) {
            for (const ReplayChatMessage& msg : replay.chatMessages) {
                const turn_t h = std::min(msg.halfTurn, total);
                events_.push_back(
                    {h, GameEvent{h >> 1, static_cast<uint8_t>(h & 1u),
                                  GameMessageText{msg.sender, msg.text}}});
            }
        }
        std::ranges::stable_sort(events_, {},
                                 &ReplayTimelineEvent::visibleAtHalfTurn);

        const ReplayStateHash simulatedFinalHash = computeStateHash(sim);
        stateHashMismatch_ =
            replay.metadata.hasFinalStateHash() &&
            replay.metadata.finalStateHash != simulatedFinalHash;

        state_ = snapshots_.front();
        data_ = std::move(replay);
        loaded_ = true;
        currentHalfTurn_ = 0;
        return true;
    }

    bool isLoaded() const noexcept { return loaded_; }
    bool hasStateHashMismatch() const noexcept { return stateHashMismatch_; }
    bool hasRulesVersionMismatch() const noexcept {
        return loaded_ && data_.metadata.rulesVersion != REPLAY_RULES_VERSION;
    }
    const ReplayData& data() const noexcept { return data_; }
    turn_t currentHalfTurn() const noexcept { return currentHalfTurn_; }
    turn_t totalHalfTurns() const noexcept { return data_.totalHalfTurns(); }
    turn_t currentTurn() const noexcept {
        return loaded_ ? state_.getCurTurn() : 0;
    }
    uint8_t currentHalfTurnPhase() const noexcept {
        return loaded_ ? state_.getHalfTurnPhase() : 0;
    }

    bool stepForward() {
        if (!loaded_ || currentHalfTurn_ >= data_.totalHalfTurns())
            return false;
        advanceOneStep();
        return true;
    }

    bool stepBackward() {
        return loaded_ && currentHalfTurn_ > 0 && seekTo(currentHalfTurn_ - 1);
    }

    bool seekTo(turn_t targetHalfTurn) {
        if (!loaded_) return false;
        targetHalfTurn = std::min(targetHalfTurn, data_.totalHalfTurns());
        if (targetHalfTurn == currentHalfTurn_) return true;

        const std::size_t keyIdx =
            static_cast<std::size_t>(targetHalfTurn / snapshotInterval_);
        const turn_t keyHalfTurn =
            static_cast<turn_t>(keyIdx) * snapshotInterval_;

        if (targetHalfTurn < currentHalfTurn_ ||
            keyHalfTurn > currentHalfTurn_) {
            state_ = snapshots_[keyIdx];
            currentHalfTurn_ = keyHalfTurn;
        }
        while (currentHalfTurn_ < targetHalfTurn) advanceOneStep();
        return true;
    }

    BoardView fullView() const {
        return loaded_ ? state_.fullView() : BoardView{};
    }

    BoardView playerView(index_t player) const {
        if (!loaded_ || player < 0 || player >= data_.playerCount()) {
            return fullView();
        }
        return state_.view(player);
    }

    /// Return the union of perspectives for all players whose bit is set in
    /// `playerMask`, or the unobstructed full map when `playerMask == 0`.
    BoardView viewForMask(uint16_t playerMask) const {
        if (!loaded_) return {};
        if (playerMask == 0) return state_.fullView();
        const uint16_t validMask =
            static_cast<uint16_t>((uint32_t(1) << data_.playerCount()) - 1u);
        return state_.unionView(static_cast<uint16_t>(playerMask & validMask));
    }

    const Board& currentBoard() const { return state_.getBoard(); }
    /// Same projection as playerView(), restricted to one board position.
    TileView tileView(index_t player, Coord pos) const noexcept {
        return state_.tileView(player, pos);
    }
    const std::vector<RankItem>& currentRanklist() const noexcept {
        static const std::vector<RankItem> kEmpty;
        if (!loaded_ || currentHalfTurn_ >= rankHistory_.size()) {
            return kEmpty;
        }
        return rankHistory_[currentHalfTurn_];
    }
    bool isAlive(index_t player) const noexcept {
        return loaded_ && state_.isAlive(player);
    }

    Coord findGeneral(index_t player) const noexcept {
        if (!loaded_ || player < 0 || player >= data_.playerCount()) {
            return {-1, -1};
        }
        Coord found{-1, -1};
        state_.getBoard().forEachTile([&](Coord pos, const Tile& tile) {
            if (tile.occupier == player && tile.type == TILE_GENERAL) {
                found = pos;
            }
        });
        return found;
    }

    const std::vector<std::vector<RankItem>>& rankHistory() const noexcept {
        return rankHistory_;
    }
    const std::vector<ReplayTimelineEvent>& events() const noexcept {
        return events_;
    }
    const std::vector<ReplayTimelineMarker>& markers() const noexcept {
        return markers_;
    }

    const std::vector<ReplayPlayerQueueEntry>& currentMoveQueues()
        const noexcept {
        static const std::vector<ReplayPlayerQueueEntry> kEmpty;
        if (!data_.hasMoveQueues() ||
            currentHalfTurn_ >= data_.halfTurnQueues.size()) {
            return kEmpty;
        }
        return data_.halfTurnQueues[currentHalfTurn_];
    }

   private:
    void fillStepMoves(const std::vector<ReplayMoveEntry>& entries) noexcept {
        std::ranges::fill(stepBuffer_, Move{});
        for (const ReplayMoveEntry& entry : entries) {
            if (entry.player >= 0 &&
                static_cast<std::size_t>(entry.player) < stepBuffer_.size()) {
                stepBuffer_[entry.player] = entry.move;
            }
        }
    }

    void advanceOneStep() {
        fillStepMoves(data_.halfTurnMoves[currentHalfTurn_]);
        state_.step(stepBuffer_, visionScratch_);
        ++currentHalfTurn_;
    }

    void reset() {
        loaded_ = false;
        stateHashMismatch_ = false;
        state_ = GameState{};
        data_ = ReplayData{};
        snapshots_.clear();
        rankHistory_.clear();
        events_.clear();
        markers_.clear();
        stepBuffer_.clear();
        snapshotInterval_ = 50;
        currentHalfTurn_ = 0;
    }

    bool loaded_ = false;
    bool stateHashMismatch_ = false;
    ReplayData data_;
    GameState state_;
    Vision::Scratch visionScratch_;
    std::vector<GameState> snapshots_;
    std::vector<std::vector<RankItem>> rankHistory_;
    std::vector<ReplayTimelineEvent> events_;
    std::vector<ReplayTimelineMarker> markers_;
    std::vector<Move> stepBuffer_;
    turn_t snapshotInterval_ = 50;
    turn_t currentHalfTurn_ = 0;
};

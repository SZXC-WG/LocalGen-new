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
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <span>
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
    std::vector<ReplayPlayerInfo> players;
    Board initialBoard;  ///< Post-`initSpawn()` board at half-turn 0

    /// Required: executed moves per half-turn in flat CSR layout
    /// (`movesAt(k)` transitions half-turn k -> k+1).
    std::vector<ReplayMoveEntry> moves;
    std::vector<uint32_t> halfTurnMoveEnds;

    /// Optional: player/bot chat messages sent during the match.
    std::vector<ReplayChatMessage> chatMessages;

    /// Optional: pre-step move queues per half-turn.
    std::vector<std::vector<ReplayPlayerQueueEntry>> halfTurnQueues;

    Modifiers modifiers{};
    bool includesChat = false;
    bool includesMoveQueues = false;

    bool hasChat() const noexcept { return includesChat; }
    bool hasMoveQueues() const noexcept { return includesMoveQueues; }
    turn_t totalHalfTurns() const noexcept {
        return static_cast<turn_t>(halfTurnMoveEnds.size());
    }
    index_t playerCount() const noexcept {
        return static_cast<index_t>(players.size());
    }

    std::span<const ReplayMoveEntry> movesAt(turn_t halfTurn) const noexcept {
        assert(halfTurn < totalHalfTurns());
        const std::size_t begin =
            halfTurn == 0 ? 0 : halfTurnMoveEnds[halfTurn - 1];
        const std::size_t end = halfTurnMoveEnds[halfTurn];
        return {moves.data() + begin, end - begin};
    }

    /// Return a copy containing only the requested optional sections.
    ReplayData filtered(ReplaySaveOptions options) const {
        ReplayData copy = *this;
        if (!options.includeChat) {
            copy.includesChat = false;
            copy.chatMessages.clear();
        }
        if (!options.includeMoveQueues) {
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

/// Expand the sparse moves for a half-turn into one slot per player.
inline void fillStepMoves(std::span<const ReplayMoveEntry> entries,
                          std::span<Move> moves) noexcept {
    std::ranges::fill(moves, Move{});
    for (const auto& entry : entries) {
        assert(entry.player >= 0 &&
               static_cast<std::size_t>(entry.player) < moves.size());
        moves[entry.player] = entry.move;
    }
}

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
    std::array<RankItem, detail::MAX_REPLAY_PLAYERS> rankBuf;
    const auto rank =
        std::span{rankBuf}.first(static_cast<std::size_t>(playerCount));
    state.ranklist(rank);
    for (const RankItem& item : rank) {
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
    std::copy_n(reinterpret_cast<const uint8_t*>(digest.constData()),
                out.size(), out.begin());
    return out;
}

/// Records a live `BasicGame` match into an in-memory `ReplayData`.
class ReplayRecorder {
   public:
    /// Begin recording immediately after `game.init()` succeeds.
    void begin(const BasicGame& game, ReplayMetadata metadata,
               std::span<const ReplayPlayerKind> playerKinds,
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
        assert(playerKinds.size() == static_cast<std::size_t>(count));
        data_.players.reserve(playerKinds.size());
        for (index_t i = 0; i < count; ++i) {
            data_.players.push_back({game.getName(i), playerKinds[i]});
        }
    }

    /// Mark the start of `game.step()` and snapshot active players' move queues
    /// if queue recording is enabled.
    void recordBeforeStep(const BasicGame& game) {
        assert(isActive() && !inStep_);
        inStep_ = true;
        if (!data_.includesMoveQueues) return;
        pendingQueues_.clear();

        const index_t count = game.getPlayerCount();
        for (index_t i = 0; i < count; ++i) {
            if (!game.isAlive(i)) continue;
            const std::deque<Move>& queue = game.getPlayerMoveQueue(i);
            ReplayPlayerQueueEntry entry{i, {}};
            for (const Move& m : queue) {
                if (entry.queue.size() == detail::MAX_REPLAY_QUEUE_LENGTH)
                    break;
                if (m.type == MoveType::MOVE_ARMY &&
                    !data_.initialBoard.isValidStep(m.from, m.to)) {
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
        assert(inStep_);
        inStep_ = false;

        const auto executedMoves = game.getLastMoves();
        for (index_t i = 0; i < static_cast<index_t>(executedMoves.size());
             ++i) {
            if (executedMoves[i].type != MoveType::EMPTY) {
                data_.moves.push_back({i, executedMoves[i]});
            }
        }
        data_.halfTurnMoveEnds.push_back(
            static_cast<uint32_t>(data_.moves.size()));

        if (data_.includesMoveQueues) {
            data_.halfTurnQueues.push_back(std::move(pendingQueues_));
        }
        // Invalidate any previously computed hash now that state has advanced.
        data_.metadata.finalStateHash = {};
    }

    /// Compute and store the SHA-256 final state hash right before saving or
    /// exporting (avoids hashing on every half-turn during live gameplay).
    void updateFinalStateHash(const GameState& state) {
        assert(isActive());
        data_.metadata.finalStateHash = computeStateHash(state);
    }

    void updateFinalStateHash(const BasicGame& game) {
        updateFinalStateHash(game.getState());
    }

    /// Hook for `BasicGame::setEventCallback`.
    void recordEvent(const GameEvent& event) {
        assert(isActive());

        if (const auto* text = std::get_if<GameMessageText>(&event.data)) {
            if (data_.includesChat && text->sender >= 0) {
                turn_t halfTurn = event.halfTurn;
                if (inStep_ && halfTurn == data_.totalHalfTurns()) {
                    ++halfTurn;
                }
                data_.chatMessages.push_back(
                    {halfTurn, text->sender, text->text});
            }
        } else if (const auto* win = std::get_if<GameMessageWin>(&event.data)) {
            data_.metadata.winner = win->winner;
        }
    }

    bool isActive() const noexcept { return !data_.players.empty(); }
    const ReplayData& data() const noexcept { return data_; }

    /// Build a replay snapshot containing the selected optional sections.
    ReplayData buildReplay(ReplaySaveOptions options = {true, true}) const {
        return data_.filtered(options);
    }

   private:
    ReplayData data_;
    std::vector<ReplayPlayerQueueEntry> pendingQueues_;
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
    /// Build the timeline from a decoded replay or a live recorder snapshot.
    bool load(ReplayData replay, QString& errMsg) {
        errMsg.clear();
        reset();

        const index_t count = replay.playerCount();
        const std::size_t stride = static_cast<std::size_t>(count);
        GameState sim(replay.initialBoard, count, replay.modifiers);
        sim.init(visionScratch_);

        const turn_t total = replay.totalHalfTurns();
        const std::size_t snapshotBytes = std::max<std::size_t>(
            1024, replay.initialBoard.tiles().size() *
                      (sizeof(Tile) + 2 * sizeof(Vision::mask_t)));
        const std::size_t maxSnapshots =
            std::max<std::size_t>(4, (32u * 1024u * 1024u) / snapshotBytes);
        snapshotInterval_ =
            std::max<turn_t>(50, static_cast<turn_t>(total / maxSnapshots + 1));

        snapshots_.reserve(total / snapshotInterval_ + 2);
        rankHistory_.reserve((static_cast<std::size_t>(total) + 1) * stride);
        std::array<Move, detail::MAX_REPLAY_PLAYERS> stepBuffer{};
        const auto stepSpan = std::span{stepBuffer}.first(stride);

        auto appendRank = [&] {
            const std::size_t offset = rankHistory_.size();
            rankHistory_.resize(offset + stride);
            sim.ranklist(std::span{rankHistory_}.subspan(offset, stride));
        };

        snapshots_.push_back(sim);
        appendRank();

        const bool updateVisionEachStep = replay.modifiers.fadingSmog;
        for (turn_t h = 0; h < total; ++h) {
            if (sim.isOver()) {
                reset();
                return detail::setReplayError(
                    errMsg,
                    "Replay contains moves after the match has already ended.");
            }
            detail::fillStepMoves(replay.movesAt(h), stepSpan);
            for (GameMessageData& msg :
                 sim.step(stepSpan, visionScratch_, updateVisionEachStep)) {
                const auto* txt = std::get_if<GameMessageText>(&msg);
                const turn_t visibleAt =
                    (h == 0 && txt != nullptr && txt->sender == -1) ? 0 : h + 1;

                if (const auto* cap = std::get_if<GameMessageCapture>(&msg)) {
                    markers_.push_back({h + 1,
                                        ReplayTimelineMarker::Kind::Capture,
                                        cap->capturer, cap->captured});
                } else if (const auto* surr =
                               std::get_if<GameMessageSurrender>(&msg)) {
                    markers_.push_back({h + 1,
                                        ReplayTimelineMarker::Kind::Surrender,
                                        surr->player, -1});
                } else if (const auto* win =
                               std::get_if<GameMessageWin>(&msg)) {
                    markers_.push_back({h + 1, ReplayTimelineMarker::Kind::Win,
                                        win->winner, -1});
                    if (replay.metadata.winner == -1) {
                        replay.metadata.winner = win->winner;
                    }
                }

                events_.push_back({visibleAt, {h, std::move(msg)}});
            }
            appendRank();
            if ((h + 1) % snapshotInterval_ == 0) {
                if (!updateVisionEachStep) sim.refreshVision(visionScratch_);
                snapshots_.push_back(sim);
            }
        }

        for (const ReplayChatMessage& msg : replay.chatMessages) {
            const turn_t h = msg.halfTurn;
            assert(h <= total);
            events_.push_back(
                {h, GameEvent{h, GameMessageText{msg.sender, msg.text}}});
        }
        std::ranges::stable_sort(events_, {},
                                 &ReplayTimelineEvent::visibleAtHalfTurn);

        stateHashMismatch_ =
            replay.metadata.hasFinalStateHash() &&
            replay.metadata.finalStateHash != computeStateHash(sim);

        state_ = snapshots_.front();
        data_ = std::move(replay);
        return true;
    }

    bool isLoaded() const noexcept { return !data_.players.empty(); }
    bool hasStateHashMismatch() const noexcept { return stateHashMismatch_; }
    bool hasRulesVersionMismatch() const noexcept {
        return data_.metadata.rulesVersion != REPLAY_RULES_VERSION;
    }
    const ReplayData& data() const noexcept { return data_; }
    turn_t currentHalfTurn() const noexcept { return state_.getCurHalfTurn(); }
    turn_t totalHalfTurns() const noexcept { return data_.totalHalfTurns(); }

    bool stepForward() {
        if (currentHalfTurn() == totalHalfTurns()) return false;
        advanceOneStep();
        return true;
    }

    bool stepBackward() {
        if (currentHalfTurn() == 0) return false;
        seekTo(currentHalfTurn() - 1);
        return true;
    }

    void seekTo(turn_t targetHalfTurn) {
        assert(targetHalfTurn <= totalHalfTurns());

        const std::size_t keyIdx =
            static_cast<std::size_t>(targetHalfTurn / snapshotInterval_);
        const turn_t keyHalfTurn =
            static_cast<turn_t>(keyIdx) * snapshotInterval_;

        if (targetHalfTurn < currentHalfTurn() ||
            keyHalfTurn > currentHalfTurn()) {
            state_ = snapshots_.at(keyIdx);
        }
        const bool updateVisionEachStep = data_.modifiers.fadingSmog;
        bool stepped = false;
        while (currentHalfTurn() < targetHalfTurn) {
            advanceOneStep(updateVisionEachStep);
            stepped = true;
        }
        if (stepped && !updateVisionEachStep) {
            state_.refreshVision(visionScratch_);
        }
    }

    BoardView fullView() const { return state_.fullView(); }

    BoardView playerView(index_t player) const {
        return player == -1 ? fullView() : state_.view(player);
    }

    /// Return the union of perspectives for all players whose bit is set in
    /// `playerMask`, or the unobstructed full map when `playerMask == 0`.
    BoardView viewForMask(uint16_t playerMask) const {
        return playerMask == 0 ? fullView() : state_.unionView(playerMask);
    }

    const Board& currentBoard() const { return state_.getBoard(); }
    /// Same projection as playerView(), restricted to one board position.
    TileView tileView(index_t player, Coord pos) const noexcept {
        return state_.tileView(player, pos);
    }
    std::span<const RankItem> rankAt(turn_t halfTurn) const noexcept {
        const std::size_t stride =
            static_cast<std::size_t>(data_.playerCount());
        return {
            rankHistory_.data() + static_cast<std::size_t>(halfTurn) * stride,
            stride};
    }
    std::span<const RankItem> currentRanklist() const noexcept {
        return rankAt(currentHalfTurn());
    }
    bool isAlive(index_t player) const noexcept {
        return state_.isAlive(player);
    }
    uint16_t getAliveMask() const noexcept { return state_.getAliveMask(); }

    Coord findGeneral(index_t player) const noexcept {
        Coord found{-1, -1};
        state_.getBoard().forEachTile([&](Coord pos, const Tile& tile) {
            if (tile.occupier == player && tile.type == TILE_GENERAL) {
                found = pos;
            }
        });
        return found;
    }

    /// Flat row-major rank history (`totalHalfTurns() + 1` rows of
    /// `data().playerCount()` items).
    std::span<const RankItem> rankHistory() const noexcept {
        return rankHistory_;
    }
    std::span<const ReplayTimelineEvent> events() const noexcept {
        return events_;
    }
    std::span<const ReplayTimelineEvent> visibleEvents() const noexcept {
        return {events_.begin(), std::ranges::upper_bound(
                                     events_, currentHalfTurn(), {},
                                     &ReplayTimelineEvent::visibleAtHalfTurn)};
    }
    std::span<const ReplayTimelineMarker> markers() const noexcept {
        return markers_;
    }

    std::span<const ReplayPlayerQueueEntry> currentMoveQueues() const noexcept {
        if (!data_.hasMoveQueues() || currentHalfTurn() == totalHalfTurns())
            return {};
        return data_.halfTurnQueues[currentHalfTurn()];
    }

   private:
    void advanceOneStep(bool updateVision = true) {
        std::array<Move, detail::MAX_REPLAY_PLAYERS> stepBuffer{};
        const auto stepSpan = std::span{stepBuffer}.first(
            static_cast<std::size_t>(data_.playerCount()));
        detail::fillStepMoves(data_.movesAt(currentHalfTurn()), stepSpan);
        state_.step(stepSpan, visionScratch_, updateVision);
    }

    void reset() {
        stateHashMismatch_ = false;
        state_ = GameState{};
        data_ = ReplayData{};
        snapshots_.clear();
        rankHistory_.clear();
        events_.clear();
        markers_.clear();
    }

    ReplayData data_;
    GameState state_;
    Vision::Scratch visionScratch_;
    std::vector<GameState> snapshots_;
    std::vector<RankItem> rankHistory_;
    std::vector<ReplayTimelineEvent> events_;
    std::vector<ReplayTimelineMarker> markers_;
    turn_t snapshotInterval_ = 50;
    bool stateHashMismatch_ = false;
};

// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

/**
 * @file game.hpp
 *
 * LocalGen Module: core
 *
 * Games
 *
 * Pure deterministic simulation state (`GameState`) and player-coordinating
 * match runner (`BasicGame`).
 */

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <span>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include "board.hpp"
#include "message.hpp"
#include "modifiers.hpp"
#include "move.hpp"
#include "player.hpp"
#include "tile.hpp"
#include "utils.hpp"
#include "vision.hpp"

/// Immutable game parameters passed to players during initialization.
struct GameConstantsPack {
    pos_t mapHeight, mapWidth;
    index_t playerCount;
    Modifiers modifiers;
};

/// Leaderboard entry for a single player.
struct RankItem {
    army_t army = 0;
    index_t player = -1;
    pos_t land = 0;
    int killCount = 0;
    turn_t surrLeft = static_cast<turn_t>(-1);
    bool alive = false;
};

/// Pure value-type deterministic game simulation state.
///
/// Contains all mutable match state (board, persistent vision, turn counters,
/// player status, surrender timers) with zero player pointers, RNG, or scratch
/// buffers — trivially copyable for replay keyframes, networking, or search.
class GameState {
   protected:
    Board board;
    Vision vision;
    turn_t curHalfTurn = 0;
    uint16_t aliveMask = 0;
    uint16_t surrenderingMask = 0;
    uint8_t playerCount = 0;
    Modifiers mod{};
    std::array<uint8_t, 16> killCount{};
    std::array<uint8_t, 16> surrLeft{};
    std::array<turn_t, 16> eliminatedTurn{};

    // ---- Internal Helpers ---------------------------------------------------

    static constexpr uint16_t playerBit(index_t player) noexcept {
        return static_cast<uint16_t>(uint32_t{1} << player);
    }

    constexpr bool isValidPlayer(index_t player) const noexcept {
        return player >= 0 && player < playerCount;
    }

    void eliminatePlayer(index_t player) noexcept {
        assert(isAlive(player));
        aliveMask ^= playerBit(player);
        eliminatedTurn[player] = curHalfTurn;
    }

    template <typename EmitFn>
    void emitEvent(EmitFn&& onEvent, GameMessageData messageData) const {
        if constexpr (!std::is_same_v<std::decay_t<EmitFn>, std::nullptr_t>) {
            onEvent(GameEvent{curHalfTurn, std::move(messageData)});
        }
    }

    /// Emit system notices listing enabled modifiers and special tile types.
    template <typename EmitFn>
    void emitInitialNotices(EmitFn&& onEvent) const {
        if constexpr (std::is_same_v<std::decay_t<EmitFn>, std::nullptr_t>) {
            return;
        } else {
            // Active modifiers
            std::string modList;
            std::size_t modCount = 0;
            for (const auto& desc : MODIFIER_DESCRIPTORS) {
                if (!(mod.*(desc.field))) continue;
                if (modCount++ > 0) modList.append(", ");
                modList.append(desc.name);
            }
            if (modCount == 1) {
                emitEvent(
                    onEvent,
                    GameMessageText{-1, "1 modifier is enabled: " + modList});
            } else if (modCount > 1) {
                emitEvent(onEvent,
                          GameMessageText{
                              -1, std::to_string(modCount) +
                                      " modifiers are enabled: " + modList});
            }

            // Special tile types present on board
            bool hasTile[TILE_CAPTURED_GENERAL + 1] = {};
            for (const Tile& tile : board.tiles()) {
                hasTile[tile.type] = true;
            }

            static constexpr std::pair<tile_type_e, const char*>
                kSpecialTypes[] = {
                    {TILE_SWAMP, "swamps"},
                    {TILE_DESERT, "deserts"},
                    {TILE_LOOKOUT, "lookouts"},
                    {TILE_OBSERVATORY, "observatories"},
            };

            std::string tileList;
            std::size_t tileCount = 0;
            for (auto [type, label] : kSpecialTypes) {
                if (!hasTile[type]) continue;
                if (tileCount++ > 0) tileList.append(", ");
                tileList.append(label);
            }
            if (tileCount == 1) {
                emitEvent(onEvent,
                          GameMessageText{
                              -1, "1 special tile is enabled: " + tileList});
            } else if (tileCount > 1) {
                emitEvent(onEvent, GameMessageText{
                                       -1, std::to_string(tileCount) +
                                               " special tiles are enabled: " +
                                               tileList});
            }
        }
    }

    // ---- Board & Territory Updates ------------------------------------------

    /// Apply full-turn army growth and swamp attrition across all owned tiles.
    void updateBoard(bool increaseAllArmy = false) noexcept {
        for (Tile& tile : board.tiles()) {
            if (tile.occupier == -1) continue;
            switch (tile.type) {
                case TILE_DESERT:           continue;
                case TILE_CITY:
                case TILE_GENERAL:
                case TILE_CAPTURED_GENERAL: ++tile.army; break;
                case TILE_SWAMP:
                    if (tile.army > 0 && --tile.army == 0) {
                        tile.occupier = -1;
                        continue;
                    }
                    break;
                default: break;
            }
            if (increaseAllArmy) ++tile.army;
        }
    }

    /// Turn all tiles of `player` neutral and mark their general as captured.
    void neutralize(index_t player) noexcept {
        for (Tile& tile : board.tiles()) {
            if (tile.occupier == player) {
                tile.occupier = -1;
                if (tile.type == TILE_GENERAL) {
                    tile.type = TILE_CAPTURED_GENERAL;
                }
            }
        }
    }

    /// Handle `p1` capturing `p2`'s general: eliminate `p2`, halve `p2`'s
    /// remaining armies, transfer territory to `p1`, and emit the capture.
    template <typename EmitFn>
    void capture(index_t p1, index_t p2, EmitFn&& onEvent) {
        ++killCount[p1];
        if (isAlive(p2)) {
            eliminatePlayer(p2);
        } else {
            // Already surrendered: keep the original elimination turn and
            // cancel the pending neutralization countdown.
            surrLeft[p2] = 0;
            surrenderingMask &= static_cast<uint16_t>(~playerBit(p2));
        }

        for (Tile& tile : board.tiles()) {
            if (tile.occupier == p2) {
                tile.occupier = p1;
                if (tile.type == TILE_GENERAL) {
                    // Leapfrog: victor's general moves to the captured general,
                    // so its type remains TILE_GENERAL.
                    if (!mod.leapfrog) tile.type = TILE_CAPTURED_GENERAL;
                } else if (tile.army > 1) {
                    tile.army = (tile.army + 1) >> 1;
                }
            } else if (mod.leapfrog && tile.occupier == p1 &&
                       tile.type == TILE_GENERAL) {
                // The original general becomes a city,
                // but stays displayed as a blank tile in others' fog.
                tile.type = TILE_CAPTURED_GENERAL;
            }
        }

        emitEvent(onEvent, GameMessageCapture{p1, p2});
    }

    /// Tick surrender countdowns and neutralize players whose timers expire.
    void processSurrenderQueue() noexcept {
        for (uint32_t m = surrenderingMask; m; m &= m - 1) {
            const index_t p = std::countr_zero(m);
            if (--surrLeft[p] == 0) {
                surrenderingMask ^= playerBit(p);
                neutralize(p);
            }
        }
    }

    // ---- Move Ordering & Execution ------------------------------------------

    /// Compute move execution priority: `(categoryRank, sourceArmy, tieBreak)`.
    std::tuple<int, army_t, index_t> movePriority(
        index_t player, std::span<const Move> moves) const noexcept {
        const Move& move = moves[player];
        const Tile& target = board.tileAt(move.to);

        // Default: general (0) < normal (1) < defensive (2) < chase (3).
        // Chase takes precedence even when the fleeing enemy is on a general.
        int rank = 1;
        if (target.occupier == player) {
            rank = 2;
        } else if (target.occupier != -1) {
            if (moves[target.occupier].type == MoveType::MOVE_ARMY &&
                moves[target.occupier].from == move.to) {
                rank = 3;
            } else if (target.type == TILE_GENERAL) {
                rank = 0;
            }
        }
        // Slippery: general (0) < chase (1) < normal (2) < defensive (3).
        if (mod.slippery && rank > 0) rank = rank % 3 + 1;

        return {rank, board.tileAt(move.from).army,
                (curHalfTurn & 1u) ? player : -player};
    }

    /// Execute a single army move for `player` if still valid.
    template <typename EmitFn>
    void executeMove(index_t player, const Move& move, EmitFn&& onEvent) {
        // Earlier moves can capture the source or deplete its army.
        Tile& fromTile = board.tileAt(move.from);
        if (fromTile.occupier != player || fromTile.army <= 1) return;

        Tile& toTile = board.tileAt(move.to);
        const army_t takenArmy =
            move.takeHalf ? (fromTile.army >> 1) : (fromTile.army - 1);
        fromTile.army -= takenArmy;

        if (toTile.occupier == player) {
            toTile.army += takenArmy;
            return;
        }

        toTile.army -= takenArmy;
        if (toTile.army < 0 ||
            (mod.defenseless && toTile.type == TILE_GENERAL)) {
            toTile.army = std::max<army_t>(0, -toTile.army);
            if (toTile.type == TILE_GENERAL) {
                capture(player, toTile.occupier, onEvent);
            }
            toTile.occupier = player;
        }
    }

    /// Process surrenders, sort valid army moves by priority, and execute them.
    template <typename EmitFn>
    void resolveMoves(std::span<const Move> moves, EmitFn&& onEvent) {
        std::array<index_t, 16> moveOrder{};
        std::size_t moveCount = 0;

        for (index_t i = 0; i < playerCount; ++i) {
            const Move& move = moves[i];
            assert(move.type == MoveType::EMPTY ||
                   (isAlive(i) && isMoveAvailable(i, move)));
            if (move.type == MoveType::MOVE_ARMY) {
                moveOrder[moveCount++] = i;
            } else if (move.type == MoveType::SURRENDER) {
                surrLeft[i] = 50;
                surrenderingMask |= playerBit(i);
                eliminatePlayer(i);
                emitEvent(onEvent, GameMessageSurrender{i});
            }
        }

        std::ranges::sort(
            moveOrder.begin(),
            moveOrder.begin() + static_cast<std::ptrdiff_t>(moveCount),
            std::ranges::greater{},
            [&](index_t i) noexcept { return movePriority(i, moves); });

        for (std::size_t k = 0; k < moveCount; ++k) {
            const index_t player = moveOrder[k];
            executeMove(player, moves[player], onEvent);
        }
    }

    /// Advance turn timers, check victory, update board growth, and optionally
    /// refresh vision.
    template <typename EmitFn>
    void advanceHalfTurn(Vision::Scratch& scratch, EmitFn&& onEvent,
                         bool updateVision = true) {
        processSurrenderQueue();

        if (aliveMask && isOver()) {
            emitEvent(onEvent, GameMessageWin{static_cast<index_t>(
                                   std::countr_zero<uint32_t>(aliveMask))});
        }

        ++curHalfTurn;
        if ((curHalfTurn & 1u) == 0) {
            updateBoard(curHalfTurn % 50 == 0);
        }
        if (updateVision) {
            vision.update(board, mod, playerCount, curHalfTurn, scratch);
        }
    }

   public:
    GameState() = default;

    GameState(Board _board, index_t _playerCount, Modifiers _mod = {})
        : board(std::move(_board)),
          playerCount(static_cast<uint8_t>(_playerCount)),
          mod(_mod) {
        assert(_playerCount >= 0 && _playerCount <= 16);
    }

    /// Initialize player state and turn-0 visibility for an already-spawned
    /// board with 1 to 16 players and a valid set of modifiers.
    void init(Vision::Scratch& scratch) {
        assert(playerCount > 0 && playerCount <= 16);
        assert(board.getWidth() > 0 && board.getHeight() > 0);

        curHalfTurn = 0;
        aliveMask = static_cast<uint16_t>((uint32_t{1} << playerCount) - 1u);
        surrenderingMask = 0;
        killCount.fill(0);
        surrLeft.fill(0);
        eliminatedTurn.fill(std::numeric_limits<turn_t>::max());

        vision.update(board, mod, playerCount, 0, scratch);
    }

    /// Convenience overload allocating a temporary vision scratch buffer.
    void init() {
        Vision::Scratch scratch;
        init(scratch);
    }

    /// Check whether `move` is currently legal for `player`.
    bool isMoveAvailable(index_t player, const Move& move) const noexcept {
        assert(isValidPlayer(player));
        if (move.type != MoveType::MOVE_ARMY)
            return move.type == MoveType::SURRENDER;

        if (!board.isValidStep(move.from, move.to)) return false;
        const Tile& source = board.tileAt(move.from);
        return source.occupier == player && source.army > 1 &&
               !isImpassableTile(board.tileAt(move.to).type);
    }

    /// Advance one half-turn with legal moves from `BasicGame::collectMoves()`.
    /// Use `MoveType::EMPTY` for idle or eliminated players.
    template <typename EmitFn>
    void stepWithLegalMoves(std::span<const Move> moves,
                            Vision::Scratch& scratch, EmitFn&& onEvent,
                            bool updateVision = true) {
        assert(!isOver());
        assert(moves.size() == static_cast<std::size_t>(playerCount));
        if (curHalfTurn == 0) {
            emitInitialNotices(onEvent);
        }
        resolveMoves(moves, onEvent);
        advanceHalfTurn(scratch, onEvent, updateVision);
    }

    /// Recompute visibility for the current board state.
    void refreshVision(Vision::Scratch& scratch) {
        vision.update(board, mod, playerCount, curHalfTurn, scratch);
    }

    /// Advance the simulation by one half-turn using `moves`. Pass a callable
    /// `onEvent(GameEvent&&)` to observe emitted events, or `nullptr` to skip
    /// event construction entirely. Illegal moves are ignored.
    template <typename EmitFn = std::nullptr_t>
    void step(std::span<const Move> moves, Vision::Scratch& scratch,
              EmitFn&& onEvent = nullptr, bool updateVision = true) {
        assert(moves.size() == static_cast<std::size_t>(playerCount));
        std::array<Move, 16> legalMoves{};
        for (index_t i = 0; i < playerCount; ++i) {
            if (isAlive(i) && isMoveAvailable(i, moves[i]))
                legalMoves[i] = moves[i];
        }
        stepWithLegalMoves(std::span(legalMoves).first(moves.size()), scratch,
                           std::forward<EmitFn>(onEvent), updateVision);
    }

    /// Convenience overload allocating a temporary vision scratch buffer.
    template <typename EmitFn = std::nullptr_t>
    void step(std::span<const Move> moves, EmitFn&& onEvent = nullptr) {
        Vision::Scratch scratch;
        step(moves, scratch, std::forward<EmitFn>(onEvent));
    }

    /// Populate `rank` (must have size `playerCount`) with the current
    /// leaderboard sorted by descending rank.
    void ranklist(std::span<RankItem> rank) const noexcept {
        assert(rank.size() == static_cast<std::size_t>(playerCount));
        uint32_t alive = aliveMask;
        for (index_t i = 0; i < playerCount; ++i, alive >>= 1) {
            const turn_t s = surrLeft[i];
            rank[i] = {
                .player = i,
                .killCount = killCount[i],
                .surrLeft = s ? s : ~turn_t{0},
                .alive = static_cast<bool>(alive & 1u),
            };
        }

        board.forEachTile([&](const Tile& tile) noexcept {
            if (tile.occupier == -1) return;
            RankItem& item = rank[tile.occupier];
            item.army += tile.army;
            ++item.land;
        });

        if (rank.size() <= 1) return;
        std::ranges::sort(
            rank, std::ranges::greater{}, [&](const RankItem& r) noexcept {
                return std::tuple(r.killCount > 0, r.army,
                                  eliminatedTurn[r.player], -r.player);
            });
    }

    /// Populate `rank` with the current leaderboard sorted by descending rank,
    /// reusing its buffer capacity to avoid per-step heap allocations.
    void ranklist(std::vector<RankItem>& rank) const {
        rank.resize(static_cast<std::size_t>(playerCount));
        ranklist(std::span<RankItem>(rank));
    }

    /// Compute the current player leaderboard sorted by descending rank.
    std::vector<RankItem> ranklist() const {
        std::vector<RankItem> rank;
        ranklist(rank);
        return rank;
    }

    // ---- Queries & View Projection ------------------------------------------

    constexpr turn_t getCurTurn() const noexcept { return curHalfTurn >> 1; }
    constexpr uint8_t getHalfTurnPhase() const noexcept {
        return static_cast<uint8_t>(curHalfTurn & 1u);
    }
    constexpr turn_t getCurHalfTurn() const noexcept { return curHalfTurn; }

    const Board& getBoard() const noexcept { return board; }
    Board& mutableBoard() noexcept { return board; }
    const Modifiers& getModifiers() const noexcept { return mod; }

    constexpr index_t getPlayerCount() const noexcept {
        return static_cast<index_t>(playerCount);
    }
    constexpr index_t getAlivePlayerCount() const noexcept {
        return static_cast<index_t>(std::popcount<uint32_t>(aliveMask));
    }
    constexpr bool isOver() const noexcept {
        return (aliveMask & (aliveMask - 1u)) == 0;
    }
    constexpr bool isAlive(index_t player) const noexcept {
        assert(isValidPlayer(player));
        return (aliveMask >> player) & 1;
    }
    std::vector<index_t> getAlivePlayers() const {
        std::vector<index_t> res;
        res.reserve(static_cast<std::size_t>(getAlivePlayerCount()));
        for (uint32_t m = aliveMask; m; m &= m - 1)
            res.push_back(std::countr_zero(m));
        return res;
    }

    void view(index_t player, BoardView& out) const {
        assert(isValidPlayer(player));
        vision.view(board, player, out);
    }
    BoardView view(index_t player) const {
        assert(isValidPlayer(player));
        return vision.view(board, player);
    }

    /// Return the tile at `pos` as seen by `player` (`-1` for the full view).
    TileView tileView(index_t player, Coord pos) const noexcept {
        assert(board.isValidPos(pos));
        assert(player == -1 || isValidPlayer(player));
        return {board.tileAt(pos),
                player == -1 || vision.visible(board, pos, player)};
    }

    void unionView(uint16_t playerMask, BoardView& out) const {
        vision.unionView(board, playerMask, out);
    }
    BoardView unionView(uint16_t playerMask) const {
        return vision.unionView(board, playerMask);
    }

    BoardView fullView() const { return Vision::fullView(board); }
};

/// Live match coordinator binding `Player` instances, RNG spawning, and event
/// dispatch around a `GameState`.
class BasicGame {
   protected:
    GameState state;
    Vision::Scratch visionScratch;

    std::vector<std::unique_ptr<Player>> players;
    std::vector<std::string> names;
    mutable std::vector<BoardView> playerViews;
    std::vector<Move> lastMoves;
    std::vector<RankItem> rankBuffer;

    std::function<void(const GameEvent&)> eventCallback;

    /// Select and assign one general tile per player by priority:
    /// 1. One random spawn from each labeled team group
    /// 2. Unlabeled spawn tiles
    /// 3. Remaining tiles from labeled team groups
    /// 4. Empty plain tiles
    [[nodiscard]] bool initSpawn(std::optional<std::uint64_t> spawnSeed) {
        std::mt19937 rng;
        if (spawnSeed) {
            std::seed_seq seq{static_cast<std::uint32_t>(*spawnSeed),
                              static_cast<std::uint32_t>(*spawnSeed >> 32)};
            rng.seed(seq);
        } else {
            rng.seed(std::random_device{}());
        }
        Board& board = state.mutableBoard();
        const std::size_t playerCount = players.size();
        std::map<uint16_t, std::vector<Coord>> spawnGroups;
        std::vector<Coord> unlabelledSpawns, emptySpawns;

        board.forEachTile([&](Coord coord, const Tile& tile) {
            if (tile.type == TILE_SPAWN) {
                (tile.spawnTeam == 0 ? unlabelledSpawns
                                     : spawnGroups[tile.spawnTeam])
                    .push_back(coord);
            } else if (tile.type == TILE_PLAIN && tile.army == 0) {
                emptySpawns.push_back(coord);
            }
        });

        std::vector<Coord> primarySpawns, extraSpawns;
        for (auto& [_, group] : spawnGroups) {
            std::ranges::shuffle(group, rng);
            primarySpawns.push_back(group.front());
            extraSpawns.insert(extraSpawns.end(), group.begin() + 1,
                               group.end());
        }

        std::vector<Coord> spawns;
        spawns.reserve(playerCount);
        for (auto* pool :
             {&primarySpawns, &unlabelledSpawns, &extraSpawns, &emptySpawns}) {
            if (spawns.size() == playerCount) break;
            std::ranges::shuffle(*pool, rng);
            const std::size_t needed =
                std::min(playerCount - spawns.size(), pool->size());
            spawns.insert(spawns.end(), pool->begin(), pool->begin() + needed);
        }
        if (spawns.size() < playerCount) return false;

        std::ranges::shuffle(spawns, rng);
        for (Tile& tile : board.tiles()) {
            if (tile.type == TILE_SPAWN) {
                tile.type = TILE_BLANK;
                tile.spawnTeam = 0;
            }
        }
        for (index_t i = 0; i < getPlayerCount(); ++i) {
            Tile& spawnTile = board.tileAt(spawns[i]);
            spawnTile.occupier = i;
            spawnTile.type = TILE_GENERAL;
            spawnTile.army = 1;
        }
        return true;
    }

    /// Poll each alive player's next legal move into `lastMoves`.
    void collectMoves() {
        lastMoves.assign(players.size(), Move{});
        for (index_t i = 0; i < getPlayerCount(); ++i) {
            if (!state.isAlive(i)) continue;
            Move& move = lastMoves[i];
            while ((move = players[i]->step()).type != MoveType::EMPTY &&
                   !state.isMoveAvailable(i, move));
        }
    }

    void dispatchEvent(GameEvent event) {
        for (const auto& player : players) {
            player->onGameEvent(event);
        }
        if (eventCallback) eventCallback(event);
    }

   public:
    // ---- Construction & Initialization --------------------------------------

    BasicGame() = delete;
    BasicGame(BasicGame&&) = delete;

    BasicGame(std::vector<std::unique_ptr<Player>> _players,
              std::vector<std::string> name, Board _board, Modifiers modifiers)
        : state(std::move(_board), static_cast<index_t>(_players.size()),
                modifiers),
          players(std::move(_players)),
          names(std::move(name)),
          playerViews(players.size(), BoardView(state.getBoard().getHeight(),
                                                state.getBoard().getWidth())),
          lastMoves(players.size()) {
        assert(!players.empty() && players.size() == names.size());
        assert(std::ranges::none_of(players, std::logical_not{}));
    }

    /// Initialize spawns, board tiles, players, and initial vision.
    /// Pass `spawnSeed` for deterministic spawn assignment, or `std::nullopt`
    /// to seed from `std::random_device`.
    /// Returns 0 on success, 1 if spawns are insufficient.
    [[nodiscard]] int init(
        std::optional<std::uint64_t> spawnSeed = std::nullopt) {
        if (!initSpawn(spawnSeed)) return 1;
        state.init(visionScratch);

        const GameConstantsPack constants{
            state.getBoard().getHeight(), state.getBoard().getWidth(),
            getPlayerCount(), state.getModifiers()};
        // Players may send messages to one another during initialization.
        for (index_t i = 0; i < getPlayerCount(); ++i) {
            players[i]->setSendMessageCallback(
                [this, i](const std::string& text) {
                    sendPlayerMessage(i, text);
                });
        }
        for (index_t i = 0; i < getPlayerCount(); ++i) {
            players[i]->init(i, constants);
        }
        return 0;
    }

    // ---- Simulation & Ranking -----------------------------------------------

    /// Advance the game by one half-turn.
    void step() {
        assert(!state.isOver());
        collectMoves();
        state.stepWithLegalMoves(
            lastMoves, visionScratch,
            [this](GameEvent event) { dispatchEvent(std::move(event)); });

        state.ranklist(rankBuffer);
        for (index_t i = 0; i < getPlayerCount(); ++i) {
            if (state.isAlive(i)) players[i]->requestMove(view(i), rankBuffer);
        }
    }

    std::vector<RankItem> ranklist() const { return state.ranklist(); }

    // ---- State & View Queries -----------------------------------------------

    const GameState& getState() const noexcept { return state; }
    constexpr turn_t getCurTurn() const noexcept { return state.getCurTurn(); }
    constexpr uint8_t getHalfTurnPhase() const noexcept {
        return state.getHalfTurnPhase();
    }
    constexpr turn_t getCurHalfTurn() const noexcept {
        return state.getCurHalfTurn();
    }
    const Board& getBoard() const noexcept { return state.getBoard(); }
    const Modifiers& getModifiers() const noexcept {
        return state.getModifiers();
    }

    index_t getPlayerCount() const noexcept { return state.getPlayerCount(); }
    index_t getAlivePlayerCount() const noexcept {
        return state.getAlivePlayerCount();
    }
    constexpr bool isOver() const noexcept { return state.isOver(); }
    bool isAlive(index_t player) const noexcept {
        return state.isAlive(player);
    }
    std::vector<index_t> getAlivePlayers() const {
        return state.getAlivePlayers();
    }

    const std::string& getName(index_t player) const noexcept {
        return names[player];
    }
    constexpr const std::vector<std::string>& getNames() const noexcept {
        return names;
    }
    const std::vector<Move>& getLastMoves() const noexcept { return lastMoves; }
    const std::deque<Move>& getPlayerMoveQueue(index_t player) const {
        return players.at(player)->getMoveQueue();
    }

    const BoardView& view(index_t player) const {
        BoardView& playerView = playerViews.at(player);
        state.view(player, playerView);
        return playerView;
    }

    BoardView unionView(uint16_t playerMask) const {
        return state.unionView(playerMask);
    }

    BoardView fullView() const { return state.fullView(); }

    // ---- Events & Messaging -------------------------------------------------

    void setEventCallback(
        std::function<void(const GameEvent&)> callback) noexcept {
        eventCallback = std::move(callback);
    }

    void broadcast(GameMessageData messageData) {
        dispatchEvent(
            GameEvent{state.getCurHalfTurn(), std::move(messageData)});
    }

    void sendPlayerMessage(index_t sender, std::string text) {
        assert(sender >= 0 && sender < getPlayerCount());
        auto notspace = [](unsigned char ch) noexcept {
            return std::isspace(ch) == 0;
        };
        if (std::ranges::any_of(text, notspace)) {
            broadcast(GameMessageText{sender, std::move(text)});
        }
    }

    void sendSystemMessage(std::string text) {
        broadcast(GameMessageText{-1, std::move(text)});
    }
};

// Copyright (C) 2026 AppOfficer
// SPDX-License-Identifier: GPL-3.0-or-later

/**
 * @file zlyBot.cpp
 *
 * ZlyBot: single-focus BFS heuristic.
 *
 * @author AppOfficer
 */

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <vector>

#include "core/bot.h"
#include "core/game.hpp"

class ZlyBot : public BasicBot {
   private:
    using value_t = std::int64_t;

    static constexpr value_t kInf = 10'000'000'000'000'000LL;
    static constexpr pos_t kUnvisitedDistance = -1;
    static constexpr pos_t kPaddingDistance = -2;

    static constexpr std::array<Coord, 4> kDirs = {
        {{-1, 0}, {0, -1}, {1, 0}, {0, 1}}};
    static constexpr std::uint8_t kDirectionCount = 4;
    static constexpr std::uint8_t kNoDirection = kDirectionCount;

    // 0 = unknown, 1..15 = seen, 16..31 = fog.
    static constexpr std::uint8_t kActualTypeBase = 1;
    static constexpr std::uint8_t kFogTypeBase = 16;

    enum class BotMode { ATTACK, EXPLORE };

    static constexpr std::array<value_t, 16> kTileWeight = [] {
        std::array<value_t, 16> weight{};
        weight[TILE_BLANK] = 5;
        weight[TILE_SWAMP] = -1500;
        weight[TILE_MOUNTAIN] = -kInf;
        weight[TILE_SPAWN] = 5;
        weight[TILE_CITY] = 30;
        weight[TILE_DESERT] = 1;
        weight[TILE_LOOKOUT] = -kInf;
        weight[TILE_OBSERVATORY] = -kInf;
        weight[TILE_OBSTACLE] = 30;
        return weight;
    }();

    pos_t height = 0;
    pos_t width = 0;
    pos_t stride = 0;
    index_t playerCount = 0;
    index_t id = 0;
    std::array<std::ptrdiff_t, 4> step{};

    BotMode mode = BotMode::EXPLORE;
    Coord focus{0, 0};
    std::vector<RankItem> rank;
    std::vector<Coord> generals;
    std::deque<Coord> route;

    std::vector<pos_t> dist;              // padded grid distances
    std::vector<std::uint8_t> typeCode;   // actual/fog terrain cache
    std::vector<value_t> routeArmy;       // army gathered along the best route
    std::vector<std::uint8_t> routeDir;   // parent -> tile direction
    std::vector<std::uint32_t> bfsOrder;  // BFS queue and discovery order
    std::vector<std::uint32_t> paddingIndices;

    [[nodiscard]] constexpr std::size_t indexOf(pos_t x,
                                                pos_t y) const noexcept {
        return static_cast<std::size_t>(x * stride + y);
    }
    [[nodiscard]] constexpr std::size_t indexOf(Coord pos) const noexcept {
        return indexOf(pos.x, pos.y);
    }
    [[nodiscard]] constexpr std::uint32_t index32(Coord pos) const noexcept {
        return static_cast<std::uint32_t>(indexOf(pos));
    }
    [[nodiscard]] constexpr Coord coordOf(std::uint32_t i) const noexcept {
        const auto s = static_cast<std::uint32_t>(stride);
        return Coord{static_cast<pos_t>(i / s), static_cast<pos_t>(i % s)};
    }

    [[nodiscard]] tile_type_e typeAtIndex(const BoardView& board,
                                          std::size_t i) {
        const std::uint8_t code = typeCode[i];
        if (code >= kFogTypeBase)
            return static_cast<tile_type_e>(code - kFogTypeBase);
        if (code != 0) return static_cast<tile_type_e>(code - kActualTypeBase);

        const TileView& tile = board.tiles()[i];
        const std::uint8_t base = tile.visible ? kActualTypeBase : kFogTypeBase;
        typeCode[i] = static_cast<std::uint8_t>(tile.type) + base;
        return tile.type;
    }
    [[nodiscard]] tile_type_e typeAt(const BoardView& board, Coord pos) {
        return typeAtIndex(board, indexOf(pos));
    }

    [[nodiscard]] value_t armyGain(const TileView& tile,
                                   tile_type_e type) const noexcept {
        if (tile.occupier == id) return tile.army;
        if (tile.visible) return -tile.army;
        switch (type) {
            case TILE_BLANK:  return -5;
            case TILE_SWAMP:  return -10;
            case TILE_SPAWN:  return -5;
            case TILE_CITY:   return -40;
            case TILE_DESERT: return -200;
            default:          return 0;
        }
    }

    [[nodiscard]] Coord findMaxArmyPos(const BoardView& board) const {
        army_t maxArmy = -1;
        Coord best = generals[id];
        board.forEachTile([&](Coord pos, const TileView& tile) {
            if (tile.occupier == id && tile.army > maxArmy) {
                maxArmy = tile.army;
                best = pos;
            }
        });
        return best;
    }

    void runSearch(const BoardView& board, Coord source) {
        std::ranges::fill(dist, kUnvisitedDistance);
        for (const std::uint32_t i : paddingIndices) dist[i] = kPaddingDistance;

        bfsOrder.clear();
        const std::uint32_t sourceIndex = index32(source);
        dist[sourceIndex] = 0;
        bfsOrder.push_back(sourceIndex);

        for (std::size_t head = 0; head < bfsOrder.size(); ++head) {
            const std::uint32_t curIndex = bfsOrder[head];
            const pos_t curDist = dist[curIndex];

            for (std::uint8_t d = 0; d < kDirectionCount; ++d) {
                const std::uint32_t nextIndex = static_cast<std::uint32_t>(
                    static_cast<std::ptrdiff_t>(curIndex) + step[d]);
                if (dist[nextIndex] != kUnvisitedDistance) continue;

                const tile_type_e nextType = typeAtIndex(board, nextIndex);
                if (isImpassableTile(nextType)) continue;

                dist[nextIndex] = curDist + 1;
                bfsOrder.push_back(nextIndex);
            }
        }

        // Cache the source once.
        if (bfsOrder.size() > 1) (void)typeAtIndex(board, sourceIndex);
    }

    [[nodiscard]] Coord chooseExploreTarget(const BoardView& board) {
        value_t bestValue = -kInf;
        Coord best = focus;
        const auto tiles = board.tiles();

        for (pos_t x = 1; x <= height; ++x) {
            for (pos_t y = 1, i = x * stride + 1; y <= width; ++y, ++i) {
                const std::size_t index = static_cast<std::size_t>(i);
                if (tiles[index].occupier == id) continue;
                if (dist[index] < 0) continue;

                const value_t value =
                    kTileWeight[typeAtIndex(board, index)] - dist[index];
                if (value > bestValue) {
                    bestValue = value;
                    best = Coord{x, y};
                }
            }
        }
        return best;
    }

    void buildRoute(const BoardView& board, Coord dest) {
        const std::uint32_t destIndex = index32(dest);
        const pos_t destDist = dist[destIndex];
        if (dest == focus || destDist < 0) return;

        std::ranges::fill(routeDir, kNoDirection);
        const std::uint32_t sourceIndex = index32(focus);
        routeArmy[sourceIndex] = board.tiles()[sourceIndex].army;

        for (const std::uint32_t curIndex : bfsOrder) {
            const pos_t curDist = dist[curIndex];
            if (curDist >= destDist) break;
            const value_t curArmy = routeArmy[curIndex];

            for (std::uint8_t d = 0; d < kDirectionCount; ++d) {
                const std::uint32_t nextIndex = static_cast<std::uint32_t>(
                    static_cast<std::ptrdiff_t>(curIndex) + step[d]);
                if (dist[nextIndex] != curDist + 1) continue;

                const tile_type_e nextType = typeAtIndex(board, nextIndex);
                const value_t newArmy =
                    curArmy + armyGain(board.tiles()[nextIndex], nextType);

                if (routeDir[nextIndex] == kNoDirection) {
                    routeArmy[nextIndex] = newArmy;
                    routeDir[nextIndex] = d;
                } else if (newArmy > routeArmy[nextIndex]) {
                    routeArmy[nextIndex] = newArmy;
                    routeDir[nextIndex] = d;
                }
            }
        }
    }

    void traceRoute(const BoardView& board, Coord dest) {
        route.clear();
        const std::uint32_t destIndex = index32(dest);
        const pos_t destDist = dist[destIndex];

        if (dest != focus && destDist > 0) {
            const std::uint32_t focusIndex = index32(focus);
            std::uint32_t posIndex = destIndex;
            while (posIndex != focusIndex) {
                route.push_front(coordOf(posIndex));
                const std::uint8_t dir = routeDir[posIndex];
                if (dir >= kDirectionCount) {
                    route.clear();
                    break;
                }
                posIndex = static_cast<std::uint32_t>(
                    static_cast<std::ptrdiff_t>(posIndex) - step[dir]);
            }
        }

        // Fall back to the first passable neighbor.
        if (route.empty() && focus != dest) {
            for (const Coord delta : kDirs) {
                const Coord next = focus + delta;
                if (!isImpassableTile(typeAt(board, next))) {
                    route.push_back(next);
                    break;
                }
            }
        }
    }

    void queueRoute() {
        if (route.empty()) return;
        Coord from = focus;
        for (const Coord& to : route) {
            moveQueue.emplace_back(MoveType::MOVE_ARMY, from, to, false);
            from = to;
        }
        focus = route.front();
        route.pop_front();
    }

   public:
    void init(index_t playerId, const GameConstantsPack& constants) override {
        id = playerId;
        height = constants.mapHeight;
        width = constants.mapWidth;
        stride = width + 2;
        playerCount = constants.playerCount;
        step = {-static_cast<std::ptrdiff_t>(stride), -1,
                static_cast<std::ptrdiff_t>(stride), 1};

        mode = BotMode::EXPLORE;
        focus = Coord{0, 0};
        generals.assign(playerCount, Coord{-1, -1});

        const std::size_t tileCount = static_cast<std::size_t>(height + 2) *
                                      static_cast<std::size_t>(stride);
        dist.assign(tileCount, kUnvisitedDistance);
        typeCode.assign(tileCount, 0);
        routeArmy.assign(tileCount, 0);
        routeDir.assign(tileCount, kNoDirection);
        bfsOrder.clear();
        bfsOrder.reserve(tileCount);

        paddingIndices.clear();
        paddingIndices.reserve(
            static_cast<std::size_t>(2 * stride + 2 * height));
        const pos_t lastRow = height + 1;
        for (pos_t y = 0; y < stride; ++y) {
            paddingIndices.push_back(static_cast<std::uint32_t>(y));
            paddingIndices.push_back(
                static_cast<std::uint32_t>(lastRow * stride + y));
        }
        for (pos_t x = 1; x <= height; ++x) {
            paddingIndices.push_back(static_cast<std::uint32_t>(x * stride));
            paddingIndices.push_back(
                static_cast<std::uint32_t>(x * stride + width + 1));
        }
    }

    void requestMove(const BoardView& boardView,
                     std::span<const RankItem> newRank) override {
        rank.assign(newRank.begin(), newRank.end());
        std::ranges::sort(rank, {}, &RankItem::player);

        moveQueue.clear();

        boardView.forEachTile([&](Coord pos, const TileView& tile) {
            const std::size_t i = indexOf(pos);
            if (tile.visible && typeCode[i] >= kFogTypeBase) typeCode[i] = 0;

            if (tile.visible && tile.type == TILE_GENERAL &&
                tile.occupier >= 0 && tile.occupier < playerCount) {
                generals[tile.occupier] = pos;
            }
        });

        if (boardView.tileAt(focus).occupier != id ||
            boardView.tileAt(focus).army == 0) {
            focus = findMaxArmyPos(boardView);
        }

        mode = BotMode::EXPLORE;
        index_t targetPlayer = -1;
        army_t targetArmy = kInf;
        for (index_t p = 0; p < playerCount; ++p) {
            if (p == id || !rank[p].alive || generals[p] == Coord{-1, -1})
                continue;
            mode = BotMode::ATTACK;
            if (rank[p].army < targetArmy) {
                targetArmy = rank[p].army;
                targetPlayer = p;
            }
        }

        const bool needValues = mode == BotMode::EXPLORE;
        runSearch(boardView, focus);

        const Coord target = needValues ? chooseExploreTarget(boardView)
                                        : generals[targetPlayer];
        buildRoute(boardView, target);
        traceRoute(boardView, target);
        queueRoute();
    }
};

static BotRegistrar<ZlyBot> zlyBot_reg("ZlyBot");

// Copyright (C) 2026 AppOfficer
// SPDX-License-Identifier: GPL-3.0-or-later

/**
 * @file zlyBot_v2.cpp
 *
 * ZlyBot v2: memory-aware weighted search.
 *
 * @author AppOfficer
 */

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <queue>
#include <utility>
#include <vector>

#include "core/bot.h"
#include "core/game.hpp"

class ZlyBot_v2 : public BasicBot {
   private:
    using value_t = std::int64_t;

    static constexpr std::int32_t kDistInf = 32767;
    static constexpr value_t kInf = 10'000'000'000'000'000LL;
    static constexpr value_t kPaddingDist = -1;
    static constexpr std::uint32_t kNoIndex = 0xFFFFFFFFu;
    static constexpr std::uint8_t kDirectionCount = 4;

    static constexpr std::array<Coord, 4> kDirs = {
        {{-1, 0}, {0, -1}, {1, 0}, {0, 1}}};

    enum class BotMode { ATTACK, EXPLORE };

    static constexpr std::array<value_t, 16> kTileWeight = [] {
        std::array<value_t, 16> weight{};
        weight[TILE_BLANK] = 60;
        weight[TILE_SWAMP] = -1'500'000'000;
        weight[TILE_MOUNTAIN] = -kInf;
        weight[TILE_SPAWN] = 10;
        weight[TILE_CITY] = 300;
        weight[TILE_DESERT] = 0;
        weight[TILE_LOOKOUT] = -kInf;
        weight[TILE_OBSERVATORY] = -kInf;
        weight[TILE_OBSTACLE] = 300;
        return weight;
    }();

    struct TileMemory {
        army_t army = 0;
        tile_type_e type = TILE_BLANK;
        index_t occupier = -1;
        bool visible = false;
        bool typeKnown = false;
        bool seenBefore = false;
    };

    using HeapEntry = std::pair<value_t, std::uint32_t>;
    class DijkstraQueue
        : public std::priority_queue<HeapEntry, std::vector<HeapEntry>,
                                     std::greater<>> {
       public:
        void reset() noexcept { this->c.clear(); }
    };

    class DistanceQueue {
       public:
        void reset() noexcept {
            for (auto& bucket : buckets_) bucket.clear();
            last_ = 0;
            size_ = 0;
        }

        [[nodiscard]] bool empty() const noexcept { return size_ == 0; }

        void push(std::uint32_t key, std::uint32_t node) {
            ++size_;
            buckets_[IndexOf(key)].emplace_back(key, node);
        }

        [[nodiscard]] std::pair<std::uint32_t, std::uint32_t> pop() {
            if (buckets_[0].empty()) {
                std::size_t bucket = 1;
                while (buckets_[bucket].empty()) ++bucket;

                last_ = buckets_[bucket][0].first;
                for (const auto& entry : buckets_[bucket]) {
                    last_ = std::min(last_, entry.first);
                }
                for (const auto& entry : buckets_[bucket]) {
                    buckets_[IndexOf(entry.first)].push_back(entry);
                }
                buckets_[bucket].clear();
            }

            auto entry = buckets_[0].back();
            buckets_[0].pop_back();
            --size_;
            return entry;
        }

       private:
        static constexpr std::size_t kBucketCount = 32;
        std::array<std::vector<std::pair<std::uint32_t, std::uint32_t>>,
                   kBucketCount>
            buckets_{};
        std::uint32_t last_ = 0;
        std::size_t size_ = 0;

        [[nodiscard]] std::size_t IndexOf(std::uint32_t key) const noexcept {
            return static_cast<std::size_t>(std::bit_width(key ^ last_));
        }
    };

    pos_t height = 0;
    pos_t width = 0;
    pos_t stride = 0;
    index_t playerCount = 0;
    index_t id = 0;
    turn_t halfTurn = 0;
    turn_t turn = 0;
    std::array<std::ptrdiff_t, 4> step{};

    BotMode mode = BotMode::EXPLORE;
    Coord focus{0, 0};
    std::vector<RankItem> rank;
    std::vector<Coord> generals;
    std::deque<Coord> route;

    std::vector<TileMemory> memory;
    std::vector<std::int32_t> dist;
    std::vector<std::int32_t> enterCost;
    std::vector<value_t> routeDist;
    std::vector<std::uint32_t> routePrev;
    std::vector<std::uint8_t> routeVisited;
    std::vector<std::uint32_t> paddingIndices;
    DistanceQueue distanceQueue;
    DijkstraQueue queue;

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

    [[nodiscard]] static constexpr value_t typeCost(tile_type_e type) noexcept {
        switch (type) {
            case TILE_BLANK:       return 0;
            case TILE_SWAMP:       return 10;
            case TILE_MOUNTAIN:    return kInf;
            case TILE_SPAWN:       return 0;
            case TILE_CITY:        return 1;
            case TILE_DESERT:      return 0;
            case TILE_LOOKOUT:     return kInf;
            case TILE_OBSERVATORY: return kInf;
            case TILE_OBSTACLE:    return 5;
            default:               return kInf;
        }
    }

    [[nodiscard]] Coord findMaxArmyPos() const {
        army_t maxArmy = 0;
        Coord best = generals[id];
        for (pos_t x = 1; x <= height; ++x) {
            std::size_t index = static_cast<std::size_t>(x * stride + 1);
            for (pos_t y = 1; y <= width; ++y, ++index) {
                const TileMemory& tile = memory[index];
                if (tile.occupier == id && tile.army > maxArmy) {
                    maxArmy = tile.army;
                    best = Coord{x, y};
                }
            }
        }
        return best;
    }

    void updateMemory(const BoardView& board) {
        const auto tiles = board.tiles();
        for (pos_t x = 1; x <= height; ++x) {
            std::size_t index = static_cast<std::size_t>(x * stride + 1);
            for (pos_t y = 1; y <= width; ++y, ++index) {
                const TileView& view = tiles[index];
                TileMemory& tile = memory[index];

                if (tile.army > 0) --tile.army;
                if (view.visible || view.type == TILE_SWAMP)
                    tile.seenBefore = true;

                if (view.visible) {
                    tile.type = view.type;
                    tile.typeKnown = true;
                    tile.army = view.army;
                    tile.occupier = view.occupier;
                    tile.visible = true;
                    if (view.type == TILE_GENERAL && view.occupier >= 0 &&
                        view.occupier < playerCount) {
                        generals[view.occupier] = Coord{x, y};
                    }
                } else {
                    tile.occupier = -1;
                    tile.visible = false;
                    if (!tile.typeKnown) tile.type = view.type;
                    if (!tile.seenBefore) {
                        switch (tile.type) {
                            case TILE_BLANK:
                            case TILE_SWAMP:       tile.army = 0; break;
                            case TILE_MOUNTAIN:
                            case TILE_LOOKOUT:
                            case TILE_OBSERVATORY: tile.army = kInf; break;
                            case TILE_SPAWN:       tile.army = -kInf; break;
                            case TILE_CITY:
                            case TILE_DESERT:
                            case TILE_OBSTACLE:    tile.army = 40; break;
                            default:               break;
                        }
                    }
                }

                if (isImpassableTile(tile.type)) {
                    enterCost[index] = kDistInf;
                } else {
                    value_t cost = 10;
                    if (!tile.visible || tile.occupier != id) {
                        cost += std::max(tile.army, army_t{0});
                    }
                    if (tile.type == TILE_SWAMP) cost += 100;
                    enterCost[index] = static_cast<std::int32_t>(
                        std::min(cost, static_cast<value_t>(kDistInf)));
                }
            }
        }
    }

    void buildDistanceField() {
        std::ranges::fill(dist, kDistInf);
        for (const std::uint32_t i : paddingIndices) dist[i] = kPaddingDist;

        const std::uint32_t source = index32(focus);
        dist[source] = 0;
        distanceQueue.reset();
        distanceQueue.push(0, source);

        while (!distanceQueue.empty()) {
            const auto [curDist, cur] = distanceQueue.pop();
            if (static_cast<std::int32_t>(curDist) > dist[cur]) continue;

            for (std::uint8_t d = 0; d < kDirectionCount; ++d) {
                const std::uint32_t next = static_cast<std::uint32_t>(
                    static_cast<std::ptrdiff_t>(cur) + step[d]);
                if (dist[next] < 0) continue;

                const std::int32_t nextDist =
                    static_cast<std::int32_t>(curDist) + enterCost[next];
                if (nextDist < dist[next]) {
                    dist[next] = nextDist;
                    distanceQueue.push(static_cast<std::uint32_t>(nextDist),
                                       next);
                }
            }
        }
    }

    [[nodiscard]] Coord chooseExploreTarget() const {
        value_t bestValue = -kInf;
        Coord best = focus;
        const double age = static_cast<double>(turn) -
                           100000.0 / static_cast<double>(rank[id].army);

        for (pos_t x = 1; x <= height; ++x) {
            std::size_t index = static_cast<std::size_t>(x * stride + 1);
            for (pos_t y = 1; y <= width; ++y, ++index) {
                const TileMemory& tile = memory[index];
                if (tile.occupier != id) {
                    value_t value = kTileWeight[tile.type];
                    value -= dist[index];
                    value -= tile.army;
                    value = static_cast<value_t>(static_cast<double>(value) -
                                                 (tile.seenBefore ? age : 0.0));

                    if (tile.visible && tile.occupier != -1) {
                        army_t adjacentMin = kInf;
                        for (std::uint8_t d = 0; d < kDirectionCount; ++d) {
                            const std::size_t adj = static_cast<std::size_t>(
                                static_cast<std::ptrdiff_t>(index) + step[d]);
                            const TileMemory& neighbour = memory[adj];
                            if (neighbour.visible &&
                                neighbour.occupier == tile.occupier) {
                                adjacentMin =
                                    std::min(adjacentMin, neighbour.army);
                            }
                        }
                        if (adjacentMin == kInf) adjacentMin = tile.army;
                        value += 2 * (tile.army - adjacentMin);
                    }

                    if (value > bestValue) {
                        bestValue = value;
                        best = Coord{x, y};
                    }
                }
            }
        }
        return best;
    }

    void findRoute(Coord dest) {
        std::ranges::fill(routeDist, kInf);
        std::ranges::fill(routePrev, kNoIndex);
        std::ranges::fill(routeVisited, 0);
        for (const std::uint32_t i : paddingIndices) routeVisited[i] = 1;

        const std::uint32_t start = index32(focus);
        const std::uint32_t destIndex = index32(dest);
        routeDist[start] = 0;
        queue.reset();
        queue.emplace(0, start);

        while (!queue.empty()) {
            const auto [curVal, cur] = queue.top();
            queue.pop();
            if (curVal > routeDist[cur]) continue;
            if (routeVisited[cur]) continue;
            routeVisited[cur] = 1;
            if (cur == destIndex) break;

            for (std::uint8_t d = 0; d < kDirectionCount; ++d) {
                const std::uint32_t next = static_cast<std::uint32_t>(
                    static_cast<std::ptrdiff_t>(cur) + step[d]);
                if (routeVisited[next]) continue;

                const TileMemory& tile = memory[next];
                if (isImpassableTile(tile.type)) continue;

                const value_t armyCost =
                    tile.occupier == id ? -tile.army : tile.army;
                const value_t nextVal =
                    curVal + 1000 + armyCost + typeCost(tile.type);
                if (nextVal < routeDist[next]) {
                    routeDist[next] = nextVal;
                    routePrev[next] = cur;
                    queue.emplace(nextVal, next);
                }
            }
        }

        route.clear();
        std::uint32_t pos = destIndex;
        while (pos != kNoIndex) {
            route.push_front(coordOf(pos));
            pos = routePrev[pos];
        }
        route.pop_front();

        if (route.empty() && focus != dest) {
            for (const Coord delta : kDirs) {
                const Coord next = focus + delta;
                if (!isImpassableTile(memory[indexOf(next)].type)) {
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

        halfTurn = turn = 0;
        mode = BotMode::EXPLORE;
        focus = Coord{0, 0};
        generals.assign(playerCount, Coord{-1, -1});

        const std::size_t tileCount = static_cast<std::size_t>(height + 2) *
                                      static_cast<std::size_t>(stride);
        memory.assign(tileCount, TileMemory{});
        dist.assign(tileCount, kDistInf);
        enterCost.assign(tileCount, kDistInf);
        routeDist.assign(tileCount, kInf);
        routePrev.assign(tileCount, kNoIndex);
        routeVisited.assign(tileCount, 0);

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
        ++halfTurn;
        turn += halfTurn & 1;

        rank.assign(newRank.begin(), newRank.end());
        std::ranges::sort(rank, {}, &RankItem::player);

        moveQueue.clear();
        updateMemory(boardView);

        const std::size_t focusIndex = indexOf(focus);
        if (memory[focusIndex].occupier != id || memory[focusIndex].army == 0) {
            focus = findMaxArmyPos();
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

        Coord target = focus;
        if (mode == BotMode::EXPLORE) {
            buildDistanceField();
            target = chooseExploreTarget();
        } else {
            target = generals[targetPlayer];
        }

        findRoute(target);
        queueRoute();
    }
};

static BotRegistrar<ZlyBot_v2> zlyBot_v2_reg("ZlyBot v2");

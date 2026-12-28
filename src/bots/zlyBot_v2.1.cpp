// Copyright (C) 2026 AppOfficer
// SPDX-License-Identifier: GPL-3.0-or-later

/**
 * @file zlyBot_v2.1.cpp
 *
 * ZlyBot v2.1 — dual-focus, memory-aware bot.
 *
 * @author AppOfficer
 */

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <ranges>
#include <utility>
#include <vector>

#include "core/bot.h"
#include "core/game.hpp"

class ZlyBot_v2_1 : public BasicBot {
   private:
    using value_t = std::intmax_t;
    constexpr static pos_t DIST_INF = 1048576;
    constexpr static int64_t INF = 10'000'000'000'000'000LL;
    static constexpr std::array<Coord, 4> delta = {Coord{-1, 0}, Coord{0, -1},
                                                   Coord{1, 0}, Coord{0, 1}};

    enum class BotMode { ATTACK, EXPLORE, DEFEND };
    BotMode mode;

    pos_t height, width, W;
    index_t playerCnt;
    index_t id;
    army_t totalArmy;

    turn_t halfTurn, turn;

    BoardView board;
    std::vector<RankItem> rank;

    struct RouteNode {
        value_t friendArmy;
        value_t oppoArmy;
        value_t key;
        value_t typeCost;
        std::uint32_t pos;
        std::int32_t dist;
        int parent;
        int next;
        std::uint64_t pathBits;  // entry directions, 2 bits per step

        [[nodiscard]] value_t united(
            value_t army, const std::vector<std::int32_t>& penaltyTable) const {
            const value_t penalty =
                dist < static_cast<value_t>(penaltyTable.size())
                    ? penaltyTable[static_cast<std::size_t>(dist)]
                    : static_cast<value_t>(
                          std::pow(static_cast<double>(dist), 0.9) * 200);
            return penalty -
                   (friendArmy > oppoArmy * 20 ? army
                                               : (friendArmy - oppoArmy)) +
                   typeCost;
        }
    };

    class LabelQueue {
       public:
        void reset() noexcept { data_.clear(); }
        void reserve(std::size_t n) { data_.reserve(n); }
        [[nodiscard]] bool empty() const noexcept { return data_.empty(); }

        void push(value_t key, int id) {
            data_.emplace_back(key, id);
            siftUp(data_.size() - 1);
        }

        [[nodiscard]] std::pair<value_t, int> pop() {
            auto top = data_.front();
            data_.front() = data_.back();
            data_.pop_back();
            if (!data_.empty()) siftDown(0);
            return top;
        }

       private:
        using Entry = std::pair<value_t, int>;
        std::vector<Entry> data_;

        [[nodiscard]] static bool less(const Entry& a,
                                       const Entry& b) noexcept {
            return a.first < b.first ||
                   (a.first == b.first && a.second < b.second);
        }

        void siftUp(std::size_t i) noexcept {
            while (i > 0) {
                const std::size_t parent = (i - 1) / 2;
                if (!less(data_[i], data_[parent])) break;
                std::swap(data_[i], data_[parent]);
                i = parent;
            }
        }

        void siftDown(std::size_t i) noexcept {
            const std::size_t n = data_.size();
            while (true) {
                const std::size_t first = i * 2 + 1;
                if (first >= n) break;
                std::size_t best = first;
                const std::size_t last = std::min(first + 2, n);
                for (std::size_t j = first + 1; j < last; ++j)
                    if (less(data_[j], data_[best])) best = j;
                if (!less(data_[best], data_[i])) break;
                std::swap(data_[best], data_[i]);
                i = best;
            }
        }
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

    struct TileInfo {
        int routeHead = -1;  // head of this tile's label frontier
        army_t army = 0;
        value_t danger = 0;
        int heat = 0;  // hot tiles forget their army faster
        tile_type_e type = tile_type_e(-1);
        index_t occupier = -1;
        bool visible = false;
        bool isSeenBefore = false;
    };

    std::vector<TileInfo> tiles;
    std::vector<RouteNode> routePool;  // label arena
    std::vector<char> routeAlive;      // 1 while the label is staged
    std::vector<int> routePos;         // tile -> position in rebuilt path
    std::vector<int> heatStamp;        // tile -> heat BFS token
    int heatToken = 0;
    std::vector<std::uint32_t> pathMark;
    std::uint32_t pathToken = 0;
    std::array<std::ptrdiff_t, 4> step{};
    std::vector<std::uint8_t> padding;
    LabelQueue labelQueue;
    std::vector<std::int32_t> enterCost;
    std::vector<std::int32_t> distFocus;
    std::vector<std::int32_t> distHome;
    std::vector<std::int32_t> distSpawn;
    std::vector<std::uint8_t> homeMember;
    int homeRemaining = 0;
    std::vector<int> routePath;
    std::vector<int> routeSimple;
    std::vector<std::uint32_t> bfsQueue;
    std::vector<std::pair<std::uint32_t, int>> heatQueue;
    DistanceQueue distanceQueue;
    std::vector<std::int32_t> distPenaltyTable;  // 200 * d^0.9
    constexpr static int kFrontierLabels = 2;    // labels kept per tile
    std::array<Coord, 2> focus{};
    Coord exploreTarget{};
    std::vector<bool> alive;
    std::vector<Coord> generals;
    std::deque<Coord> route;
    std::vector<Coord> visibleEnemies;
    std::array<value_t, 16> tileTypeWeight{};
    pos_t homeZoneMaxRange;
    std::vector<Coord> homeZone;
    Coord spawnCoord;

    [[nodiscard]] inline size_t idx(pos_t x, pos_t y) const {
        return static_cast<size_t>(x * W + y);
    }
    [[nodiscard]] inline size_t idx(Coord coo) const {
        return static_cast<size_t>(coo.x * W + coo.y);
    }
    [[nodiscard]] inline Coord coordOf(std::uint32_t i) const {
        const auto w = static_cast<std::uint32_t>(W);
        return Coord{static_cast<pos_t>(i / w), static_cast<pos_t>(i % w)};
    }

    inline TileInfo& tileAt(pos_t x, pos_t y) { return tiles[idx(x, y)]; }
    inline const TileInfo& tileAt(pos_t x, pos_t y) const {
        return tiles[idx(x, y)];
    }
    inline TileInfo& tileAt(Coord coo) { return tiles[idx(coo)]; }
    inline const TileInfo& tileAt(Coord coo) const { return tiles[idx(coo)]; }

    [[nodiscard]] inline tile_type_e typeAtIndex(std::uint32_t i) {
        TileInfo& t = tiles[i];
        if (t.type != tile_type_e(-1)) return t.type;
        return t.type = board.tiles()[i].type;
    }
    [[nodiscard]] inline tile_type_e typeAt(Coord pos) {
        return typeAtIndex(static_cast<std::uint32_t>(idx(pos)));
    }

    void dijkstraFocus(Coord start) {
        std::ranges::fill(distFocus, DIST_INF);
        const auto source = static_cast<std::uint32_t>(idx(start));
        distFocus[source] = 0;
        distanceQueue.reset();
        distanceQueue.push(0, source);

        while (!distanceQueue.empty()) {
            const auto [curDist, cur] = distanceQueue.pop();
            const auto baseDist = static_cast<std::int32_t>(curDist);
            if (baseDist > distFocus[cur]) continue;

            for (int i = 0; i < 4; ++i) {
                const auto next = static_cast<std::uint32_t>(
                    static_cast<std::ptrdiff_t>(cur) + step[i]);
                if (padding[next]) continue;

                const std::int32_t nextDist = baseDist + enterCost[next];
                if (nextDist < distFocus[next]) {
                    distFocus[next] = nextDist;
                    distanceQueue.push(static_cast<std::uint32_t>(nextDist),
                                       next);
                }
            }
        }
    }

    void dijkstraHome(Coord start) {
        std::ranges::fill(distHome, DIST_INF);
        if (homeRemaining == 0) return;

        const auto source = static_cast<std::uint32_t>(idx(start));
        distHome[source] = 0;
        distanceQueue.reset();
        distanceQueue.push(0, source);
        int remaining = homeRemaining;

        while (!distanceQueue.empty()) {
            const auto [curDist, cur] = distanceQueue.pop();
            const auto baseDist = static_cast<std::int32_t>(curDist);
            if (baseDist > distHome[cur]) continue;

            if (homeMember[cur]) {
                if (--remaining == 0) break;
            }

            for (int i = 0; i < 4; ++i) {
                const auto next = static_cast<std::uint32_t>(
                    static_cast<std::ptrdiff_t>(cur) + step[i]);
                if (padding[next]) continue;

                const std::int32_t nextDist = baseDist + enterCost[next];
                if (nextDist < distHome[next]) {
                    distHome[next] = nextDist;
                    distanceQueue.push(static_cast<std::uint32_t>(nextDist),
                                       next);
                }
            }
        }
    }

    void dijkstraBFS(Coord start) {
        std::ranges::fill(distSpawn, DIST_INF);
        const auto source = static_cast<std::uint32_t>(idx(start));
        distSpawn[source] = 0;

        bfsQueue.clear();
        bfsQueue.push_back(source);
        for (std::size_t head = 0; head < bfsQueue.size(); ++head) {
            const std::uint32_t cur = bfsQueue[head];
            const std::int32_t curDist = distSpawn[cur];
            for (int i = 0; i < 4; ++i) {
                const auto next = static_cast<std::uint32_t>(
                    static_cast<std::ptrdiff_t>(cur) + step[i]);
                if (padding[next]) continue;

                TileInfo& nt = tiles[next];
                if (isImpassableTile(nt.type)) continue;
                if (distSpawn[next] != DIST_INF) continue;
                distSpawn[next] = curDist + 1;
                bfsQueue.push_back(next);
            }
        }
    }

    BotMode updateMode(value_t homeZoneDangerAver, bool homeZoneThreat,
                       value_t homeZoneDanger) {
        if ((mode == BotMode::ATTACK && homeZoneDangerAver > 5) ||
            (mode == BotMode::EXPLORE && homeZoneDangerAver > 0) ||
            homeZoneThreat) {
            return BotMode::DEFEND;
        }
        if (mode == BotMode::DEFEND && homeZoneDanger <= 0) {
            return BotMode::EXPLORE;
        }
        return mode;
    }

    /// Rebuild the home zone and its spawn distance field.
    void refreshHomeZone() {
        homeZone.clear();
        dijkstraBFS(spawnCoord);
        const auto defenseDist =
            std::clamp(static_cast<int>(std::sqrt(rank[id].land) - 4.0),
                       static_cast<int>(3), static_cast<int>(homeZoneMaxRange));
        std::ranges::fill(homeMember, 0);
        homeRemaining = 0;
        for (pos_t i = 1; i <= height; ++i) {
            std::size_t index = static_cast<std::size_t>(i * W + 1);
            for (pos_t j = 1; j <= width; ++j, ++index) {
                const TileInfo& t = tiles[index];
                if (distSpawn[index] <= defenseDist &&
                    !(t.type == TILE_SWAMP &&
                      (!t.visible || t.occupier == -1))) {
                    homeZone.emplace_back(i, j);
                    homeMember[index] = 1;
                    ++homeRemaining;
                }
            }
        }
    }

    /// Score tiles for exploration and defence; update exploreTarget.
    void scoreTiles() {
        const double age = static_cast<double>(turn) -
                           100000.0 / static_cast<double>(rank[id].army);
        value_t bestExploreValue = -INF;
        Coord bestExploreTarget = focus[0];
        for (pos_t i = 1; i <= height; ++i) {
            std::size_t index = static_cast<std::size_t>(i * W + 1);
            for (pos_t j = 1; j <= width; ++j, ++index) {
                TileInfo& t = tiles[index];
                if (t.occupier == id) {
                    t.danger = -INF;
                    continue;
                }

                const tile_type_e tt = t.type;
                value_t value = tileTypeWeight[tt];
                value -= distFocus[index];
                value -= t.army;
                t.danger = -tileTypeWeight[tt];
                t.danger -= distSpawn[index] * 2;
                t.danger -= distHome[index] / 2;
                value = static_cast<value_t>(static_cast<double>(value) -
                                             (t.isSeenBefore ? age : 0.0));

                if (t.visible && t.occupier != -1) {
                    army_t adjacent_minimum_same_player = INF;
                    for (int k = 0; k < 4; ++k) {
                        const std::size_t adj = static_cast<std::size_t>(
                            static_cast<std::ptrdiff_t>(index) + step[k]);
                        const TileInfo& at = tiles[adj];
                        if (at.visible && at.occupier == t.occupier)
                            adjacent_minimum_same_player =
                                std::min(adjacent_minimum_same_player, at.army);
                    }
                    if (adjacent_minimum_same_player == INF)
                        adjacent_minimum_same_player = t.army;
                    value += 2 * (t.army - adjacent_minimum_same_player);
                }
                if (t.visible) {
                    if (t.occupier != -1)
                        t.danger += 2 * t.army;
                    else
                        t.danger -= t.army / 2;
                }
                if (!isImpassableTile(tt) && value > bestExploreValue) {
                    bestExploreValue = value;
                    bestExploreTarget = Coord(i, j);
                }
            }
        }
        exploreTarget = bestExploreTarget;
    }

    /// Build the fields the move planner needs for this half-turn.
    void calcData(Coord foc0, Coord foc1) {
        dijkstraFocus(foc0);
        refreshHomeZone();
        dijkstraHome(foc1);
        scoreTiles();
    }

    /// Label-setting search from @p start to @p desti, leaving the steps to
    /// walk in `route`.  Labels are pruned by per-tile dominance and width.
    void findRoute(Coord start, Coord desti) {
        auto typeCost = [](tile_type_e type) -> value_t {
            switch (type) {
                case TILE_BLANK:    return 0;
                case TILE_SWAMP:    return 10;
                case TILE_SPAWN:    return 0;
                case TILE_CITY:     return 1;
                case TILE_DESERT:   return 0;
                case TILE_OBSTACLE: return 5;
                default:            return INF;
            }
        };

        const long long popLimit =
            8LL * static_cast<long long>(tiles.size()) + 1024;

        for (TileInfo& t : tiles) t.routeHead = -1;
        routePool.clear();
        routeAlive.clear();
        routePool.reserve(tiles.size() * 4);
        routeAlive.reserve(tiles.size() * 4);

        auto unlink = [&](int tileId, int labelId) {
            int* p = &tiles[tileId].routeHead;
            while (*p != -1) {
                if (*p == labelId) {
                    *p = routePool[labelId].next;
                    return;
                }
                p = &routePool[*p].next;
            }
        };
        auto insert = [&](int tileId, const RouteNode& node) {
            int labelId = static_cast<int>(routePool.size());
            routePool.push_back(node);
            routeAlive.push_back(1);
            routePool[labelId].next = tiles[tileId].routeHead;
            tiles[tileId].routeHead = labelId;
            return labelId;
        };
        auto trim = [&](int tileId) {
            int count = 0;
            for (int q = tiles[tileId].routeHead; q != -1;
                 q = routePool[q].next)
                ++count;
            while (count > kFrontierLabels) {
                int worst = -1;
                for (int q = tiles[tileId].routeHead; q != -1;
                     q = routePool[q].next)
                    if (worst == -1 || routePool[q].key > routePool[worst].key)
                        worst = q;
                unlink(tileId, worst);
                routeAlive[worst] = 0;
                --count;
            }
        };

        // Labels carry their last CYCLE_WINDOW directions, two bits each, so
        // the simple-path lookback stays in registers.
        constexpr int CYCLE_WINDOW = 32;
        auto markPath = [&](int labelId, std::uint32_t from,
                            std::int32_t depth) {
            ++pathToken;
            if (pathToken == 0) {
                std::ranges::fill(pathMark, 0);
                pathToken = 1;
            }
            const int window = static_cast<int>(
                std::min<std::int32_t>(CYCLE_WINDOW, depth + 1));
            std::uint64_t bits = routePool[labelId].pathBits;
            auto cur = static_cast<std::ptrdiff_t>(from);
            for (int k = 0; k < window; ++k) {
                pathMark[static_cast<std::size_t>(cur)] = pathToken;
                cur -= step[static_cast<int>(bits & 3u)];
                bits >>= 2;
            }
        };

        const auto startIndex = static_cast<std::uint32_t>(idx(start));
        const auto destIndex = static_cast<std::uint32_t>(idx(desti));
        const auto spawnIndex = static_cast<std::uint32_t>(idx(spawnCoord));

        auto incNode = [&](std::uint32_t curPos, std::int32_t curDist,
                           value_t curFriend, value_t curOppo,
                           value_t curTypeCost, std::uint32_t next, int parent,
                           tile_type_e tt) -> RouteNode {
            RouteNode node{};
            node.dist = curDist + 1;
            const TileInfo& t = tiles[next];
            if (curPos == spawnIndex &&
                (mode == BotMode::EXPLORE || mode == BotMode::DEFEND))
                curFriend >>= 1;
            if (t.occupier == id)
                curFriend += (t.army - 1);
            else
                curOppo += (t.army + 1);
            node.friendArmy = curFriend;
            node.oppoArmy = curOppo;
            node.typeCost = curTypeCost + typeCost(tt);
            node.pos = next;
            node.key = node.united(totalArmy, distPenaltyTable);
            node.parent = parent;
            return node;
        };

        labelQueue.reset();
        RouteNode startNode{};
        startNode.friendArmy = tiles[startIndex].army;
        startNode.oppoArmy = 0;
        startNode.typeCost = 0;
        startNode.pos = startIndex;
        startNode.dist = 0;
        startNode.parent = -1;
        startNode.key = startNode.united(totalArmy, distPenaltyTable);
        const int startId = insert(static_cast<int>(startIndex), startNode);
        labelQueue.push(startNode.key, startId);

        value_t bestKey = INF;
        int bestId = -1;
        long long pops = 0;
        while (!labelQueue.empty()) {
            auto [curKey, curId] = labelQueue.pop();
            if (!routeAlive[curId]) continue;

            const RouteNode& stored = routePool[curId];
            if (curKey != stored.key) continue;
            if (++pops > popLimit) break;

            const std::uint32_t curPos = stored.pos;
            const std::int32_t curDist = stored.dist;
            const value_t curFriend = stored.friendArmy;
            const value_t curOppo = stored.oppoArmy;
            const value_t curTypeCost = stored.typeCost;
            const std::uint64_t curBits = stored.pathBits;

            if (curPos == destIndex) {
                if (curKey < bestKey) {
                    bestKey = curKey;
                    bestId = curId;
                }
                continue;
            }

            const int parentId = stored.parent;
            const std::uint32_t parentTile =
                parentId >= 0 ? routePool[parentId].pos : 0xFFFFFFFFu;
            bool pathMarked = false;
            for (int i = 0; i < 4; ++i) {
                const auto next = static_cast<std::uint32_t>(
                    static_cast<std::ptrdiff_t>(curPos) + step[i]);
                if (padding[next] || next == parentTile) continue;

                const tile_type_e tt = tiles[next].type;
                if (isImpassableTile(tt)) continue;

                if (!pathMarked) {
                    markPath(curId, curPos, curDist);
                    pathMarked = true;
                }
                if (pathMark[next] == pathToken) continue;

                const int tileId = static_cast<int>(next);
                RouteNode nextNode =
                    incNode(curPos, curDist, curFriend, curOppo, curTypeCost,
                            next, curId, tt);
                nextNode.pathBits =
                    (curBits << 2) | static_cast<std::uint64_t>(i);
                if (nextNode.dist >= DIST_INF) continue;

                bool dominated = false;
                for (int q = tiles[tileId].routeHead; q != -1;
                     q = routePool[q].next) {
                    if (routePool[q].dist <= nextNode.dist &&
                        routePool[q].friendArmy >= nextNode.friendArmy &&
                        routePool[q].oppoArmy <= nextNode.oppoArmy &&
                        routePool[q].typeCost <= nextNode.typeCost) {
                        dominated = true;
                        break;
                    }
                }
                if (dominated) continue;
                for (int q = tiles[tileId].routeHead; q != -1;) {
                    int qn = routePool[q].next;
                    if (nextNode.dist <= routePool[q].dist &&
                        nextNode.friendArmy >= routePool[q].friendArmy &&
                        nextNode.oppoArmy <= routePool[q].oppoArmy &&
                        nextNode.typeCost <= routePool[q].typeCost) {
                        unlink(tileId, q);
                        routeAlive[q] = 0;
                    }
                    q = qn;
                }
                int newId = insert(tileId, nextNode);
                trim(tileId);
                if (routeAlive[newId])
                    labelQueue.push(routePool[newId].key, newId);
            }
        }

        route.clear();
        if (bestId >= 0) {
            routePath.clear();
            for (int q = bestId; q != -1; q = routePool[q].parent)
                routePath.push_back(static_cast<int>(routePool[q].pos));

            routeSimple.clear();
            auto& path = routePath;
            auto& simple = routeSimple;
            simple.reserve(path.size());
            for (auto it = path.rbegin(); it != path.rend(); ++it) {
                const int id = *it;
                const int prev = routePos[id];
                if (prev >= 0) {
                    for (std::size_t q = static_cast<std::size_t>(prev) + 1;
                         q < simple.size(); ++q)
                        routePos[simple[q]] = -1;
                    simple.resize(static_cast<std::size_t>(prev) + 1);
                    continue;
                }
                routePos[id] = static_cast<int>(simple.size());
                simple.push_back(id);
            }
            for (const int id : simple) routePos[id] = -1;
            for (std::size_t q = 1; q < simple.size(); ++q)
                route.push_back(coordOf(static_cast<std::uint32_t>(simple[q])));
        }

        if (route.empty() && start != desti) {
            for (int i = 0; i < 4; ++i) {
                Coord next = start + delta[i];
                if (!isImpassableTile(typeAt(next))) {
                    route.push_back(next);
                    break;
                }
            }
        }
    }

    Coord findMaxArmyPos() {
        army_t maxArmy = 0;
        Coord maxCoo = generals[id];
        for (pos_t i = 1; i <= height; ++i) {
            for (pos_t j = 1; j <= width; ++j) {
                const TileInfo& t = tileAt(i, j);
                if (t.occupier == id && t.army > maxArmy) {
                    maxArmy = t.army;
                    maxCoo = Coord(i, j);
                }
            }
        }
        return maxCoo;
    }

    Coord findMaxArmyPosInHomeZone() {
        army_t maxArmy = 0;
        Coord maxCoo = spawnCoord;
        for (auto pos : homeZone) {
            const TileInfo& t = tileAt(pos);
            if (t.visible && t.occupier == id) {
                if (t.army > maxArmy) {
                    maxArmy = t.army;
                    maxCoo = pos;
                }
            }
        }
        return maxCoo;
    }

   public:
    void init(index_t playerId, const GameConstantsPack& constants) override {
        id = playerId;
        height = constants.mapHeight;
        width = constants.mapWidth;
        W = width + 2;
        playerCnt = constants.playerCount;

        halfTurn = turn = 0;

        homeZoneMaxRange =
            std::max(static_cast<pos_t>(10), std::max(height, width) >> 1);

        focus[0] = focus[1] = Coord(0, 0);
        tileTypeWeight[TILE_BLANK] = 60;
        tileTypeWeight[TILE_SWAMP] = -1500000000;
        tileTypeWeight[TILE_MOUNTAIN] = -INF;
        tileTypeWeight[TILE_SPAWN] = 10;
        tileTypeWeight[TILE_CITY] = 300;
        tileTypeWeight[TILE_DESERT] = 0;
        tileTypeWeight[TILE_LOOKOUT] = -INF;
        tileTypeWeight[TILE_OBSERVATORY] = -INF;
        tileTypeWeight[TILE_OBSTACLE] = 300;
        alive.assign(constants.playerCount, true);
        generals.assign(constants.playerCount, Coord(-1, -1));

        tiles.assign((height + 2) * W, TileInfo{});
        routePos.assign(tiles.size(), -1);
        heatStamp.assign(tiles.size(), 0);
        enterCost.assign(tiles.size(), DIST_INF);
        distFocus.assign(tiles.size(), DIST_INF);
        distHome.assign(tiles.size(), DIST_INF);
        distSpawn.assign(tiles.size(), DIST_INF);
        bfsQueue.reserve(tiles.size());
        homeMember.assign(tiles.size(), 0);
        labelQueue.reserve(tiles.size() * 4);
        step = {-static_cast<std::ptrdiff_t>(W), -1,
                static_cast<std::ptrdiff_t>(W), 1};
        padding.assign(tiles.size(), 0);
        for (pos_t y = 0; y < W; ++y) {
            padding[static_cast<std::size_t>(y)] = 1;
            padding[static_cast<std::size_t>((height + 1) * W + y)] = 1;
        }
        for (pos_t x = 1; x <= height; ++x) {
            padding[static_cast<std::size_t>(x * W)] = 1;
            padding[static_cast<std::size_t>(x * W + width + 1)] = 1;
        }
        pathMark.assign(tiles.size(), 0);
        pathToken = 0;
        distPenaltyTable.resize(tiles.size() + 2);
        for (size_t d = 0; d < distPenaltyTable.size(); ++d)
            distPenaltyTable[d] = static_cast<std::int32_t>(
                std::pow(static_cast<double>(d), 0.9) * 200);
        mode = BotMode::EXPLORE;
    }

    void requestMove(const BoardView& boardView,
                     std::span<const RankItem> _rank) override {
        ++halfTurn;
        turn += (halfTurn & 1);

        board = boardView;
        rank.assign(_rank.begin(), _rank.end());

        std::ranges::sort(rank, {}, &RankItem::player);
        for (index_t i = 0; i < playerCnt; ++i) {
            alive[i] = rank[i].alive;
        }
        totalArmy = rank[id].army;

        moveQueue.clear();
        visibleEnemies.clear();

        observe();
        stampThreat();
        pickFocus();
        const index_t targetOppoId = pickAttackTarget();

        calcData(focus[0], focus[1]);
        evaluateDefense();
        act(targetOppoId);
    }

   private:
    /// Queue the route from findRoute, mirroring the engine's army bookkeeping.
    void queueRoute(Coord& from, bool halfIfGeneral) {
        if (route.empty()) return;
        Move ret = Move(MoveType::MOVE_ARMY, from, route.front(), false);
        if (halfIfGeneral && from == generals[id]) ret.takeHalf = true;

        const army_t takenArmy = tileAt(from).army >> ret.takeHalf;
        if (tileAt(route.front()).occupier != id)
            tileAt(route.front()).army -= takenArmy;
        else
            tileAt(route.front()).army += takenArmy;
        tileAt(from).army -= takenArmy;

        moveQueue.emplace_back(ret);
        for (auto it = route.begin() + 1; it != route.end(); ++it)
            moveQueue.emplace_back(
                Move(MoveType::MOVE_ARMY, *(it - 1), *it, false));
        from = route.front();
        route.pop_front();
    }

    void runAttack(index_t targetOppoId) {
        findRoute(focus[0], generals[targetOppoId]);
        queueRoute(focus[0], false);
    }

    void runExplore() {
        findRoute(focus[0], exploreTarget);
        queueRoute(focus[0], true);
    }

    void runDefend() {
        Coord bestTarget = focus[1];
        value_t bestDanger = -INF;
        for (auto pos : homeZone) {
            const TileInfo& t = tileAt(pos);
            if (t.danger > bestDanger) {
                bestDanger = t.danger;
                bestTarget = pos;
            }
        }
        findRoute(focus[1], bestTarget);
        queueRoute(focus[1], true);
    }

    /// Fold the visible board into the remembered tiles.
    void observe() {
        const auto views = board.tiles();
        for (pos_t i = 1; i <= height; ++i) {
            std::size_t index = static_cast<std::size_t>(i * W + 1);
            for (pos_t j = 1; j <= width; ++j, ++index) {
                TileInfo& t = tiles[index];
                const TileView& view = views[index];

                // remembered armies decay faster on hot tiles
                if (t.army > 0) {
                    t.army -= (1 + t.heat);
                    if (t.army < 0) t.army = 0;
                }
                t.heat = t.heat * 15 / 16;

                if (view.visible || view.type == TILE_SWAMP) {
                    t.isSeenBefore = true;
                }
                if (view.visible) {
                    t.type = view.type;
                    t.army = view.army;
                    t.occupier = view.occupier;
                    t.visible = true;
                    if (view.occupier != -1 && view.occupier != id)
                        visibleEnemies.emplace_back(i, j);
                } else {
                    t.visible = false;
                    t.occupier = -1;
                    if (!t.isSeenBefore) {
                        switch (
                            typeAtIndex(static_cast<std::uint32_t>(index))) {
                            case TILE_BLANK:       t.army = 0; break;
                            case TILE_SWAMP:       t.army = 0; break;
                            case TILE_MOUNTAIN:
                            case TILE_LOOKOUT:
                            case TILE_OBSERVATORY: t.army = INF; break;
                            case TILE_SPAWN:       t.army = -INF; break;
                            case TILE_CITY:
                            case TILE_DESERT:
                            case TILE_OBSTACLE:    t.army = 40; break;
                            default:               break;
                        }
                    }
                }
                if (t.type == tile_type_e(-1))
                    t.type = typeAtIndex(static_cast<std::uint32_t>(index));
                if (isImpassableTile(t.type)) {
                    enterCost[index] = DIST_INF;
                } else {
                    value_t cost = 10;
                    if (!t.visible || t.occupier != id)
                        cost += std::max(t.army, army_t(0));
                    if (t.type == TILE_SWAMP) cost += 100;
                    enterCost[index] =
                        static_cast<std::int32_t>(std::min<value_t>(
                            cost, static_cast<value_t>(DIST_INF)));
                }
                if (view.visible && view.type == TILE_GENERAL)
                    generals[view.occupier] = Coord(i, j);
            }
        }
    }

    /// Warm the passable tiles within HEAT_RANGE of each visible enemy.
    void stampThreat() {
        constexpr int HEAT_RANGE = 4;
        constexpr int HEAT_GAIN = 40;
        constexpr int HEAT_CAP = 260;
        if (!visibleEnemies.empty()) {
            ++heatToken;
            if (heatToken <= 0) {
                std::ranges::fill(heatStamp, 0);
                heatToken = 1;
            }
            heatQueue.clear();
            for (const Coord& e : visibleEnemies) {
                const auto source = static_cast<std::uint32_t>(idx(e));
                heatQueue.clear();
                heatQueue.emplace_back(source, 0);
                heatStamp[source] = heatToken;
                for (std::size_t head = 0; head < heatQueue.size(); ++head) {
                    const auto cur = heatQueue[head].first;
                    const int depth = heatQueue[head].second;
                    TileInfo& t = tiles[cur];
                    t.heat = std::min(t.heat + HEAT_GAIN, HEAT_CAP);
                    if (depth == HEAT_RANGE) continue;
                    for (int k = 0; k < 4; ++k) {
                        const auto nb = static_cast<std::uint32_t>(
                            static_cast<std::ptrdiff_t>(cur) + step[k]);
                        if (padding[nb]) continue;
                        if (heatStamp[nb] == heatToken) continue;
                        if (isImpassableTile(tiles[nb].type)) continue;
                        heatStamp[nb] = heatToken;
                        heatQueue.emplace_back(nb, depth + 1);
                    }
                }
            }
        }
    }

    /// Re-anchor each stack on the strongest stack we still hold.
    void pickFocus() {
        if (generals[id] != Coord(-1, -1)) spawnCoord = generals[id];
        if (tileAt(focus[0]).occupier != id || tileAt(focus[0]).army == 0)
            focus[0] = findMaxArmyPos();
        if (tileAt(focus[1]).occupier != id || tileAt(focus[1]).army == 0)
            focus[1] = findMaxArmyPosInHomeZone();
    }

    /// Choose the weakest living opponent with a known general.
    index_t pickAttackTarget() {
        index_t target = -1;
        army_t targetArmy = INF;
        for (pos_t i = 0; i < playerCnt; ++i) {
            if (i != id && generals[i] != Coord(-1, -1) && alive[i]) {
                mode = BotMode::ATTACK;
                if (rank[i].army < targetArmy) {
                    targetArmy = rank[i].army;
                    target = i;
                }
            }
        }
        if (target == -1 && mode == BotMode::ATTACK) mode = BotMode::EXPLORE;
        return target;
    }

    /// Enter DEFEND while the home zone is threatened; leave once it clears.
    void evaluateDefense() {
        bool homeZoneThreat = false;
        value_t homeZoneDanger = 0;
        const TileInfo& spawnTile = tileAt(spawnCoord);
        for (auto pos : homeZone) {
            const TileInfo& t = tileAt(pos);
            if (!t.visible || t.occupier != id) {
                homeZoneDanger += t.danger + 10;
            }
            if (t.visible && t.occupier != -1 && t.occupier != id &&
                t.army > spawnTile.army)
                homeZoneThreat = true;
        }
        value_t homeZoneDangerAver =
            homeZoneDanger / static_cast<value_t>(homeZone.size());

        mode = updateMode(homeZoneDangerAver, homeZoneThreat, homeZoneDanger);
        if (mode == BotMode::DEFEND) {
            auto newFocus1 = findMaxArmyPosInHomeZone();
            if (focus[1] != newFocus1) {
                if (!(tileAt(focus[1]).occupier == id &&
                      tileAt(focus[1]).army > tileAt(newFocus1).army))
                    focus[1] = newFocus1;
            }
        }
    }

    void act(index_t targetOppoId) {
        if (mode == BotMode::ATTACK)
            runAttack(targetOppoId);
        else if (mode == BotMode::EXPLORE)
            runExplore();
        else
            runDefend();
    }
};

static BotRegistrar<ZlyBot_v2_1> zlyBot_v2_1_reg("ZlyBot v2.1");

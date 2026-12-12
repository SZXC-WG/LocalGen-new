// Copyright (C) 2026 AppOfficer
// SPDX-License-Identifier: GPL-3.0-or-later

/**
 * @file zlyBot_v2.1.cpp
 *
 * ZlyBot v2.1
 *
 * @author AppOfficer
 */

#include <algorithm>
#include <array>
#include <cmath>
#include <concepts>
#include <queue>
#include <ranges>
#include <string>

#include "core/bot.h"
#include "core/game.hpp"

class ZlyBot_v2_1 : public BasicBot {
   private:
    using value_t = intmax_t;
    constexpr static pos_t DIST_INF = 1048576;
    constexpr static int64_t INF = 10'000'000'000'000'000LL;
    static constexpr std::array<Coord, 4> delta = {
        Coord{-1, 0}, Coord{0, -1}, Coord{1, 0}, Coord{0, 1}};

    enum class BotMode { ATTACK, EXPLORE, DEFEND };
    BotMode mode;

    pos_t height, width, W;
    index_t playerCnt;
    index_t id;
    Modifiers modifiers;
    army_t totalArmy;
    pos_t totalLand;

    turn_t halfTurn, turn;

    BoardView board;
    std::vector<RankItem> rank;

    struct RouteNode {
        // constants
        value_t totalArmy;
        // core values
        Coord pos;
        value_t dist;
        value_t friendArmy;
        value_t oppoArmy;
        value_t typeCost;
        // caches
        value_t distPenalty;
        // search bookkeeping
        value_t key;  // cached united()
        int parent;   // label index in routePool, -1 at the start
        int next;     // next label staged on the same tile, -1 if none
        [[nodiscard]] constexpr value_t united() const {
            return distPenalty -
                   (friendArmy > oppoArmy * 20 ? totalArmy
                                               : (friendArmy - oppoArmy)) +
                   typeCost;
        }
    };
    struct RouteNodeLess {
        inline bool operator()(const RouteNode& lhs,
                               const RouteNode& rhs) const {
            return lhs.united() < rhs.united();
        }
    };
    struct RouteNodeGreater {
        inline bool operator()(const RouteNode& lhs,
                               const RouteNode& rhs) const {
            return lhs.united() > rhs.united();
        }
    };
    constexpr static RouteNodeLess routeComparerLess{};
    constexpr static RouteNodeGreater routeComparerGreater{};
    static constexpr RouteNode ROUTE_INF = {.totalArmy = 0,
                                            .pos = {-1, -1},
                                            .dist = DIST_INF,
                                            .friendArmy = -INF,
                                            .oppoArmy = INF,
                                            .typeCost = 0,
                                            .distPenalty = 0,
                                            .key = INF,
                                            .parent = -1,
                                            .next = -1};

    struct TileInfo {
        int routeHead = -1;  // head of this tile's label frontier
        // 8-byte aligned fields
        army_t army = 0;
        value_t value = 0;
        value_t danger = 0;
        value_t dist0 = DIST_INF;
        value_t dist1 = DIST_INF;
        value_t distToSpawn = DIST_INF;
        int heat = 0;  // heat-map value: hot tiles forget their army faster
        // 4-byte aligned fields
        tile_type_e type = tile_type_e(-1);
        index_t occupier = -1;
        // 1-byte aligned fields
        bool visible = false;
        bool isSeenBefore = false;
        bool inPrevMoves = false;
    };

    std::vector<TileInfo> tiles;
    std::vector<RouteNode> routePool;  // label arena for findRoute
    std::vector<char> routeAlive;      // 1 while the label is still staged
    std::vector<int> routePos;         // tile -> position in the rebuilt path
    std::vector<int> heatStamp;        // tile -> BFS token for heat stamping
    int heatToken = 0;
    std::vector<value_t> distPenaltyTable;  // 200 * d^0.9, filled in init()
    int routeLabelLimit = 0;  // 0 = auto (by map size); tuning/testing override
    constexpr static int kSmallMapLabels = 2;  // frontier size, <= 2500 tiles
    constexpr static int kLargeMapLabels = 2;  // frontier size, larger maps
    std::array<Coord, 2> focus{};
    std::vector<bool> alive;
    std::vector<Coord> generals;
    std::deque<Coord> route;
    pos_t leastUsage;
    std::vector<Coord> visibleEnemies;
    std::array<value_t, 16> tileTypeWeight{};
    pos_t homeZoneMaxRange;
    std::vector<Coord> homeZone;
    std::deque<Coord> prevMoves;
    Coord spawnCoord;

    [[nodiscard]] inline size_t idx(pos_t x, pos_t y) const {
        return static_cast<size_t>(x * W + y);
    }
    [[nodiscard]] inline size_t idx(Coord coo) const {
        return static_cast<size_t>(coo.x * W + coo.y);
    }

    inline TileInfo& tileAt(pos_t x, pos_t y) { return tiles[idx(x, y)]; }
    inline const TileInfo& tileAt(pos_t x, pos_t y) const {
        return tiles[idx(x, y)];
    }
    inline TileInfo& tileAt(Coord coo) { return tiles[idx(coo)]; }
    inline const TileInfo& tileAt(Coord coo) const { return tiles[idx(coo)]; }

    inline void recordNewMove(Coord pos) {
        prevMoves.emplace_back(pos);
        tileAt(pos).inPrevMoves = true;
        if (prevMoves.size() > 20) {
            auto front = prevMoves.front();
            prevMoves.pop_front();
            tileAt(front).inPrevMoves = false;
        }
    }

    inline tile_type_e typeAt(pos_t x, pos_t y) {
        TileInfo& t = tileAt(x, y);
        if (t.type != tile_type_e(-1))
            return t.type;
        else if (board.tileAt(x, y).visible)
            return t.type = board.tileAt(x, y).type;
        else if (board.tileAt(x, y).type == TILE_MOUNTAIN ||
                 board.tileAt(x, y).type == TILE_CITY)
            return t.type = TILE_OBSTACLE;
        else if (board.tileAt(x, y).type == TILE_SPAWN)
            return t.type = TILE_BLANK;
        else
            return board.tileAt(x, y).type;
    }
    inline tile_type_e typeAt(Coord pos) { return typeAt(pos.x, pos.y); }

    template <typename DistPtr, typename WeightFunc>
        requires std::invocable<WeightFunc, pos_t, pos_t>
    void dijkstra(Coord start, DistPtr dist, WeightFunc weight) {
        for (TileInfo& t : tiles) t.*dist = DIST_INF;
        tileAt(start).*dist = 0;
        std::priority_queue<std::pair<value_t, Coord>,
                            std::vector<std::pair<value_t, Coord>>,
                            std::greater<>>
            queue;
        queue.emplace(0, start);
        while (!queue.empty()) {
            auto [curDist, cur] = queue.top();
            queue.pop();
            if (curDist > tileAt(cur).*dist) continue;
            for (int i = 0; i < 4; ++i) {
                Coord next = cur + delta[i];
                if (next.x < 1 || next.x > height || next.y < 1 ||
                    next.y > width)
                    continue;
                if (isImpassableTile(typeAt(next.x, next.y))) continue;
                value_t newDist = curDist + weight(next.x, next.y);
                TileInfo& nt = tileAt(next);
                if (newDist < nt.*dist) {
                    nt.*dist = newDist;
                    queue.emplace(newDist, next);
                }
            }
        }
    }

    void dijkstraBFS(Coord start) {
        for (TileInfo& t : tiles) t.distToSpawn = DIST_INF;
        tileAt(start).distToSpawn = 0;
        std::vector<Coord> queue;
        queue.reserve(tiles.size());
        queue.emplace_back(start);
        size_t head = 0;
        while (head < queue.size()) {
            Coord cur = queue[head++];
            for (int i = 0; i < 4; ++i) {
                Coord next = cur + delta[i];
                if (next.x < 1 || next.x > height || next.y < 1 ||
                    next.y > width)
                    continue;
                if (isImpassableTile(typeAt(next.x, next.y))) continue;
                TileInfo& nt = tileAt(next);
                if (nt.distToSpawn != DIST_INF) continue;
                nt.distToSpawn = tileAt(cur).distToSpawn + 1;
                queue.emplace_back(next);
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

    void calcData(Coord foc0, Coord foc1) {
        auto edgeWeight = [&](pos_t x, pos_t y) -> value_t {
            const TileInfo& t = tileAt(x, y);
            value_t w = 10;
            if (t.visible) {
                if (t.occupier != id) w += std::max(t.army, army_t(0));
            } else {
                w += std::max(t.army, army_t(0));
            }
            if (typeAt(x, y) == TILE_SWAMP) w += 100;
            return w;
        };

        dijkstra(foc0, &TileInfo::dist0, edgeWeight);
        dijkstra(foc1, &TileInfo::dist1, edgeWeight);

        {
            homeZone.clear();
            dijkstraBFS(spawnCoord);
            const auto defenseDist = std::clamp(
                static_cast<int>(std::sqrt(rank[id].land) - 4.0),
                static_cast<int>(3), static_cast<int>(homeZoneMaxRange));
            for (pos_t i = 1; i <= height; ++i) {
                for (pos_t j = 1; j <= width; ++j) {
                    const TileInfo& t = tileAt(i, j);
                    if (t.distToSpawn <= defenseDist &&
                        !(typeAt(i, j) == TILE_SWAMP &&
                          (!t.visible || t.occupier == -1)))
                        homeZone.emplace_back(i, j);
                }
            }
        }

        for (pos_t i = 1; i <= height; ++i) {
            for (pos_t j = 1; j <= width; ++j) {
                TileInfo& t = tileAt(i, j);
                if (t.occupier == id) {
                    t.value = -INF;
                    t.danger = -INF;
                } else {
                    tile_type_e tt = typeAt(i, j);
                    t.value = tileTypeWeight[tt];
                    t.value -= t.dist0;
                    t.value -= t.army;
                    t.danger = -tileTypeWeight[tt];
                    t.danger -= t.distToSpawn * 2;
                    t.danger -= t.dist1 / 2;
                    t.value -=
                        t.isSeenBefore * (turn - 100000.0 / rank[id].army);
                    if (t.visible && t.occupier != -1) {
                        army_t adjacent_minimum_same_player = INF;
                        for (int k = 0; k < 4; ++k) {
                            Coord adja = Coord(i, j) + delta[k];
                            if (adja.x < 1 || adja.x > height || adja.y < 1 ||
                                adja.y > width)
                                continue;
                            const TileInfo& at = tileAt(adja);
                            if (at.visible && at.occupier == t.occupier)
                                adjacent_minimum_same_player = std::min(
                                    adjacent_minimum_same_player, at.army);
                        }
                        if (adjacent_minimum_same_player == INF)
                            adjacent_minimum_same_player = t.army;
                        t.value += 2 * (t.army - adjacent_minimum_same_player);
                    }
                    if (t.visible) {
                        if (t.occupier != -1)
                            t.danger += 2 * t.army;
                        else
                            t.danger -= t.army / 2;
                    }
                }
            }
        }
    }

    void findRoute(Coord start, Coord desti) {
        constexpr value_t DIST_INC = 1;

        auto typeCost = [](tile_type_e type) -> value_t {
            switch (type) {
                case TILE_BLANK:    return 0; break;
                case TILE_SWAMP:    return 10; break;
                case TILE_SPAWN:    return 0; break;
                case TILE_CITY:     return 1; break;
                case TILE_DESERT:   return 0; break;
                case TILE_OBSTACLE: return 5; break;
                default:            return INF;
            }
        };
        auto incNode = [&](const RouteNode& ori, Coord next,
                           int parent) -> RouteNode {
            const tile_type_e tt = typeAt(next);
            if (isImpassableTile(tt)) return ROUTE_INF;
            RouteNode node = ori;
            node.dist += DIST_INC;
            const TileInfo& t = tileAt(next);
            if (node.pos == spawnCoord &&
                (mode == BotMode::EXPLORE || mode == BotMode::DEFEND))
                node.friendArmy >>= 1;
            if (t.occupier == id)
                node.friendArmy += (t.army - 1);
            else
                node.oppoArmy += (t.army + 1);
            node.typeCost += typeCost(tt);
            node.pos = next;
            // calculate cache
            node.distPenalty = node.dist < (value_t)distPenaltyTable.size()
                                   ? distPenaltyTable[(size_t)node.dist]
                                   : static_cast<value_t>(
                                         std::pow((double)node.dist, 0.9) * 200);
            node.key = node.united();
            node.parent = parent;
            node.next = -1;
            return node;
        };

        // The key is not monotone: own-tile army credit and the totalArmy clamp
        // can both lower it, so a settle-once Dijkstra cannot return the
        // minimum. Keep a small Pareto frontier of labels per tile and re-open
        // a tile whenever a label improves. labelLimit bounds the time and is
        // the only lossy step; exact minima need an unbounded frontier.
        const int labelLimit =
            routeLabelLimit > 0
                ? routeLabelLimit
                : (static_cast<int>(tiles.size()) <= 2500 ? kSmallMapLabels : kLargeMapLabels);
        const long long popLimit =
            8LL * static_cast<long long>(tiles.size()) + 1024;

        for (TileInfo& t : tiles) t.routeHead = -1;
        routePool.clear();
        routeAlive.clear();
        routePool.reserve(tiles.size() * labelLimit);
        routeAlive.reserve(tiles.size() * labelLimit);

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
            while (count > labelLimit) {
                int worst = -1;
                for (int q = tiles[tileId].routeHead; q != -1;
                     q = routePool[q].next)
                    if (worst == -1 ||
                        routePool[q].key > routePool[worst].key)
                        worst = q;
                unlink(tileId, worst);
                routeAlive[worst] = 0;
                --count;
            }
        };
        // Bounded look-back: a cycle longer than this is not worth chasing and
        // would carry a large distPenalty anyway.
        constexpr int CYCLE_WINDOW = 32;
        auto onPath = [&](int labelId, Coord pos) {
            int steps = 0;
            for (int q = labelId; q != -1 && steps < CYCLE_WINDOW;
                 q = routePool[q].parent, ++steps)
                if (routePool[q].pos == pos) return true;
            return false;
        };

        std::priority_queue<std::pair<value_t, int>,
                            std::vector<std::pair<value_t, int>>,
                            std::greater<>>
            queue;
        RouteNode startNode{.totalArmy = totalArmy,
                            .pos = start,
                            .dist = 0,
                            .friendArmy = tileAt(start).army,
                            .oppoArmy = 0,
                            .typeCost = 0,
                            .distPenalty = 0,
                            .key = 0,
                            .parent = -1,
                            .next = -1};
        startNode.key = startNode.united();
        int startId = insert(idx(start), startNode);
        queue.emplace(startNode.key, startId);

        value_t bestKey = INF;
        int bestId = -1;
        long long pops = 0;
        while (!queue.empty()) {
            auto [curKey, curId] = queue.top();
            queue.pop();
            if (!routeAlive[curId]) continue;
            const RouteNode cur = routePool[curId];
            if (curKey != cur.key) continue;
            if (++pops > popLimit) break;
            if (cur.pos == desti) {
                if (cur.key < bestKey) {
                    bestKey = cur.key;
                    bestId = curId;
                }
                continue;
            }
            for (int i = 0; i < 4; ++i) {
                Coord next = cur.pos + delta[i];
                if (next.x < 1 || next.x > height || next.y < 1 ||
                    next.y > width)
                    continue;
                if (isImpassableTile(typeAt(next.x, next.y))) continue;
                const int tileId = idx(next);
                if (tiles[tileId].inPrevMoves) continue;
                if (onPath(curId, next)) continue;  // keep routes simple
                RouteNode nextNode = incNode(cur, next, curId);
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
                    queue.emplace(routePool[newId].key, newId);
            }
        }
        route.clear();
        if (bestId >= 0) {
            std::vector<Coord> path;
            for (int q = bestId; q != -1; q = routePool[q].parent)
                path.push_back(routePool[q].pos);
            // path runs desti .. start. The parent chain can contain a loop
            // because onPath only guards a CYCLE_WINDOW-step window, so a long
            // route may revisit an old tile. Cut every loop before exposing it.
            std::vector<Coord> simple;
            simple.reserve(path.size());
            for (auto it = path.rbegin(); it != path.rend(); ++it) {
                const Coord c = *it;
                const int id = static_cast<int>(idx(c));
                const int prev = routePos[id];
                if (prev >= 0) {
                    for (size_t q = static_cast<size_t>(prev) + 1;
                         q < simple.size(); ++q)
                        routePos[idx(simple[q])] = -1;
                    simple.resize(static_cast<size_t>(prev) + 1);
                    continue;
                }
                routePos[id] = static_cast<int>(simple.size());
                simple.push_back(c);
            }
            for (const Coord& c : simple) routePos[idx(c)] = -1;
            // simple[0] == start; the route starts after the start tile
            for (size_t q = 1; q < simple.size(); ++q) route.push_back(simple[q]);
        }
        if (route.empty() && start != desti) {
            for (int i = 0; i < 4; ++i) {
                Coord next = start + delta[i];
                if (!isImpassableTile(typeAt(next.x, next.y))) {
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
        modifiers = constants.modifiers;

        halfTurn = turn = 0;

        homeZoneMaxRange =
            std::max(static_cast<pos_t>(10), std::max(height, width) >> 1);
        leastUsage = 0;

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
        distPenaltyTable.resize(tiles.size() + 2);
        for (size_t d = 0; d < distPenaltyTable.size(); ++d)
            distPenaltyTable[d] =
                static_cast<value_t>(std::pow(static_cast<double>(d), 0.9) * 200);
        mode = BotMode::EXPLORE;
    }

    void requestMove(const BoardView& boardView,
                     const std::vector<RankItem>& _rank) override {
        ++halfTurn;
        turn += (halfTurn & 1);

        board = boardView;
        rank = _rank;

        std::ranges::sort(rank, {}, &RankItem::player);
        for (index_t i = 0; i < playerCnt; ++i) {
            alive[i] = rank[i].alive;
        }
        totalArmy = rank[id].army;
        totalLand = rank[id].land;

        moveQueue.clear();
        visibleEnemies.clear();

        for (pos_t i = 1; i <= height; ++i) {
            for (pos_t j = 1; j <= width; ++j) {
                TileInfo& t = tileAt(i, j);
                const TileView& view = board.tileAt(i, j);

                // hot tiles forget their remembered army much faster
                if (t.army > 0) {
                    t.army -= (1 + t.heat);
                    if (t.army < 0) t.army = 0;
                }
                t.heat = t.heat * 15 / 16;  // cool down slowly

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
                        switch (typeAt(i, j)) {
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
                if (view.visible && view.type == TILE_GENERAL)
                    generals[view.occupier] = Coord(i, j);
            }
        }

        // Heat map: every visible enemy tile warms the passable tiles within
        // HEAT_RANGE steps (path distance, so mountains block the spread). Hot
        // tiles lose their remembered army much faster than the baseline one
        // per half-turn, and cool down again once the enemy is gone.
        constexpr int HEAT_RANGE = 4;
        constexpr int HEAT_GAIN = 40;
        constexpr int HEAT_CAP = 260;
        if (!visibleEnemies.empty()) {
            ++heatToken;
            if (heatToken <= 0) {
                std::ranges::fill(heatStamp, 0);
                heatToken = 1;
            }
            std::vector<std::pair<Coord, int>> bfs;
            for (const Coord& e : visibleEnemies) {
                bfs.clear();
                bfs.emplace_back(e, 0);
                heatStamp[idx(e)] = heatToken;
                for (size_t head = 0; head < bfs.size(); ++head) {
                    const Coord c = bfs[head].first;
                    const int depth = bfs[head].second;
                    TileInfo& t = tileAt(c);
                    t.heat = std::min(t.heat + HEAT_GAIN, HEAT_CAP);
                    if (depth == HEAT_RANGE) continue;
                    for (int k = 0; k < 4; ++k) {
                        const Coord nb = c + delta[k];
                        if (nb.x < 1 || nb.x > height || nb.y < 1 ||
                            nb.y > width)
                            continue;
                        const int nid = static_cast<int>(idx(nb));
                        if (heatStamp[nid] == heatToken) continue;
                        if (isImpassableTile(typeAt(nb.x, nb.y))) continue;
                        heatStamp[nid] = heatToken;
                        bfs.emplace_back(nb, depth + 1);
                    }
                }
            }
        }

        if (generals[id] != Coord(-1, -1)) spawnCoord = generals[id];
        if (tileAt(focus[0]).occupier != id || tileAt(focus[0]).army == 0) {
            focus[0] = findMaxArmyPos();
            leastUsage = 0;
        }
        if (tileAt(focus[1]).occupier != id || tileAt(focus[1]).army == 0) {
            focus[1] = findMaxArmyPosInHomeZone();
        }
        if (leastUsage != 0) {
            --leastUsage;
            auto next = route.front();
            route.pop_front();
            moveQueue.emplace_back(MoveType::MOVE_ARMY, focus[0], next, false);
            focus[0] = next;
        }
        index_t targetOppoId = -1;
        army_t targetOppoArmy = INF;
        for (pos_t i = 0; i < playerCnt; ++i) {
            if (i != id && generals[i] != Coord(-1, -1) && alive[i]) {
                mode = BotMode::ATTACK;
                if (rank[i].army < targetOppoArmy) {
                    targetOppoArmy = rank[i].army;
                    targetOppoId = i;
                }
            }
        }
        if (targetOppoId == -1 && mode == BotMode::ATTACK)
            mode = BotMode::EXPLORE;

        calcData(focus[0], focus[1]);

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

        if (mode == BotMode::ATTACK) {
            findRoute(focus[0], generals[targetOppoId]);
            if (!route.empty()) {
                Move ret =
                    Move(MoveType::MOVE_ARMY, focus[0], route.front(), false);

                const army_t takenArmy = tileAt(focus[0]).army >> ret.takeHalf;
                if (tileAt(route.front()).occupier != id)
                    tileAt(route.front()).army -= takenArmy;
                else
                    tileAt(route.front()).army += takenArmy;
                tileAt(focus[0]).army -= takenArmy;

                moveQueue.emplace_back(ret);
                for (auto it = route.begin() + 1; it != route.end(); ++it) {
                    moveQueue.emplace_back(
                        Move(MoveType::MOVE_ARMY, *(it - 1), *it, false));
                }
                focus[0] = route.front();
                route.pop_front();
                leastUsage = 0;
            }
        } else if (mode == BotMode::EXPLORE) {
            Coord bestTarget = focus[0];
            value_t bestValue = -INF;
            for (pos_t i = 1; i <= height; ++i) {
                for (pos_t j = 1; j <= width; ++j) {
                    const TileInfo& t = tileAt(i, j);
                    if (!isImpassableTile(typeAt(i, j)) &&
                        t.value > bestValue) {
                        bestValue = t.value;
                        bestTarget = Coord(i, j);
                    }
                }
            }
            findRoute(focus[0], bestTarget);
            if (!route.empty()) {
                Move ret =
                    Move(MoveType::MOVE_ARMY, focus[0], route.front(), false);
                if (focus[0] == generals[id]) ret.takeHalf = true;

                const army_t takenArmy = tileAt(focus[0]).army >> ret.takeHalf;
                if (tileAt(route.front()).occupier != id)
                    tileAt(route.front()).army -= takenArmy;
                else
                    tileAt(route.front()).army += takenArmy;
                tileAt(focus[0]).army -= takenArmy;

                moveQueue.emplace_back(ret);
                for (auto it = route.begin() + 1; it != route.end(); ++it) {
                    moveQueue.emplace_back(
                        Move(MoveType::MOVE_ARMY, *(it - 1), *it, false));
                }
                focus[0] = route.front();
                route.pop_front();
                leastUsage = 0;
            }
        } else if (mode == BotMode::DEFEND) {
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
            if (!route.empty()) {
                Move ret =
                    Move(MoveType::MOVE_ARMY, focus[1], route.front(), false);
                if (focus[1] == generals[id]) ret.takeHalf = true;

                const army_t takenArmy = tileAt(focus[1]).army >> ret.takeHalf;
                if (tileAt(route.front()).occupier != id)
                    tileAt(route.front()).army -= takenArmy;
                else
                    tileAt(route.front()).army += takenArmy;
                tileAt(focus[1]).army -= takenArmy;

                moveQueue.emplace_back(ret);
                for (auto it = route.begin() + 1; it != route.end(); ++it) {
                    moveQueue.emplace_back(
                        Move(MoveType::MOVE_ARMY, *(it - 1), *it, false));
                }
                focus[1] = route.front();
                route.pop_front();
                leastUsage = 0;
            }
        }
    }
};

static BotRegistrar<ZlyBot_v2_1> zlyBot_v2_1_reg("ZlyBot v2.1");

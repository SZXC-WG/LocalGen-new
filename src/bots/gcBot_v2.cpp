// Copyright (C) 2026 GoodCoder666
// SPDX-License-Identifier: GPL-3.0-or-later

/**
 * @file gcBot_v2.cpp
 *
 * GcBot v2
 *
 * @author GoodCoder666
 */

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

#include "core/bot.h"
#include "core/game.hpp"

class GcBot_v2 : public BasicBot {
   private:
    using value_t = long long;
    static constexpr value_t INF = 10'000'000'000'000'000LL;
    static constexpr pos_t DIST_INF = 32767;

    // Routing, Defense, Economy, Combat, Fog & Strategy constants
    static constexpr value_t kBaseStep = 12, kOwnEmptyStep = 11;
    static constexpr value_t kOwnLoadedStep = 4, kSwampExtra = 32;
    static constexpr value_t kCityTransit = 4, kEnemyTransit = 2;
    static constexpr value_t kRallyBlocker = 6;
    static constexpr pos_t kDefAlert = 6;
    static constexpr double kDefRatio = 0.68;
    static constexpr army_t kThreatMinArmy = 6, kGarrisonMin = 12;
    static constexpr turn_t kGarrisonTurn = 28;
    static constexpr value_t kPlainBase = 52, kDesertPen = 4;
    static constexpr double kPlainDecay = 4.5, kSwampScale = 32.0;
    static constexpr value_t kSwampBase = -320, kCityBase = 52;
    static constexpr double kCityScale = 10.0, kCityRelCost = 85.0;
    static constexpr double kCitySqrtCost = 2.5, kTickBoost = 35.0;
    static constexpr value_t kCityAfford = 38, kCityUnafford = 45;
    static constexpr value_t kEnemyBonus = 26, kEnemyCityBonus = 55;
    static constexpr value_t kKillableBonus = 18, kStrongEnemyPen = 35;
    static constexpr value_t kKillGenBonus = 600, kIntruderBonus = 9;
    static constexpr pos_t kIntruderRad = 7, kHuntRadius = 6;
    static constexpr double kFogPlainCap = 65.0, kFogObsCap = 48.0;
    static constexpr double kFogSqrt = 3.5, kFogGainWeight = 2.0;
    static constexpr double kHuntBonus = 38.0, kPickupSqrt = 3.5;
    static constexpr double kDistOffset = 4.0, kHomeDistCoeff = 5.5;
    static constexpr double kGatherBase = 32.0, kGatherScale = 4.2;
    static constexpr value_t kSwitchPen = 320;

    struct NbrList {
        pos_t n[4]{};
        int cnt = 0;
    };

    struct TileInfo {
        army_t army = -1;
        value_t eval = 0, routeCost = INF;
        pos_t par = -1, dist = DIST_INF, swampSteps = 0;
        int lastSeenHalfTurn = -1000;
        index_t occupier = -1;
        tile_type_e type = TILE_PLAIN;
        bool known = false, passable = true;
    };

    struct SourcePlan {
        Coord src{-1, -1}, targetPos{-1, -1}, firstStep{-1, -1};
        value_t score = -INF, targetEval = -INF, safeEval = -INF;
        pos_t targetDist = DIST_INF;
        bool isKillableGen = false, isGather = false, takeHalf = false;
        Coord safeTarget{-1, -1};
    };

    struct TurnCtx {
        army_t selfArmy = 0, srcArmy = 0;
        int toGlobal = 0, myCities = 0;
        bool isDuel = false, isLarge = false, hasKnownEnemy = false;
        bool hasKnownEnemyGen = false, hasUnknownFog = true;
        double invSqrtMapScale = 1.0, armyStr = 0.0, sqrtSelf = 0.0;
        double plainVal = 0.0, swampVal = 0.0;
        Coord myGen{-1, -1}, srcPos{-1, -1};
    };

    pos_t height = 0, width = 0, totalTiles = 0;
    index_t playerCnt = 0, id = 0;
    Modifiers modifiers{};
    turn_t halfTurn = 0, turn = 0;
    bool curIsDuel = false, prevIsGather = false;
    bool curGenAllowed = true, curGenMustHalf = false;
    bool hasUnknownFog = true, hadKnownEnemy = true, hadAdjEnemy = true;
    bool genBfsDirty = true;
    army_t curGenKeep = 0;
    std::vector<TileInfo> tiles;
    std::vector<NbrList> boardNbrs;
    std::vector<pos_t> tileX, tileY, distToGen, distToEnemy, bfsQueue;
    std::vector<pos_t> ownTiles, enemyTiles, path, bestPar, playerLand;
    std::vector<army_t> adjEnemyMax, playerArmy;
    std::vector<uint64_t> heap;
    std::vector<Coord> seenGeneral;
    std::vector<uint8_t> alivePlayers;
    std::vector<double> sqrtLut;
    Coord prevTarget{-1, -1}, lastPos{-1, -1}, lastFrom{-1, -1};
    Coord lastGenBfsPos{-1, -1};

    pos_t flatIdx(pos_t x, pos_t y) const { return x * width + y; }
    pos_t flatIdx(Coord c) const { return c.x * width + c.y; }
    Coord coordOf(pos_t i) const { return Coord(tileX[i], tileY[i]); }
    TileInfo& tileAt(pos_t x, pos_t y) { return tiles[flatIdx(x, y)]; }
    const TileInfo& tileAt(pos_t x, pos_t y) const {
        return tiles[flatIdx(x, y)];
    }
    TileInfo& tileAt(Coord c) { return tileAt(c.x, c.y); }
    const TileInfo& tileAt(Coord c) const { return tileAt(c.x, c.y); }
    bool inBoard(pos_t x, pos_t y) const {
        return x >= 0 && x < height && y >= 0 && y < width;
    }
    bool inBoard(Coord c) const { return inBoard(c.x, c.y); }
    static bool isPassable(const TileInfo& t) {
        return !isImpassableTile(t.type) && t.type != TILE_OBSTACLE;
    }
    void heapPush(uint64_t v) {
        std::size_t i = heap.size();
        heap.push_back(v);
        while (i > 0) {
            const std::size_t p = (i - 1) >> 2;
            if (heap[p] <= v) break;
            heap[i] = heap[p];
            i = p;
        }
        heap[i] = v;
    }
    uint64_t heapPop() {
        const uint64_t top = heap[0];
        const uint64_t v = heap.back();
        heap.pop_back();
        const std::size_t n = heap.size();
        if (n > 0) {
            std::size_t i = 0;
            while (true) {
                const std::size_t c = (i << 2) + 1;
                if (c >= n) break;
                std::size_t best = c;
                const std::size_t end = std::min(n, c + 4);
                for (std::size_t j = c + 1; j < end; ++j)
                    if (heap[j] < heap[best]) best = j;
                if (v <= heap[best]) break;
                heap[i] = heap[best];
                i = best;
            }
            heap[i] = v;
        }
        return top;
    }
    static uint64_t packHeap(value_t cost, pos_t idx) {
        return (static_cast<uint64_t>(std::min<value_t>(cost, (1LL << 43) - 1))
                << 20) |
               static_cast<uint32_t>(idx);
    }
    double fastSqrt(value_t v) const {
        if (v <= 0) return 0.0;
        if (v < 2048) return sqrtLut[static_cast<std::size_t>(v)];
        return std::sqrt(static_cast<double>(v));
    }
    bool isGenProtected(Coord myGen) const {
        return curGenKeep > 1 && inBoard(myGen) &&
               tileAt(myGen).occupier == id && tileAt(myGen).army >= 4 &&
               (!curIsDuel || curGenKeep >= 10);
    }
    static bool isPlainLike(tile_type_e t) {
        return t == TILE_PLAIN || t == TILE_DESERT;
    }
    static bool isCityType(tile_type_e t) {
        return t == TILE_CITY || t == TILE_CAPTURED_GENERAL;
    }
    static int approxDist(Coord a, Coord b) {
        return std::abs(a.x - b.x) + std::abs(a.y - b.y);
    }
    static army_t weightedArmy(const TileInfo& t) {
        if (t.type == TILE_GENERAL) return t.army - t.army / 4;
        if (isCityType(t.type)) return t.army - t.army / 8;
        return t.army;
    }
    static value_t ownStepCost(army_t a, army_t loadThresh) {
        if (a >= loadThresh) return kOwnLoadedStep;
        if (a > 1) return 9 - (9 - kOwnLoadedStep) * a / loadThresh;
        return kOwnEmptyStep;
    }
    bool isKillableEnemyGen(const TileInfo& t) const {
        return t.type == TILE_GENERAL && t.occupier >= 0 && t.occupier != id &&
               (modifiers.defenseless ||
                t.eval > static_cast<value_t>(t.dist / 2));
    }

    bool hasUnknownAdjObs(pos_t idx) const {
        const NbrList& nb = boardNbrs[idx];
        for (int k = 0; k < nb.cnt; ++k) {
            const TileInfo& nt = tiles[nb.n[k]];
            if (nt.type == TILE_OBSTACLE && !nt.known) return true;
        }
        return false;
    }

    int countUnknownFog(pos_t idx) const {
        int cnt = 0;
        if (modifiers.mistyVeil) return tiles[idx].known ? 0 : 1;
        const pos_t x0 = std::max<pos_t>(0, tileX[idx] - 1);
        const pos_t x1 = std::min<pos_t>(height - 1, tileX[idx] + 1);
        const pos_t y0 = std::max<pos_t>(0, tileY[idx] - 1);
        const pos_t y1 = std::min<pos_t>(width - 1, tileY[idx] + 1);
        for (pos_t nx = x0; nx <= x1; ++nx) {
            const pos_t row = nx * width;
            for (pos_t ny = y0; ny <= y1; ++ny)
                if (!tiles[row + ny].known) ++cnt;
        }
        return cnt;
    }

    int countUnownedOpenNeighbors(pos_t idx) const {
        int cnt = 0;
        const NbrList& nb = boardNbrs[idx];
        for (int k = 0; k < nb.cnt; ++k) {
            const TileInfo& nt = tiles[nb.n[k]];
            if (nt.passable && nt.occupier != id) ++cnt;
        }
        return cnt;
    }

    bool hasAdjacentUnownedAffordable(Coord pos) const {
        if (!inBoard(pos)) return false;
        const pos_t idx = flatIdx(pos);
        const army_t a = tiles[idx].army;
        if (a <= 1) return false;
        const NbrList& nb = boardNbrs[idx];
        for (int k = 0; k < nb.cnt; ++k) {
            const TileInfo& n = tiles[nb.n[k]];
            if (!n.passable || n.occupier == id) continue;
            if (!n.known) return true;
            if ((isPlainLike(n.type) || (isCityType(n.type) && n.army <= 15)) &&
                n.army < a - 1)
                return true;
        }
        return false;
    }

    void updateMemory(const BoardView& board) {
        const bool fullTick = (halfTurn >= 3 && (halfTurn & 1) == 1);
        const bool globalTick = fullTick && ((turn - 1) % 25 == 0);
        bool anyUnk = false;
        index_t mistyFoe = -1;
        if (modifiers.mistyVeil) {
            for (index_t p = 0; p < playerCnt; ++p)
                if (p != id && alivePlayers[p]) {
                    mistyFoe = p;
                    break;
                }
        }
        ownTiles.clear();
        enemyTiles.clear();
        for (pos_t i = 0; i < height; ++i) {
            const pos_t row = i * width;
            for (pos_t j = 0; j < width; ++j) {
                const pos_t idx = row + j;
                const TileView& view = board.tileAt(i + 1, j + 1);
                TileInfo& tile = tiles[idx];
                const bool oldPass = tile.passable;
                const bool oldBlk = (tile.known && isCityType(tile.type) &&
                                     tile.occupier == -1 && tile.army >= 40);
                if (view.visible) {
                    tile.known = true;
                    tile.lastSeenHalfTurn = static_cast<int>(halfTurn);
                    tile.type = view.type;
                    tile.occupier = view.occupier;
                    tile.army = view.army;
                    if (view.type == TILE_GENERAL && view.occupier >= 0 &&
                        view.occupier < playerCnt)
                        seenGeneral[view.occupier] = Coord(i, j);
                } else {
                    if (!tile.known) {
                        tile.type = view.type;
                        anyUnk = true;
                    }
                    if (tile.occupier == id) {
                        if (modifiers.mistyVeil && mistyFoe >= 0 &&
                            !(tile.type == TILE_SWAMP && tile.army <= 1)) {
                            tile.occupier = mistyFoe;
                            tile.lastSeenHalfTurn = static_cast<int>(halfTurn);
                            tile.army = std::max<army_t>(tile.army, 4);
                        } else {
                            tile.occupier = -1;
                            tile.army = 0;
                        }
                    } else if (tile.occupier >= 0 &&
                               tile.occupier < playerCnt) {
                        if (!alivePlayers[tile.occupier]) {
                            tile.occupier = -1;
                            if (!isCityType(tile.type)) tile.army = 0;
                        } else {
                            const int age = static_cast<int>(halfTurn) -
                                            tile.lastSeenHalfTurn;
                            if (fullTick && age <= 50) {
                                if (isCityType(tile.type) ||
                                    tile.type == TILE_GENERAL)
                                    ++tile.army;
                                else if (tile.type == TILE_SWAMP &&
                                         tile.army > 0 && --tile.army == 0)
                                    tile.occupier = -1;
                                if (globalTick && tile.type != TILE_DESERT &&
                                    tile.type != TILE_SWAMP &&
                                    tile.occupier >= 0)
                                    ++tile.army;
                            }
                            if (tile.type == TILE_GENERAL) {
                                if (modifiers.leapfrog && age > 80)
                                    tile.occupier = -1;
                            } else if (isCityType(tile.type)) {
                                if (age > 90) tile.occupier = -1;
                            } else if (age > 44) {
                                tile.occupier = -1;
                                tile.army = 0;
                            }
                        }
                    }
                }
                const bool newPass = isPassable(tile);
                const bool newBlk = (tile.known && isCityType(tile.type) &&
                                     tile.occupier == -1 && tile.army >= 40);
                tile.passable = newPass;
                if (newPass != oldPass || newBlk != oldBlk) genBfsDirty = true;
                if (tile.occupier == id)
                    ownTiles.push_back(idx);
                else if (tile.occupier >= 0 && tile.occupier < playerCnt &&
                         alivePlayers[tile.occupier])
                    enemyTiles.push_back(idx);
            }
        }
        hasUnknownFog = anyUnk;
        for (index_t p = 0; p < playerCnt; ++p) {
            const Coord g = seenGeneral[p];
            if (inBoard(g)) {
                const TileInfo& gt = tileAt(g);
                if (gt.lastSeenHalfTurn == static_cast<int>(halfTurn) &&
                    (gt.type != TILE_GENERAL || gt.occupier != p))
                    seenGeneral[p] = Coord(-1, -1);
            }
        }
    }

    void computeAdjEnemyMax() {
        if (enemyTiles.empty() && !hadAdjEnemy) return;
        std::fill(adjEnemyMax.begin(), adjEnemyMax.end(), 0);
        bool any = false;
        for (pos_t idx : enemyTiles) {
            const TileInfo& t = tiles[idx];
            if (static_cast<int>(halfTurn) - t.lastSeenHalfTurn > 2) continue;
            any = true;
            const NbrList& nb = boardNbrs[idx];
            for (int k = 0; k < nb.cnt; ++k) {
                army_t& mx = adjEnemyMax[nb.n[k]];
                if (t.army > mx) mx = t.army;
            }
        }
        hadAdjEnemy = any;
    }

    void runBfs(const std::vector<pos_t>& seeds, std::vector<pos_t>& outDist,
                bool blockNeutralCity) {
        std::fill(outDist.begin(), outDist.end(), DIST_INF);
        bfsQueue.clear();
        for (pos_t s : seeds) {
            outDist[s] = 0;
            bfsQueue.push_back(s);
        }
        for (std::size_t i = 0; i < bfsQueue.size(); ++i) {
            const pos_t curIdx = bfsQueue[i], nd = outDist[curIdx] + 1;
            const NbrList& nb = boardNbrs[curIdx];
            for (int ni = 0; ni < nb.cnt; ++ni) {
                const pos_t nIdx = nb.n[ni];
                const TileInfo& nt = tiles[nIdx];
                if (!nt.passable || outDist[nIdx] <= nd) continue;
                outDist[nIdx] = nd;
                if (blockNeutralCity && nt.known && isCityType(nt.type) &&
                    nt.occupier == -1 && nt.army >= 40)
                    continue;
                bfsQueue.push_back(nIdx);
            }
        }
    }

    void resetSearch() {
        for (TileInfo& t : tiles) {
            t.dist = DIST_INF;
            t.eval = -INF;
            t.routeCost = INF;
            t.par = -1;
            t.swampSteps = 0;
        }
        heap.clear();
    }

    void relaxEdge(TileInfo& nt, pos_t nIdx, pos_t curIdx, value_t nc, pos_t nd,
                   value_t nextEval, pos_t nSwamp = 0) {
        if (nc < nt.routeCost || (nc == nt.routeCost && nextEval > nt.eval)) {
            nt.routeCost = nc;
            nt.dist = nd;
            nt.eval = nextEval;
            nt.par = curIdx;
            nt.swampSteps = nSwamp;
            heapPush(packHeap(nc, nIdx));
        }
    }

    void forwardDijkstra(Coord st, bool halfStart = false) {
        resetSearch();
        if (!inBoard(st)) return;
        const pos_t stIdx = flatIdx(st);
        const army_t rawA =
            (tiles[stIdx].occupier == id) ? tiles[stIdx].army : 0;
        const army_t stArmy = halfStart ? ((rawA >> 1) + 1) : rawA;
        const army_t loadThresh = std::max<army_t>(6, stArmy / 4);
        const Coord myGen = seenGeneral[id];
        const pos_t myGenIdx = inBoard(myGen) ? flatIdx(myGen) : -1;
        const bool blockGen = isGenProtected(myGen);
        tiles[stIdx].dist = 0;
        tiles[stIdx].routeCost = 0;
        tiles[stIdx].eval = stArmy;
        heapPush(packHeap(0, stIdx));

        while (!heap.empty()) {
            const uint64_t top = heapPop();
            const value_t curCost = static_cast<value_t>(top >> 20);
            const pos_t curIdx = static_cast<pos_t>(top & 0xFFFFFU);
            const TileInfo& ct = tiles[curIdx];
            if (curCost > ct.routeCost || (curIdx != stIdx && ct.eval <= 1))
                continue;
            if (curIdx != stIdx && curIdx == myGenIdx && blockGen) continue;
            const NbrList& nb = boardNbrs[curIdx];
            for (int ni = 0; ni < nb.cnt; ++ni) {
                const pos_t nIdx = nb.n[ni];
                TileInfo& nt = tiles[nIdx];
                if (!nt.passable) continue;
                value_t ne = ct.eval - 1, step = kBaseStep;
                if (nt.occupier == id) {
                    ne += nt.army;
                    step = ownStepCost(nt.army, loadThresh);
                } else {
                    const army_t raw = nt.known ? nt.army : 0;
                    const value_t m =
                        isCityType(nt.type) ? kCityTransit : kEnemyTransit;
                    ne -= raw;
                    step = kBaseStep +
                           (nt.type == TILE_SWAMP ? kSwampExtra : 0) +
                           (nt.type == TILE_DESERT ? 1 : 0) +
                           std::max<army_t>(0, raw) * m;
                }
                if (nt.type == TILE_SWAMP) --ne;
                if (nt.type != TILE_GENERAL && ne >= 8 &&
                    adjEnemyMax[nIdx] >= ne * 3 / 2 + 4)
                    step += 10;
                relaxEdge(nt, nIdx, curIdx,
                          curCost + std::max<value_t>(1, step), ct.dist + 1, ne,
                          ct.swampSteps + (nt.type == TILE_SWAMP ? 1 : 0));
            }
        }
    }

    void reverseDijkstra(Coord dest, army_t maxPassable,
                         bool sweepOwn = false) {
        resetSearch();
        if (!inBoard(dest)) return;
        const pos_t destIdx = flatIdx(dest);
        const Coord myGen = seenGeneral[id];
        const pos_t myGenIdx = inBoard(myGen) ? flatIdx(myGen) : -1;
        const bool blockGen = isGenProtected(myGen);
        TileInfo& dt = tiles[destIdx];
        dt.dist = 0;
        dt.routeCost = 0;
        dt.eval = (dt.occupier == id) ? dt.army : -(dt.known ? dt.army : 0);
        if (dt.type == TILE_SWAMP && dt.occupier != id) --dt.eval;
        heapPush(packHeap(0, destIdx));

        while (!heap.empty()) {
            const uint64_t top = heapPop();
            const value_t curCost = static_cast<value_t>(top >> 20);
            const pos_t curIdx = static_cast<pos_t>(top & 0xFFFFFU);
            const TileInfo& ct = tiles[curIdx];
            if (curCost > ct.routeCost ||
                (curIdx != destIdx && ct.occupier != id && ct.known &&
                 ct.army > maxPassable))
                continue;
            if (curIdx != destIdx && curIdx == myGenIdx && blockGen) continue;
            const value_t pen =
                (curIdx != destIdx && ct.occupier != id && ct.known)
                    ? std::max<army_t>(0, ct.army) * kRallyBlocker
                    : 0;
            const NbrList& nb = boardNbrs[curIdx];
            for (int ni = 0; ni < nb.cnt; ++ni) {
                const pos_t nIdx = nb.n[ni];
                TileInfo& nt = tiles[nIdx];
                if (!nt.passable) continue;
                value_t ne = ct.eval - 1, ownStep = kBaseStep;
                if (nt.occupier == id) {
                    ne += nt.army;
                    if (sweepOwn) ownStep = ownStepCost(nt.army, 6);
                } else {
                    ne -= (nt.known ? nt.army : 0);
                    if (nt.type == TILE_SWAMP) --ne;
                }
                const value_t baseS =
                    (nt.occupier == id && sweepOwn) ? ownStep : kBaseStep;
                const value_t step = std::max<value_t>(
                    1, baseS + pen +
                           (nt.type == TILE_SWAMP && nt.occupier != id
                                ? kSwampExtra
                                : 0));
                relaxEdge(nt, nIdx, curIdx, curCost + step, ct.dist + 1, ne);
            }
        }
    }

    void pushMove(Coord from, Coord to, bool takeHalf = false) {
        moveQueue.emplace_back(MoveType::MOVE_ARMY,
                               Coord(from.x + 1, from.y + 1),
                               Coord(to.x + 1, to.y + 1), takeHalf);
    }

    Coord pushPathMoves(pos_t stIdx, bool reverseOrder, bool takeHalf) {
        if (reverseOrder) std::reverse(path.begin(), path.end());
        Coord from = coordOf(stIdx);
        bool first = true;
        for (pos_t nxt : path) {
            const Coord to = coordOf(nxt);
            pushMove(from, to, first && takeHalf);
            first = false;
            from = to;
        }
        return coordOf(path.front());
    }

    Coord enqueuePathFrom(Coord st, Coord dest, const std::vector<pos_t>& parV,
                          bool takeHalf) {
        path.clear();
        const pos_t stIdx = flatIdx(st);
        int guard = totalTiles;
        for (pos_t c = flatIdx(dest); c != stIdx && guard-- > 0; c = parV[c]) {
            if (c < 0 || c >= totalTiles) return st;
            path.push_back(c);
        }
        if (path.empty() || guard < 0) return st;
        return pushPathMoves(stIdx, true, takeHalf);
    }

    Coord tryEnqueueReversePath(Coord st, Coord dest, bool requireMidPositive,
                                bool requireEndPositive, bool takeHalf) {
        path.clear();
        const pos_t stIdx = flatIdx(st), destIdx = flatIdx(dest);
        int guard = totalTiles;
        value_t army =
            takeHalf ? (tiles[stIdx].army >> 1) : (tiles[stIdx].army - 1);
        if (army <= 0) return Coord(-1, -1);

        bool fallback = false;
        pos_t cur = stIdx;
        while (cur != destIdx && guard-- > 0) {
            const pos_t nxt = tiles[cur].par;
            if (nxt < 0 || nxt >= totalTiles) {
                fallback = true;
                break;
            }
            path.push_back(nxt);
            const TileInfo& nt = tiles[nxt];
            if (nxt != destIdx) {
                if (nt.occupier == id)
                    army += nt.army - 1;
                else {
                    army -= (nt.known ? nt.army : 0) + 1 +
                            (nt.type == TILE_SWAMP ? 1 : 0);
                    if (requireMidPositive && army <= 0) {
                        fallback = true;
                        break;
                    }
                }
            } else if (requireEndPositive && nt.occupier != id &&
                       army - (nt.known ? nt.army : 0) -
                               (nt.type == TILE_SWAMP ? 1 : 0) <=
                           0) {
                fallback = true;
                break;
            }
            cur = nxt;
        }
        if (fallback || cur != destIdx || path.empty()) {
            forwardDijkstra(st);
            if (tiles[destIdx].dist >= 500 ||
                (requireEndPositive && tiles[destIdx].eval <= 0))
                return Coord(-1, -1);
            path.clear();
            int fg = totalTiles;
            for (pos_t p = destIdx; p != stIdx && fg-- > 0; p = tiles[p].par) {
                if (p < 0 || p >= totalTiles) return Coord(-1, -1);
                path.push_back(p);
            }
            if (path.empty() || fg < 0) return Coord(-1, -1);
            return pushPathMoves(stIdx, true, takeHalf);
        }
        return pushPathMoves(stIdx, false, takeHalf);
    }

    bool shouldTakeHalfFromGeneral(Coord st, Coord targetPos,
                                   value_t targetEval) const {
        const Coord myGen = seenGeneral[id];
        if (!inBoard(myGen) || st != myGen || modifiers.defenseless)
            return false;
        const army_t ga = tileAt(st).army;
        if (curGenKeep > 1) return (ga - (ga >> 1)) >= curGenKeep;
        const pos_t ed = distToEnemy[flatIdx(myGen)];
        if (curIsDuel) {
            if (turn < 60 || ga < 16 || ed > 14) return false;
        } else {
            if (turn < 34 || ga < kGarrisonMin || (ed > 16 && ga >= 55))
                return false;
        }
        if (tileAt(targetPos).type == TILE_GENERAL &&
            tileAt(targetPos).occupier != id &&
            (curIsDuel || approxDist(st, targetPos) <= 9))
            return false;
        return targetEval - ((ga - (ga >> 1)) - 1) >= 2;
    }

    bool tryReverseDispatch(Coord target, army_t minArmy, army_t maxPassable,
                            Coord exclude, Coord distRef, int minApproxDist,
                            bool reqMidPos, bool reqEndPos, value_t minNet = 0,
                            int maxDist = 499) {
        reverseDijkstra(target, maxPassable, true);
        const Coord myGen = seenGeneral[id];
        const value_t baseEval =
            (tileAt(target).occupier == id) ? tileAt(target).army : 0;
        const value_t minDeliv =
            std::max<value_t>(minNet, (baseEval > 0 && minNet >= 0) ? 2 : 1);
        Coord best(-1, -1);
        value_t bestScore = -INF;
        for (pos_t idx : ownTiles) {
            const TileInfo& t = tiles[idx];
            const value_t deliv = t.eval - baseEval;
            if (t.army < minArmy || static_cast<int>(t.dist) > maxDist ||
                deliv < minDeliv || (exclude.x != -1 && t.dist == 0) ||
                (minNet >= 0 && t.dist >= 4 && deliv < t.dist))
                continue;
            const Coord p = coordOf(idx);
            if (p == exclude || (p == lastPos && lastFrom == target)) continue;
            if (p == myGen) {
                if (!curGenAllowed) continue;
                if (curGenMustHalf &&
                    deliv - ((t.army - (t.army >> 1)) - 1) < minDeliv)
                    continue;
            }
            if (minApproxDist >= 0 && approxDist(p, distRef) < minApproxDist)
                continue;
            const value_t sc = deliv * 100 / (t.dist + 3);
            if (sc > bestScore) {
                bestScore = sc;
                best = p;
            }
        }
        if (!inBoard(best)) return false;
        const bool th =
            (best == myGen && curGenMustHalf) ||
            shouldTakeHalfFromGeneral(best, target, tileAt(best).eval);
        const Coord s =
            tryEnqueueReversePath(best, target, reqMidPos, reqEndPos, th);
        if (!inBoard(s)) return false;
        lastPos = s;
        return true;
    }

    bool dispatchDefense(Coord dest, bool isIntercept, pos_t threatDist,
                         Coord myGen, army_t selfArmy) {
        if (!isIntercept && modifiers.defenseless) return false;
        reverseDijkstra(dest, selfArmy);
        Coord bestSrc(-1, -1);
        value_t bestScore = -INF;
        const pos_t maxD =
            modifiers.defenseless ? threatDist : (threatDist + 1);
        for (pos_t idx : ownTiles) {
            const TileInfo& t = tiles[idx];
            if (t.dist == 0 || t.dist >= 500 || t.eval <= 0) continue;
            const Coord p = coordOf(idx);
            value_t sc = -INF;
            if (isIntercept) {
                const bool genCanHalfKill =
                    (!modifiers.defenseless && threatDist == 2 &&
                     tileAt(myGen).army >= kGarrisonMin &&
                     (tileAt(myGen).army >> 1) > tileAt(dest).army + 3);
                if (t.army <= 1 || t.dist > maxD ||
                    (t.dist >= 4 && t.army < 4) ||
                    (p == myGen && threatDist > 1 && !genCanHalfKill))
                    continue;
                sc = t.eval * 100 / (t.dist + 2) - (p == myGen ? 200 : 0);
            } else {
                const army_t myGenArmy = tileAt(myGen).army;
                const army_t minDeliv =
                    std::max<army_t>(t.dist <= 2 ? 2 : 4, myGenArmy / 8);
                const army_t minSup = (t.dist <= 2) ? 3 : 5;
                if (p == myGen || t.army < minSup || t.dist > threatDist + 2 ||
                    t.eval - myGenArmy < minDeliv ||
                    (threatDist > 2 && t.dist == 1 && p == lastPos &&
                     lastFrom == myGen))
                    continue;
                sc = (t.dist <= threatDist ? 1000 : 0) + t.eval - 3 * t.dist;
            }
            if (sc > bestScore) {
                bestScore = sc;
                bestSrc = p;
            }
        }
        if (!inBoard(bestSrc)) return false;
        const bool th =
            (isIntercept && bestSrc == myGen && !modifiers.defenseless &&
             tileAt(myGen).army >= kGarrisonMin &&
             (tileAt(myGen).army >> 1) >= tileAt(dest).army + 2);
        const Coord step =
            tryEnqueueReversePath(bestSrc, dest, false, false, th);
        if (!inBoard(step)) return false;
        lastPos = step;
        prevTarget = isIntercept ? dest : myGen;
        prevIsGather = false;
        return true;
    }

    bool tryDefenselessSnipe(bool hasThreat, pos_t threatDist,
                             army_t selfArmy) {
        if (!modifiers.defenseless) return false;
        Coord bestSrc(-1, -1), bestGen(-1, -1);
        pos_t bestDist = DIST_INF;
        value_t bestEval = -INF;
        for (index_t p = 0; p < playerCnt; ++p) {
            if (p == id || !alivePlayers[p] || !inBoard(seenGeneral[p]))
                continue;
            const Coord gp = seenGeneral[p];
            if (tileAt(gp).occupier != p) continue;
            reverseDijkstra(gp, selfArmy);
            const army_t shield = std::max<army_t>(0, tileAt(gp).army);
            for (pos_t idx : ownTiles) {
                const TileInfo& t = tiles[idx];
                if (t.army < 2 || t.dist == 0 || t.dist >= 500 ||
                    t.eval + shield <= 0 || (hasThreat && t.dist > threatDist))
                    continue;
                if (t.dist < bestDist ||
                    (t.dist == bestDist && t.eval + shield > bestEval)) {
                    bestDist = t.dist;
                    bestEval = t.eval + shield;
                    bestSrc = coordOf(idx);
                    bestGen = gp;
                }
            }
        }
        if (!inBoard(bestSrc)) return false;
        reverseDijkstra(bestGen, selfArmy);
        const Coord step =
            tryEnqueueReversePath(bestSrc, bestGen, true, false, false);
        if (!inBoard(step)) return false;
        lastPos = step;
        prevTarget = bestGen;
        prevIsGather = false;
        return true;
    }

    bool tryDefendOrSnipe(army_t selfArmy, army_t& outThreatKeep) {
        const Coord myGen = seenGeneral[id];
        outThreatKeep = 0;
        Coord threatPos(-1, -1);
        pos_t threatDist = DIST_INF;
        double bestUrg = -1e18;
        if (inBoard(myGen)) {
            const army_t myGenArmy = tileAt(myGen).army;
            const pos_t maxAlert = modifiers.defenseless ? kDefAlert : 8;
            const bool wasDefHome = (prevTarget == myGen && !prevIsGather);
            auto safeKeep = [](army_t eff) -> army_t {
                return static_cast<army_t>(eff / kDefRatio) + 3;
            };
            for (pos_t idx : enemyTiles) {
                const TileInfo& t = tiles[idx];
                const int age = static_cast<int>(halfTurn) - t.lastSeenHalfTurn;
                const pos_t d = distToGen[idx];
                if (d <= 0 || d > maxAlert || t.army < d + 1 || age > 2)
                    continue;
                const army_t effA =
                    std::max<army_t>(0, t.army - std::max<pos_t>(0, d - 2));
                if (modifiers.defenseless) {
                    if (d > kDefAlert || (d > 2 && t.army < d + 2)) continue;
                } else {
                    if (t.army < kThreatMinArmy ||
                        (d > kDefAlert && t.army <= myGenArmy))
                        continue;
                    const army_t keep = safeKeep(effA);
                    if (effA >= kThreatMinArmy)
                        outThreatKeep = std::max(outThreatKeep, keep);
                    const bool urgent =
                        (d == 1 && t.army >= myGenArmy - 1) ||
                        (wasDefHome ? (myGenArmy < keep)
                                    : (effA >= static_cast<army_t>(myGenArmy *
                                                                   kDefRatio)));
                    if (!urgent) continue;
                }
                const double urg =
                    modifiers.defenseless
                        ? (1000.0 - d * 100.0 + t.army)
                        : ((t.army * 10.0 - myGenArmy * 5.0) / (d + 1.0) +
                           (d <= 2 ? 100.0 : 0.0));
                if (urg > bestUrg) {
                    bestUrg = urg;
                    threatPos = coordOf(idx);
                    threatDist = d;
                }
            }
        }
        const bool hasThreat = inBoard(threatPos);
        if (tryDefenselessSnipe(hasThreat, threatDist, selfArmy)) return true;
        if (!hasThreat) return false;
        if (modifiers.slippery && threatDist > 1 && !modifiers.defenseless) {
            if (dispatchDefense(myGen, false, threatDist, myGen, selfArmy))
                return true;
            return dispatchDefense(threatPos, true, threatDist, myGen,
                                   selfArmy);
        }
        return dispatchDefense(threatPos, true, threatDist, myGen, selfArmy) ||
               dispatchDefense(myGen, false, threatDist, myGen, selfArmy);
    }

    bool tryOpeningStep(const RankItem& self, Coord myGen) {
        if ((self.land != 1 && !(modifiers.cityState && self.land == 2)) ||
            !inBoard(myGen))
            return false;
        int startHT = (totalTiles <= 160 || modifiers.mistyVeil) ? 10 : 22;
        for (index_t p = 0; p < playerCnt; ++p)
            if (p != id && alivePlayers[p] && inBoard(seenGeneral[p]) &&
                approxDist(myGen, seenGeneral[p]) <= 22)
                startHT = 10;
        if (static_cast<int>(halfTurn) >= startHT) return false;

        const Coord cur =
            (self.land == 2 && inBoard(lastPos) &&
             tileAt(lastPos).occupier == id && tileAt(lastPos).army > 1)
                ? lastPos
                : myGen;
        Coord bestCity(-1, -1);
        army_t bestArmy = tileAt(cur).army - 1;
        const NbrList& nb = boardNbrs[flatIdx(cur)];
        for (int k = 0; k < nb.cnt; ++k) {
            const TileInfo& t = tiles[nb.n[k]];
            if (t.passable && t.occupier != id &&
                ((isCityType(t.type) && t.army < bestArmy) ||
                 (t.known && t.occupier == -1 && t.army < 0 &&
                  t.army < bestArmy))) {
                bestArmy = t.army;
                bestCity = coordOf(nb.n[k]);
            }
        }
        lastPos = inBoard(bestCity) ? (pushMove(cur, bestCity), bestCity) : cur;
        return true;
    }

    value_t scoreTile(pos_t idx, const TurnCtx& ctx) const {
        const TileInfo& tile = tiles[idx];
        const bool isEnemy = (tile.occupier >= 0 && tile.occupier != id);
        const army_t rawDef =
            (tile.occupier == id) ? 0 : (tile.known ? tile.army : 0);
        const army_t defPos = std::max<army_t>(0, rawDef);
        if (isKillableEnemyGen(tile))
            return static_cast<value_t>((kKillGenBonus + 120.0) * 100.0 /
                                        (static_cast<double>(tile.dist) + 1.5));

        const pos_t gd = distToGen[idx], ed = distToEnemy[idx];
        double val = ctx.plainVal, cost = static_cast<double>(defPos) * 0.5;
        if (tile.type == TILE_GENERAL && isEnemy) {
            if (ctx.selfArmy >= static_cast<army_t>(defPos * 0.85))
                val = 125.0 + std::min(80.0, playerLand[tile.occupier] * 2.0) +
                      std::max(-45.0, tile.eval * 0.45);
            else
                val = -static_cast<double>(kStrongEnemyPen);
        } else if (isCityType(tile.type)) {
            const double cheap =
                (!isEnemy && defPos < 16) ? 65.0 * (16 - defPos) / 16.0 : 0.0;
            const bool ffaFirstCity =
                (!ctx.isDuel && !isEnemy && ctx.myCities == 0 && turn >= 36 &&
                 gd <= 8 && ctx.selfArmy >= static_cast<army_t>(defPos * 1.50));
            val = kCityBase + kCityScale * ctx.armyStr + cheap +
                  (ffaFirstCity ? 22.0 : 0.0) + (ctx.isLarge ? 18.0 : 0.0) +
                  (ctx.toGlobal > 14 ? 12.0 : 0.0) +
                  (isEnemy ? kEnemyCityBonus : 0.0);
            if (tile.eval > 0)
                val += kCityAfford * std::min<value_t>(4, tile.eval) / 4.0;
            else if (ctx.selfArmy >= static_cast<army_t>(defPos * 1.45) &&
                     tile.eval >= -30)
                val += std::max(-40.0, tile.eval * 0.75);
            else
                val += -kCityUnafford + std::max(-90.0, tile.eval * 1.5);
            cost = kCityRelCost * defPos /
                       (static_cast<double>(ctx.selfArmy) + 20.0) +
                   kCitySqrtCost * fastSqrt(defPos);
        } else if (tile.type == TILE_SWAMP) {
            val = ctx.swampVal;
            cost = 3.0 * fastSqrt(defPos);
        } else {
            if (tile.type == TILE_DESERT) val -= kDesertPen;
            if (!isEnemy && tile.type == TILE_PLAIN && ctx.toGlobal <= 8 &&
                defPos <= 2)
                val += kTickBoost / (ctx.toGlobal + 1.0);
        }

        if (isEnemy && tile.type != TILE_GENERAL) {
            const double combatTerm =
                (tile.eval > 0)
                    ? static_cast<double>(kKillableBonus)
                    : (ctx.selfArmy >= static_cast<army_t>(defPos * 1.2)
                           ? (-12.0 - std::min(30.0, -tile.eval * 0.65))
                           : -static_cast<double>(kStrongEnemyPen));
            val += kEnemyBonus + (ctx.isDuel ? 16.0 : 0.0) + combatTerm;
            if (ctx.toGlobal <= 8 && !isCityType(tile.type) && defPos <= 3 &&
                tile.eval > 0)
                val += kTickBoost / (ctx.toGlobal + 1.0);
            if (!ctx.isDuel && tile.occupier < playerCnt) {
                const army_t opp = playerArmy[tile.occupier];
                if (opp > 0 && opp <= static_cast<army_t>(ctx.selfArmy * 1.15))
                    val += 18.0;
                else if (opp > static_cast<army_t>(ctx.selfArmy * 1.7) &&
                         gd > kIntruderRad)
                    val -= 16.0;
            }
            if (gd < kIntruderRad) val += (kIntruderRad - gd) * kIntruderBonus;
            if (!isCityType(tile.type)) cost = 3.0 * fastSqrt(defPos);
        }
        if (turn < 25) {
            if (tile.dist == 1 && (isPlainLike(tile.type) ||
                                   (isCityType(tile.type) && tile.army <= 15)))
                val += 18.0 + 4.0 * countUnownedOpenNeighbors(idx);
            if (inBoard(ctx.myGen) && ctx.srcPos != ctx.myGen &&
                std::abs(tileX[idx] - ctx.myGen.x) +
                        std::abs(tileY[idx] - ctx.myGen.y) ==
                    1 &&
                !isCityType(tile.type))
                val -= 28.0;
        }

        const double ambushPen =
            (tile.type != TILE_GENERAL && !isCityType(tile.type) &&
             tile.eval >= 8 && gd > 4 &&
             adjEnemyMax[idx] >= tile.eval * 3 / 2 + 4)
                ? std::min(38.0, static_cast<double>(tile.eval) * 1.2)
                : 0.0;
        const value_t pickup =
            std::max<value_t>(0, tile.eval + rawDef + tile.dist - ctx.srcArmy);
        if (tile.swampSteps > 0)
            cost += static_cast<double>(tile.swampSteps) * 6.0;
        const double homePen =
            (turn >= 25 && gd < DIST_INF)
                ? kHomeDistCoeff * fastSqrt(gd) * ctx.invSqrtMapScale
                : 0.0;
        const double gross =
            val + kPickupSqrt * fastSqrt(pickup) - cost - homePen - ambushPen;
        value_t best =
            (gross > 0.0)
                ? static_cast<value_t>(
                      gross * 100.0 /
                      (static_cast<double>(tile.dist) + kDistOffset))
                : static_cast<value_t>(gross * 10.0 - tile.dist * 10.0);
        if (ctx.hasUnknownFog && tile.eval > 0 && isPlainLike(tile.type)) {
            const bool unk = !tile.known;
            const bool adjObs = !modifiers.mistyVeil && hasUnknownAdjObs(idx);
            if (unk || adjObs) {
                const int fogGain = countUnknownFog(idx);
                const double cap =
                    !ctx.hasKnownEnemy
                        ? (unk ? kFogPlainCap : kFogObsCap)
                        : ((ctx.hasKnownEnemyGen ? 22.0
                                                 : (ctx.isDuel ? 34.0 : 28.0)) *
                           (unk ? 1.0 : 0.85) *
                           (ctx.srcArmy >= 30 ? 0.72 : 1.0));
                const bool duelScout = ctx.isDuel && !ctx.hasKnownEnemy;
                const double fogGainBonus = duelScout
                                                ? (fogGain * kFogGainWeight)
                                                : (std::min(5, fogGain) * 1.5);
                const double fogDistOff = duelScout ? 3.5 : kDistOffset;
                double fg = std::min(cap, kFogSqrt * ctx.sqrtSelf) +
                            fogGainBonus - 0.5 * homePen - ambushPen;
                if (!ctx.hasKnownEnemyGen && ed <= kHuntRadius &&
                    (!inBoard(ctx.myGen) || gd >= 4))
                    fg += kHuntBonus * (kHuntRadius + 1 - ed) /
                          (kHuntRadius + 1.0);
                best = std::max(
                    best, static_cast<value_t>(
                              std::max(1.0, fg) * 100.0 /
                              (static_cast<double>(tile.dist) + fogDistOff)));
            }
        }
        return best;
    }

    bool tryIslandFallback(Coord prefSrc, bool anyLandFrontier, int myCities,
                           army_t bestRawArmy, Coord frontAnchor,
                           Coord bestNonGen, Coord myGen, army_t selfArmy) {
        if (inBoard(prefSrc) && tileAt(prefSrc).occupier == id &&
            tileAt(prefSrc).type == TILE_SWAMP && tileAt(prefSrc).army >= 2) {
            Coord bestNb(-1, -1);
            army_t bestA = -1;
            const NbrList& nb = boardNbrs[flatIdx(prefSrc)];
            for (int k = 0; k < nb.cnt; ++k) {
                const TileInfo& nt = tiles[nb.n[k]];
                if (nt.passable && nt.occupier == id && nt.type != TILE_SWAMP &&
                    nt.army > bestA) {
                    bestA = nt.army;
                    bestNb = coordOf(nb.n[k]);
                }
            }
            if (inBoard(bestNb)) {
                pushMove(prefSrc, bestNb, false);
                lastPos = bestNb;
                prevTarget = Coord(-1, -1);
                prevIsGather = false;
                return true;
            }
        }
        if (anyLandFrontier || myCities > 4 || bestRawArmy >= 220 ||
            selfArmy < 240 || (turn < 45 && selfArmy < 300))
            return false;
        auto isGoodHub = [&](Coord c) {
            return inBoard(c) && tileAt(c).occupier == id &&
                   tileAt(c).type != TILE_SWAMP;
        };
        Coord hub = isGoodHub(frontAnchor)
                        ? frontAnchor
                        : (isGoodHub(bestNonGen)
                               ? bestNonGen
                               : (inBoard(myGen) && tileAt(myGen).occupier == id
                                      ? myGen
                                      : Coord(-1, -1)));
        const value_t minNet = std::max<value_t>(12, selfArmy / 12);
        if (inBoard(hub) && tryReverseDispatch(hub, 4, selfArmy, hub, hub, -1,
                                               false, false, minNet)) {
            prevTarget = hub;
            prevIsGather = true;
            return true;
        }
        return false;
    }

    void calcMove(const std::vector<RankItem>& rank) {
        const RankItem& self = *std::find_if(
            rank.begin(), rank.end(),
            [this](const RankItem& item) { return item.player == id; });
        const Coord myGen = seenGeneral[id];
        if (tryOpeningStep(self, myGen)) return;

        int aliveEnemies = 0;
        for (const RankItem& item : rank) {
            if (item.player >= 0 && item.player < playerCnt) {
                playerArmy[item.player] = item.army;
                playerLand[item.player] = item.land;
                if (item.player != id && item.alive) ++aliveEnemies;
            }
        }
        curIsDuel = (aliveEnemies <= 1);

        if (inBoard(myGen)) {
            if (genBfsDirty || myGen != lastGenBfsPos) {
                runBfs({flatIdx(myGen)}, distToGen, true);
                lastGenBfsPos = myGen;
                genBfsDirty = false;
            }
        } else if (inBoard(lastGenBfsPos) || genBfsDirty) {
            std::fill(distToGen.begin(), distToGen.end(), DIST_INF);
            lastGenBfsPos = Coord(-1, -1);
            genBfsDirty = false;
        }
        if (tryDefendOrSnipe(self.army, curGenKeep)) return;

        const bool hasKnownEnemy = !enemyTiles.empty();
        if (hasKnownEnemy || hadKnownEnemy)
            runBfs(enemyTiles, distToEnemy, false);
        hadKnownEnemy = hasKnownEnemy;

        if (inBoard(prevTarget)) {
            const bool done =
                (inBoard(lastPos) && lastPos == prevTarget) ||
                (!prevIsGather && tileAt(prevTarget).occupier == id) ||
                (prevIsGather && tileAt(prevTarget).occupier != id);
            if (done) {
                prevTarget = Coord(-1, -1);
                prevIsGather = false;
            }
        }

        TurnCtx ctx;
        ctx.selfArmy = self.army;
        ctx.isDuel = curIsDuel;
        ctx.isLarge = (totalTiles >= 600);
        ctx.hasKnownEnemy = hasKnownEnemy;
        for (index_t p = 0; p < playerCnt; ++p)
            if (p != id && alivePlayers[p] && inBoard(seenGeneral[p]) &&
                tileAt(seenGeneral[p]).occupier == p) {
                ctx.hasKnownEnemyGen = true;
                break;
            }
        ctx.hasUnknownFog = hasUnknownFog;
        const double mapScale =
            std::max(1.0, std::sqrt(static_cast<double>(totalTiles)) / 20.0);
        ctx.invSqrtMapScale = 1.0 / std::sqrt(mapScale);
        ctx.toGlobal = (turn % 25 == 0) ? ((halfTurn & 1) ? 0 : 25)
                                        : (25 - static_cast<int>(turn % 25));
        ctx.armyStr = std::log(std::min<army_t>(3000, self.army) + 1.0);
        ctx.sqrtSelf = std::sqrt(static_cast<double>(self.army));
        ctx.plainVal = kPlainBase - kPlainDecay * ctx.armyStr;
        ctx.swampVal = kSwampBase + kSwampScale * ctx.armyStr;
        ctx.myGen = myGen;

        Coord frontAnchor(-1, -1), bestWeighted(-1, -1), bestNonGen(-1, -1);
        pos_t bestFrontDist = hasKnownEnemy ? DIST_INF : -1;
        army_t bestFrontArmy = 0, bestW = 0, bestNonGenW = 0;
        army_t bestRawArmy = 0;
        const army_t anchorMin = std::max<army_t>(8, self.army / 12);
        for (pos_t idx : ownTiles) {
            const TileInfo& t = tiles[idx];
            if (isCityType(t.type)) ++ctx.myCities;
            const Coord p = coordOf(idx);
            if (t.army > bestRawArmy) bestRawArmy = t.army;
            if (t.army < 2) continue;
            const army_t w = weightedArmy(t);
            if (w > bestW) {
                bestW = w;
                bestWeighted = p;
            }
            if (p != myGen && w > bestNonGenW) {
                bestNonGenW = w;
                bestNonGen = p;
            }
            if (t.army >= anchorMin && !(hasKnownEnemy && p == myGen)) {
                const pos_t d =
                    hasKnownEnemy ? distToEnemy[idx] : distToGen[idx];
                const bool better =
                    hasKnownEnemy
                        ? (d < bestFrontDist ||
                           (d == bestFrontDist && t.army > bestFrontArmy))
                        : (d < DIST_INF &&
                           (d > bestFrontDist ||
                            (d == bestFrontDist && t.army > bestFrontArmy)));
                if (better) {
                    bestFrontDist = d;
                    bestFrontArmy = t.army;
                    frontAnchor = p;
                }
            }
        }

        curGenAllowed = false;
        curGenMustHalf = false;
        if (inBoard(myGen) && tileAt(myGen).occupier == id) {
            const army_t ga = tileAt(myGen).army;
            curGenMustHalf = !modifiers.defenseless && curGenKeep > 1;
            curGenAllowed = modifiers.defenseless ||
                            (curGenKeep <= 1 && ga >= 2) ||
                            (ga >= 4 && (ga - (ga >> 1)) >= curGenKeep);
        }

        if (hasKnownEnemy && !inBoard(frontAnchor) && curGenAllowed &&
            inBoard(myGen) && tileAt(myGen).occupier == id &&
            tileAt(myGen).army >= anchorMin)
            frontAnchor = myGen;
        if (!curGenAllowed) {
            bestWeighted = bestNonGen;
            if (frontAnchor == myGen) frontAnchor = Coord(-1, -1);
        }

        Coord primary = lastPos;
        if (!inBoard(primary) || tileAt(primary).occupier != id ||
            tileAt(primary).army < 2 || (primary == myGen && !curGenAllowed) ||
            (!prevIsGather && tileAt(primary).army <= 4 &&
             !hasAdjacentUnownedAffordable(primary))) {
            primary = bestWeighted;
            prevTarget = Coord(-1, -1);
            prevIsGather = false;
        }
        if (turn < 25 && curGenAllowed && inBoard(myGen) && primary != myGen &&
            !hasAdjacentUnownedAffordable(primary) && tileAt(myGen).army >= 4 &&
            hasAdjacentUnownedAffordable(myGen)) {
            primary = myGen;
            prevTarget = Coord(-1, -1);
            prevIsGather = false;
        }
        if (!inBoard(primary) || tileAt(primary).occupier != id ||
            tileAt(primary).army < 2 || (primary == myGen && !curGenAllowed)) {
            lastPos = Coord(-1, -1);
            return;
        }

        std::array<Coord, 2> sources{primary, Coord(-1, -1)};
        int srcCount = 1;
        if (turn >= 25) {
            const army_t pa = tileAt(primary).army;
            const army_t minAlt =
                (pa <= 3) ? 5 : (pa < 45 ? 10 : std::max<army_t>(14, pa / 3));
            Coord alt(-1, -1);
            value_t bestAlt = -1;
            for (pos_t idx : ownTiles) {
                const TileInfo& t = tiles[idx];
                const Coord p = coordOf(idx);
                if (p == primary || t.army < minAlt ||
                    (p == myGen && !curGenAllowed))
                    continue;
                const value_t w = (p == myGen && curGenMustHalf)
                                      ? (t.army >> 1)
                                      : weightedArmy(t);
                const value_t sc =
                    (hasKnownEnemy && distToEnemy[idx] < DIST_INF)
                        ? (w * 100 / (distToEnemy[idx] + 6))
                        : (w * (10 + std::min(12, approxDist(p, primary))));
                if (sc > bestAlt) {
                    bestAlt = sc;
                    alt = p;
                }
            }
            if (inBoard(alt)) sources[srcCount++] = alt;
        }

        const army_t gatherThresh = curIsDuel
                                        ? std::max<army_t>(14, self.army / 8)
                                        : std::max<army_t>(8, self.army / 12);
        auto saveParents = [&]() {
            for (pos_t k = 0; k < totalTiles; ++k) bestPar[k] = tiles[k].par;
        };
        SourcePlan chosen;
        bool anyLandFrontier = false;
        for (int sIdx = 0; sIdx < srcCount; ++sIdx) {
            const Coord src = sources[sIdx];
            const bool srcHalf = (src == myGen && curGenKeep > 1);
            ctx.srcPos = src;
            ctx.srcArmy =
                srcHalf ? ((tileAt(src).army >> 1) + 1) : tileAt(src).army;
            forwardDijkstra(src, srcHalf);
            SourcePlan plan;
            plan.src = src;
            value_t safeScore = -INF;
            bool hasLandFrontier = false;
            pos_t bestSwampIdx = -1;
            value_t bestSwampSc = -INF;
            const bool allowSwampExp =
                (ctx.myCities <= 4 && (turn >= 45 || ctx.srcArmy >= 260)) ||
                ctx.srcArmy >= 950;
            for (pos_t idx = 0; idx < totalTiles; ++idx) {
                const TileInfo& t = tiles[idx];
                if (t.dist >= 500 || t.occupier == id || !t.passable) continue;
                if (t.type == TILE_SWAMP && t.occupier == -1) {
                    if (allowSwampExp) {
                        const bool adjObs =
                            !modifiers.mistyVeil && hasUnknownAdjObs(idx);
                        const value_t baseMin = (ctx.myCities <= 4) ? 200 : 800;
                        const value_t minEval = std::max<value_t>(
                            baseMin,
                            static_cast<value_t>(t.swampSteps) * 6 + 120);
                        if ((!t.known || adjObs) && t.eval >= minEval) {
                            const value_t keep =
                                (sIdx == 0 && coordOf(idx) == prevTarget) ? 250
                                                                          : 0;
                            const value_t swSc =
                                (adjObs ? 2000 : 1000) -
                                static_cast<value_t>(t.dist) * 20 +
                                static_cast<value_t>(countUnknownFog(idx)) *
                                    15 +
                                keep;
                            if (swSc > bestSwampSc) {
                                bestSwampSc = swSc;
                                bestSwampIdx = idx;
                            }
                        }
                    }
                    continue;
                }
                if (t.type != TILE_SWAMP &&
                    (t.occupier >= 0 || isPlainLike(t.type) ||
                     (isCityType(t.type) &&
                      (!t.known || t.army < ctx.selfArmy)))) {
                    hasLandFrontier = true;
                    anyLandFrontier = true;
                }
                const value_t sc = scoreTile(idx, ctx);
                const bool kg = isKillableEnemyGen(t) &&
                                (curIsDuel || src != myGen || t.dist <= 10 ||
                                 t.eval > static_cast<value_t>(t.dist / 2) +
                                              (tileAt(myGen).army >> 1));
                if ((kg && !plan.isKillableGen) ||
                    (kg == plan.isKillableGen && sc > plan.score)) {
                    plan.score = sc;
                    plan.targetPos = coordOf(idx);
                    plan.isKillableGen = kg;
                }
                if (t.eval > 0 && sc > safeScore) {
                    safeScore = sc;
                    plan.safeTarget = coordOf(idx);
                    plan.safeEval = t.eval;
                }
            }
            if (!hasLandFrontier && !plan.isKillableGen && bestSwampIdx >= 0) {
                plan.score = bestSwampSc;
                plan.targetPos = coordOf(bestSwampIdx);
                plan.safeTarget = plan.targetPos;
                plan.safeEval = tiles[bestSwampIdx].eval;
            }
            if ((turn >= 40 || (sIdx == 0 && prevIsGather)) &&
                !plan.isKillableGen) {
                const bool contGather =
                    (sIdx == 0 && prevIsGather && inBoard(prevTarget) &&
                     tileAt(prevTarget).occupier == id);
                const Coord gDest = contGather ? prevTarget : frontAnchor;
                const pos_t minD = contGather ? 1 : 2;
                if (inBoard(gDest) && src != gDest &&
                    tileAt(gDest).dist >= minD && tileAt(gDest).dist < 500) {
                    const pos_t gIdx = flatIdx(gDest), sFlat = flatIdx(src);
                    const bool dagOk =
                        contGather ||
                        (hasKnownEnemy
                             ? (distToEnemy[gIdx] + 2 <= distToEnemy[sFlat])
                             : (turn >= 42 && distToGen[sFlat] < DIST_INF &&
                                distToGen[gIdx] >= distToGen[sFlat] + 2));
                    const bool sizeOk =
                        contGather ||
                        tileAt(gDest).army * 2 >= tileAt(src).army ||
                        (hasKnownEnemy && distToEnemy[gIdx] <= 2);
                    const value_t deliv = tiles[gIdx].eval - tiles[gIdx].army;
                    const army_t reqDeliv = contGather ? 2 : gatherThresh;
                    if (dagOk && sizeOk && deliv >= reqDeliv) {
                        const double g =
                            kGatherBase +
                            kGatherScale *
                                std::sqrt(static_cast<double>(deliv));
                        const value_t gSc = static_cast<value_t>(
                            g * 100.0 /
                            (static_cast<double>(tiles[gIdx].dist) +
                             kDistOffset));
                        if (contGather ? (plan.score - gSc < kSwitchPen + 150)
                                       : (gSc > plan.score)) {
                            plan.score = gSc;
                            plan.targetPos = gDest;
                            plan.isGather = true;
                        }
                    }
                }
            }
            if (sIdx == 0 && !plan.isKillableGen && !plan.isGather &&
                !prevIsGather && inBoard(prevTarget)) {
                const TileInfo& pt = tileAt(prevTarget);
                if (pt.occupier != id && pt.passable && pt.dist < 500 &&
                    (pt.eval > 0 || isCityType(pt.type) ||
                     pt.type == TILE_GENERAL)) {
                    const value_t pSc = scoreTile(flatIdx(prevTarget), ctx);
                    if (plan.score - pSc < kSwitchPen) {
                        plan.targetPos = prevTarget;
                        plan.score = pSc;
                    }
                }
            }
            if (!inBoard(plan.targetPos)) continue;
            plan.targetDist = tileAt(plan.targetPos).dist;
            plan.targetEval = tileAt(plan.targetPos).eval;
            plan.takeHalf =
                srcHalf ||
                (src == myGen && shouldTakeHalfFromGeneral(src, plan.targetPos,
                                                           plan.targetEval));
            const pos_t srcIdx = flatIdx(src);
            pos_t step = flatIdx(plan.targetPos);
            for (int g = totalTiles; step != srcIdx && g-- > 0;) {
                const pos_t p = tiles[step].par;
                if (p == srcIdx) {
                    plan.firstStep = coordOf(step);
                    break;
                }
                step = p;
            }
            const value_t pen = plan.isGather ? 120 : kSwitchPen;
            if ((sIdx == 0) || !inBoard(chosen.targetPos) ||
                (plan.isKillableGen && !chosen.isKillableGen) ||
                (plan.isKillableGen == chosen.isKillableGen &&
                 plan.score > chosen.score + pen)) {
                chosen = plan;
                saveParents();
            }
        }

        if (!inBoard(chosen.targetPos)) {
            if (!tryIslandFallback(primary, anyLandFrontier, ctx.myCities,
                                   bestRawArmy, frontAnchor, bestNonGen, myGen,
                                   self.army)) {
                lastPos = prevTarget = Coord(-1, -1);
                prevIsGather = false;
            }
            return;
        }
        if (chosen.isGather) {
            prevTarget = chosen.targetPos;
            prevIsGather = true;
            lastPos = enqueuePathFrom(chosen.src, chosen.targetPos, bestPar,
                                      chosen.takeHalf);
            return;
        }
        const army_t stackGoal = std::min<army_t>(46, self.army / 3);
        const bool urgentChosen =
            chosen.isKillableGen ||
            (chosen.targetEval > 0 &&
             (isCityType(tileAt(chosen.targetPos).type) ||
              (tileAt(chosen.targetPos).occupier >= 0 &&
               tileAt(chosen.targetPos).occupier != id &&
               distToGen[flatIdx(chosen.targetPos)] < kIntruderRad)));
        if (!curIsDuel && !modifiers.defenseless && totalTiles >= 225 &&
            turn >= 28 && ctx.toGlobal > 4 && bestRawArmy < stackGoal &&
            tileAt(chosen.src).type != TILE_SWAMP && !urgentChosen) {
            const army_t bngA =
                inBoard(bestNonGen) ? tileAt(bestNonGen).army : 0;
            const Coord sweepHub =
                (inBoard(frontAnchor) && tileAt(frontAnchor).army * 2 >= bngA)
                    ? frontAnchor
                    : (bngA >= 4 ? bestNonGen : myGen);
            const value_t minNet = std::max<value_t>(7, self.army / 15);
            if (inBoard(sweepHub) && tileAt(sweepHub).occupier == id &&
                tryReverseDispatch(sweepHub, 2, self.army, sweepHub, sweepHub,
                                   -1, false, false, minNet)) {
                prevTarget = sweepHub;
                prevIsGather = true;
                return;
            }
        }

        prevTarget = chosen.targetPos;
        prevIsGather = false;
        const bool isDefGen = modifiers.defenseless &&
                              tileAt(chosen.targetPos).type == TILE_GENERAL &&
                              tileAt(chosen.targetPos).occupier != id;
        if (chosen.targetEval > 0 || isDefGen) {
            if (!tileAt(chosen.targetPos).known && chosen.targetDist >= 14 &&
                tileAt(chosen.src).type != TILE_SWAMP) {
                const value_t minSurplus = std::max<value_t>(
                    20, std::min<value_t>(220, tileAt(chosen.src).army / 4));
                if (tryReverseDispatch(chosen.targetPos, 2, self.army,
                                       Coord(-1, -1), chosen.targetPos, -1,
                                       true, true, minSurplus,
                                       chosen.targetDist - 5))
                    return;
            }
            lastPos = enqueuePathFrom(chosen.src, chosen.targetPos, bestPar,
                                      chosen.takeHalf);
            return;
        }

        if (tryReverseDispatch(chosen.targetPos, 2, self.army, Coord(-1, -1),
                               chosen.targetPos, -1, true, true))
            return;
        if (inBoard(chosen.firstStep) &&
            tileAt(chosen.firstStep).occupier == id &&
            chosen.firstStep != lastFrom &&
            (tileAt(chosen.src).army >= 3 ||
             tileAt(chosen.firstStep).army >= 2) &&
            chosen.targetEval >= -16 &&
            !(chosen.src == myGen && chosen.takeHalf)) {
            pushMove(chosen.src, chosen.firstStep, chosen.takeHalf);
            lastPos = chosen.firstStep;
            return;
        }
        const bool cityRally =
            isCityType(tileAt(chosen.targetPos).type) &&
            self.army >=
                static_cast<army_t>(tileAt(chosen.targetPos).army * 1.45);
        if ((chosen.targetEval >= -24 || cityRally) &&
            tryReverseDispatch(
                chosen.src, 3, self.army, chosen.src, chosen.targetPos,
                std::max(0, approxDist(chosen.src, chosen.targetPos) - 1),
                false, true)) {
            prevTarget = chosen.src;
            prevIsGather = true;
            return;
        }
        if (inBoard(chosen.safeTarget)) {
            prevTarget = chosen.safeTarget;
            prevIsGather = false;
            const bool th = (chosen.src == myGen && curGenKeep > 1) ||
                            shouldTakeHalfFromGeneral(
                                chosen.src, chosen.safeTarget, chosen.safeEval);
            lastPos =
                enqueuePathFrom(chosen.src, chosen.safeTarget, bestPar, th);
            return;
        }
        if (tryIslandFallback(chosen.src, anyLandFrontier, ctx.myCities,
                              bestRawArmy, frontAnchor, bestNonGen, myGen,
                              self.army))
            return;
        if (!curGenAllowed && inBoard(myGen) && tileAt(myGen).occupier == id &&
            tryReverseDispatch(myGen, 2, self.army, myGen, myGen, -1, false,
                               false, -1)) {
            prevTarget = myGen;
            prevIsGather = true;
            return;
        }
        lastPos = Coord(-1, -1);
    }

   public:
    GcBot_v2() = default;

    void init(index_t playerId, const GameConstantsPack& constants) override {
        id = playerId;
        height = constants.mapHeight;
        width = constants.mapWidth;
        totalTiles = height * width;
        playerCnt = constants.playerCount;
        modifiers = constants.modifiers;
        halfTurn = turn = 0;
        prevIsGather = false;
        curGenAllowed = true;
        curGenMustHalf = false;
        hasUnknownFog = true;
        hadKnownEnemy = true;
        hadAdjEnemy = true;
        genBfsDirty = true;
        curGenKeep = 0;
        prevTarget = lastPos = lastFrom = lastGenBfsPos = Coord(-1, -1);
        seenGeneral.assign(playerCnt, Coord(-1, -1));
        alivePlayers.assign(playerCnt, 1);
        playerArmy.assign(playerCnt, 0);
        playerLand.assign(playerCnt, 0);
        tiles.assign(totalTiles, TileInfo{});
        tileX.resize(totalTiles);
        tileY.resize(totalTiles);
        boardNbrs.assign(totalTiles, NbrList{});
        for (pos_t i = 0; i < height; ++i) {
            for (pos_t j = 0; j < width; ++j) {
                const pos_t idx = flatIdx(i, j);
                tileX[idx] = i;
                tileY[idx] = j;
                NbrList& nb = boardNbrs[idx];
                if (i > 0) nb.n[nb.cnt++] = idx - width;
                if (j > 0) nb.n[nb.cnt++] = idx - 1;
                if (i + 1 < height) nb.n[nb.cnt++] = idx + width;
                if (j + 1 < width) nb.n[nb.cnt++] = idx + 1;
            }
        }
        distToGen.assign(totalTiles, DIST_INF);
        distToEnemy.assign(totalTiles, DIST_INF);
        adjEnemyMax.assign(totalTiles, 0);
        bestPar.assign(totalTiles, -1);
        heap.reserve(static_cast<std::size_t>(totalTiles) * 2);
        bfsQueue.reserve(totalTiles);
        ownTiles.reserve(totalTiles);
        enemyTiles.reserve(totalTiles);
        path.reserve(totalTiles);
        sqrtLut.resize(2048);
        for (int i = 0; i < 2048; ++i)
            sqrtLut[i] = std::sqrt(static_cast<double>(i));
    }

    void onCapture(turn_t, const GameMessageCapture& cap) override {
        if (cap.captured < 0 || cap.captured >= playerCnt || cap.capturer < 0 ||
            cap.capturer >= playerCnt)
            return;
        const Coord oldGen = seenGeneral[cap.captured];
        seenGeneral[cap.captured] = Coord(-1, -1);
        alivePlayers[cap.captured] = 0;
        if (modifiers.leapfrog) seenGeneral[cap.capturer] = oldGen;
        for (TileInfo& t : tiles)
            if (t.occupier == cap.captured) {
                t.occupier = cap.capturer;
                if (t.army > 1) t.army = (t.army + 1) >> 1;
            }
    }

    void requestMove(const BoardView& board,
                     const std::vector<RankItem>& rank) override {
        ++halfTurn;
        turn += (halfTurn & 1);
        for (const RankItem& item : rank)
            if (item.player >= 0 && item.player < playerCnt)
                alivePlayers[item.player] = item.alive ? 1 : 0;
        updateMemory(board);
        computeAdjEnemyMax();
        moveQueue.clear();
        calcMove(rank);
        if (!moveQueue.empty() && moveQueue.front().type == MoveType::MOVE_ARMY)
            lastFrom = Coord(moveQueue.front().from.x - 1,
                             moveQueue.front().from.y - 1);
        else
            lastFrom = Coord(-1, -1);
    }
};

static BotRegistrar<GcBot_v2> gcBot_v2_reg("GcBot v2");

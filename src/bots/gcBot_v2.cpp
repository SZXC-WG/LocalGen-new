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
#include <functional>
#include <ranges>
#include <span>
#include <utility>
#include <vector>

#include "core/bot.h"
#include "core/game.hpp"

namespace {

using val_t = long long;

constexpr val_t kInf = 10'000'000'000'000'000LL;
constexpr val_t kSwitchPen = 320;
constexpr pos_t kDistInf = 32767;
constexpr int kMaxDist = 500;
constexpr double kDefRatio = 0.68;

constexpr bool isPlain(tile_type_e type) noexcept {
    return type == TILE_PLAIN || type == TILE_DESERT;
}

constexpr bool isCity(tile_type_e type) noexcept {
    return type == TILE_CITY || type == TILE_CAPTURED_GENERAL;
}

double sqd(val_t v) { return v > 0 ? std::sqrt(double(v)) : 0.0; }

constexpr val_t ownStep(army_t army, army_t thresh) noexcept {
    if (army >= thresh) return 4;
    return army > 1 ? 9 - 5 * army / thresh : 11;
}

}  // namespace

class GcBot_v2 : public BasicBot {
   private:
    struct Nbrs {
        std::array<pos_t, 4> items{};
        int count = 0;

        [[nodiscard]] const pos_t* begin() const noexcept {
            return items.data();
        }
        [[nodiscard]] const pos_t* end() const noexcept {
            return items.data() + count;
        }
    };

    struct Tile {
        army_t army = -1;
        val_t eval = 0;
        val_t cost = kInf;
        pos_t parent = -1;
        pos_t dist = kDistInf;
        pos_t swamps = 0;
        int seen = -1000;
        index_t owner = -1;
        tile_type_e type = TILE_PLAIN;
        bool known = false;
        bool passable = true;
    };

    struct Plan {
        pos_t src = -1;
        pos_t tgt = -1;
        pos_t step = -1;
        pos_t safe = -1;
        pos_t dist = kDistInf;
        val_t score = -kInf;
        val_t eval = -kInf;
        val_t safeEval = -kInf;
        bool killGen = false;
        bool gather = false;
        bool half = false;
    };

    struct TurnCtx {
        army_t selfArmy = 0;
        army_t srcArmy = 0;
        army_t maxFoeArmy = 0;
        int toGlob = 0;
        int cities = 0;
        bool duel = false;
        bool smallFfa = false;
        bool largeMap = false;
        bool hasFoe = false;
        bool hasFoeGen = false;
        bool hasFog = true;
        bool genRevealed = false;
        double invSqMap = 1.0;
        double strength = 0.0;
        double sqSelf = 0.0;
        double plainVal = 0.0;
        double swampVal = 0.0;
        double aggro = 0.0;
        double hunt = 0.0;
        index_t focusFoe = -1;
        pos_t myGen = -1;
        pos_t src = -1;
    };

    struct OwnSummary {
        pos_t front = -1;
        pos_t bestWeighted = -1;
        pos_t bestNonGen = -1;
        army_t bestRaw = 0;
        int cities = 0;
    };

    struct SourceSet {
        std::array<pos_t, 2> items{-1, -1};
        int count = 0;
    };

    struct DispatchOpts {
        army_t minArmy = 2;
        pos_t exclude = -1;
        pos_t ref = -1;
        int minDist = -1;
        bool reqMid = false;
        bool reqEnd = false;
        val_t minNet = 0;
        int maxDist = kMaxDist - 1;
    };

    pos_t H = 0;
    pos_t W = 0;
    pos_t N = 0;
    index_t P = 0;
    index_t id = 0;
    index_t focusFoe = -1;
    Modifiers mod{};
    turn_t halfTurn = 0;
    turn_t turn = 0;

    bool duelNow = false;
    bool prevGather = false;
    bool genOk = true;
    bool genHalf = false;
    bool hasFog = true;
    bool hadFoe = true;
    bool hadAdj = true;
    bool bfsDirty = true;
    bool genRevealed = false;

    army_t genKeep = 0;
    pos_t prevTgt = -1;
    pos_t lastPos = -1;
    pos_t lastFrom = -1;
    pos_t lastTo = -1;
    std::array<std::pair<pos_t, pos_t>, 32> recentEdges{};
    int recentEdgeIdx = 0;
    int lastOscHalfHT = -100;
    int lastGenHalfHT = -100;
    int genReenterHT = -100;
    pos_t stallPos = -1;
    pos_t lastBfsGen = -1;
    int oscCnt = 0;
    int stallCD = 0;
    double noGenHT = 0.0;

    std::vector<Tile> tiles;
    std::vector<Nbrs> nbrs;
    std::vector<pos_t> tx, ty, dGen, dFoe, bfsQueue, own, foes, path;
    std::vector<pos_t> bestParent, pLand, seenGen;
    std::vector<army_t> adjMax, pArmy, prevPArmy;
    std::vector<int> foeLoss;
    std::vector<uint64_t> heap;
    std::vector<uint8_t> alive;

    [[nodiscard]] bool validPlayer(index_t p) const noexcept {
        return p >= 0 && p < P;
    }
    [[nodiscard]] bool liveEnemy(index_t p) const noexcept {
        return validPlayer(p) && p != id && alive[p] != 0;
    }
    [[nodiscard]] bool hasLiveGen(index_t p) const noexcept {
        return liveEnemy(p) && seenGen[p] >= 0 && tiles[seenGen[p]].owner == p;
    }
    [[nodiscard]] bool mine(pos_t i) const noexcept {
        return i >= 0 && tiles[i].owner == id;
    }
    [[nodiscard]] int mdist(pos_t a, pos_t b) const noexcept {
        return std::abs(tx[a] - tx[b]) + std::abs(ty[a] - ty[b]);
    }
    [[nodiscard]] int cheb(pos_t a, pos_t b) const noexcept {
        return std::max(std::abs(tx[a] - tx[b]), std::abs(ty[a] - ty[b]));
    }
    [[nodiscard]] Coord toCoord(pos_t i) const noexcept {
        return Coord(tx[i] + 1, ty[i] + 1);
    }
    [[nodiscard]] pos_t toIndex(Coord c) const noexcept {
        return (c.x - 1) * W + (c.y - 1);
    }
    [[nodiscard]] bool protectGen(pos_t g) const noexcept {
        return genKeep > 1 && mine(g) && tiles[g].army >= 4 &&
               (!duelNow || genKeep >= 10);
    }
    [[nodiscard]] static bool isBlockingCity(const Tile& t) noexcept {
        return t.known && isCity(t.type) && t.owner == -1 && t.army >= 40;
    }
    [[nodiscard]] bool killableGen(const Tile& t) const noexcept {
        return t.type == TILE_GENERAL && t.owner >= 0 && t.owner != id &&
               (mod.defenseless || t.eval > val_t(t.dist / 2));
    }
    [[nodiscard]] static army_t wArmy(const Tile& t) noexcept {
        if (t.type == TILE_GENERAL) return t.army - t.army / 4;
        return isCity(t.type) ? (t.army - t.army / 8) : t.army;
    }
    void clearTarget() noexcept {
        prevTgt = -1;
        prevGather = false;
    }
    void setTarget(pos_t tgt, bool gather = false) noexcept {
        prevTgt = tgt;
        prevGather = gather;
    }
    [[nodiscard]] bool isRecentEdge(pos_t u, pos_t v) const noexcept {
        const int lim = (pArmy[id] >= 400) ? 32 : 8;
        const std::pair edge{u, v};
        for (int k = 1; k <= lim; ++k)
            if (recentEdges[(recentEdgeIdx - k) & 31] == edge) return true;
        return false;
    }
    [[nodiscard]] army_t nearFoeArmy(pos_t src) const noexcept {
        army_t best = adjMax[src];
        for (pos_t v : nbrs[src]) best = std::max(best, adjMax[v]);
        return best;
    }
    void pushMove(pos_t u, pos_t v, bool half = false) {
        moveQueue.emplace_back(MoveType::MOVE_ARMY, toCoord(u), toCoord(v),
                               half);
    }
    void heapPush(val_t cost, pos_t idx) {
        const uint64_t packed =
            (uint64_t(std::min<val_t>(cost, (1LL << 43) - 1)) << 20) |
            uint32_t(idx);
        heap.push_back(packed);
        std::ranges::push_heap(heap, std::greater<>{});
    }
    std::pair<val_t, pos_t> heapPop() {
        std::ranges::pop_heap(heap, std::greater<>{});
        const uint64_t packed = heap.back();
        heap.pop_back();
        return {val_t(packed >> 20), pos_t(packed & 0xFFFFFU)};
    }

    bool hasAdjObs(pos_t i) const;
    int fogCount(pos_t i) const;
    bool adjCheap(pos_t i) const;
    void decayHiddenTile(Tile& t, bool fullTurn, bool globTurn,
                         index_t mistyFoe) const;
    void updateMemory(const BoardView& board);
    void computeAdjMax();
    void runBfs(std::span<const pos_t> seeds, std::vector<pos_t>& out,
                bool blockCity);
    void syncGenBfs(pos_t myGen);

    void resetSearch();
    bool relax(pos_t v, pos_t u, val_t nc, pos_t nd, val_t ne, pos_t nsw = 0);
    void forwardDijkstra(pos_t st, bool halfSt = false, bool avoidBack = false);
    void reverseDijkstra(pos_t dest, army_t maxPass, bool sweepOwn = false,
                         int maxDist = kMaxDist - 1);
    pos_t flushPath(pos_t st, bool rev, bool half);
    pos_t enqueuePath(pos_t st, pos_t dest, std::span<const pos_t> parents,
                      bool half);
    pos_t enqueueRevPath(pos_t st, pos_t dest, bool reqMid, bool reqEnd,
                         bool half);
    bool shouldHalfGen(pos_t st, pos_t tgt, val_t tgtEval) const;
    bool shouldHalfOsc(const Plan& plan) const;
    bool tryRevDispatch(pos_t tgt, army_t maxPass, const DispatchOpts& opts);

    bool dispatchDefense(pos_t dest, bool intercept, pos_t tDist, pos_t g,
                         army_t selfArmy);
    bool tryDefenselessSnipe(bool hasThreat, pos_t tDist, army_t selfArmy);
    bool tryDefendOrSnipe(army_t selfArmy, army_t& outKeep);
    bool tryOpening(const RankItem& self, pos_t g);

    val_t scoreFogScout(pos_t idx, const TurnCtx& ctx, double homePen,
                        double ambPen, val_t minBeat) const;
    val_t scoreTile(pos_t idx, const TurnCtx& ctx, val_t floorSc = -kInf) const;
    index_t selectFocusFoe(army_t selfArmy, int aliveFoes) const;

    TurnCtx buildTurnCtx(const RankItem& self, pos_t myGen, int aliveFoes,
                         bool hasFoe, army_t maxFoeArmy, int totalLand) const;
    OwnSummary scanOwnTiles(pos_t myGen, army_t selfArmy, bool hasFoe);
    SourceSet selectSources(pos_t myGen, pos_t bestWeighted, bool hasFoe);
    Plan evaluateSource(pos_t src, bool isPrimary, const OwnSummary& ownInfo,
                        pos_t myGen, army_t gatherThresh, TurnCtx& ctx,
                        bool& anyLand);
    bool tryIslandFallback(pos_t pref, bool anyLand, const OwnSummary& ownInfo,
                           pos_t myGen, army_t selfArmy);
    void executePlan(const Plan& chosen, const RankItem& self,
                     const TurnCtx& ctx, const OwnSummary& ownInfo, pos_t myGen,
                     pos_t primary, bool anyLand);
    void calcMove(const std::vector<RankItem>& rank);
    void updateRankTelemetry(const std::vector<RankItem>& rank);
    void recordExecutedMove();

   public:
    GcBot_v2() = default;
    void init(index_t playerId, const GameConstantsPack& constants) override;
    void onCapture(turn_t, const GameMessageCapture& cap) override;
    void requestMove(const BoardView& board,
                     const std::vector<RankItem>& rank) override;
};

// --- Geometry & Neighborhood Queries ---

bool GcBot_v2::hasAdjObs(pos_t i) const {
    return std::ranges::any_of(nbrs[i], [&](pos_t v) {
        return tiles[v].type == TILE_OBSTACLE && !tiles[v].known;
    });
}

int GcBot_v2::fogCount(pos_t i) const {
    if (mod.mistyVeil) return tiles[i].known ? 0 : 1;
    int cnt = 0;
    const pos_t x0 = std::max<pos_t>(0, tx[i] - 1);
    const pos_t x1 = std::min<pos_t>(H - 1, tx[i] + 1);
    const pos_t y0 = std::max<pos_t>(0, ty[i] - 1);
    const pos_t y1 = std::min<pos_t>(W - 1, ty[i] + 1);
    for (pos_t x = x0; x <= x1; ++x)
        for (pos_t y = y0, row = x * W; y <= y1; ++y)
            if (!tiles[row + y].known) ++cnt;
    return cnt;
}

bool GcBot_v2::adjCheap(pos_t i) const {
    if (i < 0 || tiles[i].army <= 1) return false;
    const army_t army = tiles[i].army;
    for (pos_t v : nbrs[i]) {
        const Tile& n = tiles[v];
        if (!n.passable || n.owner == id) continue;
        if (!n.known) return true;
        if ((isPlain(n.type) || (isCity(n.type) && n.army <= 15)) &&
            n.army < army - 1)
            return true;
    }
    return false;
}

// --- Board Memory & Distance Fields ---

void GcBot_v2::decayHiddenTile(Tile& t, bool fullTurn, bool globTurn,
                               index_t mistyFoe) const {
    if (t.owner == id) {
        if (mod.mistyVeil && mistyFoe >= 0 &&
            !(t.type == TILE_SWAMP && t.army <= 1)) {
            t.owner = mistyFoe;
            t.seen = int(halfTurn);
            t.army = std::max<army_t>(t.army, 4);
        } else {
            t.owner = -1;
            t.army = 0;
        }
        return;
    }
    if (!validPlayer(t.owner)) return;
    if (!alive[t.owner]) {
        t.owner = -1;
        if (!isCity(t.type)) t.army = 0;
        return;
    }

    const int age = int(halfTurn) - t.seen;
    if (fullTurn && age <= 50) {
        if (isCity(t.type) || t.type == TILE_GENERAL)
            ++t.army;
        else if (t.type == TILE_SWAMP && t.army > 0 && --t.army == 0)
            t.owner = -1;
        if (globTurn && t.type != TILE_DESERT && t.type != TILE_SWAMP &&
            t.owner >= 0)
            ++t.army;
    }
    if (t.type == TILE_GENERAL) {
        if (mod.leapfrog && age > 80) t.owner = -1;
    } else if (isCity(t.type)) {
        if (age > 90) t.owner = -1;
    } else if (age > 44) {
        t.owner = -1;
        t.army = 0;
    }
}

void GcBot_v2::updateMemory(const BoardView& board) {
    const bool fullTurn = (halfTurn >= 3 && (halfTurn & 1));
    const bool globTurn = fullTurn && ((turn - 1) % 25 == 0);
    bool anyUnknown = false;
    index_t mistyFoe = -1;
    if (mod.mistyVeil) {
        for (index_t p = 0; p < P; ++p)
            if (liveEnemy(p)) {
                mistyFoe = p;
                break;
            }
    }
    own.clear();
    foes.clear();

    for (pos_t idx = 0; idx < N; ++idx) {
        const TileView& view = board.tileAt(tx[idx] + 1, ty[idx] + 1);
        Tile& t = tiles[idx];
        const bool oldPass = t.passable;
        const bool oldBlocked = isBlockingCity(t);

        if (view.visible) {
            t.known = true;
            t.seen = int(halfTurn);
            t.type = view.type;
            t.owner = view.occupier;
            t.army = view.army;
            if (view.type == TILE_GENERAL && validPlayer(view.occupier))
                seenGen[view.occupier] = idx;
        } else {
            if (!t.known) {
                t.type = view.type;
                anyUnknown = true;
            }
            decayHiddenTile(t, fullTurn, globTurn, mistyFoe);
        }

        t.passable = !isImpassableTile(t.type) && t.type != TILE_OBSTACLE;
        if (t.passable != oldPass || isBlockingCity(t) != oldBlocked)
            bfsDirty = true;
        if (t.owner == id)
            own.push_back(idx);
        else if (liveEnemy(t.owner))
            foes.push_back(idx);
    }

    hasFog = anyUnknown;
    bool anyFoeGen = false;
    army_t maxFoe = 0;
    for (index_t p = 0; p < P; ++p) {
        const pos_t g = seenGen[p];
        if (g >= 0 && tiles[g].seen == int(halfTurn) &&
            (tiles[g].type != TILE_GENERAL || tiles[g].owner != p))
            seenGen[p] = -1;
        if (hasLiveGen(p)) anyFoeGen = true;
        if (liveEnemy(p)) maxFoe = std::max(maxFoe, pArmy[p]);
    }
    if (!anyFoeGen && hasFog && maxFoe > 0) {
        const double step = (pArmy[id] >= army_t(maxFoe * 0.75)) ? 1.0 : 0.45;
        noGenHT = std::min(1200.0, noGenHT + step);
    } else {
        noGenHT = std::max(0.0, noGenHT - (hasFog ? 10.0 : 40.0));
    }
    const pos_t myGen = seenGen[id];
    if (!genRevealed && myGen >= 0) {
        genRevealed = std::ranges::any_of(foes, [&](pos_t idx) {
            const int dVis =
                mod.mistyVeil ? mdist(idx, myGen) : cheb(idx, myGen);
            return dVis <= 1;
        });
    }
}

void GcBot_v2::computeAdjMax() {
    if (foes.empty() && !hadAdj) return;
    std::ranges::fill(adjMax, 0);
    bool any = false;
    for (pos_t idx : foes) {
        const Tile& t = tiles[idx];
        if (int(halfTurn) - t.seen > 2) continue;
        any = true;
        for (pos_t v : nbrs[idx]) adjMax[v] = std::max(adjMax[v], t.army);
    }
    hadAdj = any;
}

void GcBot_v2::runBfs(std::span<const pos_t> seeds, std::vector<pos_t>& out,
                      bool blockCity) {
    std::ranges::fill(out, kDistInf);
    bfsQueue.clear();
    for (pos_t s : seeds) {
        out[s] = 0;
        bfsQueue.push_back(s);
    }
    for (std::size_t i = 0; i < bfsQueue.size(); ++i) {
        const pos_t u = bfsQueue[i];
        const pos_t nd = out[u] + 1;
        for (pos_t v : nbrs[u]) {
            const Tile& nt = tiles[v];
            if (!nt.passable || out[v] <= nd) continue;
            out[v] = nd;
            if (blockCity && isBlockingCity(nt)) continue;
            bfsQueue.push_back(v);
        }
    }
}

void GcBot_v2::syncGenBfs(pos_t myGen) {
    if (myGen >= 0) {
        if (bfsDirty || myGen != lastBfsGen) {
            runBfs(std::span{&myGen, 1}, dGen, true);
            lastBfsGen = myGen;
            bfsDirty = false;
        }
    } else if (lastBfsGen >= 0 || bfsDirty) {
        std::ranges::fill(dGen, kDistInf);
        lastBfsGen = -1;
        bfsDirty = false;
    }
}

// --- Pathfinding & Dispatch ---

void GcBot_v2::resetSearch() {
    for (Tile& t : tiles) {
        t.dist = kDistInf;
        t.eval = -kInf;
        t.cost = kInf;
        t.parent = -1;
        t.swamps = 0;
    }
    heap.clear();
}

bool GcBot_v2::relax(pos_t v, pos_t u, val_t nc, pos_t nd, val_t ne,
                     pos_t nsw) {
    Tile& nt = tiles[v];
    if (nc > nt.cost || (nc == nt.cost && ne <= nt.eval)) return false;
    nt.cost = nc;
    nt.dist = nd;
    nt.eval = ne;
    nt.parent = u;
    nt.swamps = nsw;
    return true;
}

void GcBot_v2::forwardDijkstra(pos_t st, bool halfSt, bool avoidBack) {
    resetSearch();
    if (st < 0) return;
    const army_t rawA = (tiles[st].owner == id) ? tiles[st].army : 0;
    const army_t stA = halfSt ? ((rawA >> 1) + 1) : rawA;
    const army_t thresh = std::max<army_t>(6, stA / 4);
    const pos_t g = seenGen[id];
    const bool blockG = protectGen(g);
    const bool avoidGenReenter =
        !blockG && mine(g) && int(halfTurn) - lastGenHalfHT <= 6 &&
        (int(halfTurn) - genReenterHT <= 10 || oscCnt >= 2);

    tiles[st].dist = 0;
    tiles[st].cost = 0;
    tiles[st].eval = stA;
    heapPush(0, st);

    const bool canAvoid =
        avoidBack && std::ranges::any_of(nbrs[st], [&](pos_t v) {
            return tiles[v].passable && !isRecentEdge(st, v);
        });

    while (!heap.empty()) {
        const auto [curCost, u] = heapPop();
        const Tile& ct = tiles[u];
        if (curCost > ct.cost) continue;

        for (pos_t v : nbrs[u]) {
            const Tile& nt = tiles[v];
            if (!nt.passable) continue;
            val_t ne = ct.eval - 1;
            val_t step = 12;
            const bool loopEdge =
                canAvoid && u == st && isRecentEdge(st, v) &&
                !(nt.type == TILE_GENERAL && nt.owner >= 0 && nt.owner != id);
            if (loopEdge && oscCnt >= 6) continue;
            if (nt.owner == id) {
                ne += nt.army;
                step = (v == g && avoidGenReenter) ? 120
                                                   : ownStep(nt.army, thresh);
            } else {
                const army_t raw = nt.known ? nt.army : 0;
                ne -= raw;
                step += (nt.type == TILE_SWAMP ? 32 : 0) +
                        (nt.type == TILE_DESERT ? 1 : 0) +
                        std::max<army_t>(0, raw) * (isCity(nt.type) ? 4 : 2);
            }
            if (nt.type == TILE_SWAMP) --ne;
            if (nt.type != TILE_GENERAL && ne >= 8 &&
                adjMax[v] >= ne * 3 / 2 + 4)
                step += 10;
            const val_t nc = curCost + std::max<val_t>(1, step);
            const pos_t nsw = ct.swamps + (nt.type == TILE_SWAMP ? 1 : 0);
            if (relax(v, u, nc, ct.dist + 1, ne, nsw) && ne > 1 &&
                !(v == g && blockG))
                heapPush(nc, v);
        }
    }
}

void GcBot_v2::reverseDijkstra(pos_t dest, army_t maxPass, bool sweepOwn,
                               int maxDist) {
    resetSearch();
    if (dest < 0) return;
    const pos_t g = seenGen[id];
    const bool blockG = protectGen(g);
    Tile& dt = tiles[dest];
    dt.dist = 0;
    dt.cost = 0;
    dt.eval = (dt.owner == id) ? dt.army : -(dt.known ? dt.army : 0);
    if (dt.type == TILE_SWAMP && dt.owner != id) --dt.eval;
    heapPush(0, dest);

    while (!heap.empty()) {
        const auto [curCost, u] = heapPop();
        const Tile& ct = tiles[u];
        if (curCost > ct.cost) continue;

        const val_t pen = (u != dest && ct.owner != id && ct.known)
                              ? std::max<army_t>(0, ct.army) * val_t(6)
                              : 0;
        for (pos_t v : nbrs[u]) {
            const Tile& nt = tiles[v];
            if (!nt.passable) continue;
            val_t ne = ct.eval - 1;
            val_t baseStep = 12;
            if (nt.owner == id) {
                ne += nt.army;
                if (sweepOwn) baseStep = ownStep(nt.army, 6);
            } else {
                ne -= (nt.known ? nt.army : 0);
                if (nt.type == TILE_SWAMP) --ne;
            }
            const val_t swCost =
                (nt.type == TILE_SWAMP && nt.owner != id) ? 32 : 0;
            const val_t nc =
                curCost + std::max<val_t>(1, baseStep + pen + swCost);
            const pos_t nd = ct.dist + 1;
            if (relax(v, u, nc, nd, ne) && int(nd) < maxDist &&
                !(v == g && blockG) &&
                !(nt.owner != id && nt.known && nt.army > maxPass))
                heapPush(nc, v);
        }
    }
}

pos_t GcBot_v2::flushPath(pos_t st, bool rev, bool half) {
    if (rev) std::ranges::reverse(path);
    pos_t cur = st;
    bool first = true;
    for (pos_t nxt : path) {
        pushMove(cur, nxt, first && half);
        first = false;
        cur = nxt;
    }
    return path.front();
}

pos_t GcBot_v2::enqueuePath(pos_t st, pos_t dest,
                            std::span<const pos_t> parents, bool half) {
    path.clear();
    int guard = N;
    for (pos_t c = dest; c != st && guard-- > 0; c = parents[c]) {
        if (c < 0 || c >= N) return st;
        path.push_back(c);
    }
    return (path.empty() || guard < 0) ? st : flushPath(st, true, half);
}

pos_t GcBot_v2::enqueueRevPath(pos_t st, pos_t dest, bool reqMid, bool reqEnd,
                               bool half) {
    path.clear();
    val_t army = half ? (tiles[st].army >> 1) : (tiles[st].army - 1);
    if (army <= 0) return -1;
    bool needFallback = false;
    pos_t cur = st;
    int guard = N;
    while (cur != dest && guard-- > 0) {
        const pos_t nxt = tiles[cur].parent;
        if (nxt < 0 || nxt >= N) {
            needFallback = true;
            break;
        }
        path.push_back(nxt);
        const Tile& nt = tiles[nxt];
        const val_t cost =
            (nt.known ? nt.army : 0) + (nt.type == TILE_SWAMP ? 1 : 0);
        if (nxt != dest) {
            if (nt.owner == id)
                army += nt.army - 1;
            else if ((army -= cost + 1) <= 0 && reqMid) {
                needFallback = true;
                break;
            }
        } else if (reqEnd && nt.owner != id && army - cost <= 0) {
            needFallback = true;
            break;
        }
        cur = nxt;
    }
    if (!needFallback && cur == dest && !path.empty())
        return flushPath(st, false, half);

    forwardDijkstra(st);
    if (tiles[dest].dist >= kMaxDist || (reqEnd && tiles[dest].eval <= 0))
        return -1;
    path.clear();
    guard = N;
    for (pos_t p = dest; p != st && guard-- > 0; p = tiles[p].parent) {
        if (p < 0 || p >= N) return -1;
        path.push_back(p);
    }
    return (path.empty() || guard < 0) ? -1 : flushPath(st, true, half);
}

bool GcBot_v2::shouldHalfGen(pos_t st, pos_t tgt, val_t tgtEval) const {
    const pos_t g = seenGen[id];
    if (g < 0 || st != g || mod.defenseless) return false;
    const army_t genArmy = tiles[st].army;
    if (genKeep > 1) return (genArmy - (genArmy >> 1)) >= genKeep;
    const pos_t distFoe = dFoe[g];
    if (duelNow
            ? (turn < 60 || genArmy < 16 || distFoe > 14)
            : (turn < 34 || genArmy < 12 || (distFoe > 16 && genArmy >= 55)))
        return false;
    if (tiles[tgt].type == TILE_SWAMP) return false;
    if (tiles[tgt].type == TILE_GENERAL && tiles[tgt].owner != id &&
        (duelNow || mdist(st, tgt) <= 9))
        return false;
    return tgtEval - ((genArmy - (genArmy >> 1)) - 1) >= 2;
}

bool GcBot_v2::shouldHalfOsc(const Plan& plan) const {
    if (int(halfTurn) - lastOscHalfHT < 6 || plan.killGen || plan.gather ||
        plan.src != lastTo || plan.step < 0 || tiles[plan.step].owner == id)
        return false;
    const Tile& st = tiles[plan.src];
    if (st.type == TILE_SWAMP || st.army < 8) return false;
    const army_t nearFoe = nearFoeArmy(plan.src);
    if (duelNow) {
        if (oscCnt < 4 || st.army < 80 ||
            (nearFoe >= 2 && st.army < nearFoe * 2) ||
            (nearFoe < 2 && oscCnt < 6))
            return false;
    } else if (oscCnt < 2 || nearFoe < 2) {
        return false;
    }
    return plan.eval - ((st.army - (st.army >> 1)) - 1) >= 2;
}

bool GcBot_v2::tryRevDispatch(pos_t tgt, army_t maxPass,
                              const DispatchOpts& opts) {
    reverseDijkstra(tgt, maxPass, true, opts.maxDist);
    const pos_t g = seenGen[id];
    const val_t base = mine(tgt) ? tiles[tgt].army : 0;
    const val_t need =
        std::max<val_t>(opts.minNet, (base > 0 && opts.minNet >= 0) ? 2 : 1);
    pos_t best = -1;
    val_t bestSc = -kInf;

    for (pos_t idx : own) {
        const Tile& t = tiles[idx];
        const val_t deliv = t.eval - base;
        if (t.army < opts.minArmy || int(t.dist) > opts.maxDist ||
            deliv < need || (opts.exclude >= 0 && t.dist == 0) ||
            (opts.minNet >= 0 && t.dist >= 4 && deliv < t.dist) ||
            idx == opts.exclude || (idx == lastPos && lastFrom == tgt) ||
            (opts.minDist >= 0 && mdist(idx, opts.ref) < opts.minDist))
            continue;
        if (idx == g &&
            (!genOk ||
             (genHalf && deliv - ((t.army - (t.army >> 1)) - 1) < need)))
            continue;
        const val_t sc = deliv * 100 / (t.dist + 3);
        if (sc > bestSc) {
            bestSc = sc;
            best = idx;
        }
    }
    if (best < 0) return false;
    const bool takeHalf =
        (best == g && genHalf) || shouldHalfGen(best, tgt, tiles[best].eval);
    const pos_t step =
        enqueueRevPath(best, tgt, opts.reqMid, opts.reqEnd, takeHalf);
    if (step < 0) return false;
    lastPos = step;
    return true;
}

// --- Defense & Opening ---

bool GcBot_v2::dispatchDefense(pos_t dest, bool intercept, pos_t tDist, pos_t g,
                               army_t selfArmy) {
    if (!intercept && mod.defenseless) return false;
    const pos_t maxD =
        intercept ? (mod.defenseless ? tDist : (tDist + 1)) : (tDist + 2);
    reverseDijkstra(dest, selfArmy, false, maxD);
    pos_t best = -1;
    val_t bestSc = -kInf;
    const army_t genArmy = tiles[g].army;

    for (pos_t idx : own) {
        const Tile& t = tiles[idx];
        if (t.dist == 0 || t.dist >= kMaxDist || t.eval <= 0) continue;
        val_t sc = -kInf;
        if (intercept) {
            const bool halfKill = !mod.defenseless && tDist == 2 &&
                                  genArmy >= 12 &&
                                  (genArmy >> 1) > tiles[dest].army + 3;
            if (t.army <= 1 || t.dist > maxD || (t.dist >= 4 && t.army < 4) ||
                (idx == g && tDist > 1 && !halfKill))
                continue;
            sc = t.eval * 100 / (t.dist + 2) - (idx == g ? 200 : 0);
        } else {
            const army_t need =
                std::max<army_t>(t.dist <= 2 ? 2 : 4, genArmy / 8);
            if (idx == g || t.army < (t.dist <= 2 ? 3 : 5) || t.dist > maxD ||
                t.eval - genArmy < need ||
                (tDist > 2 && t.dist == 1 && idx == lastPos && lastFrom == g))
                continue;
            sc = (t.dist <= tDist ? 1000 : 0) + t.eval - 3 * t.dist;
        }
        if (sc > bestSc) {
            bestSc = sc;
            best = idx;
        }
    }
    if (best < 0) return false;
    const bool takeHalf = intercept && best == g && !mod.defenseless &&
                          genArmy >= 12 &&
                          (genArmy >> 1) >= tiles[dest].army + 2;
    const pos_t step = enqueueRevPath(best, dest, false, false, takeHalf);
    if (step < 0) return false;
    lastPos = step;
    setTarget(intercept ? dest : g);
    return true;
}

bool GcBot_v2::tryDefenselessSnipe(bool hasThreat, pos_t tDist,
                                   army_t selfArmy) {
    if (!mod.defenseless) return false;
    pos_t bestSrc = -1;
    pos_t bestGen = -1;
    pos_t bestDist = kDistInf;
    val_t bestEval = -kInf;
    for (index_t p = 0; p < P; ++p) {
        if (!hasLiveGen(p)) continue;
        const pos_t gp = seenGen[p];
        reverseDijkstra(gp, selfArmy, false, hasThreat ? tDist : kMaxDist - 1);
        const army_t shield = std::max<army_t>(0, tiles[gp].army);
        for (pos_t idx : own) {
            const Tile& t = tiles[idx];
            if (t.army < 2 || t.dist == 0 || t.dist >= kMaxDist ||
                t.eval + shield <= 0 || (hasThreat && t.dist > tDist))
                continue;
            if (t.dist < bestDist ||
                (t.dist == bestDist && t.eval + shield > bestEval)) {
                bestDist = t.dist;
                bestEval = t.eval + shield;
                bestSrc = idx;
                bestGen = gp;
            }
        }
    }
    if (bestSrc < 0) return false;
    reverseDijkstra(bestGen, selfArmy);
    const pos_t step = enqueueRevPath(bestSrc, bestGen, true, false, false);
    if (step < 0) return false;
    lastPos = step;
    setTarget(bestGen);
    return true;
}

bool GcBot_v2::tryDefendOrSnipe(army_t selfArmy, army_t& outKeep) {
    const pos_t g = seenGen[id];
    outKeep = 0;
    pos_t threatPos = -1;
    pos_t threatDist = kDistInf;
    double bestUrg = -1e18;

    if (g >= 0) {
        const army_t genArmy = tiles[g].army;
        const pos_t maxAlert = mod.defenseless ? 6 : 8;
        const bool defHome = (prevTgt == g && !prevGather);
        for (pos_t idx : foes) {
            const Tile& t = tiles[idx];
            const pos_t d = dGen[idx];
            if (d <= 0 || d > maxAlert || t.army < d + 1 ||
                int(halfTurn) - t.seen > 2)
                continue;
            const army_t effA =
                std::max<army_t>(0, t.army - std::max<pos_t>(0, d - 2));
            if (mod.defenseless) {
                if (d > 6 || (d > 2 && t.army < d + 2)) continue;
            } else {
                if (t.army < 6 || (d > 6 && t.army <= genArmy)) continue;
                const army_t keep = army_t(effA / kDefRatio) + 3;
                if (effA >= 6) outKeep = std::max(outKeep, keep);
                const bool urg =
                    (d == 1 && t.army >= genArmy - 1) ||
                    (defHome ? (genArmy < keep)
                             : (effA >= army_t(genArmy * kDefRatio)));
                if (!urg) continue;
            }
            const double urg =
                mod.defenseless ? (1000.0 - d * 100.0 + t.army)
                                : ((t.army * 10.0 - genArmy * 5.0) / (d + 1.0) +
                                   (d <= 2 ? 100.0 : 0.0));
            if (urg > bestUrg) {
                bestUrg = urg;
                threatPos = idx;
                threatDist = d;
            }
        }
    }
    const bool hasThreat = (threatPos >= 0);
    if (tryDefenselessSnipe(hasThreat, threatDist, selfArmy)) return true;
    if (!hasThreat) return false;
    if (mod.slippery && threatDist > 1 && !mod.defenseless)
        return dispatchDefense(g, false, threatDist, g, selfArmy) ||
               dispatchDefense(threatPos, true, threatDist, g, selfArmy);
    return dispatchDefense(threatPos, true, threatDist, g, selfArmy) ||
           dispatchDefense(g, false, threatDist, g, selfArmy);
}

bool GcBot_v2::tryOpening(const RankItem& self, pos_t g) {
    if ((self.land != 1 && !(mod.cityState && self.land == 2)) || g < 0)
        return false;
    int startHT = (N <= 160 || mod.mistyVeil) ? 10 : 22;
    for (index_t p = 0; p < P; ++p)
        if (liveEnemy(p) && seenGen[p] >= 0 && mdist(g, seenGen[p]) <= 22)
            startHT = 10;
    if (int(halfTurn) >= startHT) return false;

    const pos_t cur =
        (self.land == 2 && mine(lastPos) && tiles[lastPos].army > 1) ? lastPos
                                                                     : g;
    pos_t bestCell = -1;
    army_t bestArmy = tiles[cur].army - 1;
    for (pos_t v : nbrs[cur]) {
        const Tile& t = tiles[v];
        if (t.passable && t.owner != id &&
            ((isCity(t.type) && t.army < bestArmy) ||
             (t.known && t.owner == -1 && t.army < 0 && t.army < bestArmy))) {
            bestArmy = t.army;
            bestCell = v;
        }
    }
    if (bestCell >= 0) {
        pushMove(cur, bestCell);
        lastPos = bestCell;
    } else {
        lastPos = cur;
    }
    return true;
}

// --- Evaluation & Target Selection ---

val_t GcBot_v2::scoreFogScout(pos_t idx, const TurnCtx& ctx, double homePen,
                              double ambPen, val_t minBeat) const {
    const Tile& t = tiles[idx];
    const bool unk = !t.known;
    const bool duelScout = ctx.duel && !ctx.hasFoe;
    const double fogOff = duelScout ? 3.5 : 4.0;
    const double dom = ctx.hunt;
    const double srcPen = (ctx.srcArmy >= 30) ? (0.72 + 0.28 * dom) : 1.0;
    const double baseCap =
        !ctx.hasFoe ? (unk ? 65.0 : 48.0)
                    : ((ctx.hasFoeGen ? 22.0 : (ctx.duel ? 34.0 : 28.0)) *
                       (unk ? 1.0 : 0.85) * srcPen);
    const double cap = baseCap + dom * (unk ? 130.0 : 85.0);
    const pos_t distFoe = dFoe[idx];
    const pos_t distGen = dGen[idx];
    const int huntRange = 6 + int(6.0 * dom);
    const double hunt = (!ctx.hasFoeGen && distFoe <= huntRange &&
                         (ctx.myGen < 0 || distGen >= 4))
                            ? (38.0 + 58.0 * dom) * (huntRange + 1 - distFoe) /
                                  double(huntRange + 1)
                            : 0.0;
    const double capTerm = std::min(cap, (3.5 + 2.5 * dom) * ctx.sqSelf);
    const double homeW = 0.5 * (1.0 - 0.85 * dom);
    const double effDist = t.dist * (1.0 - 0.35 * dom) + fogOff;
    const double maxFgBonus =
        std::max(duelScout ? 18.0 : 7.5, 9.0 * (1.5 + 2.5 * dom));
    const double fgUb = capTerm + maxFgBonus - homeW * homePen - ambPen + hunt;
    const val_t ub = val_t(std::max(1.0, fgUb) * 100.0 / effDist);
    if (ub <= minBeat || !(unk || (!mod.mistyVeil && hasAdjObs(idx))))
        return minBeat;

    const int fgCnt = fogCount(idx);
    const double baseBonus =
        duelScout ? (fgCnt * 2.0) : (std::min(5, fgCnt) * 1.5);
    const double fgBonus = (dom > 0.0)
                               ? std::max(baseBonus, fgCnt * (1.5 + 2.5 * dom))
                               : baseBonus;
    const double fg = capTerm + fgBonus - homeW * homePen - ambPen + hunt;
    return val_t(std::max(1.0, fg) * 100.0 / effDist);
}

val_t GcBot_v2::scoreTile(pos_t idx, const TurnCtx& ctx, val_t floorSc) const {
    const Tile& t = tiles[idx];
    const bool isFoe = (t.owner >= 0 && t.owner != id);
    const army_t rawDef = (t.owner == id) ? 0 : (t.known ? t.army : 0);
    const army_t defPos = std::max<army_t>(0, rawDef);
    if (killableGen(t)) return val_t(72000.0 / (t.dist + 1.5));

    const pos_t distGen = dGen[idx];
    double val = ctx.plainVal;
    double cost = defPos * 0.5;
    if (t.type == TILE_GENERAL && isFoe) {
        val = (ctx.selfArmy >= army_t(defPos * 0.85))
                  ? (125.0 + std::min(80.0, pLand[t.owner] * 2.0) +
                     std::max(-45.0, t.eval * 0.45))
                  : -35.0;
        if (!ctx.duel && ctx.focusFoe >= 0 && t.owner == ctx.focusFoe &&
            val > 0.0)
            val += 18.0;
        cost = std::min(defPos * 0.5, 5.0 * sqd(defPos));
    } else if (isCity(t.type)) {
        const double cheap =
            (!isFoe && defPos < 16) ? 65.0 * (16 - defPos) / 16.0 : 0.0;
        const bool firstCity = !ctx.duel && !isFoe && ctx.cities == 0 &&
                               turn >= 36 && distGen <= 8 &&
                               ctx.selfArmy >= army_t(defPos * 1.50);
        val = 52.0 + 10.0 * ctx.strength + cheap + (firstCity ? 22.0 : 0.0) +
              (ctx.largeMap ? 18.0 : 0.0) + (ctx.toGlob > 14 ? 12.0 : 0.0) +
              (isFoe ? 55.0 : 0.0);
        if (t.eval > 0)
            val += 38.0 * std::min<val_t>(4, t.eval) / 4.0;
        else if (ctx.selfArmy >= army_t(defPos * 1.45) && t.eval >= -30)
            val += std::max(-40.0, t.eval * 0.75);
        else
            val += -45.0 + std::max(-90.0, t.eval * 1.5);
        const double cityDamp = std::max(ctx.aggro, ctx.hunt);
        if (!isFoe && defPos >= 16 && cityDamp > 0.0 && val > 0.0)
            val *= (1.0 - 0.55 * cityDamp);
        cost = 85.0 * defPos / (ctx.selfArmy + 20.0) + 2.5 * sqd(defPos);
    } else if (t.type == TILE_SWAMP) {
        val = ctx.swampVal;
        cost = 3.0 * sqd(defPos);
    } else {
        if (t.type == TILE_DESERT) val -= 4.0;
        if (!isFoe && t.type == TILE_PLAIN && ctx.toGlob <= 8 && defPos <= 2)
            val += 35.0 / (ctx.toGlob + 1.0);
    }

    if (isFoe && t.type != TILE_GENERAL) {
        const double combatTerm =
            (t.eval > 0) ? 18.0
                         : (ctx.selfArmy >= army_t(defPos * 1.2)
                                ? (-12.0 - std::min(30.0, -t.eval * 0.65))
                                : -35.0);
        val += 26.0 + (ctx.duel ? 16.0 : 0.0) + combatTerm;
        if (ctx.toGlob <= 8 && !isCity(t.type) && defPos <= 3 && t.eval > 0)
            val += 35.0 / (ctx.toGlob + 1.0);
        if (!ctx.duel && t.owner < P) {
            const army_t opp = pArmy[t.owner];
            if (opp > 0 && opp <= army_t(ctx.selfArmy * 1.15))
                val += 18.0;
            else if (opp > army_t(ctx.selfArmy * 1.7) && distGen > 7)
                val -= 16.0;
            if (ctx.focusFoe >= 0 && t.owner == ctx.focusFoe) val += 14.0;
        }
        if (distGen < 7) val += (7 - distGen) * 9.0;
        if (!ctx.hasFoeGen && ctx.hasFog && t.eval > 0 && !mod.mistyVeil) {
            const bool probeOk = (ctx.duel || ctx.smallFfa) && t.eval >= 16 &&
                                 ctx.selfArmy >= 90;
            const double foeFogW = (probeOk ? 2.0 : 0.0) + 6.0 * ctx.hunt;
            if (foeFogW > 0.0) {
                const int fg = fogCount(idx);
                if (fg > 0) {
                    val += fg * foeFogW;
                } else if (isCity(t.type) && t.known && ctx.hunt > 0.0 &&
                           val > 0.0) {
                    const double citySat =
                        std::clamp(double(ctx.cities - 8) / 6.0, 0.0, 1.0);
                    val *= (1.0 - 0.40 * ctx.hunt * citySat);
                }
            }
        }
        if (ctx.smallFfa && !ctx.genRevealed && !mod.crystalClear &&
            !mod.mistyVeil && !mod.slippery && !mod.fadingSmog &&
            ctx.myGen >= 0 && t.army >= 2) {
            const int cd = cheb(idx, ctx.myGen);
            if (cd <= 3) val += (4 - cd) * 18.0;
        }
        if (!isCity(t.type)) cost = 3.0 * sqd(defPos);
    }

    if (turn < 25) {
        if (t.dist == 1 &&
            (isPlain(t.type) || (isCity(t.type) && t.army <= 15))) {
            int openNb = 0;
            for (pos_t v : nbrs[idx])
                if (tiles[v].passable && tiles[v].owner != id) ++openNb;
            val += 18.0 + 4.0 * openNb;
        }
        if (ctx.myGen >= 0 && ctx.src != ctx.myGen &&
            mdist(idx, ctx.myGen) == 1 && !isCity(t.type))
            val -= 28.0;
    }

    const double ambPen =
        (t.type != TILE_GENERAL && !isCity(t.type) && t.eval >= 8 &&
         distGen > 4 && adjMax[idx] >= t.eval * 3 / 2 + 4)
            ? std::min(38.0, t.eval * 1.2)
            : 0.0;
    const val_t pickup = std::min<val_t>(
        2000, std::max<val_t>(0, t.eval + rawDef + t.dist - ctx.srcArmy));
    const double stackReady =
        (ctx.maxFoeArmy > 0 && ctx.srcArmy >= ctx.maxFoeArmy)
            ? 1.0
            : std::clamp(double(ctx.srcArmy - 200) / 200.0, 0.0, 1.0);
    const double pickW = 3.5 - (ctx.hasFoe ? 1.8 : 2.5) * ctx.hunt * stackReady;
    if (t.swamps > 0) cost += t.swamps * 6.0;
    const double homePen = (turn >= 25 && distGen < kDistInf)
                               ? 5.5 * sqd(distGen) * ctx.invSqMap
                               : 0.0;
    const double homeScale =
        isFoe ? (t.type == TILE_GENERAL ? (1.0 - 0.75 * ctx.aggro)
                                        : (1.0 - 0.60 * ctx.hunt))
              : 1.0;
    const double gross =
        val + pickW * sqd(pickup) - cost - homeScale * homePen - ambPen;
    val_t best = (gross > 0.0) ? val_t(gross * 100.0 / (t.dist + 4.0))
                               : val_t(gross * 10.0 - t.dist * 10.0);

    if (ctx.hasFog && t.eval > 0 && isPlain(t.type))
        best = std::max(best, scoreFogScout(idx, ctx, homePen, ambPen,
                                            std::max(best, floorSc)));
    return best;
}

index_t GcBot_v2::selectFocusFoe(army_t selfArmy, int aliveFoes) const {
    if (duelNow || aliveFoes > 3 || mod.mistyVeil || mod.fadingSmog) return -1;
    std::vector<int> contactCnt(P, 0);
    std::vector<pos_t> minDGen(P, kDistInf);
    for (pos_t idx : foes) {
        const index_t p = tiles[idx].owner;
        if (validPlayer(p) && alive[p]) {
            ++contactCnt[p];
            minDGen[p] = std::min(minDGen[p], dGen[idx]);
        }
    }
    index_t bestP = -1;
    double bestSc = 5.0;
    for (index_t p = 0; p < P; ++p) {
        if (!liveEnemy(p) || contactCnt[p] == 0 || minDGen[p] > 18) continue;
        const bool knownGen = hasLiveGen(p);
        const bool weakGen =
            knownGen && tiles[seenGen[p]].army <= army_t(selfArmy * 0.65);
        double sc = knownGen ? (weakGen ? 60.0 : 35.0) : 0.0;
        const double ratio = double(pArmy[p]) / std::max<army_t>(1, selfArmy);
        if (ratio < 0.90)
            sc += (0.90 - ratio) * 65.0;
        else if (ratio > 1.20)
            sc -= (ratio - 1.20) * 55.0;
        if (foeLoss[p] >= 12) sc += std::min(30.0, foeLoss[p] * 0.6);
        if (pLand[p] >= 10 && pArmy[p] < pLand[p] * 2) sc += 15.0;
        if (minDGen[p] <= 6) sc += (7 - minDGen[p]) * 14.0;
        sc -= minDGen[p] * 2.0;
        if (p == focusFoe) sc += 28.0;
        if (sc > bestSc) {
            bestSc = sc;
            bestP = p;
        }
    }
    return bestP;
}

// --- Turn Planner & Execution ---

GcBot_v2::TurnCtx GcBot_v2::buildTurnCtx(const RankItem& self, pos_t myGen,
                                         int aliveFoes, bool hasFoe,
                                         army_t maxFoeArmy,
                                         int totalLand) const {
    TurnCtx ctx;
    ctx.selfArmy = self.army;
    ctx.maxFoeArmy = maxFoeArmy;
    ctx.duel = duelNow;
    ctx.smallFfa = !duelNow && aliveFoes <= 3;
    ctx.largeMap = (N >= 600);
    ctx.hasFoe = hasFoe;
    for (index_t p = 0; p < P; ++p)
        if (hasLiveGen(p)) {
            ctx.hasFoeGen = true;
            break;
        }
    ctx.hasFog = hasFog;
    ctx.genRevealed = genRevealed;
    ctx.invSqMap = 1.0 / std::sqrt(std::max(1.0, std::sqrt(double(N)) / 20.0));
    ctx.toGlob =
        (turn % 25 == 0) ? ((halfTurn & 1) ? 0 : 25) : (25 - int(turn % 25));
    ctx.strength = std::log(std::min<army_t>(3000, self.army) + 1.0);
    ctx.sqSelf = std::sqrt(double(self.army));
    ctx.plainVal = 52.0 - 4.5 * ctx.strength;
    ctx.swampVal = -320.0 + 32.0 * ctx.strength;
    if (self.army >= 300 && maxFoeArmy > 0) {
        const double sizeF =
            std::clamp(double(self.army - 300) / 500.0, 0.0, 1.0);
        const double lead = double(self.army) / double(maxFoeArmy);
        const double leadMin = ctx.largeMap ? 1.25 : 1.55;
        const double leadF = std::clamp((lead - leadMin) / 0.85, 0.0, 1.0);
        ctx.aggro = leadF * sizeF;
        if (!ctx.hasFoeGen && ctx.hasFog) {
            const double stallReady =
                std::clamp(double(self.army - 300) / 100.0, 0.0, 1.0);
            const double occ =
                double(totalLand) / double(std::max<pos_t>(1, N));
            const double boardSat =
                (self.army >= army_t(maxFoeArmy * 0.75))
                    ? std::clamp((occ - 0.36) / 0.26, 0.0, 1.0)
                    : 0.0;
            const double stallF =
                std::clamp((noGenHT - 500.0) / 600.0, 0.0, 1.0);
            ctx.hunt =
                std::max(ctx.aggro, std::max(boardSat, stallF) * stallReady);
        }
    }
    ctx.myGen = myGen;
    ctx.focusFoe = focusFoe;
    return ctx;
}

GcBot_v2::OwnSummary GcBot_v2::scanOwnTiles(pos_t myGen, army_t selfArmy,
                                            bool hasFoe) {
    OwnSummary summary;
    pos_t bestFrontDist = hasFoe ? kDistInf : -1;
    army_t bestFrontArmy = 0;
    army_t bestWeightedVal = 0;
    army_t bestNonGenVal = 0;
    const army_t minFrontArmy = std::max<army_t>(8, selfArmy / 12);

    for (pos_t idx : own) {
        const Tile& t = tiles[idx];
        if (isCity(t.type)) ++summary.cities;
        if (t.army > summary.bestRaw) summary.bestRaw = t.army;
        if (t.army < 2) continue;

        const army_t w = wArmy(t);
        if (w > bestWeightedVal) {
            bestWeightedVal = w;
            summary.bestWeighted = idx;
        }
        if (idx != myGen && w > bestNonGenVal) {
            bestNonGenVal = w;
            summary.bestNonGen = idx;
        }
        if (t.army >= minFrontArmy && !(hasFoe && idx == myGen)) {
            const pos_t d = hasFoe ? dFoe[idx] : dGen[idx];
            const bool better =
                hasFoe ? (d < bestFrontDist ||
                          (d == bestFrontDist && t.army > bestFrontArmy))
                       : (d < kDistInf &&
                          (d > bestFrontDist ||
                           (d == bestFrontDist && t.army > bestFrontArmy)));
            if (better) {
                bestFrontDist = d;
                bestFrontArmy = t.army;
                summary.front = idx;
            }
        }
    }

    genOk = false;
    genHalf = false;
    if (mine(myGen)) {
        const army_t ga = tiles[myGen].army;
        genHalf = !mod.defenseless && genKeep > 1;
        genOk = mod.defenseless || (genKeep <= 1 && ga >= 2) ||
                (ga >= 4 && (ga - (ga >> 1)) >= genKeep);
    }
    if (hasFoe && summary.front < 0 && genOk && mine(myGen) &&
        tiles[myGen].army >= minFrontArmy)
        summary.front = myGen;
    if (!genOk &&
        (!mine(summary.bestNonGen) || tiles[summary.bestNonGen].army < 2) &&
        mine(myGen) && tiles[myGen].army >= 8) {
        genOk = true;
        genHalf = true;
        summary.bestWeighted = myGen;
    }
    if (!genOk) {
        summary.bestWeighted = summary.bestNonGen;
        if (summary.front == myGen) summary.front = -1;
    }
    return summary;
}

GcBot_v2::SourceSet GcBot_v2::selectSources(pos_t myGen, pos_t bestWeighted,
                                            bool hasFoe) {
    const int pivotLim = 6 + ((int(id) + int(turn >> 3)) & 3);
    if (oscCnt >= pivotLim && lastPos >= 0) {
        stallPos = lastPos;
        stallCD = 8;
        oscCnt = 0;
        recentEdges.fill({-1, -1});
        clearTarget();
        pos_t altFront = -1;
        army_t altW = 0;
        for (pos_t idx : own) {
            const Tile& t = tiles[idx];
            if (t.army < 6 || mdist(idx, stallPos) < 4 ||
                (idx == myGen && !genOk))
                continue;
            const army_t w = wArmy(t);
            if (w > altW) {
                altW = w;
                altFront = idx;
            }
        }
        if (altFront >= 0) lastPos = altFront;
    }

    pos_t primary = lastPos;
    if (!mine(primary) || tiles[primary].army < 2 ||
        (primary == myGen && !genOk) ||
        (!prevGather && tiles[primary].army <= 4 && !adjCheap(primary))) {
        primary = bestWeighted;
        clearTarget();
    }
    if (turn < 25 && genOk && myGen >= 0 && primary != myGen &&
        !adjCheap(primary) && tiles[myGen].army >= 4 && adjCheap(myGen)) {
        primary = myGen;
        clearTarget();
    }

    SourceSet srcs;
    if (!mine(primary) || tiles[primary].army < 2 ||
        (primary == myGen && !genOk))
        return srcs;

    srcs.items[srcs.count++] = primary;
    if (turn >= 25) {
        const army_t pa = tiles[primary].army;
        const army_t minAlt =
            (pa <= 3) ? 5 : (pa < 45 ? 10 : std::max<army_t>(14, pa / 3));
        pos_t alt = -1;
        val_t bestAlt = -1;
        for (pos_t idx : own) {
            const Tile& t = tiles[idx];
            if (idx == primary || t.army < minAlt ||
                (stallCD > 0 && stallPos >= 0 && mdist(idx, stallPos) <= 2) ||
                (idx == myGen && (!genOk || lastFrom == myGen)))
                continue;
            const val_t w =
                (idx == myGen && genHalf) ? (t.army >> 1) : wArmy(t);
            const val_t sc =
                (hasFoe && dFoe[idx] < kDistInf)
                    ? (w * (mdist(idx, primary) >= 4 ? 120 : 100) /
                       (dFoe[idx] + 6))
                    : (w * (10 + std::min(12, mdist(idx, primary))));
            if (sc > bestAlt) {
                bestAlt = sc;
                alt = idx;
            }
        }
        if (alt >= 0) srcs.items[srcs.count++] = alt;
    }
    return srcs;
}

GcBot_v2::Plan GcBot_v2::evaluateSource(pos_t src, bool isPrimary,
                                        const OwnSummary& ownInfo, pos_t myGen,
                                        army_t gatherThresh, TurnCtx& ctx,
                                        bool& anyLand) {
    const bool srcHalf = (src == myGen && genKeep > 1);
    ctx.src = src;
    ctx.srcArmy = srcHalf ? ((tiles[src].army >> 1) + 1) : tiles[src].army;
    forwardDijkstra(src, srcHalf, oscCnt >= 4 && src == lastTo);

    Plan plan;
    plan.src = src;
    val_t safeSc = -kInf;
    val_t bestSwSc = -kInf;
    pos_t bestSwamp = -1;
    bool hasLand = false;
    const bool onSwamp = (tiles[src].type == TILE_SWAMP);
    const bool allowSwamp =
        (ownInfo.cities <= 4 && (turn >= 45 || ctx.srcArmy >= 260)) ||
        ctx.srcArmy >= (onSwamp ? 700 : 950);

    for (pos_t idx = 0; idx < N; ++idx) {
        const Tile& t = tiles[idx];
        if (t.dist >= kMaxDist || t.owner == id || !t.passable) continue;
        if (t.type == TILE_SWAMP && t.owner == -1) {
            if (allowSwamp) {
                const bool adjObs = !mod.mistyVeil && hasAdjObs(idx);
                const val_t minEval = std::max<val_t>(
                    ownInfo.cities <= 4 ? 200 : (onSwamp ? 600 : 800),
                    val_t(t.swamps) * 6 + 120);
                if ((!t.known || adjObs) && t.eval >= minEval) {
                    const val_t swSc = (adjObs ? 2000 : 1000) -
                                       val_t(t.dist) * 20 +
                                       val_t(fogCount(idx)) * 15 +
                                       (isPrimary && idx == prevTgt ? 250 : 0);
                    if (swSc > bestSwSc) {
                        bestSwSc = swSc;
                        bestSwamp = idx;
                    }
                    const bool probeSwamp =
                        (adjObs ||
                         (!t.known && t.swamps <= 2 && dFoe[idx] <= 4)) &&
                        (ctx.srcArmy >= 2000 || ctx.selfArmy >= ctx.maxFoeArmy);
                    if (probeSwamp && ctx.hunt >= 0.45) {
                        const val_t floorSc =
                            std::min(plan.killGen ? kInf : plan.score, safeSc);
                        const val_t sc = scoreFogScout(
                            idx, ctx, 0.0, double(t.swamps) * 3.0, floorSc);
                        if (!plan.killGen && sc > plan.score) {
                            plan.score = sc;
                            plan.tgt = idx;
                        }
                        if (sc > safeSc) {
                            safeSc = sc;
                            plan.safe = idx;
                            plan.safeEval = t.eval;
                        }
                    }
                }
            }
            continue;
        }
        if (t.type != TILE_SWAMP &&
            (t.owner >= 0 || isPlain(t.type) ||
             (isCity(t.type) && (!t.known || t.army < ctx.selfArmy)))) {
            hasLand = true;
            anyLand = true;
        }
        const val_t floorSc =
            std::min(plan.killGen ? kInf : plan.score, safeSc);
        const val_t sc = scoreTile(idx, ctx, floorSc);
        const bool kg = killableGen(t) &&
                        (duelNow || src != myGen || t.dist <= 10 ||
                         t.eval > val_t(t.dist / 2) + (tiles[myGen].army >> 1));
        if ((kg && !plan.killGen) || (kg == plan.killGen && sc > plan.score)) {
            plan.score = sc;
            plan.tgt = idx;
            plan.killGen = kg;
        }
        if (t.eval > 0 && sc > safeSc) {
            safeSc = sc;
            plan.safe = idx;
            plan.safeEval = t.eval;
        }
    }
    if (!hasLand && !plan.killGen && bestSwamp >= 0) {
        plan.score = bestSwSc;
        plan.tgt = bestSwamp;
        plan.safe = bestSwamp;
        plan.safeEval = tiles[bestSwamp].eval;
    }
    if ((turn >= 40 || (isPrimary && prevGather)) && !plan.killGen &&
        (hasLand || bestSwamp < 0)) {
        const bool contGather = (isPrimary && prevGather && mine(prevTgt));
        const army_t soloNeed =
            ctx.hasFoe ? std::max<army_t>(120, ctx.maxFoeArmy * 3 / 4) : 80;
        const bool skipNewGather =
            !contGather && (ctx.hasFoe ? ctx.aggro : ctx.hunt) >= 0.45 &&
            tiles[src].army >= soloNeed;
        const pos_t gDest = contGather ? prevTgt : ownInfo.front;
        if (!skipNewGather && gDest >= 0 && src != gDest &&
            !(gDest == myGen && genKeep > 1 && genOk) &&
            tiles[gDest].dist >= (contGather ? 1 : 2) &&
            tiles[gDest].dist < kMaxDist) {
            const bool dagOk =
                contGather ||
                (ctx.hasFoe ? (dFoe[gDest] + 2 <= dFoe[src])
                            : (turn >= 42 && dGen[src] < kDistInf &&
                               dGen[gDest] >= dGen[src] + 2));
            const bool sizeOk = contGather ||
                                tiles[gDest].army * 2 >= tiles[src].army ||
                                (ctx.hasFoe && dFoe[gDest] <= 2);
            const val_t deliv = tiles[gDest].eval - tiles[gDest].army;
            if (dagOk && sizeOk && deliv >= (contGather ? 2 : gatherThresh)) {
                const val_t effDeliv = std::min<val_t>(deliv, 2000);
                const val_t gSc = val_t((32.0 + 4.2 * sqd(effDeliv)) * 100.0 /
                                        (tiles[gDest].dist + 4.0));
                if (contGather ? (plan.score - gSc < kSwitchPen + 150)
                               : (gSc > plan.score)) {
                    plan.score = gSc;
                    plan.tgt = gDest;
                    plan.gather = true;
                }
            }
        }
    }
    if (isPrimary && !plan.killGen && !plan.gather && !prevGather &&
        prevTgt >= 0 && oscCnt < 4) {
        const Tile& pt = tiles[prevTgt];
        if (pt.owner != id && pt.passable && pt.dist < kMaxDist &&
            (pt.eval > 0 || isCity(pt.type) || pt.type == TILE_GENERAL)) {
            const val_t pSc = scoreTile(prevTgt, ctx);
            if (plan.score - pSc < kSwitchPen) {
                plan.tgt = prevTgt;
                plan.score = pSc;
            }
        }
    }
    if (plan.tgt < 0) return plan;

    plan.dist = tiles[plan.tgt].dist;
    plan.eval = tiles[plan.tgt].eval;
    plan.half =
        srcHalf || (src == myGen && shouldHalfGen(src, plan.tgt, plan.eval));
    for (pos_t step = plan.tgt, guard = N; step != src && guard-- > 0;) {
        const pos_t p = tiles[step].parent;
        if (p == src) {
            plan.step = step;
            break;
        }
        step = p;
    }
    return plan;
}

bool GcBot_v2::tryIslandFallback(pos_t pref, bool anyLand,
                                 const OwnSummary& ownInfo, pos_t myGen,
                                 army_t selfArmy) {
    if (mine(pref) && tiles[pref].type == TILE_SWAMP && tiles[pref].army >= 2) {
        pos_t bestNb = -1;
        army_t bestArmy = -1;
        for (pos_t u : nbrs[pref]) {
            if (tiles[u].passable && tiles[u].owner == id &&
                tiles[u].type != TILE_SWAMP && tiles[u].army > bestArmy) {
                bestArmy = tiles[u].army;
                bestNb = u;
            }
        }
        if (bestNb >= 0) {
            pushMove(pref, bestNb);
            lastPos = bestNb;
            clearTarget();
            return true;
        }
    }
    if (anyLand || ownInfo.cities > 4 || ownInfo.bestRaw >= 220 ||
        selfArmy < 240 || (turn < 45 && selfArmy < 300))
        return false;

    auto goodHub = [&](pos_t p) {
        return mine(p) && tiles[p].type != TILE_SWAMP;
    };
    const pos_t hub =
        goodHub(ownInfo.front)
            ? ownInfo.front
            : (goodHub(ownInfo.bestNonGen) ? ownInfo.bestNonGen
                                           : (mine(myGen) ? myGen : -1));
    if (hub >= 0 &&
        tryRevDispatch(hub, selfArmy,
                       {.minArmy = 4,
                        .exclude = hub,
                        .ref = hub,
                        .minNet = std::max<val_t>(12, selfArmy / 12)})) {
        setTarget(hub, true);
        return true;
    }
    return false;
}

void GcBot_v2::executePlan(const Plan& chosen, const RankItem& self,
                           const TurnCtx& ctx, const OwnSummary& ownInfo,
                           pos_t myGen, pos_t primary, bool anyLand) {
    if (chosen.tgt < 0) {
        if (!tryIslandFallback(primary, anyLand, ownInfo, myGen, self.army)) {
            lastPos = -1;
            clearTarget();
        }
        return;
    }
    if (chosen.gather) {
        setTarget(chosen.tgt, true);
        lastPos = enqueuePath(chosen.src, chosen.tgt, bestParent, chosen.half);
        return;
    }

    const army_t stackGoal = std::min<army_t>(46, self.army / 3);
    const Tile& targetTile = tiles[chosen.tgt];
    const bool urgentCombat =
        chosen.killGen ||
        (chosen.eval > 0 && (isCity(targetTile.type) ||
                             (targetTile.owner >= 0 && targetTile.owner != id &&
                              dGen[chosen.tgt] < 7)));
    if (!duelNow && !mod.defenseless && N >= 225 && turn >= 28 &&
        ctx.toGlob > 4 && ownInfo.bestRaw < stackGoal &&
        tiles[chosen.src].type != TILE_SWAMP && !urgentCombat) {
        const army_t bngArmy =
            (ownInfo.bestNonGen >= 0) ? tiles[ownInfo.bestNonGen].army : 0;
        const pos_t hub =
            (ownInfo.front >= 0 && tiles[ownInfo.front].army * 2 >= bngArmy)
                ? ownInfo.front
                : (bngArmy >= 4 ? ownInfo.bestNonGen : myGen);
        if (mine(hub) &&
            tryRevDispatch(hub, self.army,
                           {.exclude = hub,
                            .ref = hub,
                            .minNet = std::max<val_t>(7, self.army / 15)})) {
            setTarget(hub, true);
            return;
        }
    }

    setTarget(chosen.tgt);
    const bool isDefGen = mod.defenseless && targetTile.type == TILE_GENERAL &&
                          targetTile.owner != id;
    if (chosen.eval > 0 || isDefGen) {
        const int splitDist = 14 - int(3.0 * ctx.hunt);
        if (!targetTile.known && chosen.dist >= splitDist &&
            tiles[chosen.src].type != TILE_SWAMP) {
            const val_t maxSplit = val_t(220.0 - 90.0 * ctx.hunt);
            const val_t minSplit =
                std::clamp<val_t>(tiles[chosen.src].army / 4, 20, maxSplit);
            if (tryRevDispatch(chosen.tgt, self.army,
                               {.ref = chosen.tgt,
                                .reqMid = true,
                                .reqEnd = true,
                                .minNet = minSplit,
                                .maxDist = chosen.dist - 5}))
                return;
        }
        bool takeHalf = chosen.half;
        if (!takeHalf && !isDefGen && shouldHalfOsc(chosen)) {
            takeHalf = true;
            lastOscHalfHT = int(halfTurn);
        }
        lastPos = enqueuePath(chosen.src, chosen.tgt, bestParent, takeHalf);
        return;
    }
    if (tryRevDispatch(chosen.tgt, self.army,
                       {.ref = chosen.tgt, .reqMid = true, .reqEnd = true}))
        return;
    if (mine(chosen.step) && chosen.step != lastFrom &&
        (tiles[chosen.src].army >= 3 || tiles[chosen.step].army >= 2) &&
        chosen.eval >= -16 && !(chosen.src == myGen && chosen.half)) {
        pushMove(chosen.src, chosen.step, chosen.half);
        lastPos = chosen.step;
        return;
    }
    const bool siegeRally =
        (isCity(targetTile.type) &&
         self.army >= army_t(targetTile.army * 1.45)) ||
        (targetTile.type == TILE_GENERAL && targetTile.owner != id &&
         self.army >= army_t(targetTile.army * 1.15));
    if ((chosen.eval >= -24 || siegeRally) &&
        tryRevDispatch(
            chosen.src, self.army,
            {.minArmy = 3,
             .exclude = chosen.src,
             .ref = chosen.tgt,
             .minDist = std::max(0, mdist(chosen.src, chosen.tgt) - 1),
             .reqEnd = true})) {
        setTarget(chosen.src, true);
        return;
    }
    if (chosen.safe >= 0) {
        setTarget(chosen.safe);
        const bool takeHalf =
            (chosen.src == myGen && genKeep > 1) ||
            shouldHalfGen(chosen.src, chosen.safe, chosen.safeEval);
        lastPos = enqueuePath(chosen.src, chosen.safe, bestParent, takeHalf);
        return;
    }
    if (tryIslandFallback(chosen.src, anyLand, ownInfo, myGen, self.army))
        return;
    if (!genOk && mine(myGen) &&
        tryRevDispatch(myGen, self.army,
                       {.exclude = myGen, .ref = myGen, .minNet = -1})) {
        setTarget(myGen, true);
        return;
    }
    lastPos = -1;
}

void GcBot_v2::calcMove(const std::vector<RankItem>& rank) {
    const RankItem& self = *std::ranges::find(rank, id, &RankItem::player);
    const pos_t myGen = seenGen[id];
    if (tryOpening(self, myGen)) return;

    int aliveFoes = 0;
    army_t maxFoeArmy = 0;
    int totalLand = 0;
    for (const RankItem& r : rank) {
        if (!validPlayer(r.player)) continue;
        if (r.alive) totalLand += int(r.land);
        if (r.player != id && r.alive) {
            ++aliveFoes;
            maxFoeArmy = std::max(maxFoeArmy, r.army);
        }
    }
    duelNow = (aliveFoes <= 1);

    syncGenBfs(myGen);
    if (tryDefendOrSnipe(self.army, genKeep)) return;

    const bool hasFoe = !foes.empty();
    if (hasFoe || hadFoe) runBfs(foes, dFoe, false);
    hadFoe = hasFoe;

    if (prevTgt >= 0 && ((lastPos >= 0 && lastPos == prevTgt) ||
                         (!prevGather && tiles[prevTgt].owner == id) ||
                         (prevGather && tiles[prevTgt].owner != id))) {
        clearTarget();
    }

    focusFoe = selectFocusFoe(self.army, aliveFoes);
    TurnCtx ctx =
        buildTurnCtx(self, myGen, aliveFoes, hasFoe, maxFoeArmy, totalLand);
    const OwnSummary ownInfo = scanOwnTiles(myGen, self.army, hasFoe);
    ctx.cities = ownInfo.cities;

    const SourceSet srcs = selectSources(myGen, ownInfo.bestWeighted, hasFoe);
    if (srcs.count == 0) {
        lastPos = -1;
        return;
    }

    const army_t gatherThresh = duelNow ? std::max<army_t>(14, self.army / 8)
                                        : std::max<army_t>(8, self.army / 12);
    Plan chosen;
    bool anyLand = false;
    for (int sIdx = 0; sIdx < srcs.count; ++sIdx) {
        const Plan plan = evaluateSource(srcs.items[sIdx], sIdx == 0, ownInfo,
                                         myGen, gatherThresh, ctx, anyLand);
        if (plan.tgt < 0) continue;
        const val_t pen = plan.gather ? 120 : kSwitchPen;
        if (sIdx == 0 || chosen.tgt < 0 || (plan.killGen && !chosen.killGen) ||
            (plan.killGen == chosen.killGen &&
             plan.score > chosen.score + pen)) {
            chosen = plan;
            for (pos_t k = 0; k < N; ++k) bestParent[k] = tiles[k].parent;
        }
    }

    executePlan(chosen, self, ctx, ownInfo, myGen, srcs.items[0], anyLand);
}

// --- Bot Lifecycle ---

void GcBot_v2::init(index_t playerId, const GameConstantsPack& constants) {
    id = playerId;
    H = constants.mapHeight;
    W = constants.mapWidth;
    N = H * W;
    P = constants.playerCount;
    mod = constants.modifiers;
    halfTurn = turn = 0;
    duelNow = prevGather = genHalf = false;
    genOk = hasFog = hadFoe = hadAdj = bfsDirty = true;
    genRevealed = mod.crystalClear;
    genKeep = 0;
    prevTgt = lastPos = lastFrom = lastTo = stallPos = lastBfsGen = -1;
    recentEdges.fill({-1, -1});
    recentEdgeIdx = 0;
    lastOscHalfHT = -100;
    lastGenHalfHT = -100;
    genReenterHT = -100;
    oscCnt = stallCD = 0;
    noGenHT = 0.0;
    focusFoe = -1;

    seenGen.assign(P, -1);
    alive.assign(P, 1);
    pArmy.assign(P, 0);
    prevPArmy.assign(P, 0);
    foeLoss.assign(P, 0);
    pLand.assign(P, 0);
    tiles.assign(N, Tile{});
    tx.resize(N);
    ty.resize(N);
    nbrs.assign(N, Nbrs{});
    for (pos_t i = 0; i < H; ++i)
        for (pos_t j = 0; j < W; ++j) {
            const pos_t idx = i * W + j;
            tx[idx] = i;
            ty[idx] = j;
            Nbrs& nb = nbrs[idx];
            if (i > 0) nb.items[nb.count++] = idx - W;
            if (j > 0) nb.items[nb.count++] = idx - 1;
            if (i + 1 < H) nb.items[nb.count++] = idx + W;
            if (j + 1 < W) nb.items[nb.count++] = idx + 1;
        }
    dGen.assign(N, kDistInf);
    dFoe.assign(N, kDistInf);
    adjMax.assign(N, 0);
    bestParent.assign(N, -1);
    heap.reserve(std::size_t(N) * 2);
    bfsQueue.reserve(N);
    own.reserve(N);
    foes.reserve(N);
    path.reserve(N);
}

void GcBot_v2::onCapture(turn_t, const GameMessageCapture& cap) {
    if (!validPlayer(cap.captured) || !validPlayer(cap.capturer)) return;
    const pos_t oldGen = seenGen[cap.captured];
    seenGen[cap.captured] = -1;
    alive[cap.captured] = 0;
    if (mod.leapfrog) seenGen[cap.capturer] = oldGen;
    for (Tile& t : tiles) {
        if (t.owner == cap.captured) {
            t.owner = cap.capturer;
            if (t.army > 1) t.army = (t.army + 1) >> 1;
        }
    }
}

void GcBot_v2::updateRankTelemetry(const std::vector<RankItem>& rank) {
    for (const RankItem& r : rank) {
        if (!validPlayer(r.player)) continue;
        alive[r.player] = r.alive ? 1 : 0;
        pArmy[r.player] = r.army;
        pLand[r.player] = r.land;
        if ((halfTurn & 1) && r.player != id) {
            const index_t p = r.player;
            foeLoss[p] = foeLoss[p] * 3 / 4;
            if (prevPArmy[p] > 0 && r.army < prevPArmy[p] - 8)
                foeLoss[p] =
                    std::min(80, foeLoss[p] + int(prevPArmy[p] - r.army));
            prevPArmy[p] = r.army;
        }
    }
}

void GcBot_v2::recordExecutedMove() {
    if (stallCD > 0 && --stallCD == 0) stallPos = -1;
    pos_t mvFrom = -1;
    pos_t mvTo = -1;
    bool mvHalf = false;
    if (!moveQueue.empty() && moveQueue.front().type == MoveType::MOVE_ARMY) {
        mvFrom = toIndex(moveQueue.front().from);
        mvTo = toIndex(moveQueue.front().to);
        mvHalf = moveQueue.front().takeHalf;
    }
    if (mvFrom >= 0 && mvTo >= 0) {
        if (mvFrom != lastTo) recentEdges.fill({-1, -1});
        if (isRecentEdge(mvFrom, mvTo))
            oscCnt = std::min(12, oscCnt + 1);
        else if (oscCnt > 0)
            --oscCnt;
        recentEdges[recentEdgeIdx] = {mvFrom, mvTo};
        recentEdgeIdx = (recentEdgeIdx + 1) & 31;
        lastFrom = mvFrom;
        lastTo = mvTo;
        if (mvHalf && mvFrom == seenGen[id]) lastGenHalfHT = int(halfTurn);
        if (mvTo == seenGen[id] && genKeep <= 1 && !prevGather &&
            int(halfTurn) - lastGenHalfHT <= 6)
            genReenterHT = int(halfTurn);
    } else {
        recentEdges.fill({-1, -1});
        oscCnt = 0;
        lastFrom = -1;
        lastTo = -1;
    }
}

void GcBot_v2::requestMove(const BoardView& board,
                           const std::vector<RankItem>& rank) {
    ++halfTurn;
    turn += (halfTurn & 1);
    updateRankTelemetry(rank);
    updateMemory(board);
    computeAdjMax();
    moveQueue.clear();
    calcMove(rank);
    recordExecutedMove();
}

static BotRegistrar<GcBot_v2> gcBot_v2_reg("GcBot v2");

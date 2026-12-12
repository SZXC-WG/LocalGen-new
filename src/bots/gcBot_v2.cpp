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
#include <tuple>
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

[[nodiscard]] constexpr bool isPlain(tile_type_e type) noexcept {
    return type == TILE_PLAIN || type == TILE_DESERT;
}

[[nodiscard]] constexpr bool isCity(tile_type_e type) noexcept {
    return type == TILE_CITY || type == TILE_CAPTURED_GENERAL;
}

[[nodiscard]] double sqd(val_t v) noexcept {
    return v > 0 ? std::sqrt(double(v)) : 0.0;
}

[[nodiscard]] constexpr val_t ownStep(army_t army, army_t thresh) noexcept {
    if (army >= thresh) return 4;
    return army > 1 ? 9 - 5 * army / thresh : 11;
}

}  // namespace

class GcBot_v2 : public BasicBot {
   private:
    // --- Internal Types ---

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

    // Persistent tile memory plus per-search Dijkstra labels.
    struct Tile {
        army_t army = -1;
        val_t eval = -kInf;
        val_t cost = kInf;
        pos_t parent = -1;
        pos_t dist = kDistInf;
        pos_t swamps = 0;
        int seen = -1000;
        index_t owner = -1;
        tile_type_e type = TILE_PLAIN;
        bool known = false;
        bool passable = true;

        army_t halfPenalty() const noexcept { return army - 1 - army / 2; }
        army_t defense() const noexcept { return known ? army : 0; }
        army_t resistance() const noexcept {
            return defense() + (type == TILE_SWAMP);
        }
    };

    // Tracks the highest-scoring tile with deterministic board-order ties.
    struct Choice {
        pos_t pos = -1;
        val_t score = -kInf;

        void consider(pos_t idx, val_t value) noexcept {
            if (value > score || (value == score && idx < pos))
                *this = {idx, value};
        }
    };

    enum class Goal { Advance, Gather, Capture };

    struct Plan {
        pos_t src = -1;
        Choice target;
        pos_t safe = -1;
        pos_t dist = kDistInf;
        val_t eval = -kInf;
        Goal goal = Goal::Advance;
        bool half = false;

        [[nodiscard]] bool beats(const Plan& other) const noexcept {
            if (target.pos < 0) return false;
            if (other.target.pos < 0) return true;
            const bool capture = goal == Goal::Capture;
            if (capture != (other.goal == Goal::Capture)) return capture;
            const val_t margin = goal == Goal::Gather ? 120 : kSwitchPen;
            return target.score > other.target.score + margin;
        }
    };

    // Per-turn derived state; anyLand accumulates across evaluated sources.
    struct TurnCtx {
        // Match and visibility state.
        army_t selfArmy = 0;
        army_t maxFoeArmy = 0;
        int totalLand = 0;
        int aliveFoes = 0;
        int toGlob = 0;
        bool duel = false;
        bool smallFfa = false;
        bool largeMap = false;
        bool hasFoe = false;
        bool hasFoeGen = false;
        bool hasFog = false;
        bool guardHome = false;
        bool anyLand = false;

        // Continuous scoring parameters.
        double growthBonus = 0.0;
        double strength = 0.0;
        double plainVal = 0.0;
        double swampVal = 0.0;
        double aggro = 0.0;
        double hunt = 0.0;
        double armyFloor = 300.0;

        // Per-source scoring parameters set in evaluateSource.
        pos_t src = -1;
        army_t srcArmy = 0;
        double pickWeight = 0.0;
        double scoutCap = 0.0;
        double borderCap = 0.0;

        // Own-tile scan summary.
        pos_t myGen = -1;
        pos_t front = -1;
        pos_t bestWeighted = -1;
        pos_t bestNonGen = -1;
        army_t bestRaw = 0;
        int cities = 0;
    };

    enum class PathCheck { None, Through, Capture, Reinforce };

    // Reverse-dispatch filters; minNet == 0 allows small, distant transfers.
    struct DispatchOpts {
        pos_t siege = -1;
        val_t minNet = 1;
        int maxDist = kMaxDist - 1;
    };

    // --- Match & Tactical State ---

    pos_t H = 0;
    pos_t W = 0;
    pos_t N = 0;
    index_t P = 0;
    index_t id = 0;
    Modifiers mod{};
    double invSqMap = 1.0;
    turn_t halfTurn = 0;
    turn_t turn = 0;

    // Home defense, target memory, and oscillation tracking.
    index_t focusFoe = -1;
    army_t genKeep = 0;
    bool genOk = true;
    bool genHalf = false;
    bool genRevealed = false;
    bool prevGather = false;
    bool bfsDirty = true;
    bool foeDirty = true;
    pos_t prevTgt = -1;
    pos_t lastPos = -1;
    pos_t lastFrom = -1;
    pos_t lastTo = -1;
    pos_t stallPos = -1;
    pos_t lastBfsGen = -1;
    std::array<std::pair<pos_t, pos_t>, 32> recentEdges{};
    int recentEdgeIdx = 0;
    int oscCnt = 0;
    int stallCD = 0;
    int lastOscHalfHT = -100;
    int lastGenHalfHT = -100;
    int genReenterHT = -100;
    double noGenHT = 0.0;

    // Reusable board, distance, search, and per-player buffers.
    std::vector<Tile> tiles;
    std::vector<Nbrs> nbrs;
    std::vector<pos_t> tx, ty, dGen, dFoe, bfsQueue;
    std::vector<pos_t> own, foes, foeSeeds, reached;
    std::vector<pos_t> path, mainPath, safePath;
    std::vector<pos_t> seenGen, pLand;
    std::vector<army_t> adjMax, pArmy, prevPArmy;
    std::vector<int> foeLoss;
    std::vector<uint64_t> heap;
    std::vector<uint8_t> alive;

    // --- Inline Helpers ---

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
        return genKeep > 1 && mine(g);
    }
    [[nodiscard]] static bool isBlockingCity(const Tile& t) noexcept {
        return t.known && isCity(t.type) && t.owner == -1 && t.army >= 40;
    }
    [[nodiscard]] bool killableGen(const Tile& t) const noexcept {
        if (t.type != TILE_GENERAL || !liveEnemy(t.owner)) return false;
        // Count only enemy growth strictly before the capturing step arrives.
        const int wait = t.dist - 1;
        const int growth =
            (int(halfTurn & 1) + wait) / 2 + (int(halfTurn % 50) + wait) / 50;
        return mod.defenseless || t.eval > growth;
    }
    [[nodiscard]] static val_t captureScore(const Tile& t) noexcept {
        return val_t(72000.0 / (t.dist + 1.5));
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

    // --- Method Declarations ---

    bool hasAdjObs(pos_t i) const;
    int fogCount(pos_t i) const;
    bool adjCheap(pos_t i) const;
    void decayHiddenTile(Tile& t, bool fullTurn, bool globTurn,
                         index_t mistyFoe) const;
    void updateMemory(const BoardView& board, TurnCtx& ctx);
    void runBfs(std::span<const pos_t> seeds, std::vector<pos_t>& out,
                bool blockCity);
    void syncGenBfs(pos_t myGen);

    void beginSearch(pos_t root, val_t army);
    template <bool Forward>
    bool relax(pos_t v, pos_t u, val_t cost, val_t army);
    void forwardDijkstra(pos_t st, bool halfSt, bool avoidBack = false);
    void reverseDijkstra(pos_t dest, int maxDist = kMaxDist - 1,
                         bool sweepOwn = false);
    void tracePath(pos_t src, pos_t dest, std::vector<pos_t>& out) const;
    void commitPath(pos_t src, std::span<const pos_t> route, bool half);
    bool dispatch(pos_t src, pos_t dest, PathCheck check, bool half = false);
    bool shouldHalfOsc(const Plan& plan, bool duel) const;
    bool tryRevDispatch(pos_t tgt, const DispatchOpts& opts);

    bool dispatchDefense(pos_t dest, bool intercept, pos_t tDist);
    bool tryDefenselessSnipe(pos_t limit);
    bool tryDefendOrSnipe();
    bool tryOpening(pos_t g);

    val_t scoreFogScout(pos_t idx, const TurnCtx& ctx, double homePen,
                        double ambPen, val_t minBeat) const;
    val_t scoreTile(pos_t idx, const TurnCtx& ctx, val_t floorSc = -kInf) const;
    index_t selectFocusFoe(const TurnCtx& ctx) const;

    void prepareScores(TurnCtx& ctx) const;
    void scanOwnTiles(TurnCtx& ctx);
    pos_t primarySource(const TurnCtx& ctx);
    pos_t secondarySource(pos_t primary, const TurnCtx& ctx) const;
    bool considerGather(Plan& plan, bool continuing, const TurnCtx& ctx) const;
    Plan evaluateSource(pos_t src, bool isPrimary, TurnCtx& ctx);
    bool tryIslandFallback(pos_t pref, const TurnCtx& ctx);
    void executePlan(const Plan& chosen, const TurnCtx& ctx, pos_t primary);
    void calcMove(TurnCtx& ctx);
    void updateRanks(const std::vector<RankItem>& rank, TurnCtx& ctx);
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
    // Lost own tiles vanish from view; treat them as hostile in Misty Veil.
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

    // Mirror engine full-turn and global-turn growth until memory goes stale.
    const int age = int(halfTurn) - t.seen;
    if (fullTurn && age <= 50) {
        if (isCity(t.type) || t.type == TILE_GENERAL)
            ++t.army;
        else if (t.type == TILE_SWAMP && t.army > 0 && --t.army == 0)
            t.owner = -1;
        if (globTurn && t.type != TILE_DESERT && t.owner >= 0) ++t.army;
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

void GcBot_v2::updateMemory(const BoardView& board, TurnCtx& ctx) {
    // The view already includes growth from the just-completed half-turn.
    const bool fullTurn = (halfTurn & 1) == 0;
    const bool globTurn = halfTurn % 50 == 0;
    index_t mistyFoe = -1;
    if (mod.mistyVeil) {
        for (index_t p = 0; p < P && mistyFoe < 0; ++p)
            if (liveEnemy(p)) mistyFoe = p;
    }

    own.clear();
    foes.clear();
    std::ranges::fill(adjMax, 0);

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
                ctx.hasFog = true;
            }
            decayHiddenTile(t, fullTurn, globTurn, mistyFoe);
        }

        t.passable = !isImpassableTile(t.type) && t.type != TILE_OBSTACLE;
        if (t.passable != oldPass) bfsDirty = foeDirty = true;
        if (isBlockingCity(t) != oldBlocked) bfsDirty = true;

        if (t.owner == id) {
            own.push_back(idx);
        } else if (liveEnemy(t.owner)) {
            foes.push_back(idx);
            if (int(halfTurn) - t.seen <= 2)
                for (pos_t v : nbrs[idx])
                    adjMax[v] = std::max(adjMax[v], t.army);
        }
    }

    // Refresh known generals and accumulate the unseen-general stall timer.
    ctx.hasFoe = !foes.empty();
    for (index_t p = 0; p < P; ++p) {
        const pos_t g = seenGen[p];
        if (g >= 0 && tiles[g].seen == int(halfTurn) &&
            (tiles[g].type != TILE_GENERAL || tiles[g].owner != p))
            seenGen[p] = -1;
        if (hasLiveGen(p)) ctx.hasFoeGen = true;
    }
    if (!ctx.hasFoeGen && ctx.hasFog && ctx.maxFoeArmy > 0) {
        const double step =
            ctx.selfArmy >= army_t(ctx.maxFoeArmy * 0.75) ? 1.0 : 0.45;
        noGenHT = std::min(1200.0, noGenHT + step);
    } else {
        noGenHT = std::max(0.0, noGenHT - (ctx.hasFog ? 10.0 : 40.0));
    }

    ctx.myGen = seenGen[id];
    if (!genRevealed && ctx.myGen >= 0) {
        genRevealed = std::ranges::any_of(foes, [&](pos_t idx) {
            const int dVis =
                mod.mistyVeil ? mdist(idx, ctx.myGen) : cheb(idx, ctx.myGen);
            return dVis <= 1;
        });
    }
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
    if (!bfsDirty && myGen == lastBfsGen) return;
    if (myGen >= 0)
        runBfs(std::span{&myGen, 1}, dGen, true);
    else
        std::ranges::fill(dGen, kDistInf);
    lastBfsGen = myGen;
    bfsDirty = false;
}

// --- Pathfinding & Dispatch ---

void GcBot_v2::beginSearch(pos_t root, val_t army) {
    // Reset only cells touched by the previous search.
    for (pos_t idx : reached) {
        Tile& t = tiles[idx];
        t.dist = kDistInf;
        t.eval = -kInf;
        t.cost = kInf;
        t.parent = -1;
    }
    reached.clear();
    reached.push_back(root);
    Tile& t = tiles[root];
    t.dist = t.swamps = 0;
    t.cost = 0;
    t.eval = army;
    heap.clear();
    heapPush(0, root);
}

template <bool Forward>
bool GcBot_v2::relax(pos_t v, pos_t u, val_t cost, val_t army) {
    Tile& t = tiles[v];
    // In forward search, prefer paths that can continue (army >= 2) over dead
    // ends (army <= 1) so a cheap stalling route cannot mask a live route.
    const auto key = [](val_t c, val_t a) {
        const int reach = Forward ? int(std::clamp<val_t>(a, 0, 2)) : 0;
        return std::tuple{reach, -c, a};
    };
    if (key(cost, army) <= key(t.cost, t.eval)) return false;
    if (t.cost == kInf) reached.push_back(v);
    t.cost = cost;
    t.dist = tiles[u].dist + 1;
    t.eval = army;
    t.parent = u;
    if constexpr (Forward) t.swamps = tiles[u].swamps + (t.type == TILE_SWAMP);
    return true;
}

void GcBot_v2::forwardDijkstra(pos_t st, bool halfSt, bool avoidBack) {
    const army_t stA = halfSt ? tiles[st].army / 2 + 1 : tiles[st].army;
    const army_t thresh = std::max<army_t>(6, stA / 4);
    const pos_t g = seenGen[id];
    const bool blockG = protectGen(g);
    const bool avoidGenReenter =
        !blockG && mine(g) && int(halfTurn) - lastGenHalfHT <= 6 &&
        (int(halfTurn) - genReenterHT <= 10 || oscCnt >= 2);

    beginSearch(st, stA);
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
            if (!nt.passable || (nt.eval > 1 && nt.cost <= curCost)) continue;
            // Avoid burning over half the stack on a garrisoned neutral plain.
            if (nt.owner < 0 && isPlain(nt.type) && nt.army > 0 &&
                nt.army * 2 > ct.eval)
                continue;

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
                const army_t raw = nt.defense();
                ne -= raw;
                step += (nt.type == TILE_SWAMP ? 32 : 0) +
                        (nt.type == TILE_DESERT ? 1 : 0) +
                        std::max<army_t>(0, raw) * (isCity(nt.type) ? 4 : 2);
            }
            if (nt.type == TILE_SWAMP) --ne;
            if (nt.type != TILE_GENERAL && ne >= 8 &&
                adjMax[v] >= ne * 3 / 2 + 4)
                step += 10;

            const val_t nc = curCost + step;
            if (relax<true>(v, u, nc, ne) && ne > 1 && !(v == g && blockG))
                heapPush(nc, v);
        }
    }
}

void GcBot_v2::reverseDijkstra(pos_t dest, int maxDist, bool sweepOwn) {
    const pos_t g = seenGen[id];
    const bool blockG = protectGen(g);
    const Tile& dt = tiles[dest];
    beginSearch(dest, dt.owner == id ? dt.army : -dt.resistance());

    while (!heap.empty()) {
        const auto [curCost, u] = heapPop();
        const Tile& ct = tiles[u];
        if (curCost > ct.cost) continue;

        const val_t pen = u != dest && ct.owner != id
                              ? 6 * std::max<army_t>(0, ct.defense())
                              : 0;
        for (pos_t v : nbrs[u]) {
            const Tile& nt = tiles[v];
            if (!nt.passable || nt.cost <= curCost) continue;
            const bool friendly = nt.owner == id;
            const val_t ne =
                ct.eval - 1 + (friendly ? nt.army : -nt.resistance());
            const val_t step = friendly && sweepOwn ? ownStep(nt.army, 6) : 12;
            const val_t nc = curCost + step + pen +
                             (!friendly && nt.type == TILE_SWAMP ? 32 : 0);
            if (relax<false>(v, u, nc, ne) && nt.dist < maxDist &&
                !(v == g && blockG) &&
                (friendly || !nt.known || nt.army <= pArmy[id]))
                heapPush(nc, v);
        }
    }
}

void GcBot_v2::tracePath(pos_t src, pos_t dest, std::vector<pos_t>& out) const {
    // Bound parent walks by N in case saturated heap costs introduce a cycle.
    out.clear();
    for (pos_t v = dest; v != src; v = tiles[v].parent) {
        if (v < 0 || out.size() >= tiles.size()) {
            out.clear();
            return;
        }
        out.push_back(v);
    }
    std::ranges::reverse(out);
}

void GcBot_v2::commitPath(pos_t src, std::span<const pos_t> route, bool half) {
    lastPos = route.empty() ? src : route.front();
    for (pos_t next : route) {
        pushMove(src, next, half);
        src = next;
        half = false;
    }
}

bool GcBot_v2::dispatch(pos_t src, pos_t dest, PathCheck check, bool half) {
    if (src < 0 || src == dest) return false;
    path.clear();
    val_t army = half ? tiles[src].army / 2 : tiles[src].army - 1;
    pos_t v = src;
    while (v != dest && path.size() < tiles.size()) {
        const pos_t next = tiles[v].parent;
        if (next < 0) break;
        if (check == PathCheck::Capture ||
            (check == PathCheck::Through && next != dest)) {
            const Tile& t = tiles[next];
            if (t.owner == id)
                army += t.army - 1;
            else if ((army -= t.resistance() + (next != dest)) <= 0)
                break;
        }
        path.push_back(next);
        v = next;
    }
    if (v != dest) {
        // Reverse sums can cross a bottleneck; verify via forward search.
        forwardDijkstra(src, half);
        const bool needEnd =
            check == PathCheck::Capture || check == PathCheck::Reinforce;
        if (tiles[dest].dist >= kMaxDist || (needEnd && tiles[dest].eval <= 0))
            return false;
        tracePath(src, dest, path);
        if (path.empty()) return false;
    }
    commitPath(src, path, half);
    return true;
}

bool GcBot_v2::shouldHalfOsc(const Plan& plan, bool duel) const {
    if (int(halfTurn) - lastOscHalfHT < 6 || plan.src != lastTo ||
        mainPath.empty() || mine(mainPath.front()))
        return false;
    const Tile& st = tiles[plan.src];
    if (st.type == TILE_SWAMP || st.army < 8) return false;
    const army_t nearFoe = nearFoeArmy(plan.src);
    if (duel) {
        if (oscCnt < 4 || st.army < 80 ||
            (nearFoe >= 2 && st.army < nearFoe * 2) ||
            (nearFoe < 2 && oscCnt < 6))
            return false;
    } else if (oscCnt < 2 || nearFoe < 2) {
        return false;
    }
    return plan.eval - st.halfPenalty() >= 2;
}

bool GcBot_v2::tryRevDispatch(pos_t tgt, const DispatchOpts& opts) {
    reverseDijkstra(tgt, opts.maxDist, true);
    const pos_t g = seenGen[id];
    const bool gather = mine(tgt);
    const val_t base = gather ? tiles[tgt].army : 0;
    const val_t need = std::max<val_t>(1, opts.minNet);
    const army_t minArmy = opts.siege >= 0 ? 3 : 2;
    const int minDist = opts.siege >= 0 ? mdist(tgt, opts.siege) - 1 : 0;
    Choice best;

    for (pos_t idx : own) {
        const Tile& t = tiles[idx];
        const val_t deliv = t.eval - base;
        if (t.army < minArmy || t.dist > opts.maxDist || deliv < need ||
            (opts.minNet > 0 && t.dist >= 4 && deliv < t.dist) ||
            (idx == lastPos && lastFrom == tgt) ||
            (minDist > 0 && mdist(idx, opts.siege) < minDist))
            continue;
        if (idx == g && (!genOk || (genHalf && deliv - t.halfPenalty() < need)))
            continue;
        best.consider(idx, deliv * 100 / (t.dist + 3));
    }

    PathCheck check = gather ? PathCheck::None : PathCheck::Capture;
    if (opts.siege >= 0) check = PathCheck::Reinforce;
    if (!dispatch(best.pos, tgt, check, best.pos == g && genHalf)) return false;
    setTarget(tgt, gather);
    return true;
}

// --- Defense & Opening ---

bool GcBot_v2::dispatchDefense(pos_t dest, bool intercept, pos_t tDist) {
    const pos_t g = seenGen[id];
    const pos_t maxD = (intercept || tDist == 1) ? tDist : tDist + 1;
    reverseDijkstra(dest, maxD);
    Choice best;
    const army_t genArmy = tiles[g].army;

    for (pos_t idx : own) {
        const Tile& t = tiles[idx];
        if (t.dist == 0 || t.dist > maxD || t.eval <= 0) continue;
        val_t sc = -kInf;
        if (intercept) {
            // Reserve the general for adjacent threats only.
            if (t.army <= 1 || (t.dist >= 4 && t.army < 4) ||
                (idx == g && tDist > 1))
                continue;
            sc = t.eval * 100 / (t.dist + 2) - (idx == g ? 200 : 0);
        } else {
            const army_t minSend = tDist == 1 ? 1 : (t.dist <= 2 ? 2 : 4);
            const army_t need =
                tDist == 1 ? 1 : std::max<army_t>(minSend, genArmy / 8);
            if (t.army <= minSend || t.eval - genArmy < need ||
                (tDist > 2 && t.dist == 1 && idx == lastPos && lastFrom == g))
                continue;
            sc = (t.dist <= tDist ? 1000 : 0) + t.eval - 3 * t.dist;
        }
        best.consider(idx, sc);
    }

    if (!dispatch(best.pos, dest, PathCheck::None)) return false;
    setTarget(dest);
    return true;
}

bool GcBot_v2::tryDefenselessSnipe(pos_t limit) {
    pos_t bestSrc = -1;
    pos_t bestGen = -1;
    pos_t bestDist = kDistInf;
    val_t bestEval = -kInf;
    for (index_t p = 0; p < P; ++p) {
        if (!hasLiveGen(p)) continue;
        const pos_t gp = seenGen[p];
        reverseDijkstra(gp, limit);
        const army_t shield = std::max<army_t>(0, tiles[gp].army);
        for (pos_t idx : own) {
            const Tile& t = tiles[idx];
            if (t.army < 2 || t.dist > limit || t.eval + shield <= 0) continue;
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
    reverseDijkstra(bestGen);
    if (!dispatch(bestSrc, bestGen, PathCheck::Through)) return false;
    setTarget(bestGen);
    return true;
}

bool GcBot_v2::tryDefendOrSnipe() {
    const pos_t g = seenGen[id];
    genKeep = 0;
    pos_t threatPos = -1;
    pos_t threatDist = kMaxDist - 1;
    double bestUrg = -1e18;

    // Identify the most urgent nearby enemy and update the home reserve floor.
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
            if (mod.defenseless) {
                if (d > 2 && t.army < d + 2) continue;
            } else {
                const bool lethal = t.army > genArmy + d;
                if ((t.army < 6 && !lethal) || (d > 6 && t.army <= genArmy))
                    continue;
                const army_t power = t.army - std::max(0, d - 2);
                const army_t keep = army_t(power / kDefRatio) + 3;
                if (power >= 6 || lethal) genKeep = std::max(genKeep, keep);
                if (defHome ? genArmy >= keep
                            : power < army_t(genArmy * kDefRatio))
                    continue;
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

    if (mod.defenseless) {
        if (tryDefenselessSnipe(threatDist)) return true;
        return threatPos >= 0 && dispatchDefense(threatPos, true, threatDist);
    }
    if (threatPos < 0) return false;

    // Prefer reinforcing home when a chase would miss or expose home.
    const bool reinforce = (mod.slippery && threatDist > 1) ||
                           (threatDist <= 3 && tiles[threatPos].army >=
                                                   tiles[g].army + threatDist);
    const auto defend = [&](bool atHome) {
        return dispatchDefense(atHome ? g : threatPos, !atHome, threatDist);
    };
    return defend(reinforce) || defend(!reinforce);
}

bool GcBot_v2::tryOpening(pos_t g) {
    // Bank initial growth before expanding, grabbing adjacent free/bonus tiles.
    const pos_t land = pLand[id];
    if (halfTurn >= 22 || g < 0 || (land != 1 && !(mod.cityState && land == 2)))
        return false;
    if (mod.defenseless && !foes.empty()) return false;
    if (halfTurn >= 10) {
        if (N <= 160 || mod.mistyVeil || land > 1) return false;
        for (index_t p = 0; p < P; ++p)
            if (liveEnemy(p) && seenGen[p] >= 0 && mdist(g, seenGen[p]) <= 22)
                return false;
    }

    const pos_t cur =
        land == 2 && mine(lastPos) && tiles[lastPos].army > 1 ? lastPos : g;
    if (tiles[cur].army <= 1) return true;
    pos_t best = -1;
    army_t limit = tiles[cur].army - 1;
    for (pos_t v : nbrs[cur]) {
        const Tile& t = tiles[v];
        if (!t.passable || t.owner == id || t.army >= limit) continue;
        if (isCity(t.type) || (t.known && t.owner == -1 && t.army < 0)) {
            best = v;
            limit = t.army;
        }
    }
    lastPos = best >= 0 ? best : cur;
    if (best >= 0) pushMove(cur, best);
    return true;
}

// --- Evaluation & Target Selection ---

val_t GcBot_v2::scoreFogScout(pos_t idx, const TurnCtx& ctx, double homePen,
                              double ambPen, val_t minBeat) const {
    const Tile& t = tiles[idx];
    const bool unk = !t.known;
    if (!unk && (mod.mistyVeil || !hasAdjObs(idx))) return -kInf;

    const bool duelScout = ctx.duel && !ctx.hasFoe;
    const double fogOff = duelScout ? 3.5 : 4.0;
    const double dom = ctx.hunt;
    const double capTerm = unk ? ctx.scoutCap : ctx.borderCap;
    const pos_t distFoe = dFoe[idx];
    const int huntRange = 6 + int(6.0 * dom);
    const double hunt =
        (!ctx.hasFoeGen && distFoe <= huntRange && dGen[idx] >= 4)
            ? (38.0 + 58.0 * dom) * (huntRange + 1 - distFoe) /
                  double(huntRange + 1)
            : 0.0;
    const double homeW = 0.5 * (1.0 - 0.85 * dom);
    const double effDist = t.dist * (1.0 - 0.35 * dom) + fogOff;

    const auto score = [&](int count) {
        const double base = duelScout ? count * 2.0 : std::min(5, count) * 1.5;
        const double bonus =
            dom > 0.0 ? std::max(base, count * (1.5 + 2.5 * dom)) : base;
        const double value = capTerm + bonus - homeW * homePen - ambPen + hunt;
        return val_t(std::max(1.0, value) * 100.0 / effDist);
    };

    // Prune using the max fog reveal (9 cells, or 1 in Misty Veil).
    if (score(mod.mistyVeil ? 1 : 9) < minBeat) return -kInf;
    return score(fogCount(idx));
}

val_t GcBot_v2::scoreTile(pos_t idx, const TurnCtx& ctx, val_t floorSc) const {
    const Tile& t = tiles[idx];
    if (killableGen(t)) return captureScore(t);

    const bool isFoe = t.owner >= 0;
    const army_t rawDef = t.defense();
    const army_t defPos = std::max<army_t>(0, rawDef);
    const pos_t distGen = dGen[idx];

    // Base value and capture cost by terrain type.
    double val = ctx.plainVal;
    double cost = defPos * 0.5;
    if (t.type == TILE_GENERAL && isFoe) {
        val = (ctx.selfArmy >= army_t(defPos * 0.85))
                  ? (125.0 + std::min(80.0, pLand[t.owner] * 2.0) +
                     std::max(-45.0, t.eval * 0.45))
                  : -35.0;
        if (t.owner == focusFoe && val > 0.0) val += 18.0;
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
            val += 9.5 * std::min<val_t>(4, t.eval);
        else if (ctx.selfArmy >= army_t(defPos * 1.45) && t.eval >= -30)
            val += t.eval * 0.75;
        else
            val += -45.0 + std::max(-90.0, t.eval * 1.5);
        const double cityDamp = std::max(ctx.aggro, ctx.hunt);
        if (!isFoe && defPos >= 16 && val > 0.0) val *= (1.0 - 0.55 * cityDamp);
        cost = 85.0 * defPos / (ctx.selfArmy + 20.0) + 2.5 * sqd(defPos);
    } else if (t.type == TILE_SWAMP) {
        val = ctx.swampVal;
        cost = 3.0 * sqd(defPos);
    } else {
        if (t.type == TILE_DESERT) val -= 4.0;
        if (!isFoe && t.type == TILE_PLAIN && defPos <= 2)
            val += ctx.growthBonus;
    }

    // Enemy territory raid, fog-trail pursuit, and home-perimeter defense.
    if (isFoe && t.type != TILE_GENERAL) {
        const bool raid = t.eval > 0 && ctx.srcArmy >= 7 && !mod.mistyVeil;
        if (raid) val += 75.0;
        const double combatTerm =
            (t.eval > 0) ? 18.0
                         : (ctx.selfArmy >= army_t(defPos * 1.2)
                                ? (-12.0 - std::min(30.0, -t.eval * 0.65))
                                : -35.0);
        val += 26.0 + (ctx.duel ? 16.0 : 0.0) + combatTerm;
        if (!isCity(t.type) && defPos <= 3 && t.eval > 0)
            val += ctx.growthBonus;
        if (!ctx.duel && validPlayer(t.owner)) {
            const army_t opp = pArmy[t.owner];
            if (opp > 0 && opp <= army_t(ctx.selfArmy * 1.15))
                val += 18.0;
            else if (opp > army_t(ctx.selfArmy * 1.7) && distGen > 7)
                val -= 16.0;
            if (t.owner == focusFoe) val += 14.0;
        }
        if (distGen < 4) val += (4 - distGen) * 10.0;
        if (raid && ctx.hasFog && !hasLiveGen(t.owner)) {
            const int fg = fogCount(idx);
            if (fg > 0) {
                val += (18.0 + 6.0 * ctx.hunt) * fg;
            } else if (isCity(t.type) && t.known && ctx.hunt > 0.0 &&
                       val > 0.0) {
                const double citySat =
                    std::clamp(double(ctx.cities - 8) / 6.0, 0.0, 1.0);
                val *= (1.0 - 0.40 * ctx.hunt * citySat);
            }
        }
        if (ctx.guardHome && t.army >= 2) {
            const int cd = cheb(idx, ctx.myGen);
            if (cd <= 3) val += (4 - cd) * 18.0;
        }
        if (!isCity(t.type)) cost = 3.0 * sqd(defPos);
    }

    // Opening expansion: prefer open frontiers and avoid boxing in home.
    if (turn < 25) {
        if (t.eval > 0 && t.dist == 1 &&
            (isPlain(t.type) || (isCity(t.type) && t.army <= 15))) {
            int openNb = 0;
            for (pos_t v : nbrs[idx])
                if (tiles[v].passable && tiles[v].owner != id) ++openNb;
            val += 18.0 + 4.0 * openNb;
            if (t.eval > 1 && openNb <= 1) val -= 24.0;
            if (isPlain(t.type)) val += 3.0 * fogCount(idx);
        }
        if (ctx.myGen >= 0 && ctx.src != ctx.myGen &&
            mdist(idx, ctx.myGen) == 1 && !isCity(t.type))
            val -= 28.0;
    }

    // Route modifiers: ambush risk, pickup synergy, swamps, and home distance.
    const double ambPen =
        (t.type != TILE_GENERAL && !isCity(t.type) && t.eval >= 8 &&
         distGen > 4 && adjMax[idx] >= t.eval * 3 / 2 + 4)
            ? std::min(38.0, t.eval * 1.2)
            : 0.0;
    const val_t pickup =
        std::clamp<val_t>(t.eval + rawDef + t.dist - ctx.srcArmy, 0, 2000);
    cost += t.swamps * 6.0;
    if (rawDef < 0) val += 12.0 * sqd(-rawDef);
    const double homePen = (turn >= 25 && distGen < kDistInf)
                               ? 5.5 * sqd(distGen) * invSqMap
                               : 0.0;
    const double homeScale =
        isFoe ? (t.type == TILE_GENERAL ? (1.0 - 0.75 * ctx.aggro)
                                        : (1.0 - 0.60 * ctx.hunt))
              : 1.0;
    const double gross = val + ctx.pickWeight * sqd(pickup) - cost -
                         homeScale * homePen - ambPen;
    val_t best = (gross > 0.0) ? val_t(gross * 100.0 / (t.dist + 4.0))
                               : val_t(gross * 10.0 - t.dist * 10.0);

    if (ctx.hasFog && t.eval > 0 && isPlain(t.type))
        best = std::max(best, scoreFogScout(idx, ctx, homePen, ambPen,
                                            std::max(best, floorSc)));
    return best;
}

index_t GcBot_v2::selectFocusFoe(const TurnCtx& ctx) const {
    if (!ctx.smallFfa || !ctx.hasFoe || mod.mistyVeil || mod.fadingSmog)
        return -1;
    const army_t selfArmy = ctx.selfArmy;
    std::vector<pos_t> minDGen(P, kDistInf);
    for (pos_t idx : foes) {
        const index_t p = tiles[idx].owner;
        minDGen[p] = std::min(minDGen[p], dGen[idx]);
    }
    index_t bestP = -1;
    double bestSc = 5.0;
    for (index_t p = 0; p < P; ++p) {
        if (minDGen[p] > 18) continue;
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

void GcBot_v2::prepareScores(TurnCtx& ctx) const {
    ctx.largeMap = N >= 600;
    ctx.guardHome = ctx.smallFfa && ctx.myGen >= 0 && !genRevealed &&
                    !mod.mistyVeil && !mod.slippery && !mod.fadingSmog;
    ctx.toGlob = int(50 - halfTurn % 50) / 2;
    if (ctx.toGlob <= 8) ctx.growthBonus = 35.0 / (ctx.toGlob + 1.0);
    ctx.strength = std::log(std::min<army_t>(3000, ctx.selfArmy) + 1.0);
    ctx.plainVal = 52.0 - 4.5 * ctx.strength;
    ctx.swampVal = -320.0 + 32.0 * ctx.strength;

    // Scale aggression and fog-hunting thresholds by per-player board area.
    const army_t maxFoeArmy = ctx.maxFoeArmy;
    const double perPlayer = double(N) / double(ctx.aliveFoes + 1);
    const double armyFloor = std::clamp(perPlayer * 2.0, 70.0, 300.0);
    ctx.armyFloor = armyFloor;
    if (double(ctx.selfArmy) < armyFloor || maxFoeArmy <= 0) return;

    const double sizeF = std::clamp(
        (double(ctx.selfArmy) - armyFloor) / (armyFloor * 5.0 / 3.0), 0.0, 1.0);
    const double lead = double(ctx.selfArmy) / double(maxFoeArmy);
    const double leadMin = ctx.largeMap ? 1.25 : 1.55;
    const double leadF = std::clamp((lead - leadMin) / 0.85, 0.0, 1.0);
    ctx.aggro = leadF * sizeF;

    if (!ctx.hasFoeGen && ctx.hasFog) {
        const double stallReady = std::clamp(
            (double(ctx.selfArmy) - armyFloor) / (armyFloor / 3.0), 0.0, 1.0);
        const double occ = double(ctx.totalLand) / N;
        const double boardSat = (ctx.selfArmy >= army_t(maxFoeArmy * 0.75))
                                    ? std::clamp((occ - 0.36) / 0.26, 0.0, 1.0)
                                    : 0.0;
        const double noGenFloor = std::clamp(perPlayer * 3.5, 220.0, 500.0);
        const double stallF =
            std::clamp((noGenHT - noGenFloor) / 600.0, 0.0, 1.0);
        ctx.hunt = std::max(ctx.aggro, std::max(boardSat, stallF) * stallReady);
    }
}

void GcBot_v2::scanOwnTiles(TurnCtx& ctx) {
    const pos_t g = ctx.myGen;
    const army_t minFront = std::max<army_t>(8, ctx.selfArmy / 12);
    Choice weighted, field;
    std::pair<int, army_t> front{-kDistInf, 0};

    for (pos_t idx : own) {
        const Tile& t = tiles[idx];
        if (isCity(t.type)) ++ctx.cities;
        ctx.bestRaw = std::max(ctx.bestRaw, t.army);
        if (t.army < 2) continue;

        const army_t weight = wArmy(t);
        weighted.consider(idx, weight);
        if (idx != g) field.consider(idx, weight);
        if (t.army < minFront ||
            (ctx.hasFoe ? idx == g : dGen[idx] == kDistInf))
            continue;
        // Prefer the stack nearest an enemy, or farthest from home in fog.
        const auto key = std::pair{ctx.hasFoe ? -dFoe[idx] : dGen[idx], t.army};
        if (key > front) {
            front = key;
            ctx.front = idx;
        }
    }
    ctx.bestNonGen = field.pos;
    ctx.bestWeighted = weighted.pos;

    // Decide whether the general may move and whether it must keep a reserve.
    const army_t home = mine(g) ? tiles[g].army : 0;
    genHalf = protectGen(g);
    genOk = mine(g) && (mod.defenseless || (!genHalf && home >= 2) ||
                        (home >= 4 && home - home / 2 >= genKeep));
    if (ctx.hasFoe && ctx.front < 0 && genOk && home >= minFront) ctx.front = g;
    if (home >= 8 && genKeep < home && field.pos < 0) genOk = true;
    if (!genOk) {
        ctx.bestWeighted = field.pos;
        if (ctx.front == g) ctx.front = -1;
    }
}

pos_t GcBot_v2::primarySource(const TurnCtx& ctx) {
    const pos_t myGen = ctx.myGen;
    const int pivotLim = 6 + ((int(id) + int(turn >> 3)) & 3);
    if (oscCnt >= pivotLim && lastPos >= 0) {
        // Break prolonged loops by pivoting to a distant secondary stack.
        stallPos = lastPos;
        stallCD = 8;
        oscCnt = 0;
        recentEdges.fill({-1, -1});
        clearTarget();
        Choice alt;
        for (pos_t idx : own) {
            const Tile& t = tiles[idx];
            if (t.army >= 6 && mdist(idx, stallPos) >= 4 &&
                (idx != myGen || genOk))
                alt.consider(idx, wArmy(t));
        }
        if (alt.pos >= 0) lastPos = alt.pos;
    }

    pos_t primary = lastPos;
    if (!mine(primary) || tiles[primary].army < 2 ||
        (primary == myGen && !genOk) ||
        (!prevGather && tiles[primary].army <= 4 && !adjCheap(primary))) {
        primary = ctx.bestWeighted;
        clearTarget();
    }
    if (turn < 25 && genOk && myGen >= 0 && primary != myGen &&
        !adjCheap(primary) && tiles[myGen].army >= 4 && adjCheap(myGen)) {
        primary = myGen;
        clearTarget();
    }
    return primary;
}

pos_t GcBot_v2::secondarySource(pos_t primary, const TurnCtx& ctx) const {
    if (turn < 25) return -1;
    const army_t pa = tiles[primary].army;
    const army_t minAlt = pa <= 3 ? 5 : (pa < 45 ? 10 : pa / 3);
    Choice alt;
    for (pos_t idx : own) {
        const Tile& t = tiles[idx];
        if (idx == primary || t.army < minAlt ||
            (stallPos >= 0 && mdist(idx, stallPos) <= 2) ||
            (idx == ctx.myGen && (!genOk || lastFrom == idx)))
            continue;
        const val_t w = idx == ctx.myGen && genHalf ? t.army / 2 : wArmy(t);
        const int d = mdist(idx, primary);
        alt.consider(idx, ctx.hasFoe && dFoe[idx] < kDistInf
                              ? w * (d >= 4 ? 120 : 100) / (dFoe[idx] + 6)
                              : w * (10 + std::min(12, d)));
    }
    return alt.pos;
}

bool GcBot_v2::considerGather(Plan& plan, bool continuing,
                              const TurnCtx& ctx) const {
    const pos_t src = plan.src;
    const pos_t dest = continuing ? prevTgt : ctx.front;
    if (dest < 0 || (dest == ctx.myGen && genHalf && genOk)) return false;
    const Tile& t = tiles[dest];
    if (t.dist >= kMaxDist || t.dist < (continuing ? 1 : 2)) return false;

    const val_t delivered = t.eval - t.army;
    if (!continuing) {
        if (turn < 40) return false;
        const army_t army = tiles[src].army;
        const army_t solo = ctx.hasFoe
                                ? std::max<army_t>(army_t(ctx.armyFloor * 0.40),
                                                   ctx.maxFoeArmy * 3 / 4)
                                : army_t(ctx.armyFloor * 0.27);
        if (army >= solo && (ctx.hasFoe ? ctx.aggro : ctx.hunt) >= 0.45)
            return false;
        // Enforce forward DAG progress: toward enemies, or outward from home.
        if (ctx.hasFoe) {
            if (dFoe[dest] + 2 > dFoe[src]) return false;
        } else if (turn < 42 || dGen[src] + 2 > dGen[dest]) {
            return false;
        }
        if (t.army * 2 < army && !(ctx.hasFoe && dFoe[dest] <= 2)) return false;
        const army_t need = ctx.duel ? std::max<army_t>(14, ctx.selfArmy / 8)
                                     : std::max<army_t>(8, ctx.selfArmy / 12);
        if (delivered < need) return false;
    } else if (delivered < 2) {
        return false;
    }

    const double value = 32.0 + 4.2 * sqd(std::min<val_t>(delivered, 2000));
    const val_t score = val_t(value * 100.0 / (t.dist + 4.0));
    if (score + (continuing ? kSwitchPen + 150 : 0) <= plan.target.score)
        return false;
    plan.target = {dest, score};
    return true;
}

GcBot_v2::Plan GcBot_v2::evaluateSource(pos_t src, bool isPrimary,
                                        TurnCtx& ctx) {
    Plan plan;
    plan.src = src;
    plan.half = src == ctx.myGen && genHalf;
    forwardDijkstra(src, plan.half, oscCnt >= 4 && src == lastTo);

    // Derive source-dependent pickup and fog-scouting weights.
    ctx.src = src;
    ctx.srcArmy = tiles[src].eval;
    const double stackFloor = ctx.armyFloor * (2.0 / 3.0);
    const double stackReady =
        (ctx.maxFoeArmy > 0 && ctx.srcArmy >= ctx.maxFoeArmy)
            ? 1.0
            : std::clamp((double(ctx.srcArmy) - stackFloor) / stackFloor, 0.0,
                         1.0);
    ctx.pickWeight = 3.5 - (ctx.hasFoe ? 1.8 : 2.5) * ctx.hunt * stackReady;
    const double limit =
        (3.5 + 2.5 * ctx.hunt) * std::sqrt(double(ctx.selfArmy));
    const double penalty = ctx.srcArmy >= 30 ? 0.72 + 0.28 * ctx.hunt : 1.0;
    const double base = ctx.hasFoeGen ? 22.0 : (ctx.duel ? 34.0 : 28.0);
    const double scout = ctx.hasFoe ? base * penalty : 65.0;
    const double border = ctx.hasFoe ? base * 0.85 * penalty : 48.0;
    ctx.scoutCap = std::min(scout + 130.0 * ctx.hunt, limit);
    ctx.borderCap = std::min(border + 85.0 * ctx.hunt, limit);

    Choice safe, swamp, capture;
    bool hasLand = false;
    const bool onSwamp = tiles[src].type == TILE_SWAMP;
    const bool allowSwamp =
        (ctx.cities <= 4 && (turn >= 45 || ctx.srcArmy >= 260)) ||
        ctx.srcArmy >= (onSwamp ? 700 : 950);
    const int swampMin = ctx.cities <= 4 ? 200 : (onSwamp ? 600 : 800);
    const bool probe = ctx.hunt >= 0.45 &&
                       (ctx.srcArmy >= 2000 || ctx.selfArmy >= ctx.maxFoeArmy);

    for (pos_t idx : reached) {
        const Tile& t = tiles[idx];
        if (t.dist >= kMaxDist || t.owner == id) continue;
        if (killableGen(t) && (ctx.duel || src != ctx.myGen || t.dist <= 10 ||
                               t.eval > t.dist / 2 + tiles[src].army / 2)) {
            capture.consider(idx, captureScore(t));
            continue;
        }
        if (capture.pos >= 0) continue;

        // safe.score bounds both target and safe, so it prunes fog scouting.
        val_t score;
        if (t.type == TILE_SWAMP && t.owner == -1) {
            if (!allowSwamp || t.eval < std::max(swampMin, t.swamps * 6 + 120))
                continue;
            const bool adj = !mod.mistyVeil && hasAdjObs(idx);
            if (!adj && t.known) continue;
            const int keep = isPrimary && idx == prevTgt ? 250 : 0;
            swamp.consider(idx, (adj ? 2000 : 1000) - t.dist * 20 +
                                    fogCount(idx) * 15 + keep);
            if (!probe || (!adj && (t.swamps > 2 || dFoe[idx] > 4))) continue;
            score = scoreFogScout(idx, ctx, 0.0, t.swamps * 3.0, safe.score);
        } else {
            if (t.type != TILE_SWAMP &&
                (t.owner >= 0 || isPlain(t.type) ||
                 (isCity(t.type) && (!t.known || t.army < ctx.selfArmy))))
                hasLand = true;
            score = scoreTile(idx, ctx, safe.score);
        }
        plan.target.consider(idx, score);
        if (t.eval > 0) safe.consider(idx, score);
    }

    ctx.anyLand |= hasLand;
    plan.safe = safe.pos;
    if (capture.pos >= 0) {
        plan.target = capture;
        plan.goal = Goal::Capture;
    } else if (!hasLand && swamp.pos >= 0) {
        plan.target = swamp;
        plan.safe = swamp.pos;
    } else if (considerGather(plan, isPrimary && prevGather, ctx)) {
        plan.goal = Goal::Gather;
    }

    // Apply target hysteresis unless the new objective beats kSwitchPen.
    if (isPrimary && plan.goal == Goal::Advance && !prevGather &&
        prevTgt >= 0 && oscCnt < 4) {
        const Tile& t = tiles[prevTgt];
        if (t.dist < kMaxDist &&
            (t.eval > 0 || isCity(t.type) || t.type == TILE_GENERAL)) {
            const val_t score = scoreTile(prevTgt, ctx);
            if (plan.target.score - score < kSwitchPen)
                plan.target = {prevTgt, score};
        }
    }
    if (plan.target.pos >= 0) {
        plan.dist = tiles[plan.target.pos].dist;
        plan.eval = tiles[plan.target.pos].eval;
    }
    return plan;
}

bool GcBot_v2::tryIslandFallback(pos_t pref, const TurnCtx& ctx) {
    // Step off an idle swamp onto a dry neighbor before considering a rally.
    if (tiles[pref].type == TILE_SWAMP) {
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
    if (ctx.anyLand || ctx.cities > 4 || ctx.bestRaw >= 220 ||
        ctx.selfArmy < 240 || (turn < 45 && ctx.selfArmy < 300))
        return false;
    auto goodHub = [&](pos_t p) {
        return mine(p) && tiles[p].type != TILE_SWAMP;
    };
    const pos_t hub =
        goodHub(ctx.front)
            ? ctx.front
            : (goodHub(ctx.bestNonGen) ? ctx.bestNonGen
                                       : (mine(ctx.myGen) ? ctx.myGen : -1));
    return hub >= 0 && tryRevDispatch(hub, {.minNet = std::max<val_t>(
                                                12, ctx.selfArmy / 12)});
}

void GcBot_v2::executePlan(const Plan& chosen, const TurnCtx& ctx,
                           pos_t primary) {
    const pos_t myGen = ctx.myGen;
    const pos_t target = chosen.target.pos;
    if (target < 0) {
        if (!tryIslandFallback(primary, ctx)) {
            lastPos = -1;
            clearTarget();
        }
        return;
    }
    if (chosen.goal != Goal::Advance) {
        setTarget(target, chosen.goal == Goal::Gather);
        commitPath(chosen.src, mainPath, chosen.half);
        return;
    }

    // Consolidate scattered midgame growth before launching long pushes.
    const army_t stackGoal = std::min<army_t>(120, ctx.selfArmy / 2);
    const Tile& targetTile = tiles[target];
    const Tile& source = tiles[chosen.src];
    const bool urgentCombat =
        chosen.eval > 0 && (isCity(targetTile.type) ||
                            (targetTile.owner >= 0 && dGen[target] < 4));
    if (!mod.defenseless && !mod.mistyVeil && (turn >= 27 || mod.cityState) &&
        ctx.anyLand && std::max(ctx.aggro, ctx.hunt) < 0.35 && ctx.toGlob > 4 &&
        ctx.bestRaw < stackGoal && source.type != TILE_SWAMP && !urgentCombat) {
        const army_t fieldArmy =
            (ctx.bestNonGen >= 0) ? tiles[ctx.bestNonGen].army : 0;
        const pos_t hub = (mine(myGen) && tiles[myGen].army >= fieldArmy / 2)
                              ? myGen
                              : ctx.bestWeighted;
        if (mine(hub) && tryRevDispatch(hub, {.minNet = std::max<val_t>(
                                                  5, ctx.selfArmy / 22),
                                              .maxDist = 12}))
            return;
    }

    setTarget(target);
    const bool isDefGen = mod.defenseless && targetTile.type == TILE_GENERAL;
    if (chosen.eval > 0 || isDefGen) {
        // Dispatch a closer stack to distant fog instead of the main army.
        const int splitDist = 14 - int(3.0 * ctx.hunt);
        if (!targetTile.known && chosen.dist >= splitDist &&
            source.type != TILE_SWAMP) {
            const val_t maxSplit = val_t(220.0 - 90.0 * ctx.hunt);
            const val_t minSplit =
                std::clamp<val_t>(source.army / 4, 20, maxSplit);
            if (tryRevDispatch(
                    target, {.minNet = minSplit, .maxDist = chosen.dist - 5}))
                return;
        }
        bool takeHalf = chosen.half;
        if (!takeHalf && !isDefGen && shouldHalfOsc(chosen, ctx.duel)) {
            takeHalf = true;
            lastOscHalfHT = int(halfTurn);
        }
        commitPath(chosen.src, mainPath, takeHalf);
        return;
    }

    // Target is uncapturable from chosen.src; reinforce or take a safe route.
    if (tryRevDispatch(target, {})) return;
    const pos_t step = mainPath.empty() ? -1 : mainPath.front();
    if (!chosen.half && mine(step) && step != lastFrom && chosen.eval >= -16 &&
        (source.army >= 3 || tiles[step].army >= 2)) {
        pushMove(chosen.src, step);
        lastPos = step;
        return;
    }
    const bool siegeRally = (isCity(targetTile.type) &&
                             ctx.selfArmy >= army_t(targetTile.army * 1.45)) ||
                            (targetTile.type == TILE_GENERAL &&
                             ctx.selfArmy >= army_t(targetTile.army * 1.15));
    if ((chosen.eval >= -24 || siegeRally) &&
        tryRevDispatch(chosen.src, {.siege = target, .minNet = 2}))
        return;
    if (chosen.safe >= 0) {
        setTarget(chosen.safe);
        commitPath(chosen.src, safePath, chosen.half);
        return;
    }
    if (tryIslandFallback(chosen.src, ctx)) return;
    if (!genOk && mine(myGen) && tryRevDispatch(myGen, {.minNet = 0})) return;
    lastPos = -1;
}

void GcBot_v2::calcMove(TurnCtx& ctx) {
    if (tryOpening(ctx.myGen)) return;
    syncGenBfs(ctx.myGen);
    if (tryDefendOrSnipe()) return;

    // Recompute dFoe only when passability or the enemy footprint changes.
    if (foeDirty || foes != foeSeeds) {
        runBfs(foes, dFoe, false);
        foeSeeds = foes;
        foeDirty = false;
    }
    if (prevTgt >= 0 && (lastPos == prevTgt || prevGather != mine(prevTgt)))
        clearTarget();

    focusFoe = selectFocusFoe(ctx);
    prepareScores(ctx);
    scanOwnTiles(ctx);
    const pos_t primary = primarySource(ctx);
    if (primary < 0) {
        lastPos = -1;
        return;
    }

    Plan chosen;
    for (pos_t src : {primary, secondarySource(primary, ctx)}) {
        if (src < 0) break;
        const Plan plan = evaluateSource(src, src == primary, ctx);
        if (!plan.beats(chosen)) continue;
        chosen = plan;
        tracePath(src, plan.target.pos, mainPath);
        if (plan.goal == Goal::Advance && plan.eval <= 0 && plan.safe >= 0)
            tracePath(src, plan.safe, safePath);
    }
    executePlan(chosen, ctx, primary);
}

// --- Bot Lifecycle ---

void GcBot_v2::init(index_t playerId, const GameConstantsPack& constants) {
    id = playerId;
    H = constants.mapHeight;
    W = constants.mapWidth;
    N = H * W;
    P = constants.playerCount;
    mod = constants.modifiers;
    invSqMap = 1.0 / std::sqrt(std::max(1.0, std::sqrt(double(N)) / 20.0));
    halfTurn = turn = 0;

    focusFoe = -1;
    genKeep = 0;
    genOk = bfsDirty = foeDirty = true;
    genHalf = prevGather = false;
    genRevealed = mod.crystalClear;
    prevTgt = lastPos = lastFrom = lastTo = stallPos = lastBfsGen = -1;
    recentEdges.fill({-1, -1});
    recentEdgeIdx = oscCnt = stallCD = 0;
    lastOscHalfHT = lastGenHalfHT = genReenterHT = -100;
    noGenHT = 0.0;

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
    seenGen.assign(P, -1);
    alive.assign(P, 1);
    pArmy.assign(P, 0);
    prevPArmy.assign(P, 0);
    pLand.assign(P, 0);
    foeLoss.assign(P, 0);

    reached.clear();
    reached.reserve(N);
    heap.reserve(std::size_t(N) * 2);
    bfsQueue.reserve(N);
    own.reserve(N);
    foes.reserve(N);
    foeSeeds.clear();
    foeSeeds.reserve(N);
    path.reserve(kMaxDist);
    mainPath.reserve(kMaxDist);
    safePath.reserve(kMaxDist);
}

void GcBot_v2::onCapture(turn_t, const GameMessageCapture& cap) {
    if (!validPlayer(cap.captured) || !validPlayer(cap.capturer)) return;
    // A capture converts one general into a city even outside our vision.
    const pos_t oldGen = seenGen[cap.captured];
    const pos_t city = mod.leapfrog ? seenGen[cap.capturer] : oldGen;
    if (city >= 0) tiles[city].type = TILE_CAPTURED_GENERAL;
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

void GcBot_v2::updateRanks(const std::vector<RankItem>& rank, TurnCtx& ctx) {
    for (const RankItem& r : rank) {
        if (!validPlayer(r.player)) continue;
        alive[r.player] = r.alive ? 1 : 0;
        pArmy[r.player] = r.army;
        pLand[r.player] = r.land;
        if (r.alive) ctx.totalLand += int(r.land);
        if (r.alive && r.player != id) {
            ++ctx.aliveFoes;
            ctx.maxFoeArmy = std::max(ctx.maxFoeArmy, r.army);
        }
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
    if (moveQueue.empty()) {
        recentEdges.fill({-1, -1});
        oscCnt = 0;
        lastFrom = lastTo = -1;
        return;
    }
    const auto& move = moveQueue.front();
    const pos_t from = toIndex(move.from), to = toIndex(move.to);
    if (from != lastTo) recentEdges.fill({-1, -1});
    oscCnt = std::clamp(oscCnt + (isRecentEdge(from, to) ? 1 : -1), 0, 12);
    recentEdges[recentEdgeIdx] = {from, to};
    recentEdgeIdx = (recentEdgeIdx + 1) & 31;
    lastFrom = from;
    lastTo = to;
    if (move.takeHalf && from == seenGen[id]) lastGenHalfHT = int(halfTurn);
    if (to == seenGen[id] && genKeep <= 1 && !prevGather &&
        int(halfTurn) - lastGenHalfHT <= 6)
        genReenterHT = int(halfTurn);
}

void GcBot_v2::requestMove(const BoardView& board,
                           const std::vector<RankItem>& rank) {
    ++halfTurn;
    turn += (halfTurn & 1);
    TurnCtx ctx;
    updateRanks(rank, ctx);
    ctx.selfArmy = pArmy[id];
    ctx.duel = ctx.aliveFoes <= 1;
    ctx.smallFfa = !ctx.duel && ctx.aliveFoes <= 3;
    updateMemory(board, ctx);
    moveQueue.clear();
    calcMove(ctx);
    recordExecutedMove();
}

static BotRegistrar<GcBot_v2> gcBot_v2_reg("GcBot v2");

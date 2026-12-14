// Copyright (C) 2026 pinkHC
// SPDX-License-Identifier: GPL-3.0-or-later

/**
 * @file LyBot.cpp
 * Standalone two-player bot using KutuBot's duel policy.
 */

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <queue>
#include <vector>

#include "core/bot.h"
#include "core/game.hpp"

class LyBot : public BasicBot {
   private:
    static constexpr std::array<Coord, 4> kDirs = {Coord{-1, 0}, Coord{0, -1},
                                                   Coord{1, 0}, Coord{0, 1}};
    static constexpr int kInf = 1000000000;

    struct TileMemory {
        army_t army = 0;
        index_t occupier = -1;
        int estimatedTurn = -1;
        tile_type_e type = TILE_BLANK;
        bool everSeen = false;
        bool visible = false;
    };

    struct CandidateMove {
        Coord source{-1, -1};
        Coord target{-1, -1};
        double score = -1e100;
        bool valid = false;
    };

    pos_t height = 0, width = 0, W = 0;
    index_t id = -1;
    turn_t halfTurn = 0, fullTurn = 0;
    BoardView board;
    Coord myGeneral{-1, -1};
    std::array<Coord, 2> knownGenerals;
    std::vector<TileMemory> memory;
    std::vector<Coord> friendlyTilesCache;
    std::vector<Coord> generalBfsOrder;
    std::vector<int> distFromGeneral;

    inline size_t idx(Coord c) const {
        return static_cast<size_t>(c.x * W + c.y);
    }

    inline bool inside(Coord c) const {
        return c.x >= 1 && c.x <= height && c.y >= 1 && c.y <= width;
    }

    inline bool isPassable(tile_type_e type) const {
        return !isImpassableTile(type) && type != TILE_OBSTACLE;
    }

    inline bool isEnemyTile(const TileView& tile) const {
        return tile.occupier >= 0 && tile.occupier != id;
    }

    inline int manhattan(Coord a, Coord b) const {
        return std::abs(a.x - b.x) + std::abs(a.y - b.y);
    }

    void computeGeneralDistances() {
        const size_t total = static_cast<size_t>((height + 2) * W);
        distFromGeneral.assign(total, kInf);
        generalBfsOrder.clear();
        if (myGeneral == Coord{-1, -1}) return;

        std::queue<Coord> q;
        distFromGeneral[idx(myGeneral)] = 0;
        q.push(myGeneral);
        while (!q.empty()) {
            Coord cur = q.front();
            q.pop();
            generalBfsOrder.push_back(cur);
            for (Coord d : kDirs) {
                Coord nxt = cur + d;
                if (!inside(nxt)) continue;
                if (!isPassable(memory[idx(nxt)].type)) continue;
                if (distFromGeneral[idx(nxt)] != kInf) continue;
                distFromGeneral[idx(nxt)] = distFromGeneral[idx(cur)] + 1;
                q.push(nxt);
            }
        }
    }

    void evolveHiddenMemory(TileMemory& mem) {
        if (!mem.everSeen || mem.visible || mem.estimatedTurn < 0) return;
        if (fullTurn <= static_cast<turn_t>(mem.estimatedTurn)) return;

        for (int turn = mem.estimatedTurn + 1;
             turn <= static_cast<int>(fullTurn); ++turn) {
            if (mem.occupier < 0) break;
            switch (mem.type) {
                case TILE_GENERAL:
                case TILE_CITY:    ++mem.army; break;
                case TILE_BLANK:
                    if (turn > 0 && turn % 25 == 0) ++mem.army;
                    break;
                case TILE_SWAMP:
                    if (mem.army > 0) --mem.army;
                    if (mem.army <= 0) {
                        mem.army = 0;
                        mem.occupier = -1;
                    }
                    break;
                default: break;
            }
            if (mem.occupier >= 0 && mem.army > 0 && mem.type != TILE_SWAMP) {
                mem.army = std::max<army_t>(1, mem.army);
            }
        }
        mem.estimatedTurn = static_cast<int>(fullTurn);
    }

    army_t estimatedArmyAt(Coord c) const {
        const TileView& tile = board.tileAt(c);
        return tile.visible ? tile.army : memory[idx(c)].army;
    }

    void updateDuelBoard() {
        friendlyTilesCache.clear();
        myGeneral = Coord{-1, -1};
        for (pos_t x = 1; x <= height; ++x) {
            for (pos_t y = 1; y <= width; ++y) {
                const Coord c{x, y};
                const auto& tile = board.tileAt(c);
                auto& mem = memory[idx(c)];
                mem.visible = tile.visible;
                if (tile.visible) {
                    mem.everSeen = true;
                    mem.type = tile.type;
                    mem.army = tile.army;
                    mem.occupier = tile.occupier;
                    mem.estimatedTurn = static_cast<int>(fullTurn);
                    if (tile.type == TILE_GENERAL && tile.occupier >= 0)
                        knownGenerals[tile.occupier] = c;
                } else if (mem.everSeen) {
                    evolveHiddenMemory(mem);
                } else {
                    mem.type = tile.type;
                }
                if (tile.occupier != id) continue;
                friendlyTilesCache.push_back(c);
                if (tile.type == TILE_GENERAL) myGeneral = c;
            }
        }
        computeGeneralDistances();
    }

    struct DuelNode {
        int distance = kInf;
        army_t army = 0;
        double gain = -1e100;
        Coord first{-1, -1};
    };
    std::vector<DuelNode> duelPaths;
    std::vector<Coord> duelQueue;
    Coord duelFocus{-1, -1};
    Coord duelTarget{-1, -1};

    std::optional<Move> chooseDuelMove() {
        const index_t enemy = id == 0 ? 1 : 0;
        const Coord enemyGeneral = knownGenerals[enemy];
        if (!inside(myGeneral)) return std::nullopt;
        const army_t homeArmy = board.tileAt(myGeneral).army;
        constexpr int growthPeriod =
            50;  // Half-turns between global reinforcements.
        const int phase = halfTurn % growthPeriod;
        auto advance = [&](Coord from, Coord to) {
            duelFocus = to;
            return Move(MoveType::MOVE_ARMY, from, to, false);
        };

        // Take a visible win or intercept a stack close to home.
        for (Coord c : friendlyTilesCache) {
            const army_t army = board.tileAt(c).army;
            if (army <= 1) continue;
            for (Coord d : kDirs) {
                const Coord v = c + d;
                if (!inside(v)) continue;
                const auto& tile = board.tileAt(v);
                if (!isEnemyTile(tile) || army <= tile.army + 1) continue;
                if (v == enemyGeneral ||
                    (distFromGeneral[idx(v)] <= 3 && tile.army >= 3))
                    return advance(c, v);
            }
        }
        if (halfTurn < 24 || generalBfsOrder.empty()) return std::nullopt;

        // Estimate the other starting area by reflecting our general about
        // the centroid of reachable terrain. Only vision confirms a general.
        long long sx = 0, sy = 0, n = 0;
        for (Coord c : generalBfsOrder) {
            if (memory[idx(c)].type == TILE_CITY) continue;
            sx += c.x;
            sy += c.y;
            ++n;
        }
        if (!n) return std::nullopt;
        const Coord opposite{static_cast<pos_t>(2 * sx / n) - myGeneral.x - 1,
                             static_cast<pos_t>(2 * sy / n) - myGeneral.y - 1};

        // Exclude neutral cities from transit. Among shortest routes prefer
        // gathering reinforcements and taking lightly defended enemy land.
        auto search = [&](Coord source) {
            duelPaths.assign(memory.size(), DuelNode{});
            duelQueue.clear();
            duelQueue.push_back(source);
            duelPaths[idx(source)] = {0, board.tileAt(source).army, 0.0,
                                      source};
            for (size_t i = 0; i < duelQueue.size(); ++i) {
                const Coord cur = duelQueue[i];
                const DuelNode state = duelPaths[idx(cur)];
                for (Coord d : kDirs) {
                    const Coord next = cur + d;
                    if (!inside(next) || !isPassable(memory[idx(next)].type))
                        continue;
                    const TileMemory& mem = memory[idx(next)];
                    if (mem.type == TILE_CITY && mem.occupier < 0) continue;
                    DuelNode& node = duelPaths[idx(next)];
                    const int distance = state.distance + 1;
                    if (distance > node.distance) continue;
                    const army_t defenders = estimatedArmyAt(next);
                    const bool own = board.tileAt(next).occupier == id;
                    const army_t army =
                        state.army - 1 + (own ? defenders : -defenders);
                    double gain = state.gain;
                    if (own)
                        gain += std::max<army_t>(0, defenders - 1);
                    else {
                        gain -= defenders;
                        if (mem.occupier == enemy) gain += 1;
                    }
                    if (mem.type == TILE_SWAMP) gain -= 30;
                    if (distance < node.distance || gain > node.gain) {
                        if (distance < node.distance) duelQueue.push_back(next);
                        node = {distance, army, gain,
                                cur == source ? next : state.first};
                    }
                }
            }
        };
        Coord source = duelFocus;
        const bool opening = halfTurn <= growthPeriod;
        const bool depleted = !inside(source) ||
                              board.tileAt(source).occupier != id ||
                              board.tileAt(source).army <= 3;
        // Before the first growth, lay a forward path and a rear supply line.
        // Between waves spend small frontier stacks while the general banks
        // troops.
        if (opening || (halfTurn > 70 && phase != 1 &&
                        duelTarget != myGeneral && depleted)) {
            if (opening) {
                Coord tip = myGeneral;
                int nearest = kInf;
                for (Coord c : generalBfsOrder) {
                    const int dist = manhattan(c, opposite);
                    const auto type = memory[idx(c)].type;
                    if (dist < nearest && type != TILE_CITY &&
                        type != TILE_SWAMP) {
                        nearest = dist;
                        tip = c;
                    }
                }
                search(tip);
            }
            CandidateMove pick;
            for (Coord c : friendlyTilesCache) {
                const army_t army = board.tileAt(c).army;
                if (army <= 1 || (!opening && c == myGeneral)) continue;
                for (Coord d : kDirs) {
                    const Coord v = c + d;
                    if (!inside(v) || !isPassable(memory[idx(v)].type))
                        continue;
                    const auto& tile = board.tileAt(v);
                    if (tile.occupier == id || tile.army + 1 >= army ||
                        (opening && tile.army > 0))
                        continue;
                    double score = -manhattan(v, opposite);
                    if (opening) {
                        int distance = duelPaths[idx(v)].distance;
                        if (distance == kInf) distance = manhattan(v, opposite);
                        score = (c == source ? 1000 : 0) +
                                (halfTurn < 36 ? -50.0 : 10.0) * distance;
                        for (Coord e : kDirs) {
                            const Coord z = v + e;
                            if (inside(z) && isPassable(memory[idx(z)].type) &&
                                board.tileAt(z).occupier != id)
                                score += 1;
                        }
                    } else if (tile.occupier == enemy)
                        score += 50;
                    if (tile.type == TILE_SWAMP) score -= 100;
                    if (score > pick.score) {
                        pick.valid = true;
                        pick.score = score;
                        pick.source = c;
                        pick.target = v;
                    }
                }
            }
            if (pick.valid) return advance(pick.source, pick.target);
            if (opening || phase > 30) return std::nullopt;
        }

        // After each growth, funnel a rear stack through the general and
        // then along the forward path to collect the new troops in one pass.
        if (phase == 1 && (halfTurn == growthPeriod + 1 || homeArmy >= 8)) {
            search(myGeneral);
            double gain = 0;
            source = myGeneral;
            for (Coord c : friendlyTilesCache) {
                const auto& p = duelPaths[idx(c)];
                if (p.distance > 12 || board.tileAt(c).army < 2) continue;
                double score = p.army - homeArmy - 0.6 * p.distance +
                               0.5 * manhattan(c, opposite);
                if (score > gain) {
                    gain = score;
                    source = c;
                }
            }
            duelTarget = myGeneral;
        }
        if (!inside(source) || board.tileAt(source).occupier != id ||
            board.tileAt(source).army < 2) {
            source = myGeneral;
            if (homeArmy <= 1) return std::nullopt;
        }
        search(source);
        if (duelTarget == myGeneral && source != myGeneral &&
            duelPaths[idx(myGeneral)].distance < kInf) {
            return advance(source, duelPaths[idx(myGeneral)].first);
        }

        // Shift from scouting toward sustained territory denial after contact.
        const bool siege = inside(enemyGeneral) || halfTurn >= 120;
        double best = -1e100;
        Coord target{-1, -1};
        for (Coord v : duelQueue) {
            const auto& p = duelPaths[idx(v)];
            if (v == source || board.tileAt(v).occupier == id) continue;
            const auto& m = memory[idx(v)];
            const Coord first = p.first;
            const auto& ft = board.tileAt(first);
            const army_t arrival = board.tileAt(source).army - 1 +
                                   (ft.occupier == id ? ft.army : -ft.army);
            if (arrival <= 0) continue;
            const int distance = manhattan(v, opposite);
            double score = siege ? -3 * distance - 11 * p.distance + p.army * 3
                                 : -16 * distance - 6 * p.distance + p.army * 5;
            if (m.occupier == enemy) score += siege ? 90 : 28;
            if (!m.everSeen) score += 20;
            if (m.type == TILE_CITY && p.army > 0) score += 280;
            if (m.type == TILE_SWAMP) score -= 120;
            if (!inside(enemyGeneral) && distance <= 7) {
                for (int i = -1; i <= 1; ++i) {
                    for (int j = -1; j <= 1; ++j) {
                        const Coord u{v.x + i, v.y + j};
                        if (inside(u) && !memory[idx(u)].everSeen &&
                            isPassable(memory[idx(u)].type))
                            score +=
                                4 * std::max(0, 6 - manhattan(u, opposite));
                    }
                }
            }
            if (v == duelTarget) score += 15;
            if (ft.occupier == enemy && ft.army > 6) score -= ft.army * 3;
            for (Coord dir : kDirs) {
                const Coord u = first + dir;
                if (inside(u) && isEnemyTile(board.tileAt(u)) &&
                    board.tileAt(u).army > arrival)
                    score -= 300;
            }
            if (v == enemyGeneral && p.army > 0) score += 10000;
            if (score > best) {
                best = score;
                target = v;
            }
        }
        if (!inside(target)) return std::nullopt;
        duelTarget = target;
        return advance(source, duelPaths[idx(target)].first);
    }

   public:
    void init(index_t playerId, const GameConstantsPack& constants) override {
        moveQueue.clear();
        // The duel policy assumes exactly two player IDs, 0 and 1.
        id = constants.playerCount == 2 ? playerId : -1;
        if (id < 0) return;
        height = constants.mapHeight;
        width = constants.mapWidth;
        W = width + 2;
        halfTurn = fullTurn = 0;
        duelFocus = duelTarget = Coord{-1, -1};
        knownGenerals.fill(Coord{-1, -1});
        memory.assign(static_cast<size_t>(height + 2) * W, TileMemory{});
    }

    void requestMove(const BoardView& boardView,
                     const std::vector<RankItem>&) override {
        moveQueue.clear();
        if (id < 0) return;
        ++halfTurn;
        fullTurn += (halfTurn & 1);
        board = boardView;
        updateDuelBoard();
        if (auto move = chooseDuelMove()) moveQueue.push_back(*move);
    }
};

static BotRegistrar<LyBot> ly_bot_reg("LyBot", 2);

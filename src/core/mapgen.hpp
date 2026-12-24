// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

/**
 * @file mapgen.hpp
 *
 * LocalGen Module: core
 *
 * Map Generation
 *
 * Procedural random map generator:
 *   1. Uniform random mountain placement preserving exact open 4-connectivity.
 *   2. Graph-repulsive sequential relocation & Voronoi scoring for spawns.
 *   3. Fair Voronoi-bucketed cities, sightline vision tiles, and swamps.
 */

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <limits>
#include <ranges>
#include <span>
#include <utility>
#include <vector>

#include "board.hpp"
#include "tile.hpp"

/// Maximum supported mountain density for random map generation.
inline constexpr double MAX_MAPGEN_MOUNTAIN_DENSITY = 0.5;

namespace detail::mapgen {

/// Deterministic 256-bit SFC64 PRNG with stream IDs.
class Rng {
    std::uint64_t a_, b_, c_, counter_ = 1;

   public:
    constexpr Rng(std::uint64_t seed, std::uint64_t stream) noexcept
        : a_(seed), b_(stream), c_(~seed) {
        for (int i = 0; i < 12; ++i) nextU32();
    }

    constexpr std::uint32_t nextU32() noexcept {
        const std::uint64_t tmp = a_ + b_ + counter_++;
        a_ = b_ ^ (b_ >> 11);
        b_ = c_ + (c_ << 3);
        c_ = std::rotl(c_, 24) + tmp;
        return static_cast<std::uint32_t>(tmp >> 32);
    }

    /// Uniform integer in `[0, bound)`.
    constexpr int nextInt(int bound) noexcept {
        assert(bound > 0);
        return static_cast<int>(
            (std::uint64_t{nextU32()} * static_cast<std::uint32_t>(bound)) >>
            32);
    }

    /// Uniform integer in `[low, high]`.
    constexpr int nextInt(int low, int high) noexcept {
        assert(low <= high);
        return low + nextInt(high - low + 1);
    }

    /// Uniform count in `[minPct%, maxPct%]` of `total`.
    constexpr int percentOf(int total, int minPct, int maxPct) noexcept {
        assert(total >= 0 && 0 <= minPct && minPct <= maxPct);
        return nextInt(static_cast<int>(1LL * total * minPct / 100),
                       static_cast<int>(1LL * total * maxPct / 100));
    }

    constexpr void shuffle(auto&& items) noexcept {
        for (int i = static_cast<int>(items.size()) - 1; i > 0; --i)
            std::swap(items[i], items[nextInt(i + 1)]);
    }
};

inline long long mountainCountFor(int width, int height, double density) {
    assert(width >= 2 && height >= 2);
    assert(density >= 0.0 && density <= MAX_MAPGEN_MOUNTAIN_DENSITY);
    return std::llround(static_cast<double>(1LL * width * height) * density);
}

/// Single-map generator on a 1-indexed grid with a `TILE_OBSTACLE` border.
class MapGenerator {
    static constexpr int kNoOwner = -1;
    static constexpr int kFrontierOwner = -2;
    static constexpr int kInfDist = std::numeric_limits<int>::max();
    static constexpr int kNearRadius = 4;

    struct Region {
        int area = 0, nearArea = 0, nnDist = kInfDist;
    };

    struct BorderTile {
        int cell = 0, owner = kNoOwner, openDeg = 0, spawnDist = kInfDist,
            score = 0;
    };

    int width_, height_, stride_, paddedSize_;
    int mountainCount_, blankCount_, spawnCount_;
    // Clockwise 4-cardinal (N,E,S,W) and 8-neighbor ring offsets.
    std::array<int, 4> dirs4_{};
    std::array<int, 8> ring8_{};

    // Separate RNG streams so optional flags do not shift base terrain/spawns.
    Rng terrainRng_, decorRng_, armyRng_;

    std::vector<std::uint8_t> grid_;
    std::vector<int> blanks_, spawns_, queue_, owner_, dist_;
    std::vector<double> openPen_;
    std::vector<Region> regions_;

   public:
    MapGenerator(int width, int height, int spawnCount, double density,
                 std::uint64_t seed)
        : width_(width),
          height_(height),
          spawnCount_(spawnCount),
          terrainRng_(seed, 0),
          decorRng_(seed, 1),
          armyRng_(seed, 2) {
        mountainCount_ =
            static_cast<int>(mountainCountFor(width, height, density));
        assert(isValidBoardSize(width, height));
        const int tileCount = width * height;
        blankCount_ = tileCount - mountainCount_;
        assert(spawnCount >= 0 && spawnCount <= blankCount_);

        stride_ = width + 2;
        paddedSize_ = (height + 2) * stride_;
        dirs4_ = {-stride_, 1, stride_, -1};
        ring8_ = {-stride_, -stride_ + 1, 1,  stride_ + 1,
                  stride_,  stride_ - 1,  -1, -stride_ - 1};
        grid_.assign(paddedSize_, TILE_OBSTACLE);
        queue_.resize(tileCount);
        owner_.assign(paddedSize_, kNoOwner);
        dist_.assign(paddedSize_, kInfDist);
        regions_.resize(spawnCount_);
    }

    Board generate(bool cityState, bool placeSwamp, bool placeLookout,
                   bool placeObservatory) {
        placeMountains();
        placeSpawns();
        decorate(placeSwamp, placeLookout, placeObservatory);
        return buildBoard(cityState);
    }

   private:
    // ---- Grid Primitives ----------------------------------------------------

    template <typename Fn>
    void forEachCell(Fn&& fn) const noexcept {
        for (int row = 1; row <= height_; ++row)
            for (int col = 1, base = row * stride_; col <= width_; ++col)
                fn(base + col);
    }

    auto neighbors(int cell, bool includeDiag = false) const noexcept {
        return std::views::transform(
            includeDiag ? std::span<const int>(ring8_)
                        : std::span<const int>(dirs4_),
            [cell](int d) noexcept { return cell + d; });
    }

    bool isOpen(int cell) const noexcept {
        return grid_[cell] == TILE_BLANK || grid_[cell] == TILE_SPAWN;
    }

    int openDegree(int cell) const noexcept {
        return isOpen(cell - stride_) + isOpen(cell + stride_) +
               isOpen(cell - 1) + isOpen(cell + 1);
    }

    bool hasNeighbor(int cell, tile_type_e type,
                     bool includeDiag = false) const noexcept {
        return std::ranges::any_of(
            neighbors(cell, includeDiag),
            [this, type](int nb) noexcept { return grid_[nb] == type; });
    }

    // ---- 1. Terrain Generation (Uniform Connected Scatter) ------------------

    void placeMountains() {
        // Outer border cells stay rooted at 0 in `parent`; interior cells start
        // as singleton roots and reuse `queue_` as the shuffled candidate list.
        std::vector<int> parent(paddedSize_, 0);
        int idx = 0;
        forEachCell([&](int cell) noexcept {
            grid_[cell] = TILE_BLANK;
            parent[cell] = cell;
            queue_[idx++] = cell;
        });
        if (mountainCount_ == 0) return;
        terrainRng_.shuffle(queue_);

        // Track 8-connected obstacle components (outer border + mountains):
        // by planar duality, adding a mountain preserves open 4-connectivity
        // iff its local 8-neighbor obstacle arcs belong to distinct components.
        auto findRoot = [&](int x) noexcept {
            while (parent[x] != x) x = parent[x] = parent[parent[x]];
            return x;
        };
        auto tryPlace = [&](int cell) noexcept {
            std::uint8_t m = 0;
            for (int d = 0; d < 8; ++d)
                if (grid_[cell + ring8_[d]] != TILE_BLANK)
                    m = static_cast<std::uint8_t>(m | (1u << d));
            // Bridge blank diagonals (0xAA) flanked by two cardinal obstacles.
            const auto arc = static_cast<std::uint8_t>(
                m | (std::rotl(m, 1) & std::rotr(m, 1) & 0xAAu));
            int roots[4], count = 0;
            for (unsigned s = arc & ~std::rotl(arc, 1); s; s &= s - 1) {
                const int r = findRoot(cell + ring8_[std::countr_zero(s)]);
                for (int i = 0; i < count; ++i)
                    if (roots[i] == r) return false;
                roots[count++] = r;
            }
            grid_[cell] = TILE_MOUNTAIN;
            for (int i = 0; i < count; ++i) parent[roots[i]] = cell;
            return true;
        };

        for (int placed = 0; placed < mountainCount_;) {
            for (int cell : queue_) {
                if (placed == mountainCount_) break;
                if (grid_[cell] == TILE_BLANK && tryPlace(cell)) ++placed;
            }
        }
    }

    // ---- 2. Spawn Placement (Graph-Repulsive Sequential Relocation) ---------

    void placeSpawns() {
        blanks_.reserve(blankCount_);
        forEachCell([&](int cell) noexcept {
            if (grid_[cell] == TILE_BLANK) blanks_.push_back(cell);
        });
        assert(static_cast<int>(blanks_.size()) == blankCount_);
        if (spawnCount_ == 0) return;

        // Precompute openness penalty (degree + local reach + tiny tie-break).
        openPen_.resize(paddedSize_);
        int maxReach = 1;
        std::ranges::fill(dist_, kInfDist);
        for (int start : blanks_) {
            dist_[queue_[0] = start] = 0;
            const int reach = flushBfs(1, kNearRadius);
            openPen_[start] = reach;
            maxReach = std::max(maxReach, reach);
            for (int c : std::span{queue_}.first(reach)) dist_[c] = kInfDist;
        }
        for (int c : blanks_) {
            const int deg = openDegree(c);
            openPen_[c] = (deg <= 1 ? 8.0 : (deg == 2 ? 1.2 : 0.0)) +
                          2.2 * (maxReach - openPen_[c]) / maxReach +
                          (terrainRng_.nextU32() >> 8) * 0x1p-36;
        }

        if (spawnCount_ == 1) {
            spawns_ = {std::ranges::min(
                blanks_, {}, [this](int c) noexcept { return openPen_[c]; })};
        } else {
            const double kappa =
                std::lerp(1.25, 2.15, terrainRng_.nextInt(1001) / 1000.0);
            const double targetDist =
                kappa *
                std::sqrt(static_cast<double>(blankCount_) / spawnCount_);
            constexpr int kTrials = 4;
            const int maxSweeps = spawnCount_ <= 32 ? 2 : 1;
            std::vector<int> cur(spawnCount_);
            double bestScore = std::numeric_limits<double>::infinity();

            for (int trial = 0; trial < kTrials; ++trial) {
                seedFarthestSpawns(cur);
                for (int sweep = 0; sweep < maxSweeps; ++sweep) {
                    const bool moved = relocateSpawns(cur, targetDist);
                    updateVoronoi(cur);
                    if (const double s = scoreSpawnLayout(cur, targetDist);
                        s + 1e-10 < bestScore) {
                        bestScore = s;
                        spawns_ = cur;
                    }
                    if (!moved) break;
                }
            }
        }
        assert(!spawns_.empty());
        updateVoronoi(spawns_);
        for (int sp : spawns_) grid_[sp] = TILE_SPAWN;
    }

    /// Expand queued `TILE_BLANK` seeds in `dist_` up to `maxDepth`.
    int flushBfs(int tail, int maxDepth = kInfDist) noexcept {
        for (int head = 0; head < tail; ++head) {
            const int cell = queue_[head];
            if (dist_[cell] == maxDepth) continue;
            const int nextDist = dist_[cell] + 1;
            for (int nb : neighbors(cell)) {
                if (grid_[nb] == TILE_BLANK && nextDist < dist_[nb]) {
                    dist_[nb] = nextDist;
                    queue_[tail++] = nb;
                }
            }
        }
        return tail;
    }

    /// Steep `1/d^2` repulsion below `targetDist`; gentle pull above it.
    static double pairPotential(int d, double targetDist) noexcept {
        assert(d > 0);
        if (d < targetDist) {
            const double r = targetDist / d;
            return r * r - 1.0;
        }
        const double r = (d - targetDist) / targetDist;
        return 0.55 * r * r;
    }

    void seedFarthestSpawns(std::vector<int>& spawns) noexcept {
        spawns[0] = blanks_[terrainRng_.nextInt(blankCount_)];
        std::ranges::fill(dist_, kInfDist);
        for (int i = 1; i < spawnCount_; ++i) {
            dist_[queue_[0] = spawns[i - 1]] = 0;
            flushBfs(1);
            spawns[i] = std::ranges::max(blanks_, {}, [this](int c) noexcept {
                return dist_[c] == 0 ? -1e9 : dist_[c] - 0.25 * openPen_[c];
            });
        }
    }

    /// Relocate each spawn sequentially against live graph distances to others.
    bool relocateSpawns(std::vector<int>& spawns, double targetDist) noexcept {
        bool moved = false;
        for (int i = 0; i < spawnCount_; ++i) {
            std::ranges::fill(dist_, kInfDist);
            int tail = 0;
            for (int j = 0; j < spawnCount_; ++j)
                if (j != i) dist_[queue_[tail++] = spawns[j]] = 0;
            const int total = flushBfs(tail);

            int bestCell = spawns[i], lastDist = 0;
            double repel = 0.0,
                   bestCost = std::numeric_limits<double>::infinity();
            for (int k = tail; k < total; ++k) {
                const int c = queue_[k];
                if (dist_[c] != lastDist) {
                    lastDist = dist_[c];
                    repel = pairPotential(lastDist, targetDist) * 10.0;
                    if (lastDist >= targetDist && repel >= bestCost) break;
                }
                if (const double cost = repel + openPen_[c]; cost < bestCost) {
                    bestCost = cost;
                    bestCell = c;
                }
            }
            if (bestCell != spawns[i]) {
                spawns[i] = bestCell;
                moved = true;
            }
        }
        return moved;
    }

    /// Multi-source BFS over blanks; updates `owner_`, `dist_`, and `regions_`.
    void updateVoronoi(const std::vector<int>& spawns) noexcept {
        std::ranges::fill(owner_, kNoOwner);
        std::ranges::fill(regions_, Region{});
        int tail = 0;
        for (int i = 0; i < spawnCount_; ++i) {
            const int sp = spawns[i];
            assert(grid_[sp] == TILE_BLANK && owner_[sp] == kNoOwner);
            owner_[sp] = i;
            dist_[queue_[tail++] = sp] = 0;
        }
        for (int head = 0; head < tail; ++head) {
            const int cell = queue_[head], own = owner_[cell];
            Region& reg = regions_[own];
            ++reg.area;
            if (dist_[cell] <= kNearRadius) ++reg.nearArea;
            for (int nb : neighbors(cell)) {
                if (grid_[nb] != TILE_BLANK) continue;
                if (owner_[nb] == kNoOwner) {
                    owner_[nb] = own;
                    dist_[queue_[tail++] = nb] = dist_[cell] + 1;
                } else if (owner_[nb] != own) {
                    const int gap = dist_[cell] + dist_[nb] + 1;
                    reg.nnDist = std::min(reg.nnDist, gap);
                    regions_[owner_[nb]].nnDist =
                        std::min(regions_[owner_[nb]].nnDist, gap);
                }
            }
        }
        assert(tail == blankCount_);
    }

    double scoreSpawnLayout(const std::vector<int>& spawns,
                            double targetDist) const noexcept {
        double openCost = 0.0, repelSum = 0.0;
        for (int sp : spawns) openCost += openPen_[sp] * 10.0;
        int totalNear = 0;
        for (const Region& reg : regions_) {
            assert(reg.nnDist < kInfDist);
            totalNear += reg.nearArea;
            repelSum += pairPotential(reg.nnDist, targetDist);
        }
        assert(totalNear > 0);
        const auto spread = [this](auto field) noexcept {
            const auto [lo, hi] =
                std::ranges::minmax(regions_ | std::views::transform(field));
            return static_cast<double>(hi - lo);
        };
        return openCost + 120.0 * repelSum / spawnCount_ +
               40.0 * spread(&Region::nnDist) / targetDist +
               70.0 * spread(&Region::area) * spawnCount_ / blankCount_ +
               35.0 * spread(&Region::nearArea) * spawnCount_ / totalNear;
    }

    // ---- 3. Decoration (Border POIs & Swamps) -------------------------------

    void decorate(bool placeSwamp, bool placeLookout, bool placeObservatory) {
        if (mountainCount_ > 0) {
            std::vector<BorderTile> border = collectBorderMountains();
            assert(!border.empty());
            const int n = static_cast<int>(border.size());

            placeBorderTiles(
                border, decorRng_.percentOf(n, 8, 16), TILE_CITY, false, true,
                6, [](const BorderTile& t) noexcept {
                    return (t.openDeg >= 2 ? 4 : 0) + (t.openDeg >= 3 ? 2 : 0) +
                           (t.spawnDist == 0 ? -6 : (t.spawnDist <= 6 ? 3 : 0));
                });
            if (placeLookout) {
                placeBorderTiles(
                    border, decorRng_.percentOf(n, 5, 10), TILE_LOOKOUT, true,
                    false, 6, [this](const BorderTile& t) noexcept {
                        return std::min(t.openDeg, 3) * 3 +
                               (hasNeighbor(t.cell, TILE_OBSTACLE) ? 0 : 6) +
                               (t.owner == kFrontierOwner ? 4 : 0);
                    });
            }
            if (placeObservatory) {
                placeBorderTiles(border, decorRng_.percentOf(n, 5, 10),
                                 TILE_OBSERVATORY, true, false, 5,
                                 [this](const BorderTile& t) noexcept {
                                     return longestSightRay(t.cell) * 2 +
                                            (t.owner == kFrontierOwner ? 3 : 0);
                                 });
            }
        }
        if (placeSwamp) placeSwamps();
    }

    std::vector<BorderTile> collectBorderMountains() const {
        std::vector<BorderTile> border;
        border.reserve(mountainCount_);
        forEachCell([&](int cell) noexcept {
            if (grid_[cell] != TILE_MOUNTAIN) return;
            BorderTile tile{.cell = cell};
            for (int nb : neighbors(cell)) {
                if (!isOpen(nb)) continue;
                ++tile.openDeg;
                tile.spawnDist = std::min(tile.spawnDist, dist_[nb]);
                if (const int nbOwner = owner_[nb];
                    nbOwner >= 0 && tile.owner != kFrontierOwner) {
                    tile.owner =
                        (tile.owner == kNoOwner || tile.owner == nbOwner)
                            ? nbOwner
                            : kFrontierOwner;
                }
            }
            if (tile.openDeg > 0) border.push_back(tile);
        });
        return border;
    }

    /// Score remaining border mountains (with `[0, jitter)` random tie-break)
    /// and place up to `targetCount` tiles of `type`, avoiding adjacency first
    /// and optionally balancing picks across per-player and frontier buckets.
    template <typename ScoreFn>
    void placeBorderTiles(std::vector<BorderTile>& border, int targetCount,
                          tile_type_e type, bool diagClump, bool fairBuckets,
                          int jitter, ScoreFn&& scoreFn) {
        if (targetCount == 0) return;
        std::erase_if(border, [this](const BorderTile& t) noexcept {
            return grid_[t.cell] != TILE_MOUNTAIN;
        });
        for (BorderTile& t : border)
            t.score = scoreFn(t) * 256 + decorRng_.nextInt(jitter * 256);
        std::ranges::sort(border, {}, [](const BorderTile& t) noexcept {
            return std::pair{-t.score, t.cell};
        });

        // Interleave frontier picks (4*f) with player-region picks ((2*k+1)*S).
        const int frontier = fairBuckets && spawnCount_ > 1 ? spawnCount_ : 0;
        const auto begin = border.cbegin(), end = border.cend();
        const auto buckets = std::views::iota(0, frontier + 1);
        std::vector<int> placedIn(frontier + 1, 0);
        std::vector cur(frontier + 1, begin);
        auto bucketOf = [&](const BorderTile& t) noexcept {
            return frontier && t.owner >= 0 ? t.owner : frontier;
        };

        for (int pass = 0, placed = 0; pass < 2 && placed < targetCount;
             ++pass) {
            if (pass) std::ranges::fill(cur, begin);
            while (placed < targetCount) {
                for (int b : buckets) {
                    const auto eligible = [&](const BorderTile& t) noexcept {
                        return bucketOf(t) == b &&
                               grid_[t.cell] == TILE_MOUNTAIN &&
                               (pass != 0 ||
                                !hasNeighbor(t.cell, type, diagClump));
                    };
                    cur[b] = std::ranges::find_if(cur[b], end, eligible);
                }
                const int b = std::ranges::min(buckets, {}, [&](int b) {
                    const long long q =
                        cur[b] == end   ? std::numeric_limits<long long>::max()
                        : !frontier     ? 0
                        : b == frontier ? 4LL * placedIn[b]
                                        : (2LL * placedIn[b] + 1) * frontier;
                    return std::pair{q, cur[b]};
                });
                if (cur[b] == end) break;
                grid_[cur[b]->cell] = type;
                ++cur[b];
                ++placedIn[b];
                ++placed;
            }
        }
    }

    /// Best open sightline (up to 7 tiles) projected from an open entry side.
    int longestSightRay(int cell) const noexcept {
        int best = 0;
        for (int d : dirs4_) {
            if (!isOpen(cell - d)) continue;
            int openSeen = 0;
            for (int step = 1, cur = cell + d;
                 step <= 7 && grid_[cur] != TILE_OBSTACLE; ++step, cur += d) {
                openSeen += isOpen(cur);
            }
            best = std::max(best, openSeen);
        }
        return best;
    }

    void placeSwamps() {
        std::erase_if(
            blanks_, [this](int c) noexcept { return grid_[c] != TILE_BLANK; });
        const int swampCount =
            decorRng_.percentOf(static_cast<int>(blanks_.size()), 8, 15);
        if (swampCount == 0) return;

        // Prefer tiles not immediately adjacent to spawns (dist >= 2).
        const auto near = std::ranges::stable_partition(
            blanks_, [this](int c) noexcept { return dist_[c] >= 2; });
        const auto far = std::span{blanks_.begin(), near.begin()};

        decorRng_.shuffle(far);
        if (swampCount > std::ssize(far)) decorRng_.shuffle(near);

        for (int c : std::span{blanks_}.first(swampCount))
            grid_[c] = TILE_SWAMP;
    }

    // ---- 4. Board Materialization -------------------------------------------

    Board buildBoard(bool cityState) {
        Board board(height_, width_);
        auto tiles = board.tiles();
        forEachCell([&](int cell) noexcept {
            const auto type = static_cast<tile_type_e>(grid_[cell]);
            Tile& tile = tiles[cell];
            tile.type = type;
            if (type == TILE_SPAWN) {
                tile.spawnTeam = 0;
            } else if (type == TILE_CITY) {
                tile.army = armyRng_.nextInt(40, 49);
            }
        });
        if (!cityState) return board;

        // Place one adjacent -1 starter city per spawn on an unclaimed blank.
        for (int sp : spawns_) {
            int cands[4], count = 0;
            for (int nb : neighbors(sp))
                if (grid_[nb] == TILE_BLANK) cands[count++] = nb;
            if (count > 0) {
                const int pick = cands[armyRng_.nextInt(count)];
                grid_[pick] = TILE_CITY;
                tiles[pick].type = TILE_CITY;
                tiles[pick].army = -1;
            }
        }
        return board;
    }
};

}  // namespace detail::mapgen

/// Maximum passable tiles generated for the given size and mountain density.
/// Preconditions: `width >= 2 && height >= 2`,
/// `0.0 <= mountainDensity <= MAX_MAPGEN_MOUNTAIN_DENSITY`.
inline long long maxPassableTilesForMapGen(int width, int height,
                                           double mountainDensity = 0.23) {
    return 1LL * width * height -
           detail::mapgen::mountainCountFor(width, height, mountainDensity);
}

/// Generate a connected, balanced random `Board`.
/// Preconditions: `width >= 2 && height >= 2`,
/// `0.0 <= mountainDensity <= MAX_MAPGEN_MOUNTAIN_DENSITY`,
/// `0 <= spawnCount <= maxPassableTilesForMapGen(width, height,
/// mountainDensity)`.
inline Board generateMap(int width, int height, int spawnCount,
                         std::uint64_t seed, bool cityState = false,
                         bool placeSwamp = false, bool placeLookout = false,
                         bool placeObservatory = false,
                         double mountainDensity = 0.23) {
    detail::mapgen::MapGenerator gen(width, height, spawnCount, mountainDensity,
                                     seed);
    return gen.generate(cityState, placeSwamp, placeLookout, placeObservatory);
}

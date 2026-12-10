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
 * Procedural random map generator.
 */

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numeric>
#include <utility>
#include <vector>

#include "board.hpp"
#include "tile.hpp"
#include "utils.hpp"

namespace detail {

constexpr std::uint64_t splitmix64(std::uint64_t& x) noexcept {
    std::uint64_t z = (x += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    z ^= z >> 31;
    return z ? z : 0x9E3779B97F4A7C15ull;
}

// xorshift64*
constexpr std::uint32_t fastRand(std::uint64_t& state) noexcept {
    state ^= state >> 12;
    state ^= state << 25;
    state ^= state >> 27;
    return (state * 0x2545F4914F6CDD1Dull) >> 32;
}

constexpr int uniformInclusive(std::uint64_t& state, int low,
                               int high) noexcept {
    const std::uint32_t span = static_cast<std::uint32_t>(high - low + 1);
    return low + static_cast<int>(fastRand(state) % span);
}

constexpr int uniformPercentageCount(std::uint64_t& state, int total,
                                     int lowPercent, int highPercent) noexcept {
    const int low = total * lowPercent / 100, high = total * highPercent / 100;
    return uniformInclusive(state, low, high);
}

inline long long targetMountainCount(long long totalTiles,
                                     double mountainDensity) {
    if (totalTiles <= 0) return 0;
    return std::clamp<long long>(
        static_cast<long long>(std::lround(totalTiles * mountainDensity)), 0,
        totalTiles * 3 / 5);
}

inline void partialShuffle(std::vector<int>& items, std::size_t count,
                           std::uint64_t& seed) noexcept {
    const std::size_t n = items.size();
    for (std::size_t i = 0; i < count && i + 1 < n; ++i) {
        const std::size_t j =
            i + static_cast<std::size_t>(fastRand(seed) % (n - i));
        std::swap(items[i], items[j]);
    }
}

class Generator {
   public:
    Generator(int width, int height, int spawnCount, std::uint64_t seed,
              bool cityState, bool placeSwamp, bool placeLookout,
              bool placeObservatory, double mountainDensity)
        : width_(width),
          height_(height),
          totalTiles_(width_ > 0 && height_ > 0 ? width_ * height_ : 0),
          outputSpawnCount_(std::clamp(spawnCount, 0, totalTiles_)),
          searchSpawnCount_(std::max(outputSpawnCount_, 1)),
          cityState_(cityState),
          placeSwamp_(placeSwamp),
          placeLookout_(placeLookout),
          placeObservatory_(placeObservatory),
          mountainDensity_(mountainDensity),
          grid_(totalTiles_, TILE_BLANK),
          bestGrid_(totalTiles_, TILE_BLANK),
          visited_(totalTiles_, 0),
          isCandidate_(totalTiles_, 0),
          customQueue_(totalTiles_),
          minDistFps_(totalTiles_),
          curDist_(totalTiles_),
          owner_(totalTiles_),
          area_(searchSpawnCount_),
          sumRow_(searchSpawnCount_),
          sumCol_(searchSpawnCount_),
          count_(searchSpawnCount_),
          minDistSq_(searchSpawnCount_),
          erosionCandidates_(totalTiles_),
          neighbors_(totalTiles_) {
        maxConnectedComponent_.reserve(totalTiles_);
        spawns_.reserve(searchSpawnCount_);
        bestSpawns_.reserve(searchSpawnCount_);
        searchSeed_ = splitmix64(seed);
        decorateSeed_ = splitmix64(seed);
        cityArmySeed_ = splitmix64(seed);
    }

    Board run() {
        if (width_ <= 0 || height_ <= 0) {
            return Board(std::max(height_, 0), std::max(width_, 0));
        }

        generateBasicTerrain();
        decorateBorderMountains();
        placeSwamps();
        return buildBoard();
    }

   private:
    static constexpr int kNumCandidates = 96;
    static constexpr int kMaxAttempts = kNumCandidates * 8;
    static constexpr double kComponentPenaltyWeight = 60.0;
    static constexpr std::pair<int, int> kDirections[4] = {
        {-1, 0}, {1, 0}, {0, -1}, {0, 1}};

    constexpr bool inBounds(int row, int col) const noexcept {
        return row >= 0 && row < height_ && col >= 0 && col < width_;
    }

    void updateMinSpawnDistances(int start) noexcept {
        int head = 0, tail = 0;
        customQueue_[tail++] = start;
        minDistFps_[start] = 0;
        while (head < tail) {
            const int u = customQueue_[head++];
            for (int v : neighbors_[u]) {
                if (v < 0 || minDistFps_[v] <= minDistFps_[u] + 1) continue;
                minDistFps_[v] = minDistFps_[u] + 1;
                customQueue_[tail++] = v;
            }
        }
    }

    void generateBasicTerrain() {
        const int maxFeasibleMountains = totalTiles_ - searchSpawnCount_;
        const int targetMountains =
            std::min(static_cast<int>(
                         targetMountainCount(totalTiles_, mountainDensity_)),
                     maxFeasibleMountains);

        const double baseMargin = 0.06;
        double bestScore = 1e15;

        for (int cand = 0; cand < kMaxAttempts &&
                           (cand < kNumCandidates || bestSpawns_.empty());
             ++cand) {
            std::ranges::fill(grid_, TILE_BLANK);

            const double currentMargin =
                baseMargin +
                static_cast<double>(fastRand(searchSeed_) % 50) / 1000.0;
            int initialMountains =
                targetMountains + static_cast<int>(totalTiles_ * currentMargin);
            initialMountains = std::min(
                {initialMountains, totalTiles_ * 3 / 4, maxFeasibleMountains});

            int currentMountains = 0;
            while (currentMountains < initialMountains) {
                int row = static_cast<int>(fastRand(searchSeed_) % height_),
                    col = static_cast<int>(fastRand(searchSeed_) % width_);
                const int idx = row * width_ + col;
                if (grid_[idx] != TILE_BLANK) continue;

                grid_[idx] = TILE_MOUNTAIN;
                ++currentMountains;

                const int blobSize =
                    1 + static_cast<int>(fastRand(searchSeed_) % 5);
                int curRow = row, curCol = col;
                for (int step = 1;
                     step < blobSize && currentMountains < initialMountains;
                     ++step) {
                    const auto [dr, dc] =
                        kDirections[fastRand(searchSeed_) % 4];
                    curRow += dr;
                    curCol += dc;
                    if (!inBounds(curRow, curCol)) break;

                    const int curIdx = curRow * width_ + curCol;
                    if (grid_[curIdx] != TILE_BLANK) break;
                    grid_[curIdx] = TILE_MOUNTAIN;
                    ++currentMountains;
                }
            }

            if (currentMountains > targetMountains) {
                int candidateTail = 0;
                std::ranges::fill(isCandidate_, 0);
                for (int i = 0; i < totalTiles_; ++i) {
                    if (grid_[i] != TILE_MOUNTAIN) continue;
                    const int row = i / width_, col = i % width_;
                    for (auto [dr, dc] : kDirections) {
                        const int nr = row + dr, nc = col + dc;
                        if (!inBounds(nr, nc)) continue;
                        const int v = nr * width_ + nc;
                        if (grid_[v] != TILE_BLANK) continue;
                        erosionCandidates_[candidateTail++] = i;
                        isCandidate_[i] = 1;
                        break;
                    }
                }

                while (currentMountains > targetMountains &&
                       candidateTail > 0) {
                    const int pick =
                        static_cast<int>(fastRand(searchSeed_) % candidateTail);
                    const int u = erosionCandidates_[pick];
                    erosionCandidates_[pick] =
                        erosionCandidates_[--candidateTail];
                    isCandidate_[u] = 0;

                    if (grid_[u] != TILE_MOUNTAIN) continue;

                    grid_[u] = TILE_BLANK;
                    --currentMountains;
                    const int row = u / width_, col = u % width_;
                    for (auto [dr, dc] : kDirections) {
                        const int nr = row + dr, nc = col + dc;
                        if (!inBounds(nr, nc)) continue;
                        const int v = nr * width_ + nc;
                        if (grid_[v] != TILE_MOUNTAIN || isCandidate_[v])
                            continue;
                        isCandidate_[v] = 1;
                        erosionCandidates_[candidateTail++] = v;
                    }
                }
            }

            maxConnectedComponent_.clear();
            int connectedComponentCount = 0;
            std::ranges::fill(visited_, 0);
            for (int i = 0; i < totalTiles_; ++i) {
                if (grid_[i] != TILE_BLANK || visited_[i]) continue;
                ++connectedComponentCount;

                int head = 0, tail = 0;
                customQueue_[tail++] = i;
                visited_[i] = 1;
                while (head < tail) {
                    const int u = customQueue_[head++];
                    const int row = u / width_, col = u % width_;
                    // Cache passable neighbors for the remaining searches.
                    for (int d = 0; d < 4; ++d) {
                        const auto [dr, dc] = kDirections[d];
                        const int nr = row + dr, nc = col + dc;
                        const int v =
                            inBounds(nr, nc) &&
                                    grid_[nr * width_ + nc] == TILE_BLANK
                                ? nr * width_ + nc
                                : -1;
                        neighbors_[u][d] = v;
                        if (v < 0 || visited_[v]) continue;
                        visited_[v] = 1;
                        customQueue_[tail++] = v;
                    }
                }

                if (tail > static_cast<int>(maxConnectedComponent_.size())) {
                    maxConnectedComponent_.assign(customQueue_.begin(),
                                                  customQueue_.begin() + tail);
                }
            }
            if (static_cast<int>(maxConnectedComponent_.size()) <
                searchSpawnCount_)
                continue;

            spawns_.clear();
            spawns_.push_back(
                maxConnectedComponent_[fastRand(searchSeed_) %
                                       maxConnectedComponent_.size()]);
            std::ranges::fill(minDistFps_, std::numeric_limits<int>::max());

            for (int k = 1; k < searchSpawnCount_; ++k) {
                updateMinSpawnDistances(spawns_.back());
                int bestVertex = std::ranges::max(
                    maxConnectedComponent_, {},
                    [&](int u) noexcept { return minDistFps_[u]; });
                spawns_.push_back(bestVertex);
            }

            for (int iter = 0; iter < 2; ++iter) {
                std::ranges::fill(owner_, -1);
                std::ranges::fill(count_, 0);
                std::ranges::fill(sumRow_, 0);
                std::ranges::fill(sumCol_, 0);

                int head = 0, tail = 0;
                for (int i = 0; i < searchSpawnCount_; ++i) {
                    owner_[spawns_[i]] = i;
                    customQueue_[tail++] = spawns_[i];
                }

                while (head < tail) {
                    const int u = customQueue_[head++];
                    const int owner = owner_[u];
                    const int row = u / width_, col = u % width_;
                    ++count_[owner];
                    sumRow_[owner] += row;
                    sumCol_[owner] += col;
                    for (int v : neighbors_[u]) {
                        if (v < 0 || owner_[v] != -1) continue;
                        owner_[v] = owner;
                        customQueue_[tail++] = v;
                    }
                }

                for (int i = 0; i < searchSpawnCount_; ++i) {
                    if (count_[i] == 0) continue;
                    sumRow_[i] /= count_[i];
                    sumCol_[i] /= count_[i];
                }
                std::ranges::fill(minDistSq_,
                                  std::numeric_limits<long long>::max());
                for (int v : maxConnectedComponent_) {
                    const int i = owner_[v];
                    if (i < 0 || count_[i] == 0) continue;
                    const long long dr = v / width_ - sumRow_[i];
                    const long long dc = v % width_ - sumCol_[i];
                    const long long distSq = dr * dr + dc * dc;
                    if (distSq < minDistSq_[i]) {
                        minDistSq_[i] = distSq;
                        spawns_[i] = v;
                    }
                }
            }

            std::ranges::fill(owner_, -1);
            std::ranges::fill(area_, 0);

            int head = 0, tail = 0;
            for (int i = 0; i < searchSpawnCount_; ++i) {
                owner_[spawns_[i]] = i;
                curDist_[spawns_[i]] = 0;
                customQueue_[tail++] = spawns_[i];
            }

            int minPairwiseDistance = std::numeric_limits<int>::max();
            while (head < tail) {
                const int u = customQueue_[head++];
                const int owner = owner_[u];
                ++area_[owner];
                for (int v : neighbors_[u]) {
                    if (v < 0) continue;

                    if (owner_[v] == -1) {
                        curDist_[v] = curDist_[u] + 1;
                        owner_[v] = owner;
                        customQueue_[tail++] = v;
                    } else if (owner_[v] != owner) {
                        minPairwiseDistance = std::min(
                            minPairwiseDistance, curDist_[u] + curDist_[v] + 1);
                    }
                }
            }

            const auto [minArea, maxArea] = std::ranges::minmax(area_);

            int spawnPenalty = 0;
            for (int spawn : spawns_) {
                int openNeighbors = 0;
                for (int v : neighbors_[spawn]) openNeighbors += v >= 0;
                if (openNeighbors <= 1)
                    spawnPenalty += 500;
                else if (openNeighbors == 2)
                    spawnPenalty += 50;
            }

            const double averageArea =
                static_cast<double>(maxConnectedComponent_.size()) /
                static_cast<double>(searchSpawnCount_);
            const double areaPenalty =
                static_cast<double>(maxArea - minArea) / averageArea;
            const double componentPenalty =
                static_cast<double>(connectedComponentCount - 1) *
                kComponentPenaltyWeight;
            const double errorPenalty =
                std::abs(currentMountains - targetMountains) * 500.0;
            const double score = areaPenalty * 100.0 - minPairwiseDistance +
                                 spawnPenalty + componentPenalty + errorPenalty;
            if (score >= bestScore) continue;

            bestScore = score;
            bestGrid_.swap(grid_);
            bestSpawns_.swap(spawns_);
        }

        if (bestSpawns_.empty()) {
            std::ranges::fill(bestGrid_, TILE_BLANK);
            std::iota(customQueue_.begin(), customQueue_.end(), 0);
            partialShuffle(customQueue_, searchSpawnCount_, searchSeed_);
            bestSpawns_.assign(customQueue_.begin(),
                               customQueue_.begin() + searchSpawnCount_);
        }

        grid_.swap(bestGrid_);
        for (int i = 0;
             i < outputSpawnCount_ && i < static_cast<int>(bestSpawns_.size());
             ++i) {
            grid_[bestSpawns_[i]] = TILE_SPAWN;
        }
    }

    void decorateBorderMountains() {
        std::vector<int> borderMountains;
        borderMountains.reserve(totalTiles_);
        for (int i = 0; i < totalTiles_; ++i) {
            if (grid_[i] != TILE_MOUNTAIN) continue;
            const int row = i / width_, col = i % width_;
            for (auto [dr, dc] : kDirections) {
                const int nr = row + dr, nc = col + dc;
                if (!inBounds(nr, nc)) continue;
                const tile_type_e type = grid_[nr * width_ + nc];
                if (type != TILE_BLANK && type != TILE_SPAWN) continue;
                borderMountains.push_back(i);
                break;
            }
        }

        if (borderMountains.empty()) return;

        const int availableBorderMountains =
            static_cast<int>(borderMountains.size());
        const int lookoutCount =
            placeLookout_ ? uniformPercentageCount(
                                decorateSeed_, availableBorderMountains, 5, 10)
                          : 0;
        const int observatoryCount =
            placeObservatory_
                ? uniformPercentageCount(decorateSeed_,
                                         availableBorderMountains, 5, 10)
                : 0;
        const int cityCount = uniformPercentageCount(
            decorateSeed_, availableBorderMountains, 10, 20);

        partialShuffle(borderMountains, borderMountains.size(), decorateSeed_);

        std::size_t offset = 0;
        for (int i = 0; i < lookoutCount; ++i)
            grid_[borderMountains[offset++]] = TILE_LOOKOUT;
        for (int i = 0; i < observatoryCount; ++i)
            grid_[borderMountains[offset++]] = TILE_OBSERVATORY;
        for (int i = 0; i < cityCount; ++i)
            grid_[borderMountains[offset++]] = TILE_CITY;
    }

    void placeSwamps() {
        if (!placeSwamp_) return;

        std::vector<int> blankTiles;
        blankTiles.reserve(totalTiles_);
        for (int i = 0; i < totalTiles_; ++i)
            if (grid_[i] == TILE_BLANK) blankTiles.push_back(i);

        const int swampCount = uniformPercentageCount(
            decorateSeed_, static_cast<int>(blankTiles.size()), 8, 15);
        if (swampCount <= 0) return;

        partialShuffle(blankTiles, swampCount, decorateSeed_);
        for (int i = 0; i < swampCount; ++i) grid_[blankTiles[i]] = TILE_SWAMP;
    }

    Board buildBoard() {
        Board board(height_, width_);
        for (int row = 0; row < height_; ++row) {
            for (int col = 0; col < width_; ++col) {
                Tile& tile = board.tileAt(row + 1, col + 1);
                const tile_type_e type = grid_[row * width_ + col];
                tile = Tile(-1, type, 0);
                if (type == TILE_SPAWN) {
                    tile.spawnTeam = 0;
                } else if (type == TILE_CITY) {
                    tile.army = uniformInclusive(cityArmySeed_, 40, 49);
                }
            }
        }
        if (cityState_) {
            const int spawnCount = std::min(
                outputSpawnCount_, static_cast<int>(bestSpawns_.size()));
            for (int i = 0; i < spawnCount; ++i) {
                const int u = bestSpawns_[i];
                const int row = u / width_, col = u % width_;
                std::array<int, 4> candidates;
                int candidateCount = 0;
                for (auto [dr, dc] : kDirections) {
                    const int nr = row + dr, nc = col + dc;
                    if (!inBounds(nr, nc)) continue;
                    if (board.tileAt(nr + 1, nc + 1).type == TILE_BLANK) {
                        candidates[candidateCount++] = nr * width_ + nc;
                    }
                }
                if (candidateCount > 0) {
                    const int pick =
                        candidates[fastRand(cityArmySeed_) % candidateCount];
                    Tile& cityTile =
                        board.tileAt(pick / width_ + 1, pick % width_ + 1);
                    cityTile.type = TILE_CITY;
                    cityTile.army = -1;
                }
            }
        }
        return board;
    }

    int width_, height_, totalTiles_, outputSpawnCount_, searchSpawnCount_;
    bool cityState_, placeSwamp_, placeLookout_, placeObservatory_;
    double mountainDensity_;

    std::uint64_t searchSeed_, decorateSeed_, cityArmySeed_;

    std::vector<tile_type_e> grid_, bestGrid_;
    std::vector<std::uint8_t> visited_, isCandidate_;
    std::vector<int> customQueue_, maxConnectedComponent_, minDistFps_,
        curDist_, owner_, area_;
    std::vector<long long> sumRow_, sumCol_, count_, minDistSq_;
    std::vector<int> spawns_, bestSpawns_, erosionCandidates_;
    std::vector<std::array<int, 4>> neighbors_;
};

}  // namespace detail

inline long long maxPassableTilesForMapGen(int width, int height,
                                           double mountainDensity = 0.25) {
    if (width <= 0 || height <= 0) return 0;
    const long long total = static_cast<long long>(width) * height;
    return total - detail::targetMountainCount(total, mountainDensity);
}

inline Board generateMap(int width, int height, int spawnCount,
                         std::uint64_t seed, bool cityState = false,
                         bool placeSwamp = false, bool placeLookout = false,
                         bool placeObservatory = false,
                         double mountainDensity = 0.25) {
    return detail::Generator(width, height, spawnCount, seed, cityState,
                             placeSwamp, placeLookout, placeObservatory,
                             mountainDensity)
        .run();
}

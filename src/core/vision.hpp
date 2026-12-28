// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

/**
 * @file vision.hpp
 *
 * LocalGen Module: core
 *
 * Vision System
 *
 * Computes per-player hard and soft visibility masks and projects boards into
 * player-specific BoardViews.
 */

#include <algorithm>
#include <bit>
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <utility>
#include <vector>

#include "board.hpp"
#include "modifiers.hpp"
#include "tile.hpp"
#include "utils.hpp"

/// Per-game visibility state and BoardView projector.
///
/// Only persistent visibility planes (`vision` and Fading Smog `softVision`)
/// live on `Vision`, so copying a `Vision` or `GameState` snapshot carries no
/// temporary scratch buffers.
class Vision {
   public:
    using mask_t = uint16_t;

    /// Reusable temporary working buffers for `Vision::update()`.
    struct Scratch {
        std::vector<mask_t> plane;
        std::vector<mask_t> softReach;
        std::vector<pos_t> softFrontier;
        std::vector<pos_t> litTiles;
        pos_t height = 0;
        pos_t width = 0;
    };

   protected:
    // Visibility is stored as a 16-bit player bitmask (`mask_t`) per tile
    // across the padded `(height + 2) x (width + 2)` grid (border padding is
    // 0); under Fading Smog a second plane `[totalSize, 2 * totalSize)` holds
    // persistent soft-vision memory.
    static constexpr std::pair<int, int> kDirs[4] = {
        {-1, 0}, {1, 0}, {0, -1}, {0, 1}};

    std::vector<mask_t> vision;

    /// Bitmask for `player`, or `0` if neutral (`-1`).
    static constexpr mask_t playerBit(index_t player) noexcept {
        assert(player >= -1 && player < 16);
        return uint32_t(0x8000) >> (15 - player);
    }

    /// Branchless all-ones (`0xFFFF`) or all-zeros (`0x0000`) mask.
    static constexpr mask_t maskIf(bool cond) noexcept {
        return mask_t(0) - mask_t(cond);
    }

    // ---- Hard Vision Helpers ------------------------------------------------

    /// Grant `mask` hard vision within `radius` of `(cx, cy)`.
    /// `diamond`: L1 Manhattan diamond vs L-inf Chebyshev square.
    template <int radius, bool diamond>
    void addRadiusVision(const Board& board, mask_t mask, pos_t cx,
                         pos_t cy) noexcept {
        const pos_t height = board.getHeight(), width = board.getWidth();
        const pos_t stride = board.stride();
        const pos_t xEnd = std::min(cx + radius, height);
        for (pos_t x = std::max(cx - radius, 1); x <= xEnd; ++x) {
            const pos_t span = diamond ? radius - std::abs(x - cx) : radius;
            const pos_t rowBase = x * stride;
            const pos_t tEnd = rowBase + std::min(cy + span, width);
            for (pos_t t = rowBase + std::max(cy - span, 1); t <= tEnd; ++t)
                vision[t] |= mask;
        }
    }

    /// Dilate `scratch.plane` by 1 step in all 8 directions into `vision`.
    void dilateHardVision(const Board& board, const Scratch& scratch) noexcept {
        const pos_t height = board.getHeight(), width = board.getWidth();
        const pos_t stride = board.stride();
        const mask_t* __restrict s = scratch.plane.data();
        mask_t* __restrict v = vision.data();
        for (pos_t x = 1; x <= height; ++x) {
            for (pos_t y = 1, t = x * stride + 1; y <= width; ++y, ++t) {
                v[t] |= s[t - stride - 1] | s[t - stride] | s[t - stride + 1] |
                        s[t - 1] | s[t] | s[t + 1] | s[t + stride - 1] |
                        s[t + stride] | s[t + stride + 1];
            }
        }
    }

    /// Grant cross-shaped hard vision around `(x, y)` to orthogonal neighbors.
    /// Extend it to 5x5 for the uncontested leader in adjacent army totals.
    void addLookoutVision(const Board& board, pos_t x, pos_t y) noexcept {
        army_t adjacentArmies[16] = {};
        uint32_t adjacentMask = 0;
        for (auto [dx, dy] : kDirs) {
            const Tile& nb = board.tileAt(x + dx, y + dy);
            if (nb.occupier < 0) continue;
            adjacentArmies[nb.occupier] += nb.army;
            adjacentMask |= uint32_t{1} << nb.occupier;
        }
        if (!adjacentMask) return;
        addRadiusVision<1, true>(board, static_cast<mask_t>(adjacentMask), x,
                                 y);

        mask_t leaderMask = 0;
        army_t largest = -2;
        army_t runnerUp = -2;  // -2 < (any positive integer) * 66 / 100 - 1
        for (uint32_t m = adjacentMask; m; m &= m - 1) {
            const army_t army = adjacentArmies[std::countr_zero(m)];
            if (army > largest) {
                leaderMask = static_cast<mask_t>(m & -m);
                runnerUp = largest;
                largest = army;
            } else if (army > runnerUp) {
                runnerUp = army;
            }
        }

        if (runnerUp < largest * 66 / 100 - 1) {
            addRadiusVision<2, false>(board, leaderMask, x, y);
        }
    }

    /// Project a 7-tile hard-vision ray across `(x, y)` away from each
    /// occupied orthogonal neighbor.
    void addObservatoryVision(const Board& board, pos_t x, pos_t y) noexcept {
        const pos_t height = board.getHeight(), width = board.getWidth();
        const pos_t stride = board.stride();
        const pos_t center = x * stride + y;
        for (auto [dx, dy] : kDirs) {
            const index_t player = board.tileAt(x - dx, y - dy).occupier;
            if (player == -1) continue;
            const mask_t mask = 1 << player;
            const pos_t edgeDist = dx ? (dx > 0 ? height - x : x - 1)
                                      : (dy > 0 ? width - y : y - 1);
            const pos_t range = std::min<pos_t>(7, edgeDist);
            const pos_t stepOffset = dx * stride + dy;
            for (pos_t k = 0, t = center; k <= range; ++k, t += stepOffset) {
                vision[t] |= mask;
            }
        }
    }

    /// Recompute hard vision specialized for the active vision modifiers.
    template <bool watchtower, bool mistyVeil>
    void updateHardVision(const Board& board, std::size_t totalSize,
                          Scratch& scratch) {
        const pos_t height = board.getHeight(), width = board.getWidth();
        const pos_t stride = board.stride();
        const Tile* map = board.tiles().data();
        mask_t* __restrict plane = scratch.plane.data();
        scratch.litTiles.clear();
        std::fill_n(vision.data(), totalSize, mask_t{0});

        for (pos_t x = 1; x <= height; ++x) {
            for (pos_t y = 1, t = x * stride + 1; y <= width; ++y, ++t) {
                const Tile& tile = map[t];
                const mask_t owner = playerBit(tile.occupier);

                plane[t] = owner;
                if constexpr (mistyVeil) vision[t] |= owner;

                if (tile.lit) scratch.litTiles.push_back(t);

                if (tile.type == TILE_LOOKOUT && tile.occupier == -1) {
                    addLookoutVision(board, x, y);
                } else if (tile.type == TILE_OBSERVATORY &&
                           tile.occupier == -1) {
                    addObservatoryVision(board, x, y);
                } else if constexpr (watchtower) {
                    if (!isCityLikeTile(tile.type)) continue;
                    if (owner) addRadiusVision<4, true>(board, owner, x, y);
                    // Under Misty Veil, reveal cities to adjacent owners
                    // (border padding has occupier == -1, which maps to 0).
                    if constexpr (mistyVeil) {
                        vision[t] |= playerBit(map[t - stride].occupier) |
                                     playerBit(map[t + stride].occupier) |
                                     playerBit(map[t - 1].occupier) |
                                     playerBit(map[t + 1].occupier);
                    }
                }
            }
        }

        if constexpr (!mistyVeil) dilateHardVision(board, scratch);
    }

    // ---- Soft Vision (Fading Smog) Helpers ----------------------------------

    /// Bitwise OR of the 4 orthogonal neighbors of `t` in `plane`.
    static constexpr mask_t orthoMask(const mask_t* plane, pos_t t,
                                      pos_t stride) noexcept {
        return plane[t - stride] | plane[t + stride] | plane[t - 1] |
               plane[t + 1];
    }

    /// Prune soft vision to 4-connected components rooted at owned territory
    /// (blocked by enemy territory), optionally expanding by 1 orthogonal step.
    void updateSoftVision(const Board& board, bool expand, Scratch& scratch) {
        const pos_t height = board.getHeight(), width = board.getWidth();
        const pos_t stride = board.stride();
        const std::size_t totalSize = board.tiles().size();
        const pos_t end = static_cast<pos_t>(totalSize) - stride;
        mask_t* __restrict vis = vision.data();
        mask_t* __restrict soft = vis + totalSize;
        mask_t* __restrict pass = scratch.plane.data();
        mask_t* __restrict reach = scratch.softReach.data();
        auto knownVision = [vis, soft](pos_t t) noexcept {
            return vis[t] ? vis[t] : soft[t];
        };
        scratch.softFrontier.clear();

        // 1. Seed owned tiles (`pass[t]` holds `owner` from updateHardVision)
        //    and sweep forward (top-left to bottom-right).
        for (pos_t t = stride + 1; t < end - 1; ++t) {
            if (const mask_t owner = pass[t]) {
                pass[t] = 0;
                reach[t] = owner;
                continue;
            }
            const mask_t known = knownVision(t);
            pass[t] = known;
            reach[t] = known ? known & (reach[t - stride] | reach[t - 1]) : 0;
        }

        // 2. Sweep backward (bottom-right to top-left) and queue reverse turns.
        for (pos_t t = end - 2; t > stride; --t) {
            const mask_t known = pass[t];
            if (!known) continue;
            const pos_t below = t + stride, right = t + 1;
            const mask_t added =
                known & (reach[below] | reach[right]) & ~reach[t];
            if (!added) continue;
            reach[t] |= added;

            if (added & ((pass[below] & ~reach[below]) |
                         (pass[right] & ~reach[right]))) {
                scratch.softFrontier.push_back(t);
            }
        }

        // 3. Flood-fill any remaining winding paths.
        while (!scratch.softFrontier.empty()) {
            const pos_t t = scratch.softFrontier.back();
            scratch.softFrontier.pop_back();
            const mask_t curReach = reach[t];
            for (pos_t nb : {t - stride, t + stride, t - 1, t + 1}) {
                const mask_t added = curReach & pass[nb] & ~reach[nb];
                if (added) {
                    reach[nb] |= added;
                    scratch.softFrontier.push_back(nb);
                }
            }
        }

        // 4. Every 25 half-turns, expand connected soft vision by 1 step.
        if (expand) {
            const Tile* map = board.tiles().data();
            for (pos_t t = stride; t < end; ++t) {
                pass[t] =
                    reach[t] & soft[t] & maskIf(!isImpassableTile(map[t].type));
            }
            for (pos_t x = 1; x <= height; ++x) {
                for (pos_t y = 1, t = x * stride + 1; y <= width; ++y, ++t) {
                    soft[t] |= orthoMask(pass, t, stride);
                }
            }
        }

        // 5. Commit pruned soft vision and merge into final vision.
        for (pos_t t = stride; t < end; ++t) {
            const mask_t next = knownVision(t) & orthoMask(reach, t, stride);
            soft[t] = next;
            vis[t] |= next;
        }
    }

   public:
    /// Recompute player visibility after a board update using caller-owned
    /// reusable `scratch` buffers.
    void update(const Board& board, const Modifiers& modifiers,
                index_t playerCount, turn_t halfTurn, Scratch& scratch) {
        assert(isValidModifiers(modifiers));
        assert(0 < playerCount && playerCount <= 16);
        const mask_t allPlayers = (uint32_t(1) << playerCount) - 1;
        const pos_t height = board.getHeight(), width = board.getWidth();
        const std::size_t totalSize = board.tiles().size();
        const std::size_t wantedSize =
            modifiers.fadingSmog ? totalSize * 2 : totalSize;
        if (vision.size() != wantedSize) {
            vision.assign(wantedSize, 0);
            halfTurn = 0;
        }

        if (modifiers.crystalClear) {
            const pos_t stride = board.stride();
            if (halfTurn == 0 || vision[stride + 1] != allPlayers) {
                std::fill_n(vision.data(), totalSize, mask_t{0});
                for (pos_t x = 1; x <= height; ++x)
                    std::fill_n(vision.data() + x * stride + 1, width,
                                allPlayers);
            }
            return;
        }

        if (scratch.height != height || scratch.width != width) {
            scratch.plane.assign(totalSize, 0);
            scratch.softReach.clear();
            scratch.height = height;
            scratch.width = width;
        }

        if (modifiers.watchtower)
            modifiers.mistyVeil
                ? updateHardVision<true, true>(board, totalSize, scratch)
                : updateHardVision<true, false>(board, totalSize, scratch);
        else
            modifiers.mistyVeil
                ? updateHardVision<false, true>(board, totalSize, scratch)
                : updateHardVision<false, false>(board, totalSize, scratch);

        if (modifiers.fadingSmog) {
            if (halfTurn == 0)
                std::copy_n(vision.data(), totalSize,
                            vision.data() + totalSize);
            else {
                scratch.softReach.resize(totalSize);
                updateSoftVision(board, halfTurn % 25 == 0, scratch);
            }
        }

        for (pos_t t : scratch.litTiles) vision[t] = allPlayers;
    }

    /// Convenience overload allocating a temporary scratch workspace.
    void update(const Board& board, const Modifiers& modifiers,
                index_t playerCount, turn_t halfTurn = 0) {
        Scratch scratch;
        update(board, modifiers, playerCount, halfTurn, scratch);
    }

    /// Tile visibility check for a player.
    constexpr bool visible(const Board& board, pos_t x, pos_t y,
                           index_t player) const noexcept {
        assert(board.isValidPos(x, y));
        const pos_t t = x * board.stride() + y;
        return vision[t] >> player & 1;
    }

    /// Same as above, but using %Coord.
    constexpr bool visible(const Board& board, const Coord& pos,
                           index_t player) const noexcept {
        return visible(board, pos.x, pos.y, player);
    }

    /// Populate the union view of all players selected in `playerMask` into
    /// `boardView` (bit `i` corresponds to player `i`).
    /// `boardView` must have the same dimensions as `board`.
    constexpr void unionView(const Board& board, uint16_t playerMask,
                             BoardView& boardView) const {
        const pos_t height = board.getHeight(), width = board.getWidth();
        assert(boardView.getHeight() == height &&
               boardView.getWidth() == width);
        const pos_t stride = board.stride();
        const Tile* __restrict src = board.tiles().data();
        TileView* __restrict dst = boardView.tiles().data();
        const mask_t* __restrict vis = vision.data();
        for (pos_t x = 1; x <= height; ++x) {
            for (pos_t y = 1, t = x * stride + 1; y <= width; ++y, ++t)
                dst[t].updateFrom(src[t], (vis[t] & playerMask) != 0);
        }
    }

    /// Return the union view of all players selected in `playerMask`.
    constexpr BoardView unionView(const Board& board,
                                  uint16_t playerMask) const {
        BoardView boardView(board.getHeight(), board.getWidth());
        unionView(board, playerMask, boardView);
        return boardView;
    }

    /// Populate a player's view of `board` into `boardView`.
    constexpr void view(const Board& board, index_t player,
                        BoardView& boardView) const {
        unionView(board, playerBit(player), boardView);
    }

    /// Return a player's view of `board`.
    constexpr BoardView view(const Board& board, index_t player) const {
        BoardView boardView(board.getHeight(), board.getWidth());
        view(board, player, boardView);
        return boardView;
    }

    /// Return a single tile's view for `player`.
    constexpr TileView view(const Board& board, index_t player, pos_t x,
                            pos_t y) const noexcept {
        return {board.tileAt(x, y), visible(board, x, y, player)};
    }

    /// Same as above, but using %Coord.
    constexpr TileView view(const Board& board, index_t player,
                            Coord pos) const noexcept {
        return {board.tileAt(pos), visible(board, pos, player)};
    }

    /// Return a full (unobstructed) view of `board`.
    static constexpr BoardView fullView(const Board& board) {
        const pos_t height = board.getHeight(), width = board.getWidth();
        BoardView boardView(height, width);
        const pos_t stride = board.stride();
        const auto srcTiles = board.tiles();
        const auto dstTiles = boardView.tiles();
        for (pos_t x = 1; x <= height; ++x) {
            for (pos_t y = 1, t = x * stride + 1; y <= width; ++y, ++t)
                dstTiles[t].updateFrom(srcTiles[t], true);
        }
        return boardView;
    }
};

// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

/**
 * @file tile.hpp
 *
 * LocalGen Module: core
 *
 * Tiles
 *
 * Tiles are basic elements of map boards.
 */

#include <cassert>

#include "utils.hpp"

inline constexpr int TILE_TYPE_COUNT = 8;

/// Tile types.
enum tile_type_e : int8_t {
    /// Normal tile types.
    TILE_SPAWN = 0,
    TILE_BLANK = 1,
    TILE_MOUNTAIN = 2,
    TILE_CITY = 3,
    TILE_SWAMP = 4,
    TILE_DESERT = 5,
    TILE_LOOKOUT = 6,
    TILE_OBSERVATORY = 7,

    /// Mountains, cities, lookouts, and observatories
    /// appear as 'obstacles' if not visible.
    TILE_OBSTACLE = 8,
    /// Once a general is captured, it will turn into a city while still
    /// displayed blank.
    TILE_CAPTURED_GENERAL = 9,

    /// Tile aliases
    TILE_GENERAL = TILE_SPAWN,
    TILE_PLAIN = TILE_BLANK,
    TILE_NEUTRAL = TILE_BLANK
};

constexpr bool isImpassableTile(tile_type_e type) noexcept {
    return type == TILE_MOUNTAIN || type == TILE_LOOKOUT ||
           type == TILE_OBSERVATORY;
}

constexpr bool isCityLikeTile(tile_type_e type) noexcept {
    return type == TILE_CITY || type == TILE_GENERAL ||
           type == TILE_CAPTURED_GENERAL;
}

/// Information of a single tile.
struct Tile {
    index_t occupier = -1;  // -1 stands for unoccupied
    tile_type_e type = TILE_BLANK;
    bool lit = false;
    uint16_t spawnTeam = 0;
    army_t army = 0;

    constexpr bool operator==(const Tile&) const noexcept = default;
};

/// Tile information visible to a specific player.
struct TileView {
    index_t occupier = -1;
    tile_type_e type = TILE_BLANK;
    bool visible = false;
    army_t army = 0;

    constexpr TileView() noexcept = default;
    constexpr bool operator==(const TileView&) const = default;
    constexpr TileView(const Tile& tile, bool vis) noexcept {
        updateFrom(tile, vis);
    }

    /// Tile information + visibility -> TileView
    constexpr void updateFrom(const Tile& tile, bool vis) noexcept {
        assert(tile.type >= TILE_SPAWN && tile.type <= TILE_CAPTURED_GENERAL);
        if ((visible = vis)) {
            occupier = tile.occupier;
            type = tile.type == TILE_CAPTURED_GENERAL ? TILE_CITY : tile.type;
            army = tile.army;
        } else {
            // 4-bit fog projection LUT for TILE_SPAWN(0)..CAPTURED_GENERAL(9).
            constexpr uint64_t kFogTypes = 0x1888548811ULL;
            occupier = -1;
            type =
                static_cast<tile_type_e>((kFogTypes >> (tile.type * 4)) & 0xFu);
            army = 0;
        }
    }
};

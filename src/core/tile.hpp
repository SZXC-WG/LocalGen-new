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

#include "utils.hpp"

inline constexpr int TILE_TYPE_COUNT = 8;

/// Tile types.
enum tile_type_e {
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
    union {
        army_t army = 0;     // for regular tiles
        unsigned spawnTeam;  // for spawn tiles
    };
    bool lit = false;

    constexpr Tile() noexcept = default;
    constexpr Tile(index_t occupier, tile_type_e type, army_t army,
                   bool lit = false) noexcept
        : occupier(occupier), type(type), army(army), lit(lit) {}
};

/// Tile information visible to a specific player.
struct TileView {
    bool visible = false;
    index_t occupier = -1;
    tile_type_e type = TILE_BLANK;
    army_t army = 0;

    constexpr TileView() noexcept = default;
    constexpr bool operator==(const TileView&) const = default;
    constexpr TileView(const Tile& tile, bool vis) noexcept {
        updateFrom(tile, vis);
    }

    /// Tile information + visibility -> TileView
    constexpr void updateFrom(const Tile& tile, bool vis) noexcept {
        if ((visible = vis)) {
            occupier = tile.occupier;
            type = tile.type == TILE_CAPTURED_GENERAL ? TILE_CITY : tile.type;
            army = tile.army;
        } else {
            occupier = -1;
            switch (tile.type) {
                case TILE_SPAWN:
                case TILE_CAPTURED_GENERAL: type = TILE_BLANK; break;
                case TILE_MOUNTAIN:
                case TILE_CITY:
                case TILE_LOOKOUT:
                case TILE_OBSERVATORY:      type = TILE_OBSTACLE; break;
                default:                    type = tile.type;
            }
            army = 0;
        }
    }
};

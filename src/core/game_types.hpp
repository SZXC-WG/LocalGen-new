// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: MIT

#pragma once

#include <cstdint>

using index_t = std::int32_t;
using army_t = std::int64_t;
using pos_t = std::int32_t;
using turn_t = std::uint32_t;

inline constexpr pos_t dx[5] = {0, -1, 0, 1, 0};
inline constexpr pos_t dy[5] = {0, 0, -1, 0, 1};
constexpr int LEN_ZIP = 100005, CHAR_AD = 48;
constexpr int SKPORT = 14514;
constexpr index_t MAX_PLAYERS = 16;
/// Maximum map width and height.
constexpr pos_t MAX_MAP_SIZE = 100;
/// Upper bound for the in-game speed control and received speed settings.
constexpr int MAX_GAME_SPEED = 1000;
constexpr turn_t MAX_REPLAY_TURNS = 1000000;

enum tile_type_e {
    TILE_PLAIN = 0,
    TILE_SWAMP = 1,
    TILE_MOUNTAIN = 2,
    TILE_GENERAL = 3,
    TILE_CITY = 4,
    TILE_DESERT = 5,
    TILE_LOOKOUT = 6,
    TILE_OBSERVATORY = 7,

    TILE_OBSTACLE = -1,  // obstacle: unseen mountain or city
};

enum special_map_id_e {
    MAP_RANDOM_ID = 1,
    MAP_STANDARD_ID = 2,
    MAP_SP_MAZE_ID = 3,
    MAP_MR_MAZE_ID = 4,
    MAP_SP_SMAZE_ID = 5,
    MAP_MR_SMAZE_ID = 6,
    MAP_CITY_ID = 7,
    MAP_PLAIN_ID = 8,
};

/**
 * @brief Struct saving the coordinate of a player's focused tile.
 */
struct Coord {
    pos_t x, y;
    Coord() = default;
    Coord(pos_t x, pos_t y) : x(x), y(y) {};
};
inline bool operator==(Coord a, Coord b) { return a.x == b.x && a.y == b.y; }
inline bool operator!=(Coord a, Coord b) { return a.x != b.x || a.y != b.y; }
inline Coord operator+(Coord a, Coord b) { return Coord(a.x + b.x, a.y + b.y); }
inline Coord operator-(Coord a, Coord b) { return Coord(a.x - b.x, a.y - b.y); }
inline bool operator<(Coord a, Coord b) {
    return a.x < b.x || (a.x == b.x && a.y < b.y);
}
inline bool operator>(Coord a, Coord b) {
    return a.x > b.x || (a.x == b.x && a.y > b.y);
}
inline bool operator<=(Coord a, Coord b) {
    return a.x < b.x || (a.x == b.x && a.y <= b.y);
}
inline bool operator>=(Coord a, Coord b) {
    return a.x > b.x || (a.x == b.x && a.y >= b.y);
}

/* tile type: 0->plain, 1->swamp, 2->mountain, 3->general, 4->city, 5->desert,
 * 6->lookout, 7->observatory */
/* only for v5 and before */

/**
 * @brief Struct saving the basic information of a tile.
 */
struct Tile {
    index_t player; /* the player who holds this tile */
    int type;       /* the tile's type */
    army_t army;    /* count of army on this tile */
    bool lit;       /* whether the tile is lighted(lit) */
};

/**
 * @brief Struct giving player correct view of a tile.
 */
struct TileView {
    bool visible;   /* whether the tile is visible */
    index_t player; /* the player who holds this tile; -1 for not seen */
    int type;       /* the tile's type; -1 for obstacle */
    army_t army;    /* count of army on this tile; if not seen, set to 0 */
                    // no lit field 'cause it's useless
};

/**
 * @brief Struct saving a player move (in game).
 */
struct Move {
    index_t id;             // player id of move
    Coord from;             // coordinate from
    Coord to;               // coordinate to
    bool takeHalf = false;  // send floor(army / 2) instead of army - 1
};

namespace game {
/**
 * @brief One player's statistics for the current half-turn.
 */
struct turnStatS {
    index_t id;
    int plain, city, mount, swamp, desert;
    army_t army;
    Coord focus, position;
    inline int totalLand() const {
        return plain + city + mount + swamp + desert;
    }
    /**
     * @brief Army at the player's current position, read from the board.
     *
     * @param tileOwner owner of the tile at position
     * @param tileArmy army on the tile at position
     */
    inline army_t armyInHand(index_t tileOwner, army_t tileArmy) const {
        if (tileOwner != id) return 0;
        return tileArmy;
    }
};
}  // namespace game

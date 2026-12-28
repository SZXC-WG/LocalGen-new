// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

/**
 * @file move.hpp
 *
 * LocalGen Module: core
 *
 * Moves
 *
 * Moves are basic operations of players.
 */

#include "utils.hpp"

/// Move types.
/// Set value for priority settings.
enum class MoveType : uint8_t {
    EMPTY = 0,
    SURRENDER = 1,
    MOVE_ARMY = 2,
};

/// Stores a single move: `from` -> `to`.
struct Move {
    Coord from, to;
    MoveType type = MoveType::EMPTY;
    bool takeHalf = false;

    constexpr Move() noexcept = default;
    explicit constexpr Move(MoveType type) noexcept : type(type) {}
    constexpr Move(MoveType type, Coord from, Coord to, bool takeHalf) noexcept
        : from(from), to(to), type(type), takeHalf(takeHalf) {}
};

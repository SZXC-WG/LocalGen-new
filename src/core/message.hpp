// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

/**
 * @file message.hpp
 *
 * LocalGen Module: core
 *
 * Game Event Messages
 *
 * Defines the GameEvent and GameMessage data structures.
 */

#include <cstdint>
#include <string>
#include <variant>

#include "utils.hpp"  // For index_t, turn_t

// Win Message
struct GameMessageWin {
    index_t winner;
};

// Capture Message
struct GameMessageCapture {
    index_t capturer;
    index_t captured;
};

// Surrender Message
struct GameMessageSurrender {
    index_t player;
};

// Chat Text Message
struct GameMessageText {
    index_t sender;
    std::string text;
};

// The data variant
using GameMessageData = std::variant<GameMessageWin, GameMessageCapture,
                                     GameMessageSurrender, GameMessageText>;

// The complete Event wrapper
struct GameEvent {
    turn_t halfTurn = 0;
    GameMessageData data;

    constexpr turn_t turn() const noexcept { return halfTurn >> 1; }
    constexpr uint8_t halfTurnPhase() const noexcept {
        return static_cast<uint8_t>(halfTurn & 1u);
    }
};

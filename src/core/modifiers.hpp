// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

/**
 * @file modifiers.hpp
 *
 * LocalGen Module: core
 *
 * Game Modifiers
 *
 * Each modifier is an independent boolean, disabled by default.
 */

#include <cstdint>
#include <iterator>

struct Modifiers {
    // Vision modifiers
    bool watchtower = false;
    bool mistyVeil = false;
    bool crystalClear = false;
    bool fadingSmog = false;

    // Behavioral modifiers
    bool leapfrog = false;
    bool cityState = false;
    bool defenseless = false;
    bool defection = false;
    bool slippery = false;

    // Display modifiers
    bool silentWar = false;
};

struct ModifierDescriptor {
    bool Modifiers::* field;
    const char* name;
    uint32_t bit;
};

inline constexpr ModifierDescriptor MODIFIER_DESCRIPTORS[] = {
    {&Modifiers::watchtower, "Watchtower", 1u << 0},
    {&Modifiers::mistyVeil, "Misty Veil", 1u << 1},
    {&Modifiers::crystalClear, "Crystal Clear", 1u << 2},
    {&Modifiers::fadingSmog, "Fading Smog", 1u << 3},
    {&Modifiers::leapfrog, "Leapfrog", 1u << 4},
    {&Modifiers::cityState, "City State", 1u << 5},
    {&Modifiers::defenseless, "Defenseless", 1u << 6},
    {&Modifiers::defection, "Defection", 1u << 7},
    {&Modifiers::slippery, "Slippery", 1u << 8},
    {&Modifiers::silentWar, "Silent War", 1u << 9},
};

inline constexpr uint32_t VALID_MODIFIER_MASK =
    (1u << std::size(MODIFIER_DESCRIPTORS)) - 1u;

constexpr uint32_t packModifiers(const Modifiers& mod) noexcept {
    uint32_t mask = 0;
    for (const auto& desc : MODIFIER_DESCRIPTORS) {
        if (mod.*(desc.field)) mask |= desc.bit;
    }
    return mask;
}

constexpr Modifiers unpackModifiers(uint32_t mask) noexcept {
    Modifiers mod;
    for (const auto& desc : MODIFIER_DESCRIPTORS) {
        mod.*(desc.field) = (mask & desc.bit) != 0;
    }
    return mod;
}

constexpr bool isValidModifiers(const Modifiers& mod) noexcept {
    return !(mod.crystalClear &&
             (mod.watchtower || mod.mistyVeil || mod.fadingSmog));
}

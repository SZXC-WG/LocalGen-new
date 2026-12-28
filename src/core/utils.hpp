// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

/**
 * @file utils.hpp
 *
 * LocalGen Module: core
 *
 * Utility functions and definitions
 */

#include <bit>
#include <cassert>
#include <compare>
#include <cstdint>
#include <utility>

// Common type aliases

using index_t = int32_t;
using army_t = int64_t;
using pos_t = int32_t;
using turn_t = uint32_t;
using speed_t = double;

// Coordinate definition & operations

struct Coord {
    pos_t x = 0, y = 0;
    auto operator<=>(const Coord&) const = default;
    constexpr Coord operator+(Coord r) const noexcept {
        return {x + r.x, y + r.y};
    }
};

/// Helper for std::visit
template <class... Ts>
struct overloaded : Ts... {
    using Ts::operator()...;
};

/// Deterministic 256-bit SFC64 PRNG with stream IDs.
class Sfc64 {
    std::uint64_t a_, b_, c_, counter_ = 1;

   public:
    explicit constexpr Sfc64(std::uint64_t seed,
                             std::uint64_t stream = 0) noexcept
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

    constexpr void shuffle(auto&& items) noexcept(
        noexcept(std::swap(items[0], items[0]))) {
        for (int i = static_cast<int>(items.size()) - 1; i > 0; --i)
            std::swap(items[i], items[nextInt(i + 1)]);
    }
};

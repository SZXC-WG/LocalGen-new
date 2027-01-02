// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: MIT

#pragma once

#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <span>
#include <type_traits>
#include <vector>

namespace web::wire {

using Bytes = std::vector<char>;

constexpr std::uint16_t PROTOCOL_VERSION = 3;
constexpr std::uint32_t MAX_FRAME_SIZE = 8u * 1024u * 1024u;

enum Message : std::uint8_t {
    HELLO = 1,
    WELCOME = 2,
    REJECT = 3,
    STATE = 4,
    MOVE = 5,
    LEAVE = 6,
};

/// Append an integer in the protocol's little-endian byte order.
template <std::integral T>
inline void writeValue(Bytes& out, T value) {
    static_assert(!std::is_same_v<T, bool>);
    using Unsigned = std::make_unsigned_t<T>;
    Unsigned bits = static_cast<Unsigned>(value);
    for (std::size_t i = 0; i < sizeof(T); ++i) {
        out.push_back(static_cast<char>(bits & static_cast<Unsigned>(0xFFu)));
        bits >>= 8;
    }
}

/// Decode a little-endian integer; the caller guarantees enough bytes.
template <std::integral T>
inline T readValueFrom(std::span<const char> bytes) {
    static_assert(!std::is_same_v<T, bool>);
    using Unsigned = std::make_unsigned_t<T>;
    Unsigned value = 0;
    for (std::size_t i = 0; i < sizeof(T); ++i)
        value |= static_cast<Unsigned>(static_cast<unsigned char>(bytes[i]))
                 << (8 * i);
    return std::bit_cast<T>(value);
}

struct Reader {
    std::span<const char> remaining;
    explicit Reader(std::span<const char> bytes) : remaining(bytes) {}

    template <std::integral T>
    bool readValue(T& value) {
        if (remaining.size() < sizeof(T)) return false;
        value = readValueFrom<T>(remaining);
        remaining = remaining.subspan(sizeof(T));
        return true;
    }
    bool atEnd() const noexcept { return remaining.empty(); }
};

Bytes makeFrame(std::uint8_t type, std::span<const char> payload);

/// 0 = need more data, 1 = one frame removed, -1 = malformed stream.
int takeFrame(Bytes& in, std::uint8_t& type, Bytes& payload);

}  // namespace web::wire

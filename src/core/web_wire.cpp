// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: MIT

#include "web_wire.h"

namespace web::wire {

Bytes makeFrame(std::uint8_t type, std::span<const char> payload) {
    Bytes frame;
    frame.reserve(5 + payload.size());
    writeValue<std::uint32_t>(frame,
                              static_cast<std::uint32_t>(payload.size() + 1));
    frame.push_back(static_cast<char>(type));
    frame.insert(frame.end(), payload.begin(), payload.end());
    return frame;
}

int takeFrame(Bytes& in, std::uint8_t& type, Bytes& payload) {
    if (in.size() < 4) return 0;
    const std::uint32_t len =
        readValueFrom<std::uint32_t>(std::span<const char>(in).first<4>());
    if (len < 1 || len > MAX_FRAME_SIZE) return -1;
    const std::size_t frameSize = 4 + static_cast<std::size_t>(len);
    if (in.size() < frameSize) return 0;
    const std::span<const char> frame(in.data(), frameSize);
    type = static_cast<std::uint8_t>(frame[4]);
    payload.assign(frame.begin() + 5, frame.end());
    in.erase(in.begin(), in.begin() + static_cast<std::ptrdiff_t>(frameSize));
    return 1;
}

}  // namespace web::wire

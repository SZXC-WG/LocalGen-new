// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: MIT

#include "config.h"

#include "../version.h"

namespace config {

SerializedConfig serialize(const app::Config& appConfig,
                           const game::Config& gameConfig) {
    SerializedConfig buf{};
    std::size_t cursor = 0;
    auto put = [&](std::uint16_t value) { buf[cursor++] = value; };
    auto putText = [&](const std::wstring& text, std::size_t width) {
        for (std::size_t i = 0; i < width; ++i)
            put(i < text.size() ? static_cast<std::uint16_t>(text[i])
                                : std::uint16_t{0});
        put(static_cast<std::uint16_t>(L'\n'));
    };
    put(static_cast<std::uint16_t>((static_cast<unsigned>(VER_BUILD) >> 16) &
                                   0xFFFFu));
    put(static_cast<std::uint16_t>(VER_BUILD & 0xFFFFu));
    putText(appConfig.userName, 16);
    put(static_cast<std::uint16_t>(gameConfig.enableGodPower));
    put(static_cast<std::uint16_t>(appConfig.defaultPlayerNum));
    put(static_cast<std::uint16_t>(appConfig.defaultSpeed));
    put(static_cast<std::uint16_t>(appConfig.defaultUserId));
    put(static_cast<std::uint16_t>(appConfig.enableGongSound));
    put(static_cast<std::uint16_t>(L'\n'));
    putText(appConfig.replayFileName, 50);
    put(static_cast<std::uint16_t>(appConfig.enableBetaTag));
    put(static_cast<std::uint16_t>(appConfig.socketPort));
    put(static_cast<std::uint16_t>(L'\n'));
    putText(appConfig.mainFontName, 30);
    // build 2365+ settings
    put(static_cast<std::uint16_t>(appConfig.tileMinFontSize));
    put(static_cast<std::uint16_t>(appConfig.tileMaxFontSize));
    put(static_cast<std::uint16_t>(L'\n'));
    put(static_cast<std::uint16_t>(appConfig.enableAnalysisInGame));
    put(static_cast<std::uint16_t>(gameConfig.mode));
    put(static_cast<std::uint16_t>(L'\n'));
    put(static_cast<std::uint16_t>(gameConfig.modifier.Leapfrog));
    put(static_cast<std::uint16_t>(gameConfig.modifier.CityState));
    put(static_cast<std::uint16_t>(gameConfig.modifier.MistyVeil));
    put(static_cast<std::uint16_t>(gameConfig.modifier.SilentWar));
    put(static_cast<std::uint16_t>(gameConfig.modifier.SuburbPlain));
    put(static_cast<std::uint16_t>(gameConfig.modifier.DeepSwamp));
    put(static_cast<std::uint16_t>(gameConfig.modifier.NeutralResist));
    put(static_cast<std::uint16_t>(gameConfig.modifier.Watchtower));
    put(static_cast<std::uint16_t>(L'\n'));
    return buf;
}

}  // namespace config

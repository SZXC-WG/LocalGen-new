// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: MIT

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace game {
enum class Mode : std::uint8_t { NORMAL, CITY, LAND };

struct Modifiers {
    bool Leapfrog = false;  // unavailable in modes other than NORMAL
    bool CityState = false;
    bool MistyVeil = false;
    bool SilentWar = false;
    bool Watchtower = false;
    bool DeepSwamp = false;
    bool SuburbPlain = false;
    bool NeutralResist = false;
};

/// Configuration that affects the rules of one game.
class Config {
   public:
    bool enableGodPower = false;  // god power - originated from v1.0.0 bug

    /**
     * NORMAL: 普通
     * CITY: 城邦，只要 CITY > 0 即可为国
     * LAND: 社稷江山，只要 TOT > 0 即可为国
     */
    Mode mode = Mode::NORMAL;
    std::array<std::int16_t, 3> plainRate = {25, 25, 2};
    Modifiers modifier;
};

inline Config config;
}  // namespace game

namespace app {
/// Configuration shared by every game in the application.
class Config {
   public:
    std::wstring userName{
        (std::wstring(L"Anonymous") + std::wstring(16, 0)).c_str(), 16};
    std::uint16_t defaultPlayerNum = 2;
    std::uint16_t defaultSpeed = 1;
    std::uint16_t defaultUserId = 1;  // for player color
    bool enableGongSound = true;
    std::wstring replayFileName{
        (std::wstring(L"replay") + std::wstring(50, 0)).c_str(), 50};
    bool enableBetaTag = true;         // currently no change allowed
    std::uint16_t socketPort = 14514;  // no change allowed
    std::wstring mainFontName{
        (std::wstring(L"Quicksand") + std::wstring(30, 0)).c_str(), 30};
    std::uint16_t tileMinFontSize = 8;
    std::uint16_t tileMaxFontSize = 18;
    bool enableAnalysisInGame = true;
};

inline Config config;
}  // namespace app

namespace config {
/// Settings wire format: 125 little-endian 16-bit units, 250 bytes on disk.
inline constexpr std::size_t SETTINGS_SERIALIZED_SIZE = 125;
using SerializedConfig = std::array<std::uint16_t, SETTINGS_SERIALIZED_SIZE>;

SerializedConfig serialize(const app::Config& appConfig,
                           const game::Config& gameConfig);
}  // namespace config

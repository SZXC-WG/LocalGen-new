/* This is LGset.hpp file of LocalGen.                                   */
/* Copyright (c) 2024 SZXC Work Group; All rights reserved.              */
/* Developers: http://github.com/SZXC-WG                                 */
/* Project: http://github.com/SZXC-WG/LocalGen-new                       */
/*                                                                       */
/* This project is licensed under the MIT license. That means you can    */
/* download, use and share a copy of the product of this project. You    */
/* may modify the source code and make contribution to it too. But, you  */
/* must print the copyright information at the front of your product.    */
/*                                                                       */
/* The full MIT license this project uses can be found here:             */
/* http://github.com/SZXC-WG/LocalGen-new/blob/main/LICENSE.md           */

#ifndef LGSET_HPP_
#define LGSET_HPP_

#include "LGdef.hpp"

#include <filesystem>

namespace config {

inline SerializedConfig serialize(const app::Config& appConfig,
                                  const game::Config& gameConfig) {
    SerializedConfig buf{};
    std::size_t cursor = 0;
    auto put = [&](std::uint16_t value) { buf[cursor++] = value; };
    auto putText = [&](const wstring& text, std::size_t width) {
        for (std::size_t i = 0; i < width; ++i)
            put(i < text.size() ? static_cast<std::uint16_t>(text[i])
                                : std::uint16_t{0});
        put(static_cast<std::uint16_t>(L'\n'));
    };
    put(static_cast<std::uint16_t>(
        (static_cast<unsigned>(VER_BUILD) >> 16) & 0xFFFFu));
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
inline bool createIfMissing() {
    const auto path = std::filesystem::path(configFile);
    std::error_code error;
    if (std::filesystem::exists(path, error) || error) return false;
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    return static_cast<bool>(file);
}
inline void load(app::Config& appConfig, game::Config& gameConfig) {
    if (createIfMissing()) save(appConfig, gameConfig);
    std::array<std::uint8_t, SETTINGS_SERIALIZED_SIZE * sizeof(std::uint16_t)>
        raw{};
    std::ifstream file(std::filesystem::path(configFile), std::ios::binary);
    if (!file) {
        ui::notice::toast(L"SETTINGS", L"Open File Failed", 3);
        return;
    }
    file.read(reinterpret_cast<char*>(raw.data()),
              static_cast<std::streamsize>(raw.size()));
    if (!file ||
        file.gcount() != static_cast<std::streamsize>(raw.size())) {
        ui::notice::toast(L"SETTINGS", L"Reading setting file failed", 3);
        return;
    }
    SerializedConfig buf{};
    for (std::size_t i = 0; i < buf.size(); ++i)
        buf[i] = static_cast<std::uint16_t>(
            raw[i * 2] | (static_cast<std::uint16_t>(raw[i * 2 + 1]) << 8));
    const int n = static_cast<int>(buf.size());
    int i = 0, storedBuild = 0;
    storedBuild = (static_cast<int>(buf[0]) << 16) | buf[1];
    i = 2;
    appConfig.userName.clear();
    while (i < n && buf[i++] != L'\n')
        appConfig.userName.push_back(static_cast<wchar_t>(buf[i - 1]));
    appConfig.userName.resize(16);
    gameConfig.enableGodPower = buf[i++];
    appConfig.defaultPlayerNum = buf[i++];
    appConfig.defaultSpeed = static_cast<std::uint16_t>(
        min(static_cast<int>(buf[i++]), MAX_GAME_SPEED));
    appConfig.defaultUserId = buf[i++];
    appConfig.enableGongSound = buf[i++];
    ++i;  // L'\n'
    appConfig.replayFileName.clear();
    while (i < n && buf[i++] != L'\n')
        appConfig.replayFileName.push_back(
            static_cast<wchar_t>(buf[i - 1]));
    appConfig.replayFileName.resize(50);
    appConfig.enableBetaTag = buf[i++];
    appConfig.socketPort = buf[i++];
    ++i;  // L'\n'
    appConfig.mainFontName.clear();
    while (i < n && buf[i++] != L'\n')
        appConfig.mainFontName.push_back(static_cast<wchar_t>(buf[i - 1]));
    appConfig.mainFontName.resize(30);
    if (storedBuild <= 2365) return;  // build 2365+ settings
    appConfig.tileMinFontSize = buf[i++];
    appConfig.tileMaxFontSize = buf[i++];
    if (storedBuild <= 2619) return;  // build 2619+ settings
    ++i;                          // L'\n'
    appConfig.enableAnalysisInGame = buf[i++];
    switch (buf[i++]) {
        case static_cast<std::uint16_t>(game::Mode::CITY):
            gameConfig.mode = game::Mode::CITY;
            break;
        case static_cast<std::uint16_t>(game::Mode::LAND):
            gameConfig.mode = game::Mode::LAND;
            break;
        default:
            gameConfig.mode = game::Mode::NORMAL;
            break;
    }
    if (storedBuild <= 2630) return;  // build 2630+ settings
    ++i;                          // L'\n'
    gameConfig.modifier.Leapfrog = buf[i++];
    gameConfig.modifier.CityState = buf[i++];
    gameConfig.modifier.MistyVeil = buf[i++];
    gameConfig.modifier.SilentWar = buf[i++];
    if (storedBuild <= 2746) return;  // build 2746+ settings
    gameConfig.modifier.SuburbPlain = buf[i++];
    gameConfig.modifier.DeepSwamp = buf[i++];
    gameConfig.modifier.NeutralResist = buf[i++];
    if (storedBuild <= 2962) return;  // build 2962+ settings
    gameConfig.modifier.Watchtower = buf[i++];
    ++i;  // L'\n'
}
inline void save(const app::Config& appConfig,
                 const game::Config& gameConfig) {
    const SerializedConfig buf = serialize(appConfig, gameConfig);
    std::array<std::uint8_t, SETTINGS_SERIALIZED_SIZE * sizeof(std::uint16_t)>
        raw{};
    for (std::size_t i = 0; i < buf.size(); ++i) {
        raw[i * 2] = static_cast<std::uint8_t>(buf[i] & 0xFFu);
        raw[i * 2 + 1] = static_cast<std::uint8_t>(buf[i] >> 8);
    }
    const auto path = std::filesystem::path(configFile);
    auto tempPath = path;
    tempPath += L".tmp";
    std::ofstream file(tempPath, std::ios::binary | std::ios::trunc);
    if (!file) {
        ui::notice::toast(
            L"SETTINGS",
            L"Open File Failed", 3);
        return;
    }
    file.write(reinterpret_cast<const char*>(raw.data()),
               static_cast<std::streamsize>(raw.size()));
    file.flush();
    if (!file) {
        ui::notice::toast(
            L"SETTINGS",
            L"Writing setting file failed", 3);
        std::error_code error;
        std::filesystem::remove(tempPath, error);
        return;
    }
    file.close();
    std::error_code error;
    std::filesystem::rename(tempPath, path, error);
    if (error) {
        ui::notice::toast(
            L"SETTINGS",
            L"Writing setting file failed", 3);
        std::filesystem::remove(tempPath, error);
        return;
    }
    const auto attributes = GetFileAttributesW(path.c_str());
    if (attributes != INVALID_FILE_ATTRIBUTES)
        SetFileAttributesW(path.c_str(), attributes | FILE_ATTRIBUTE_HIDDEN);
}
}  // namespace config

#endif  // LGSET_HPP_

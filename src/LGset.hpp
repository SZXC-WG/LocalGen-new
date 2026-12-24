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

namespace LGset {

inline vector<wchar_t> serialize(const app::Config& appConfig,
                                 const game::Config& gameConfig) {
    vector<wchar_t> buf;
    buf.push_back(VER_BUILD >> 16);
    buf.push_back(VER_BUILD & ((1u << 16) - 1u));
    for (wchar_t wch : appConfig.userName) buf.push_back(wch);
    buf.push_back(L'\n');
    buf.push_back(gameConfig.enableGodPower);
    buf.push_back(appConfig.defaultPlayerNum);
    buf.push_back(appConfig.defaultSpeed);
    buf.push_back(appConfig.defaultUserId);
    buf.push_back(appConfig.enableGongSound);
    buf.push_back(L'\n');
    for (wchar_t wch : appConfig.replayFileName) buf.push_back(wch);
    buf.push_back(L'\n');
    buf.push_back(appConfig.enableBetaTag);
    buf.push_back(appConfig.socketPort);
    buf.push_back(L'\n');
    for (wchar_t wch : appConfig.mainFontName) buf.push_back(wch);
    buf.push_back(L'\n');
    // build 2365+ settings
    buf.push_back(appConfig.blockMinFontSize);
    buf.push_back(appConfig.blockMaxFontSize);
    buf.push_back(L'\n');
    buf.push_back(appConfig.enableAnalysisInGame);
    buf.push_back(gameConfig.gameMode);
    buf.push_back(L'\n');
    buf.push_back(gameConfig.modifier.Leapfrog);
    buf.push_back(gameConfig.modifier.CityState);
    buf.push_back(gameConfig.modifier.MistyVeil);
    buf.push_back(gameConfig.modifier.SilentWar);
    buf.push_back(gameConfig.modifier.SuburbPlain);
    buf.push_back(gameConfig.modifier.DeepSwamp);
    buf.push_back(gameConfig.modifier.NeutralResist);
    buf.push_back(gameConfig.modifier.Watchtower);
    buf.push_back(L'\n');
    return buf;
}
inline bool createIfMissing() {
    /* CHECK WHETHER THE SETTING FILE EXISTS */ {
        WIN32_FIND_DATAW findData;
        HANDLE findHandle = FindFirstFileW(configFile.c_str(), &findData);
        if (findHandle == INVALID_HANDLE_VALUE &&
            GetLastError() == ERROR_FILE_NOT_FOUND) {
            HANDLE fileHandle =
                CreateFileW(configFile.c_str(), 0, 0, nullptr, CREATE_ALWAYS,
                            FILE_ATTRIBUTE_HIDDEN, nullptr);
            CloseHandle(fileHandle);
            return true;
        } else
            CloseHandle(findHandle);
    }
    return false;
}
inline void load(app::Config& appConfig, game::Config& gameConfig) {
    const size_t serializedLength =
        serialize(appConfig, gameConfig).size();
    if (createIfMissing()) save(appConfig, gameConfig);
    HANDLE fileHandle =
        CreateFileW(configFile.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                    OPEN_EXISTING, FILE_ATTRIBUTE_HIDDEN, nullptr);
    if (fileHandle == INVALID_HANDLE_VALUE)
        LGnotice::toast(
            L"SETTINGS",
            L"Open File Failed: CODE " + to_wstring(GetLastError()), 3);
    vector<wchar_t> buf(serializedLength * 2, 0);
    DWORD bytesRead = 0;
    bool f = ReadFile(fileHandle, buf.data(), serializedLength * sizeof(wchar_t),
                      &bytesRead, nullptr);
    CloseHandle(fileHandle);
    if (!f || bytesRead < serializedLength * sizeof(wchar_t)) {
        LGnotice::toast(
            L"SETTINGS",
            L"Reading setting file failed: CODE " + to_wstring(GetLastError()),
            3);
        return;
    }
    const int n = static_cast<int>(serializedLength);
    int i = 0, storedBuild = 0;
    storedBuild = (buf[0] << 16) | buf[1];
    i = 2;
    appConfig.userName.clear();
    while (i < n && buf[i++] != L'\n')
        appConfig.userName.push_back(buf[i - 1]);
    appConfig.userName.resize(16);
    gameConfig.enableGodPower = buf[i++];
    appConfig.defaultPlayerNum = buf[i++];
    appConfig.defaultSpeed = static_cast<unsigned short>(
        min(static_cast<int>(buf[i++]), MAX_GAME_SPEED));
    appConfig.defaultUserId = buf[i++];
    appConfig.enableGongSound = buf[i++];
    buf[i++];  // L'\n'
    appConfig.replayFileName.clear();
    while (i < n && buf[i++] != L'\n')
        appConfig.replayFileName.push_back(buf[i - 1]);
    appConfig.replayFileName.resize(50);
    appConfig.enableBetaTag = buf[i++];
    appConfig.socketPort = buf[i++];
    buf[i++];  // L'\n'
    appConfig.mainFontName.clear();
    while (i < n && buf[i++] != L'\n')
        appConfig.mainFontName.push_back(buf[i - 1]);
    appConfig.mainFontName.resize(30);
    if (storedBuild <= 2365) return;  // build 2365+ settings
    appConfig.blockMinFontSize = buf[i++];
    appConfig.blockMaxFontSize = buf[i++];
    if (storedBuild <= 2619) return;  // build 2619+ settings
    buf[i++];                     // L'\n'
    appConfig.enableAnalysisInGame = buf[i++];
    gameConfig.gameMode = buf[i++];
    if (storedBuild <= 2630) return;  // build 2630+ settings
    buf[i++];                     // L'\n'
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
    buf[i++];  // L'\n'
}
inline void save(const app::Config& appConfig,
                 const game::Config& gameConfig) {
    vector<wchar_t> buf = serialize(appConfig, gameConfig);
    HANDLE fileHandle =
        CreateFileW(configFile.c_str(), GENERIC_WRITE, FILE_SHARE_WRITE, nullptr,
                    OPEN_ALWAYS, FILE_ATTRIBUTE_HIDDEN, nullptr);
    if (fileHandle == INVALID_HANDLE_VALUE)
        LGnotice::toast(
            L"SETTINGS",
            L"Open File Failed: CODE " + to_wstring(GetLastError()), 3);
    SetFilePointer(fileHandle, 0, 0, FILE_BEGIN);
    DWORD bytesWritten;
    bool f = WriteFile(fileHandle, buf.data(), buf.size() * sizeof(wchar_t),
                       &bytesWritten, nullptr);
    if (!f) {
        LGnotice::toast(
            L"SETTINGS",
            L"Writing setting file failed: CODE " +
                to_wstring(GetLastError()),
            3);
    }
    CloseHandle(fileHandle);
}
}  // namespace LGset

#endif  // LGSET_HPP_

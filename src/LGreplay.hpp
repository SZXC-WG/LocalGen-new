/* This is LGreplay.hpp file of LocalGen.                                */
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

#ifndef LGREPLAY_HPP_
#define LGREPLAY_HPP_

#include "LGdef.hpp"

#include <format>
#include <optional>

namespace LGreplay {
char toBase64Char(int x) {
    switch (x) {
        case 0 ... 25:  return x + 65;
        case 26 ... 51: return x + 71;
        case 52 ... 61: return x - 4;
        case 62:        return '+';
        case 63:        return '/';
        default:        return '_';
    }
}
int fromBase64Char(char x) {
    switch (x) {
        case 65 ... 90:  return x - 65;
        case 97 ... 122: return x - 71;
        case 48 ... 57:  return x + 4;
        case '+':        return 62;
        case '/':        return 63;
        default:         return 0;
    }
}
string encodeBase64Number(int x, int len) {
    string res = "";
    while (x) {
        res += toBase64Char(x & 63);
        x >>= 6;
    }
    if (len != -1)
        while (res.size() < len) res += 'A';
    len = res.size();
    for (int i = 0; i < len / 2; ++i) std::swap(res[i], res[len - i - 1]);
    return res;
}
int decodeBase64Number(std::span<const char> digits) {
    int res = 0;
    for (char digit : digits) res = res << 6 | fromBase64Char(digit);
    return res;
}
string encodeBlock(const Tile& B) {
    string res = "";
    res += toBase64Char(B.lit << 3 | B.type);
    res += toBase64Char(B.player << 1 | (B.army < 0));
    res += encodeBase64Number(std::abs(B.army), 4);
    return res;
}

Movement::Movement() {}
Movement::Movement(Move m) { move = m; }
string Movement::zip() {
    string res = "";
    res += toBase64Char(move.id << 1 | move.takeArmy);
    res += encodeBase64Number(move.from.x, 2);
    res += encodeBase64Number(move.from.y, 2);
    res += encodeBase64Number(move.to.x, 2);
    res += encodeBase64Number(move.to.y, 2);
    return res;
}
Movement decodeMove(std::span<const char> buf) {
    Movement mov;
    mov.move = Move{(fromBase64Char(buf[0]) >> 1), bool(fromBase64Char(buf[0]) & 1),
                     Coord{decodeBase64Number(buf.subspan(1, 2)),
                           decodeBase64Number(buf.subspan(3, 2))},
                     Coord{decodeBase64Number(buf.subspan(5, 2)),
                           decodeBase64Number(buf.subspan(7, 2))}};
    return mov;
}

/// Replay format version; files without it are rejected.
constexpr int REPLAY_VERSION = 2;

/// Bit order of the modifiers stored in a replay header.
inline int modifierBits() {
    const auto& modifier = LGset::game::config.modifier;
    return (modifier.Leapfrog << 0) | (modifier.CityState << 1) |
           (modifier.MistyVeil << 2) | (modifier.SilentWar << 3) |
           (modifier.SuburbPlain << 4) | (modifier.DeepSwamp << 5) |
           (modifier.NeutralResist << 6) | (modifier.Watchtower << 7);
}

inline void setModifierBits(int bits) {
    auto& modifier = LGset::game::config.modifier;
    modifier.Leapfrog = bits & 1;
    modifier.CityState = (bits >> 1) & 1;
    modifier.MistyVeil = (bits >> 2) & 1;
    modifier.SilentWar = (bits >> 3) & 1;
    modifier.SuburbPlain = (bits >> 4) & 1;
    modifier.DeepSwamp = (bits >> 5) & 1;
    modifier.NeutralResist = (bits >> 6) & 1;
    modifier.Watchtower = (bits >> 7) & 1;
}

ReplayRecorder::ReplayRecorder(string Fname) { Filename = Fname; }
ReplayRecorder::~ReplayRecorder() {
    if (file) {
        fclose(file);
        file = nullptr;
    }
}
std::optional<string> formatReplayTimestamp(
    std::chrono::system_clock::time_point timePoint) {
    try {
        const std::chrono::zoned_time localTime{
            std::chrono::current_zone(),
            std::chrono::floor<std::chrono::seconds>(timePoint)};
        return std::format("{:%Y%m%d%H%M%S}", localTime);
    } catch (...) {
        return std::nullopt;
    }
}
void ReplayRecorder::initReplay(string Fname) {
    if (file) {
        fclose(file);
        file = nullptr;
    }
    recording = LGset::game::config.gameMode == 0;
    if (!recording) return;
    const auto timestamp =
        formatReplayTimestamp(std::chrono::system_clock::now());
    if (!timestamp) {
        recording = false;
        return;
    }
    Filename = Fname + "_" + *timestamp + ".lgr";
    file = fopen(Filename.c_str(), "wb");
    if (!file) {
        recording = false;
        return;
    }
    string info = "";
    info += toBase64Char(REPLAY_VERSION);
    info += toBase64Char(LGgame::playerCount);
    info += encodeBase64Number(mapH, 2);
    info += encodeBase64Number(mapW, 2);
    info += encodeBase64Number(modifierBits(), 2);
    for (int i = 1; i <= mapH; ++i)
        for (int j = 1; j <= mapW; ++j) info += encodeBlock(gameMap[i][j]);
    fwrite(info.data(), 1, info.size(), file);
    fflush(file);
}
void ReplayRecorder::newTurn() {
    if (recording) {
        fputc('_', file);
        fflush(file);
    }
}
void ReplayRecorder::newMove(Movement mov) {
    if (recording) {
        string data = mov.zip();
        fwrite(data.data(), 1, data.size(), file);
    }
}

string toDecimalString(int x) {
    string s = " ";
    while (x) {
        s = (char)(x % 10 + 48) + s;
        x /= 10;
    }
    return s;
}
Tile decodeBlock(std::span<const char> readBuf) {
    Tile B;
    B.lit = fromBase64Char(readBuf[0]) >> 3;
    B.type = fromBase64Char(readBuf[0]) & 7;
    int t = fromBase64Char(readBuf[1]);
    B.player = t >> 1;
    int armySign = 1;
    if (t & 1) armySign = -1;
    B.army = decodeBase64Number(readBuf.subspan(2, 4)) * armySign;
    return B;
}
Tile readBlock(FILE* fp) {
    std::array<char, 6> readBuf{};
    fread(readBuf.data(), 1, readBuf.size(), fp);
    return decodeBlock(readBuf);
}
bool replayChar(char c) {
    return ('A' <= c && c <= 'Z') || ('a' <= c && c <= 'z') ||
           ('0' <= c && c <= '9') || c == '+' || c == '/';
}
int queueReplayMove(Movement mov) {
    if (!LGgame::checkMove(mov.move)) LGgame::pendingMoves.push_back(mov.move);
    return 0;
}
ReplayEngine::ReplayEngine(string Fname) { Filename = Fname; }
void ReplayEngine::resetGame() {
    for (int i = 1; i <= mapH; ++i)
        for (int j = 1; j <= mapW; ++j) gameMap[i][j] = startMap[i][j];
    for (auto& stats : LGgame::gameStatistics) stats.clear();
    for (int i = 1; i <= LGgame::playerCount; ++i) {
        LGgame::isAlive[i] = 1;
        lastTurnPositions[i] = startGenCoo[i];
        LGgame::playerPositions[i] = startGenCoo[i];
        LGgame::playerFocus[i] = startGenCoo[i];
        LGgame::generalPositions[i] = startGenCoo[i];
    }
    curTurn = 0;
    LGgame::curTurn = 0;
    LGgame::pendingMoves.clear();
    LGgame::statistics();
}
bool ReplayEngine::stepForward() {
    if (curTurn >= totalTurns) return false;
    LGgame::updateMap();
    curTurn = LGgame::curTurn;
    if (curTurn < 1 || curTurn > totalTurns) return false;

    const int begin = turnOffsets[curTurn - 1] + 1;
    const int end = curTurn < totalTurns ? turnOffsets[curTurn] : replaySize;
    if ((end - begin) % 9 != 0) return false;
    if (fseek(file, begin, SEEK_SET) != 0) return false;
    char moveBuf[9];
    for (int pos = begin; pos < end; pos += 9) {
        if (fread(moveBuf, 1, 9, file) != 9) return false;
        queueReplayMove(decodeMove(moveBuf));
    }
    LGgame::resolveMoves();
    LGgame::statistics();
    LGgame::applyElimination();
    return true;
}
bool ReplayEngine::seekTo(int turnid) {
    if (turnid < 0 || turnid > totalTurns) return false;
    resetGame();
    while (curTurn < turnid)
        if (!stepForward()) return false;
    return true;
}
bool ReplayEngine::stepBackward() {
    if (curTurn == 0) return false;
    return seekTo(curTurn - 1);
}
bool ReplayEngine::initReplay(string Fname) {
    if (file) {
        fclose(file);
        file = nullptr;
    }
    Filename = Fname + ".lgr";
    file = fopen(Filename.c_str(), "rb");
    if (!file) {
        LGnotice::alert(L"REPLAY ERROR", L"No such replay file!");
        return false;
    }
    auto fail = [&](const wchar_t* message) {
        fclose(file);
        file = nullptr;
        LGnotice::alert(L"REPLAY ERROR", message);
        return false;
    };
    char readBuf[8];
    if (fread(readBuf, 1, 8, file) != 8)
        return fail(L"Corrupted replay file!");
    for (char c : readBuf)
        if (!replayChar(c)) return fail(L"Corrupted replay file!");
    if (decodeBase64Number(std::span<const char>(readBuf, 1)) != REPLAY_VERSION)
        return fail(L"Unsupported replay version!");
    LGgame::playerCount = decodeBase64Number(std::span<const char>(readBuf + 1, 1));
    mapH = decodeBase64Number(std::span<const char>(readBuf + 2, 2));
    mapW = decodeBase64Number(std::span<const char>(readBuf + 4, 2));
    if (LGgame::playerCount < 1 || LGgame::playerCount > MAX_PLAYERS ||
        mapH < 1 || mapH > MAX_MAP_SIZE || mapW < 1 || mapW > MAX_MAP_SIZE) {
        return fail(L"Corrupted replay file!");
    }

    for (auto& gen : startGenCoo) gen = Coord{0, 0};
    bool hasGen[64] = {};
    for (int i = 1; i <= mapH; ++i) {
        for (int j = 1; j <= mapW; ++j) {
            char blockBuf[6];
            if (fread(blockBuf, 1, 6, file) != 6)
                return fail(L"Corrupted replay file!");
            for (char c : blockBuf)
                if (!replayChar(c)) return fail(L"Corrupted replay file!");
            if (fromBase64Char(blockBuf[0]) > 15)
                return fail(L"Corrupted replay file!");
            Tile B = decodeBlock(blockBuf);
            if (B.type < BLOCK_PLAIN || B.type > BLOCK_OBSERVATORY ||
                B.player < 0 || B.player > LGgame::playerCount ||
                B.army < -(1 << 24) || B.army > (1 << 24) - 1)
                return fail(L"Corrupted replay file!");
            startMap[i][j] = gameMap[i][j] = B;
            if (B.type == BLOCK_GENERAL) {
                if (B.player < 1 || hasGen[B.player])
                    return fail(L"Corrupted replay file!");
                hasGen[B.player] = true;
                startGenCoo[B.player] = Coord{i, j};
            }
        }
    }
    for (int i = 1; i <= LGgame::playerCount; ++i)
        if (!hasGen[i]) return fail(L"Corrupted replay file!");

    fseek(file, 0, SEEK_END);
    long fileSize = ftell(file);
    const long long mapEnd = 8 + 6LL * mapH * mapW;
    if (fileSize < mapEnd || fileSize > 0x7fffffffL)
        return fail(L"Corrupted replay file!");
    replaySize = static_cast<int>(fileSize);
    turnOffsets.clear();
    int pos = static_cast<int>(mapEnd);
    if (fseek(file, pos, SEEK_SET) != 0)
        return fail(L"Corrupted replay file!");
    while (pos < replaySize) {
        if (static_cast<int>(turnOffsets.size()) >= MAX_REPLAY_TURNS)
            return fail(L"Replay has too many turns!");
        int c = fgetc(file);
        if (c != '_') return fail(L"Corrupted replay file!");
        turnOffsets.push_back(pos);
        ++pos;
        while (pos < replaySize) {
            int c2 = fgetc(file);
            if (c2 == '_') {
                fseek(file, -1, SEEK_CUR);
                break;
            }
            if (c2 == EOF || !replayChar(static_cast<char>(c2)) ||
                pos + 9 > replaySize)
                return fail(L"Corrupted replay file!");
            char moveBuf[9];
            moveBuf[0] = static_cast<char>(c2);
            if (fread(moveBuf + 1, 1, 8, file) != 8)
                return fail(L"Corrupted replay file!");
            for (int k = 1; k < 9; ++k)
                if (!replayChar(moveBuf[k]))
                    return fail(L"Corrupted replay file!");
            Movement movement = decodeMove(moveBuf);
            const Move& mv = movement.move;
            if (mv.id < 1 || mv.id > LGgame::playerCount ||
                mv.from.x < 1 || mv.from.x > mapH ||
                mv.from.y < 1 || mv.from.y > mapW ||
                mv.to.x < 1 || mv.to.x > mapH ||
                mv.to.y < 1 || mv.to.y > mapW)
                return fail(L"Corrupted replay file!");
            pos += 9;
        }
    }
    totalTurns = static_cast<int>(turnOffsets.size());
    setModifierBits(decodeBase64Number(std::span<const char>(readBuf + 6, 2)));
    // Local games are only recorded in the normal mode; restore that rule
    // when the replay is opened from a different settings selection.
    LGset::game::config.gameMode = 0;
    LGgame::inReplay = true;
    curTurn = 0;
    resetGame();
    return true;
}
}  // namespace LGreplay

#endif  // LGREPLAY_HPP_

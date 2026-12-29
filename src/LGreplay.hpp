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

namespace replay {
constexpr army_t REPLAY_ARMY_LIMIT = (army_t{1} << 24) - 1;

char toBase64Char(int x) {
    if (x >= 0 && x <= 25) return x + 65;
    if (x >= 26 && x <= 51) return x + 71;
    if (x >= 52 && x <= 61) return x - 4;
    if (x == 62) return '+';
    if (x == 63) return '/';
    return '_';
}
int fromBase64Char(char x) {
    if (x >= 65 && x <= 90) return x - 65;
    if (x >= 97 && x <= 122) return x - 71;
    if (x >= 48 && x <= 57) return x + 4;
    if (x == '+') return 62;
    if (x == '/') return 63;
    return 0;
}
string encodeBase64Number(std::uint64_t x, int len) {
    string res = "";
    while (x) {
        res += toBase64Char(static_cast<int>(x & 63u));
        x >>= 6;
    }
    if (len >= 0) {
        if (res.size() > static_cast<std::size_t>(len)) return {};
        res.append(static_cast<std::size_t>(len) - res.size(), 'A');
    }
    const int size = static_cast<int>(res.size());
    for (int i = 0; i < size / 2; ++i)
        std::swap(res[i], res[size - i - 1]);
    return res;
}
int decodeBase64Number(std::span<const char> digits) {
    int res = 0;
    for (char digit : digits) res = res << 6 | fromBase64Char(digit);
    return res;
}
string encodeTile(const Tile& B) {
    if (B.army < -REPLAY_ARMY_LIMIT || B.army > REPLAY_ARMY_LIMIT) return {};
    string res = "";
    res += toBase64Char(B.lit << 3 | B.type);
    res += toBase64Char(B.player << 1 | (B.army < 0));
    const std::uint64_t army =
        static_cast<std::uint64_t>(B.army < 0 ? -B.army : B.army);
    const string digits = encodeBase64Number(army, 4);
    if (digits.empty()) return {};
    res += digits;
    return res;
}

Movement::Movement() {}
Movement::Movement(Move m) { move = m; }
string Movement::zip() {
    string res = "";
    // The historical low bit distinguishes full moves (set) from half moves.
    res += toBase64Char(move.id << 1 | (move.takeHalf ? 0 : 1));
    res += encodeBase64Number(move.from.x, 2);
    res += encodeBase64Number(move.from.y, 2);
    res += encodeBase64Number(move.to.x, 2);
    res += encodeBase64Number(move.to.y, 2);
    return res;
}
Movement decodeMove(std::span<const char> buf) {
    Movement mov;
    const int header = fromBase64Char(buf[0]);
    mov.move = Move{header >> 1,
                     Coord{decodeBase64Number(buf.subspan(1, 2)),
                           decodeBase64Number(buf.subspan(3, 2))},
                     Coord{decodeBase64Number(buf.subspan(5, 2)),
                           decodeBase64Number(buf.subspan(7, 2))},
                     !(header & 1)};
    return mov;
}

/// Replay format version; files without it are rejected.
constexpr int REPLAY_VERSION = 2;

/// Bit order of the modifiers stored in a replay header.
inline int modifierBits() {
    const auto& modifier = game::config.modifier;
    return (modifier.Leapfrog << 0) | (modifier.CityState << 1) |
           (modifier.MistyVeil << 2) | (modifier.SilentWar << 3) |
           (modifier.SuburbPlain << 4) | (modifier.DeepSwamp << 5) |
           (modifier.NeutralResist << 6) | (modifier.Watchtower << 7);
}

inline void setModifierBits(int bits) {
    auto& modifier = game::config.modifier;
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
    file.close();
    file.clear();
    recording = game::config.mode == game::Mode::NORMAL;
    if (!recording) return;
    const auto timestamp =
        formatReplayTimestamp(std::chrono::system_clock::now());
    if (!timestamp) {
        recording = false;
        return;
    }
    string info = "";
    info += toBase64Char(REPLAY_VERSION);
    info += toBase64Char(game::playerCount);
    info += encodeBase64Number(mapH, 2);
    info += encodeBase64Number(mapW, 2);
    info += encodeBase64Number(modifierBits(), 2);
    for (int i = 1; i <= mapH; ++i)
        for (int j = 1; j <= mapW; ++j) {
            const string tile = encodeTile(gameMap[i][j]);
            if (tile.empty()) {
                recording = false;
                return;
            }
            info += tile;
        }
    Filename = Fname + "_" + *timestamp + config::replayFileExt;
    file.open(Filename, std::ios::binary | std::ios::trunc);
    if (!file.is_open()) {
        recording = false;
        return;
    }
    file.write(info.data(), static_cast<std::streamsize>(info.size()));
    file.flush();
    if (!file) {
        recording = false;
        file.close();
        std::error_code error;
        std::filesystem::remove(Filename, error);
    }
}
void ReplayRecorder::newTurn() {
    if (recording) {
        file.put('_');
        file.flush();
    }
}
void ReplayRecorder::newMove(Movement mov) {
    if (recording) {
        string data = mov.zip();
        file.write(data.data(), static_cast<std::streamsize>(data.size()));
    }
}

Tile decodeTile(std::span<const char> readBuf) {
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
bool replayChar(char c) {
    return ('A' <= c && c <= 'Z') || ('a' <= c && c <= 'z') ||
           ('0' <= c && c <= '9') || c == '+' || c == '/';
}
int queueReplayMove(Movement mov) {
    if (!game::checkMove(mov.move)) game::pendingMoves.push_back(mov.move);
    return 0;
}
ReplayEngine::ReplayEngine(string Fname) { Filename = Fname; }
void ReplayEngine::resetGame() {
    for (int i = 1; i <= mapH; ++i)
        for (int j = 1; j <= mapW; ++j) gameMap[i][j] = startMap[i][j];
    for (auto& stats : game::gameStatistics) stats.clear();
    for (int i = 1; i <= game::playerCount; ++i) {
        game::isAlive[i] = 1;
        lastTurnPositions[i] = startGenCoo[i];
        game::playerPositions[i] = startGenCoo[i];
        game::playerFocus[i] = startGenCoo[i];
        game::generalPositions[i] = startGenCoo[i];
    }
    curTurn = 0;
    game::curTurn = 0;
    game::pendingMoves.clear();
    game::statistics();
}
bool ReplayEngine::stepForward() {
    if (curTurn >= totalTurns) return false;
    game::updateMap();
    curTurn = game::curTurn;
    if (curTurn < 1 || curTurn > totalTurns) return false;

    const index_t begin = turnOffsets[curTurn - 1] + 1;
    const index_t end =
        curTurn < totalTurns ? turnOffsets[curTurn] : replaySize;
    if ((end - begin) % 9 != 0) return false;
    const std::span<const char> bytes = replayData;
    for (index_t pos = begin; pos < end; pos += 9) {
        queueReplayMove(decodeMove(bytes.subspan(pos, 9)));
    }
    game::resolveMoves();
    game::statistics();
    game::applyElimination();
    return true;
}
bool ReplayEngine::seekTo(turn_t turnid) {
    if (turnid > totalTurns) return false;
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
    Filename = Fname + config::replayFileExt;
    std::ifstream input(Filename, std::ios::binary | std::ios::ate);
    if (!input) {
        ui::notice::alert(L"REPLAY ERROR", L"No such replay file!");
        return false;
    }
    auto fail = [&](const wchar_t* message) {
        replayData.clear();
        replaySize = 0;
        ui::notice::alert(L"REPLAY ERROR", message);
        return false;
    };
    const auto fileSize = input.tellg();
    if (fileSize < 0 || fileSize > 0x7fffffff) {
        return fail(L"Corrupted replay file!");
    }
    vector<char> data(static_cast<size_t>(fileSize));
    input.seekg(0);
    if (!data.empty() &&
        !input.read(data.data(), static_cast<std::streamsize>(data.size()))) {
        return fail(L"Corrupted replay file!");
    }

    if (data.size() < 8) return fail(L"Corrupted replay file!");
    const auto readBuf = std::span<const char>(data).first<8>();
    for (char c : readBuf)
        if (!replayChar(c)) return fail(L"Corrupted replay file!");
    if (decodeBase64Number(readBuf.first<1>()) != REPLAY_VERSION)
        return fail(L"Unsupported replay version!");
    game::playerCount = decodeBase64Number(readBuf.subspan(1, 1));
    mapH = decodeBase64Number(readBuf.subspan(2, 2));
    mapW = decodeBase64Number(readBuf.subspan(4, 2));
    if (game::playerCount < 1 || game::playerCount > MAX_PLAYERS ||
        mapH < 1 || mapH > MAX_MAP_SIZE || mapW < 1 || mapW > MAX_MAP_SIZE) {
        return fail(L"Corrupted replay file!");
    }

    for (auto& gen : startGenCoo) gen = Coord{0, 0};
    std::array<bool, 64> hasGen{};
    size_t cursor = readBuf.size();
    const auto bytes = std::span<const char>(data);
    for (int i = 1; i <= mapH; ++i) {
        for (int j = 1; j <= mapW; ++j) {
            if (cursor + 6 > data.size())
                return fail(L"Corrupted replay file!");
            const auto tileBuf = bytes.subspan(cursor, 6);
            cursor += 6;
            for (char c : tileBuf)
                if (!replayChar(c)) return fail(L"Corrupted replay file!");
            if (fromBase64Char(tileBuf[0]) > 15)
                return fail(L"Corrupted replay file!");
            Tile B = decodeTile(tileBuf);
            if (B.type < TILE_PLAIN || B.type > TILE_OBSERVATORY ||
                B.player < 0 || B.player > game::playerCount ||
                B.army < -REPLAY_ARMY_LIMIT || B.army > REPLAY_ARMY_LIMIT)
                return fail(L"Corrupted replay file!");
            startMap[i][j] = gameMap[i][j] = B;
            if (B.type == TILE_GENERAL) {
                if (B.player < 1 || hasGen[B.player])
                    return fail(L"Corrupted replay file!");
                hasGen[B.player] = true;
                startGenCoo[B.player] = Coord{i, j};
            }
        }
    }
    for (int i = 1; i <= game::playerCount; ++i)
        if (!hasGen[i]) return fail(L"Corrupted replay file!");

    const long long mapEnd = 8 + 6LL * mapH * mapW;
    if (static_cast<long long>(data.size()) < mapEnd)
        return fail(L"Corrupted replay file!");
    replaySize = static_cast<index_t>(data.size());
    turnOffsets.clear();
    size_t pos = static_cast<size_t>(mapEnd);
    while (pos < replaySize) {
        if (static_cast<turn_t>(turnOffsets.size()) >= MAX_REPLAY_TURNS)
            return fail(L"Replay has too many turns!");
        const char c = data[pos];
        if (c != '_') return fail(L"Corrupted replay file!");
        turnOffsets.push_back(static_cast<index_t>(pos));
        ++pos;
        while (pos < replaySize) {
            const char c2 = data[pos];
            if (c2 == '_') {
                break;
            }
            if (!replayChar(c2) || pos + 9 > static_cast<size_t>(replaySize))
                return fail(L"Corrupted replay file!");
            const auto moveBuf = bytes.subspan(pos, 9);
            for (size_t k = 0; k < moveBuf.size(); ++k)
                if (!replayChar(moveBuf[k]))
                    return fail(L"Corrupted replay file!");
            Movement movement = decodeMove(moveBuf);
            const Move& mv = movement.move;
            if (mv.id < 1 || mv.id > game::playerCount ||
                mv.from.x < 1 || mv.from.x > mapH ||
                mv.from.y < 1 || mv.from.y > mapW ||
                mv.to.x < 1 || mv.to.x > mapH ||
                mv.to.y < 1 || mv.to.y > mapW)
                return fail(L"Corrupted replay file!");
            pos += 9;
        }
    }
    totalTurns = static_cast<turn_t>(turnOffsets.size());
    setModifierBits(decodeBase64Number(readBuf.subspan(6, 2)));
    // Local games are only recorded in the normal mode; restore that rule
    // when the replay is opened from a different settings selection.
    game::config.mode = game::Mode::NORMAL;
    game::inReplay = true;
    curTurn = 0;
    replayData = std::move(data);
    resetGame();
    return true;
}
}  // namespace replay

#endif  // LGREPLAY_HPP_

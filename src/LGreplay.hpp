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

namespace LGreplay {
char ntoc(int x) {
    switch (x) {
        case 0 ... 25:  return x + 65;
        case 26 ... 51: return x + 71;
        case 52 ... 61: return x - 4;
        case 62:        return '+';
        case 63:        return '/';
        default:        return '_';
    }
}
int cton(char x) {
    switch (x) {
        case 65 ... 90:  return x - 65;
        case 97 ... 122: return x - 71;
        case 48 ... 57:  return x + 4;
        case '+':        return 62;
        case '/':        return 63;
        default:         return 0;
    }
}
string ntos(int x, int len) {
    string res = "";
    while (x) {
        res += ntoc(x & 63);
        x >>= 6;
    }
    if (len != -1)
        while (res.size() < len) res += 'A';
    len = res.size();
    for (int i = 0; i < len / 2; ++i) std::swap(res[i], res[len - i - 1]);
    return res;
}
int ston(char* s, int len) {
    if (len == -1) len = strlen(s);
    int res = 0;
    for (int i = 0; i < len; ++i) res = res << 6 | cton(s[i]);
    return res;
}
string zipBlock(Block B) {
    string res = "";
    res += ntoc(B.lit << 3 | B.type);
    res += ntoc(B.player << 1 | (B.army < 0));
    res += ntos(std::abs(B.army), 4);
    return res;
}

Movement::Movement() {}
Movement::Movement(moveS m) { move = m; }
string Movement::zip() {
    string res = "";
    res += ntoc(move.id << 1 | move.takeArmy);
    res += ntos(move.from.x, 2);
    res += ntos(move.from.y, 2);
    res += ntos(move.to.x, 2);
    res += ntos(move.to.y, 2);
    return res;
}
Movement readMove(char* buf) {
    Movement mov;
    mov.move = moveS{(cton(buf[0]) >> 1), bool(cton(buf[0]) & 1),
                     coordS{ston(buf + 1, 2), ston(buf + 3, 2)},
                     coordS{ston(buf + 5, 2), ston(buf + 7, 2)}};
    return mov;
}

/// Replay format version; files without it are rejected.
constexpr int REPLAY_VERSION = 2;

/// Bit order of the modifiers stored in a replay header.
inline int modifierBits() {
    using namespace LGset::modifier;
    return (Leapfrog << 0) | (CityState << 1) | (MistyVeil << 2) |
           (SilentWar << 3) | (SuburbPlain << 4) | (DeepSwamp << 5) |
           (NeutralResist << 6) | (Watchtower << 7);
}

inline void setModifierBits(int bits) {
    using namespace LGset::modifier;
    Leapfrog = bits & 1, CityState = (bits >> 1) & 1,
    MistyVeil = (bits >> 2) & 1, SilentWar = (bits >> 3) & 1,
    SuburbPlain = (bits >> 4) & 1, DeepSwamp = (bits >> 5) & 1,
    NeutralResist = (bits >> 6) & 1, Watchtower = (bits >> 7) & 1;
}

WReplay::WReplay(string Fname) { Filename = Fname; }
WReplay::~WReplay() {
    if (file) {
        fclose(file);
        file = nullptr;
    }
}
void WReplay::initReplay(string Fname) {
    if (file) {
        fclose(file);
        file = nullptr;
    }
    recording = LGset::gameMode == 0;
    if (!recording) return;
    Filename =
        Fname + "_" +
        std::to_string(
            std::chrono::system_clock::now().time_since_epoch().count()) +
        ".lgr";
    file = fopen(Filename.c_str(), "wb");
    if (!file) {
        recording = false;
        return;
    }
    string info = "";
    info += ntoc(REPLAY_VERSION);
    info += ntoc(LGgame::playerCnt);
    info += ntos(mapH, 2);
    info += ntos(mapW, 2);
    info += ntos(modifierBits(), 2);
    for (int i = 1; i <= mapH; ++i)
        for (int j = 1; j <= mapW; ++j) info += zipBlock(gameMap[i][j]);
    fwrite(info.data(), 1, info.size(), file);
    fflush(file);
}
void WReplay::newTurn() {
    if (recording) {
        fputc('_', file);
        fflush(file);
    }
}
void WReplay::newMove(Movement mov) {
    if (recording) {
        string data = mov.zip();
        fwrite(data.data(), 1, data.size(), file);
    }
}

string ts(int x) {
    string s = " ";
    while (x) {
        s = (char)(x % 10 + 48) + s;
        x /= 10;
    }
    return s;
}
Block decodeBlock(char* readBuf) {
    Block B;
    B.lit = cton(readBuf[0]) >> 3;
    B.type = cton(readBuf[0]) & 7;
    int t = cton(readBuf[1]);
    B.player = t >> 1;
    int nega = 1;
    if (t & 1) nega = -1;
    B.army = ston(readBuf + 2, 4) * nega;
    return B;
}
Block readBlock(FILE* fp) {
    char readBuf[6];
    fread(readBuf, 1, 6, fp);
    return decodeBlock(readBuf);
}
bool replayChar(char c) {
    return ('A' <= c && c <= 'Z') || ('a' <= c && c <= 'z') ||
           ('0' <= c && c <= '9') || c == '+' || c == '/';
}
int QwQ(Movement mov) {
    if (!LGgame::checkMove(mov.move)) LGgame::inlineMove.push_back(mov.move);
    return 0;
}
RReplay::RReplay(string Fname) { Filename = Fname; }
void RReplay::resetGame() {
    for (int i = 1; i <= mapH; ++i)
        for (int j = 1; j <= mapW; ++j) gameMap[i][j] = startMap[i][j];
    for (auto& stats : LGgame::gameStats) stats.clear();
    for (int i = 1; i <= LGgame::playerCnt; ++i) {
        LGgame::isAlive[i] = 1;
        lastTurn[i] = startGenCoo[i];
        LGgame::playerCoo[i] = startGenCoo[i];
        LGgame::playerFocus[i] = startGenCoo[i];
        LGgame::genCoo[i] = startGenCoo[i];
    }
    curTurn = 0;
    LGgame::curTurn = 0;
    LGgame::inlineMove.clear();
    LGgame::statistics();
}
bool RReplay::nextTurn() {
    if (curTurn >= totTurn) return false;
    LGgame::updateMap();
    curTurn = LGgame::curTurn;
    if (curTurn < 1 || curTurn > totTurn) return false;

    const int begin = turnPos[curTurn - 1] + 1;
    const int end = curTurn < totTurn ? turnPos[curTurn] : replaySize;
    if ((end - begin) % 9 != 0) return false;
    if (fseek(file, begin, SEEK_SET) != 0) return false;
    char moveBuf[9];
    for (int pos = begin; pos < end; pos += 9) {
        if (fread(moveBuf, 1, 9, file) != 9) return false;
        QwQ(readMove(moveBuf));
    }
    LGgame::flushMove();
    LGgame::statistics();
    LGgame::applyElimination();
    return true;
}
bool RReplay::gotoTurn(int turnid) {
    if (turnid < 0 || turnid > totTurn) return false;
    resetGame();
    while (curTurn < turnid)
        if (!nextTurn()) return false;
    return true;
}
bool RReplay::preTurn() {
    if (curTurn == 0) return false;
    return gotoTurn(curTurn - 1);
}
bool RReplay::initReplay(string Fname) {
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
    if (ston(readBuf, 1) != REPLAY_VERSION)
        return fail(L"Unsupported replay version!");
    LGgame::playerCnt = ston(readBuf + 1, 1);
    mapH = ston(readBuf + 2, 2);
    mapW = ston(readBuf + 4, 2);
    if (LGgame::playerCnt < 1 || LGgame::playerCnt > MAX_PLAYERS ||
        mapH < 1 || mapH > MAX_MAP_SIZE || mapW < 1 || mapW > MAX_MAP_SIZE) {
        return fail(L"Corrupted replay file!");
    }

    for (auto& gen : startGenCoo) gen = coordS{0, 0};
    bool hasGen[64] = {};
    for (int i = 1; i <= mapH; ++i) {
        for (int j = 1; j <= mapW; ++j) {
            char blockBuf[6];
            if (fread(blockBuf, 1, 6, file) != 6)
                return fail(L"Corrupted replay file!");
            for (char c : blockBuf)
                if (!replayChar(c)) return fail(L"Corrupted replay file!");
            if (cton(blockBuf[0]) > 15)
                return fail(L"Corrupted replay file!");
            Block B = decodeBlock(blockBuf);
            if (B.type < BLOCK_PLAIN || B.type > BLOCK_OBSERVATORY ||
                B.player < 0 || B.player > LGgame::playerCnt ||
                B.army < -(1 << 24) || B.army > (1 << 24) - 1)
                return fail(L"Corrupted replay file!");
            startMap[i][j] = gameMap[i][j] = B;
            if (B.type == BLOCK_GENERAL) {
                if (B.player < 1 || hasGen[B.player])
                    return fail(L"Corrupted replay file!");
                hasGen[B.player] = true;
                startGenCoo[B.player] = coordS{i, j};
            }
        }
    }
    for (int i = 1; i <= LGgame::playerCnt; ++i)
        if (!hasGen[i]) return fail(L"Corrupted replay file!");

    fseek(file, 0, SEEK_END);
    long fileSize = ftell(file);
    const long long mapEnd = 8 + 6LL * mapH * mapW;
    if (fileSize < mapEnd || fileSize > 0x7fffffffL)
        return fail(L"Corrupted replay file!");
    replaySize = static_cast<int>(fileSize);
    turnPos.clear();
    int pos = static_cast<int>(mapEnd);
    if (fseek(file, pos, SEEK_SET) != 0)
        return fail(L"Corrupted replay file!");
    while (pos < replaySize) {
        if (static_cast<int>(turnPos.size()) >= MAX_REPLAY_TURNS)
            return fail(L"Replay has too many turns!");
        int c = fgetc(file);
        if (c != '_') return fail(L"Corrupted replay file!");
        turnPos.push_back(pos);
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
            Movement movement = readMove(moveBuf);
            const moveS& mv = movement.move;
            if (mv.id < 1 || mv.id > LGgame::playerCnt ||
                mv.from.x < 1 || mv.from.x > mapH ||
                mv.from.y < 1 || mv.from.y > mapW ||
                mv.to.x < 1 || mv.to.x > mapH ||
                mv.to.y < 1 || mv.to.y > mapW)
                return fail(L"Corrupted replay file!");
            pos += 9;
        }
    }
    totTurn = static_cast<int>(turnPos.size());
    setModifierBits(ston(readBuf + 6, 2));
    // Local games are only recorded in the normal mode; restore that rule
    // when the replay is opened from a different settings selection.
    LGset::gameMode = 0;
    LGgame::inReplay = true;
    curTurn = 0;
    resetGame();
    return true;
}
}  // namespace LGreplay

#endif  // LGREPLAY_HPP_

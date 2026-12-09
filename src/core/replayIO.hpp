// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

/**
 * @file replayIO.hpp
 *
 * LocalGen Module: core
 *
 * Unified `.lgr` v1 Replay Binary Serialization & File Path Helpers (magic
 * "LG6R").
 *
 * Wire format design:
 *  - Uncompressed big-endian header with UTF-8 strings, int64 UTC epoch ms
 *    timestamps, rulesVersion, and 32-byte SHA-256 finalStateHash (readable
 *    without decompressing via `readReplayHeader()`).
 *  - zlib-compressed (`qCompress` level 9) self-describing TLV chunk stream
 *    (`INIT`, `MOVE`, optional `chat`, optional `queu`). Uppercase first-byte
 *    tags are critical (unknown tags fail); lowercase first-byte tags are
 *    ancillary (unknown tags are skipped for forward compatibility).
 *  - Every `MOVE_ARMY` stores only `from` + 2-bit orthogonal direction;
 *    chained queue moves omit `from` (1 byte/step) on top of predicted-baseline
 *    sparse delta encoding.
 */

#include <QByteArray>
#include <QCoreApplication>
#include <QDataStream>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QIODevice>
#include <QSaveFile>
#include <QString>
#include <QTimeZone>
#include <QtEndian>
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "replay.hpp"

/// Lightweight metadata extracted from a `.lgr` header without decompressing
/// the replay payload.
struct ReplayHeaderInfo {
    uint16_t formatVersion = 0;
    uint16_t rulesVersion = 0;
    ReplayMetadata metadata;
    Modifiers modifiers{};
    std::vector<ReplayPlayerInfo> players;
    int width = 0;
    int height = 0;
    turn_t totalHalfTurns = 0;
    bool hasChat = false;
    bool hasMoveQueues = false;
};

namespace detail {

inline constexpr quint32 MAGIC_REPLAY = 0x4C473652u;  // "LG6R"
inline constexpr quint16 REPLAY_FORMAT_VERSION = 1u;
inline constexpr quint32 REPLAY_FLAG_HAS_CHAT = 0x00000001u;
inline constexpr quint32 REPLAY_FLAG_HAS_MOVE_QUEUES = 0x00000002u;

inline constexpr quint32 makeChunkTag(char a, char b, char c, char d) noexcept {
    return (static_cast<quint32>(static_cast<uint8_t>(a)) << 24) |
           (static_cast<quint32>(static_cast<uint8_t>(b)) << 16) |
           (static_cast<quint32>(static_cast<uint8_t>(c)) << 8) |
           static_cast<quint32>(static_cast<uint8_t>(d));
}

inline constexpr bool isCriticalChunkTag(quint32 tag) noexcept {
    const uint8_t first = static_cast<uint8_t>(tag >> 24);
    return first >= static_cast<uint8_t>('A') &&
           first <= static_cast<uint8_t>('Z');
}

inline constexpr quint32 CHUNK_INIT = makeChunkTag('I', 'N', 'I', 'T');
inline constexpr quint32 CHUNK_MOVE = makeChunkTag('M', 'O', 'V', 'E');
inline constexpr quint32 CHUNK_CHAT = makeChunkTag('c', 'h', 'a', 't');
inline constexpr quint32 CHUNK_QUEU = makeChunkTag('q', 'u', 'e', 'u');

inline constexpr quint32 MAX_REPLAY_HALF_TURNS = 1'000'000u;
inline constexpr quint32 MAX_REPLAY_CHAT_MESSAGES = 1'000'000u;
inline constexpr quint32 MAX_REPLAY_STRING_BYTES = 16u * 1024u;
inline constexpr quint32 MAX_REPLAY_COMPRESSED_BYTES = 64u * 1024u * 1024u;
inline constexpr quint32 MAX_REPLAY_UNCOMPRESSED_BYTES = 128u * 1024u * 1024u;
inline constexpr army_t MAX_REPLAY_INITIAL_ARMY = 1'000'000'000'000LL;

inline void configureReplayStream(QDataStream& ds) {
    ds.setVersion(QDataStream::Qt_6_7);
    ds.setByteOrder(QDataStream::BigEndian);
}

// ---- Language-agnostic Bytes, UTF-8 & TLV Chunk Helpers ---------------------

inline void writeBytes(QDataStream& ds, const char* data, std::size_t size) {
    const quint32 len = static_cast<quint32>(size);
    ds << len;
    if (len > 0) ds.writeRawData(data, static_cast<int>(len));
}

inline void writeBytes(QDataStream& ds, const QByteArray& bytes) {
    writeBytes(ds, bytes.constData(), static_cast<std::size_t>(bytes.size()));
}

inline bool writeUtf8(QDataStream& ds, const QString& str) {
    const QByteArray utf8 = str.toUtf8();
    if (static_cast<quint32>(utf8.size()) > MAX_REPLAY_STRING_BYTES) {
        return false;
    }
    writeBytes(ds, utf8);
    return ds.status() == QDataStream::Ok;
}

inline bool writeUtf8(QDataStream& ds, std::string_view str) {
    if (str.size() > MAX_REPLAY_STRING_BYTES) return false;
    writeBytes(ds, str.data(), str.size());
    return ds.status() == QDataStream::Ok;
}

inline bool readBytes(QDataStream& ds, QByteArray& out, quint32 maxBytes) {
    quint32 len = 0;
    ds >> len;
    if (ds.status() != QDataStream::Ok || len > maxBytes) return false;
    out.resize(static_cast<qsizetype>(len));
    if (len > 0 && ds.readRawData(out.data(), static_cast<int>(len)) !=
                       static_cast<int>(len)) {
        return false;
    }
    return ds.status() == QDataStream::Ok;
}

inline bool readUtf8(QDataStream& ds, QString& out) {
    QByteArray utf8;
    if (!readBytes(ds, utf8, MAX_REPLAY_STRING_BYTES)) return false;
    out = QString::fromUtf8(utf8);
    return true;
}

inline bool readUtf8(QDataStream& ds, std::string& out) {
    QByteArray utf8;
    if (!readBytes(ds, utf8, MAX_REPLAY_STRING_BYTES)) return false;
    out.assign(utf8.constData(), static_cast<std::size_t>(utf8.size()));
    return true;
}

template <typename WriterFn>
inline bool writeChunk(QDataStream& ps, quint32 tag, WriterFn&& writer) {
    QByteArray body;
    QDataStream cs(&body, QIODevice::WriteOnly);
    configureReplayStream(cs);
    if (!writer(cs) || cs.status() != QDataStream::Ok) return false;
    ps << tag;
    writeBytes(ps, body);
    return ps.status() == QDataStream::Ok;
}

// ---- Zigzag Varint & Adjacent Move Codecs -----------------------------------

inline void writeVarInt64(QDataStream& ds, int64_t value) {
    uint64_t encoded =
        value >= 0 ? (static_cast<uint64_t>(value) << 1)
                   : ((static_cast<uint64_t>(-(value + 1)) << 1) | 1ull);
    while (encoded >= 0x80ull) {
        ds << static_cast<quint8>((encoded & 0x7Full) | 0x80ull);
        encoded >>= 7;
    }
    ds << static_cast<quint8>(encoded);
}

inline bool readVarInt64(QDataStream& ds, int64_t& out) {
    uint64_t encoded = 0;
    for (int i = 0, shift = 0; i < 10; ++i, shift += 7) {
        quint8 byte = 0;
        ds >> byte;
        if (ds.status() != QDataStream::Ok) return false;
        if (i == 9 && (byte & 0xFEu) != 0) return false;
        encoded |= static_cast<uint64_t>(byte & 0x7Fu) << shift;
        if ((byte & 0x80u) == 0) {
            out = (encoded & 1ull) ? (-static_cast<int64_t>(encoded >> 1) - 1)
                                   : static_cast<int64_t>(encoded >> 1);
            return true;
        }
    }
    return false;
}

inline constexpr bool movesEqual(const Move& a, const Move& b) noexcept {
    if (a.type != b.type) return false;
    if (a.type != MoveType::MOVE_ARMY) return true;
    return a.from == b.from && a.to == b.to && a.takeHalf == b.takeHalf;
}

inline constexpr uint8_t encodeOrthoDir(Coord from, Coord to) noexcept {
    const pos_t dx = to.x - from.x, dy = to.y - from.y;
    if (dx == -1 && dy == 0) return 0;
    if (dx == 1 && dy == 0) return 1;
    if (dx == 0 && dy == -1) return 2;
    if (dx == 0 && dy == 1) return 3;
    return 4;
}

inline constexpr Coord applyOrthoDir(Coord from, uint8_t dir) noexcept {
    switch (dir) {
        case 0:  return {from.x - 1, from.y};
        case 1:  return {from.x + 1, from.y};
        case 2:  return {from.x, from.y - 1};
        case 3:  return {from.x, from.y + 1};
        default: return from;
    }
}

inline void writeCoord(QDataStream& ds, Coord c, bool compact) {
    if (compact) {
        ds << static_cast<quint8>(c.x) << static_cast<quint8>(c.y);
    } else {
        ds << static_cast<quint16>(c.x) << static_cast<quint16>(c.y);
    }
}

inline bool readCoord(QDataStream& ds, Coord& c, bool compact) {
    if (compact) {
        quint8 x = 0, y = 0;
        ds >> x >> y;
        c = {static_cast<pos_t>(x), static_cast<pos_t>(y)};
    } else {
        quint16 x = 0, y = 0;
        ds >> x >> y;
        c = {static_cast<pos_t>(x), static_cast<pos_t>(y)};
    }
    return ds.status() == QDataStream::Ok;
}

/// Compact adjacent-move codec shared by `MOVE` and `queu`.
/// Header byte layout:
///   [1..0] MoveType | [2] takeHalf | [4..3] orthoDir (0..3) |
///   [5] chainedFromPrev (`from == *prevTo`, omits `from`) | [7..6] 0.
inline bool writeMove(QDataStream& ds, const Move& move, bool compactCoords,
                      std::optional<Coord> prevTo = std::nullopt) {
    const bool isArmy = move.type == MoveType::MOVE_ARMY;
    uint8_t dir = 0;
    bool chained = false;
    if (isArmy) {
        dir = encodeOrthoDir(move.from, move.to);
        if (dir >= 4u) return false;
        chained = prevTo.has_value() && move.from == *prevTo;
    }
    const uint8_t header = (static_cast<uint8_t>(move.type) & 0x03u) |
                           (move.takeHalf ? 0x04u : 0u) |
                           static_cast<uint8_t>(dir << 3) |
                           (chained ? 0x20u : 0u);
    ds << static_cast<quint8>(header);
    if (isArmy && !chained) writeCoord(ds, move.from, compactCoords);
    return ds.status() == QDataStream::Ok;
}

inline bool readMove(QDataStream& ds, Move& move, bool compactCoords,
                     bool allowEmpty,
                     std::optional<Coord> prevTo = std::nullopt) {
    quint8 header = 0;
    ds >> header;
    if (ds.status() != QDataStream::Ok || (header & 0xC0u) != 0) return false;

    const uint8_t typeBits = header & 0x03u;
    if ((!allowEmpty && typeBits == 0) ||
        typeBits > static_cast<uint8_t>(MoveType::MOVE_ARMY)) {
        return false;
    }

    move = Move{};
    move.type = static_cast<MoveType>(typeBits);
    move.takeHalf = (header & 0x04u) != 0;
    const uint8_t dir = (header >> 3) & 0x03u;
    const bool chained = (header & 0x20u) != 0;

    if (move.type == MoveType::MOVE_ARMY) {
        if (chained) {
            if (!prevTo.has_value()) return false;
            move.from = *prevTo;
        } else if (!readCoord(ds, move.from, compactCoords)) {
            return false;
        }
        move.to = applyOrthoDir(move.from, dir);
    } else if (chained) {
        return false;
    }
    return true;
}

// ---- Chunk Codecs (`INIT`, `MOVE`, `chat`, `queu`) --------------------------

inline bool writeBoard(QDataStream& ps, const Board& board) {
    board.forEachTile([&](const Tile& tile) {
        const bool hasOcc = tile.occupier >= 0;
        const bool hasArmy = tile.army != 0;
        const quint8 header = static_cast<quint8>(
            (static_cast<int>(tile.type) & 0x0F) | (tile.lit ? 0x10 : 0) |
            (hasArmy ? 0x20 : 0) | (hasOcc ? 0x40 : 0));
        ps << header;
        if (hasOcc) ps << static_cast<qint8>(tile.occupier);
        if (hasArmy) writeVarInt64(ps, tile.army);
    });
    return ps.status() == QDataStream::Ok;
}

inline bool readBoard(QDataStream& ps, Board& board, int height, int width,
                      index_t playerCount, QString& errMsg) {
    board = Board(height, width);
    for (int r = 1; r <= height; ++r) {
        for (int c = 1; c <= width; ++c) {
            quint8 header = 0;
            ps >> header;
            const int typeVal = header & 0x0F;
            if (ps.status() != QDataStream::Ok ||
                typeVal > static_cast<int>(TILE_CAPTURED_GENERAL)) {
                return setReplayError(
                    errMsg, "Corrupted initial board data in replay.");
            }
            Tile tile;
            tile.type = static_cast<tile_type_e>(typeVal);
            tile.lit = (header & 0x10) != 0;
            if (header & 0x40) {
                qint8 occ = -1;
                ps >> occ;
                if (ps.status() != QDataStream::Ok || occ < 0 ||
                    occ >= playerCount) {
                    return setReplayError(errMsg,
                                          "Invalid tile occupier in replay.");
                }
                tile.occupier = occ;
            }
            if ((header & 0x20) && (!readVarInt64(ps, tile.army) ||
                                    tile.army < -MAX_REPLAY_INITIAL_ARMY ||
                                    tile.army > MAX_REPLAY_INITIAL_ARMY)) {
                return setReplayError(errMsg,
                                      "Corrupted tile army value in replay.");
            }
            if (tile.type == TILE_OBSTACLE ||
                (tile.type == TILE_GENERAL && tile.occupier < 0)) {
                return setReplayError(errMsg,
                                      "Invalid tile state in replay board.");
            }
            board.tileAt(r, c) = tile;
        }
    }
    return true;
}

inline bool writeExecutedMoves(
    QDataStream& ps, const std::vector<std::vector<ReplayMoveEntry>>& moves,
    bool compactCoords) {
    for (const auto& stepMoves : moves) {
        ps << static_cast<quint8>(stepMoves.size());
        for (const ReplayMoveEntry& entry : stepMoves) {
            ps << static_cast<quint8>(entry.player);
            if (!writeMove(ps, entry.move, compactCoords)) return false;
        }
    }
    return ps.status() == QDataStream::Ok;
}

inline bool readExecutedMoves(
    QDataStream& ps, std::vector<std::vector<ReplayMoveEntry>>& outMoves,
    quint32 totalHalfTurns, index_t playerCount, bool compactCoords,
    QString& errMsg) {
    outMoves.resize(totalHalfTurns);
    for (quint32 h = 0; h < totalHalfTurns; ++h) {
        quint8 moveCount = 0;
        ps >> moveCount;
        if (ps.status() != QDataStream::Ok || moveCount > playerCount) {
            return setReplayError(errMsg,
                                  "Corrupted turn move table in replay.");
        }
        auto& stepMoves = outMoves[h];
        stepMoves.reserve(moveCount);
        for (quint8 m = 0; m < moveCount; ++m) {
            quint8 player = 0;
            Move move;
            ps >> player;
            if (ps.status() != QDataStream::Ok || player >= playerCount ||
                !readMove(ps, move, compactCoords, false)) {
                return setReplayError(errMsg,
                                      "Corrupted move record in replay.");
            }
            stepMoves.push_back({static_cast<index_t>(player), move});
        }
    }
    return true;
}

inline bool writeChatLog(QDataStream& ps,
                         const std::vector<ReplayChatMessage>& chat) {
    if (chat.size() > MAX_REPLAY_CHAT_MESSAGES) return false;
    ps << static_cast<quint32>(chat.size());
    for (const ReplayChatMessage& msg : chat) {
        ps << static_cast<quint32>(msg.halfTurn)
           << static_cast<qint8>(msg.sender);
        if (!writeUtf8(ps, msg.text)) return false;
    }
    return ps.status() == QDataStream::Ok;
}

inline bool readChatLog(QDataStream& ps,
                        std::vector<ReplayChatMessage>& outChat,
                        quint32 totalHalfTurns, index_t playerCount,
                        QString& errMsg) {
    quint32 chatCount = 0;
    ps >> chatCount;
    if (ps.status() != QDataStream::Ok ||
        chatCount > MAX_REPLAY_CHAT_MESSAGES) {
        return setReplayError(errMsg, "Corrupted chat log in replay.");
    }
    outChat.reserve(std::min<quint32>(chatCount, 4096u));
    for (quint32 i = 0; i < chatCount; ++i) {
        quint32 halfTurn = 0;
        qint8 sender = -1;
        std::string text;
        ps >> halfTurn >> sender;
        if (ps.status() != QDataStream::Ok || !readUtf8(ps, text) ||
            halfTurn > totalHalfTurns || sender < -1 || sender >= playerCount) {
            return setReplayError(errMsg,
                                  "Invalid chat message entry in replay.");
        }
        outChat.push_back({halfTurn, sender, std::move(text)});
    }
    return true;
}

// ---- Predicted-Baseline Sparse Delta Move Queue Codec -----------------------

enum class QueueDeltaOp : uint8_t {
    Clear = 0,
    Edit = 1,     ///< Pop `popBack` from predicted tail, then append moves
    Replace = 2,  ///< Replace entire queue with explicit move list
};

inline void fillStepExecMoves(const std::vector<ReplayMoveEntry>& entries,
                              index_t playerCount,
                              std::array<Move, MAX_REPLAY_PLAYERS>& out) {
    out.fill(Move{});
    for (const ReplayMoveEntry& e : entries) {
        if (e.player >= 0 && e.player < playerCount) out[e.player] = e.move;
    }
}

/// Advance `queue` from half-turn `h - 1` to the default prediction for `h`:
/// 1. Simulate `BasicGame::collectMoves()` consuming `prevExec` from front.
/// 2. If empty and `curExec` is `MOVE_ARMY`, predict `{curExec}` (0 bytes for
///    all single-step bots).
inline void advanceQueuePrediction(std::vector<Move>& queue,
                                   const Move& prevExec, const Move& curExec,
                                   bool hasPrev) {
    if (hasPrev) {
        if (prevExec.type != MoveType::EMPTY) {
            auto it = std::ranges::find_if(
                queue, [&](const Move& m) { return movesEqual(m, prevExec); });
            if (it != queue.end()) {
                queue.erase(queue.begin(), it + 1);
            } else {
                queue.clear();
            }
        } else {
            queue.clear();
        }
    }
    if (queue.empty() && curExec.type == MoveType::MOVE_ARMY) {
        queue.push_back(curExec);
    }
}

inline bool writeChainedMoves(QDataStream& ps, const Move* moves,
                              std::size_t count, bool compactCoords,
                              std::optional<Coord> prevTo) {
    for (std::size_t i = 0; i < count; ++i) {
        if (!writeMove(ps, moves[i], compactCoords, prevTo)) return false;
        prevTo = moves[i].type == MoveType::MOVE_ARMY
                     ? std::optional<Coord>(moves[i].to)
                     : std::nullopt;
    }
    return true;
}

inline bool readChainedMoves(QDataStream& ps, std::vector<Move>& dst,
                             std::size_t count, bool compactCoords,
                             std::optional<Coord> prevTo) {
    const std::size_t base = dst.size();
    dst.resize(base + count);
    for (std::size_t i = 0; i < count; ++i) {
        Move& m = dst[base + i];
        if (!readMove(ps, m, compactCoords, true, prevTo)) return false;
        prevTo = m.type == MoveType::MOVE_ARMY ? std::optional<Coord>(m.to)
                                               : std::nullopt;
    }
    return true;
}

inline bool writeMoveQueues(
    QDataStream& ps,
    const std::vector<std::vector<ReplayPlayerQueueEntry>>& queues,
    const std::vector<std::vector<ReplayMoveEntry>>& executedMoves,
    index_t playerCount, bool compactCoords) {
    QByteArray opsBuf;
    QDataStream os(&opsBuf, QIODevice::WriteOnly);
    configureReplayStream(os);

    const std::size_t totalHalfTurns = executedMoves.size();
    std::array<std::vector<Move>, MAX_REPLAY_PLAYERS> stateQueues{};
    std::array<Move, MAX_REPLAY_PLAYERS> prevExec{}, curExec{};
    std::array<const std::vector<Move>*, MAX_REPLAY_PLAYERS> actualPtrs{};
    static const std::vector<Move> kEmptyQueue;
    quint32 opCount = 0;

    for (std::size_t h = 0; h < totalHalfTurns; ++h) {
        fillStepExecMoves(executedMoves[h], playerCount, curExec);
        actualPtrs.fill(&kEmptyQueue);
        if (h < queues.size()) {
            for (const ReplayPlayerQueueEntry& pq : queues[h]) {
                if (pq.player >= 0 && pq.player < playerCount) {
                    actualPtrs[pq.player] = &pq.queue;
                }
            }
        }

        for (index_t p = 0; p < playerCount; ++p) {
            std::vector<Move>& predicted = stateQueues[p];
            advanceQueuePrediction(predicted, prevExec[p], curExec[p], h > 0);

            const std::vector<Move>& rawActual = *actualPtrs[p];
            const std::size_t actualLen = std::min<std::size_t>(
                rawActual.size(), MAX_REPLAY_QUEUE_LENGTH);

            std::size_t common = 0;
            const std::size_t maxCommon = std::min(predicted.size(), actualLen);
            while (common < maxCommon &&
                   movesEqual(predicted[common], rawActual[common])) {
                ++common;
            }
            if (common == predicted.size() && common == actualLen) continue;

            auto makeHeader = [&](QueueDeltaOp op) noexcept {
                return static_cast<quint8>((p & 0x0F) |
                                           (static_cast<uint8_t>(op) << 4));
            };

            if (actualLen == 0) {
                os << static_cast<quint32>(h)
                   << makeHeader(QueueDeltaOp::Clear);
            } else if (common > 0) {
                const quint16 popBack =
                    static_cast<quint16>(predicted.size() - common);
                const quint16 appendLen =
                    static_cast<quint16>(actualLen - common);
                os << static_cast<quint32>(h) << makeHeader(QueueDeltaOp::Edit)
                   << popBack << appendLen;
                const std::optional<Coord> prevTo =
                    predicted[common - 1].type == MoveType::MOVE_ARMY
                        ? std::optional<Coord>(predicted[common - 1].to)
                        : std::nullopt;
                if (!writeChainedMoves(os, rawActual.data() + common, appendLen,
                                       compactCoords, prevTo)) {
                    return false;
                }
            } else {
                const quint16 len = static_cast<quint16>(actualLen);
                os << static_cast<quint32>(h)
                   << makeHeader(QueueDeltaOp::Replace) << len;
                if (!writeChainedMoves(os, rawActual.data(), len, compactCoords,
                                       std::nullopt)) {
                    return false;
                }
            }

            predicted.assign(
                rawActual.begin(),
                rawActual.begin() + static_cast<std::ptrdiff_t>(actualLen));
            ++opCount;
        }
        prevExec = curExec;
    }

    ps << opCount;
    if (!opsBuf.isEmpty()) ps.writeRawData(opsBuf.constData(), opsBuf.size());
    return os.status() == QDataStream::Ok && ps.status() == QDataStream::Ok;
}

inline bool readMoveQueues(
    QDataStream& ps,
    std::vector<std::vector<ReplayPlayerQueueEntry>>& outQueues,
    const std::vector<std::vector<ReplayMoveEntry>>& executedMoves,
    quint32 totalHalfTurns, index_t playerCount, bool compactCoords,
    QString& errMsg) {
    quint32 opCount = 0;
    ps >> opCount;
    const uint64_t maxOps = static_cast<uint64_t>(totalHalfTurns) *
                            static_cast<uint64_t>(playerCount);
    if (ps.status() != QDataStream::Ok || opCount > maxOps) {
        return setReplayError(errMsg, "Corrupted move queue header in replay.");
    }

    outQueues.resize(totalHalfTurns);
    std::array<std::vector<Move>, MAX_REPLAY_PLAYERS> stateQueues{};
    std::array<Move, MAX_REPLAY_PLAYERS> prevExec{}, curExec{};

    struct PendingOp {
        quint32 halfTurn = 0;
        quint8 playerOp = 0;
    };
    quint32 opsRead = 0;
    std::optional<PendingOp> pending;
    auto fetchNextOp = [&]() -> bool {
        if (pending.has_value() || opsRead >= opCount) return true;
        PendingOp op;
        ps >> op.halfTurn >> op.playerOp;
        if (ps.status() != QDataStream::Ok || op.halfTurn >= totalHalfTurns ||
            (op.playerOp & 0xC0u) != 0) {
            return false;
        }
        pending = op;
        return true;
    };

    if (!fetchNextOp()) {
        return setReplayError(errMsg, "Corrupted move queue record in replay.");
    }

    for (quint32 h = 0; h < totalHalfTurns; ++h) {
        fillStepExecMoves(executedMoves[h], playerCount, curExec);
        for (index_t p = 0; p < playerCount; ++p) {
            advanceQueuePrediction(stateQueues[p], prevExec[p], curExec[p],
                                   h > 0);
        }

        index_t lastOpPlayer = -1;
        while (pending.has_value() && pending->halfTurn == h) {
            const index_t player =
                static_cast<index_t>(pending->playerOp & 0x0Fu);
            const uint8_t opVal = (pending->playerOp >> 4) & 0x03u;
            if (player >= playerCount || player <= lastOpPlayer ||
                opVal > static_cast<uint8_t>(QueueDeltaOp::Replace)) {
                return setReplayError(
                    errMsg, "Invalid move queue delta entry in replay.");
            }
            lastOpPlayer = player;
            pending.reset();
            ++opsRead;

            std::vector<Move>& q = stateQueues[player];
            const auto op = static_cast<QueueDeltaOp>(opVal);
            if (op == QueueDeltaOp::Clear) {
                q.clear();
            } else if (op == QueueDeltaOp::Edit) {
                quint16 popBack = 0, appendLen = 0;
                ps >> popBack >> appendLen;
                if (ps.status() != QDataStream::Ok || popBack > q.size() ||
                    q.size() - popBack + appendLen > MAX_REPLAY_QUEUE_LENGTH) {
                    return setReplayError(
                        errMsg, "Corrupted move queue edit in replay.");
                }
                q.resize(q.size() - popBack);
                const std::optional<Coord> prevTo =
                    (!q.empty() && q.back().type == MoveType::MOVE_ARMY)
                        ? std::optional<Coord>(q.back().to)
                        : std::nullopt;
                if (!readChainedMoves(ps, q, appendLen, compactCoords,
                                      prevTo)) {
                    return setReplayError(
                        errMsg, "Corrupted move queue entry in replay.");
                }
            } else {
                quint16 len = 0;
                ps >> len;
                if (ps.status() != QDataStream::Ok ||
                    len > MAX_REPLAY_QUEUE_LENGTH) {
                    return setReplayError(
                        errMsg, "Invalid move queue length in replay.");
                }
                q.clear();
                if (!readChainedMoves(ps, q, len, compactCoords,
                                      std::nullopt)) {
                    return setReplayError(
                        errMsg, "Corrupted move queue entry in replay.");
                }
            }

            if (!fetchNextOp()) {
                return setReplayError(errMsg,
                                      "Corrupted move queue record in replay.");
            }
        }

        if (pending.has_value() && pending->halfTurn < h) {
            return setReplayError(errMsg,
                                  "Out-of-order move queue record in replay.");
        }

        auto& stepQueues = outQueues[h];
        for (index_t p = 0; p < playerCount; ++p) {
            if (!stateQueues[p].empty()) {
                stepQueues.push_back({p, stateQueues[p]});
            }
        }
        prevExec = curExec;
    }

    if (opsRead != opCount || pending.has_value()) {
        return setReplayError(errMsg,
                              "Unexpected trailing move queue ops in replay.");
    }
    return true;
}

// ---- Shared Header Deserializer ---------------------------------------------

inline bool readReplayHeaderStream(QDataStream& ds, ReplayHeaderInfo& out,
                                   QString& errMsg) {
    quint32 magic = 0, flags = 0;
    quint16 formatVersion = 0, rulesVersion = 0;
    ds >> magic >> formatVersion >> rulesVersion >> flags;
    if (ds.status() != QDataStream::Ok) {
        return setReplayError(errMsg, "Invalid or truncated replay header.");
    }
    if (magic != MAGIC_REPLAY) {
        return setReplayError(
            errMsg, "Invalid replay file: unrecognized magic number.");
    }
    if (formatVersion != REPLAY_FORMAT_VERSION) {
        return setReplayError(errMsg,
                              QString("Unsupported replay format version (%1).")
                                  .arg(formatVersion));
    }

    out = ReplayHeaderInfo{};
    out.formatVersion = formatVersion;
    out.rulesVersion = rulesVersion;
    out.metadata.rulesVersion = rulesVersion;
    out.hasChat = (flags & REPLAY_FLAG_HAS_CHAT) != 0;
    out.hasMoveQueues = (flags & REPLAY_FLAG_HAS_MOVE_QUEUES) != 0;

    qint64 recordedAtUtcMs = 0;
    quint32 initialSpeed = 1, totalHalfTurns = 0, modifiersMask = 0;
    qint32 winner = -1;
    ReplayStateHash finalStateHash{};
    quint8 playerCount = 0;

    if (!readUtf8(ds, out.metadata.appVersion)) {
        return setReplayError(errMsg, "Invalid or corrupted replay metadata.");
    }
    ds >> recordedAtUtcMs;
    if (!readUtf8(ds, out.metadata.mapTitle) ||
        !readUtf8(ds, out.metadata.mapAuthor)) {
        return setReplayError(errMsg, "Invalid or corrupted replay metadata.");
    }
    ds >> initialSpeed >> totalHalfTurns >> winner;
    if (ds.readRawData(reinterpret_cast<char*>(finalStateHash.data()),
                       static_cast<int>(finalStateHash.size())) !=
        static_cast<int>(finalStateHash.size())) {
        return setReplayError(errMsg, "Invalid or corrupted replay metadata.");
    }
    ds >> modifiersMask >> playerCount;

    if (ds.status() != QDataStream::Ok) {
        return setReplayError(errMsg, "Invalid or corrupted replay metadata.");
    }
    if (totalHalfTurns > MAX_REPLAY_HALF_TURNS) {
        return setReplayError(errMsg,
                              "Replay length exceeds supported maximum.");
    }
    if ((modifiersMask & ~VALID_MODIFIER_MASK) != 0) {
        return setReplayError(errMsg,
                              "Replay contains unknown modifier flags.");
    }
    if (playerCount == 0 || playerCount > MAX_REPLAY_PLAYERS) {
        return setReplayError(errMsg, "Invalid player count in replay file.");
    }
    if (winner < -1 || winner >= static_cast<qint32>(playerCount)) {
        return setReplayError(errMsg, "Invalid winner index in replay header.");
    }

    if (recordedAtUtcMs != 0) {
        out.metadata.recordedAt =
            QDateTime::fromMSecsSinceEpoch(recordedAtUtcMs, QTimeZone::UTC)
                .toLocalTime();
    }
    out.metadata.initialSpeed = std::max<uint32_t>(initialSpeed, 1u);
    out.metadata.winner = winner;
    out.metadata.finalStateHash = finalStateHash;
    out.totalHalfTurns = totalHalfTurns;
    out.modifiers = unpackModifiers(modifiersMask);
    if (!isValidModifiers(out.modifiers)) {
        return setReplayError(
            errMsg, "Replay contains an invalid combination of modifiers.");
    }

    out.players.resize(playerCount);
    for (quint8 i = 0; i < playerCount; ++i) {
        std::string name;
        quint8 kind = 0;
        if (!readUtf8(ds, name)) {
            return setReplayError(errMsg,
                                  "Corrupted player metadata in replay file.");
        }
        ds >> kind;
        if (ds.status() != QDataStream::Ok || kind > 2) {
            return setReplayError(errMsg,
                                  "Corrupted player metadata in replay file.");
        }
        out.players[i] = {std::move(name), static_cast<ReplayPlayerKind>(kind)};
    }

    quint16 width = 0, height = 0;
    ds >> width >> height;
    if (ds.status() != QDataStream::Ok || width == 0 || height == 0 ||
        width > MAX_REPLAY_BOARD_DIM || height > MAX_REPLAY_BOARD_DIM) {
        return setReplayError(errMsg,
                              "Invalid board dimensions in replay file.");
    }
    out.width = width;
    out.height = height;
    return true;
}

}  // namespace detail

/// Default directory for storing replay files (next to the executable).
inline QString defaultReplayDirectory() {
    return QDir(QCoreApplication::applicationDirPath()).filePath("replays");
}

/// Build a timestamped default filename such as `replay_20261208_201530.lgr`.
inline QString makeDefaultReplayFileName(
    const QDateTime& timestamp = QDateTime::currentDateTime()) {
    const QDateTime localTs = timestamp.isValid()
                                  ? timestamp.toLocalTime()
                                  : QDateTime::currentDateTime();
    return QStringLiteral("replay_") +
           localTs.toString(QStringLiteral("yyyyMMdd_HHmmss")) +
           QStringLiteral(".lgr");
}

/// Read only the uncompressed header of a `.lgr` replay without decompressing
/// the payload (fast for listing/inspecting replay folders).
inline bool readReplayHeader(const QString& filename, ReplayHeaderInfo& out,
                             QString& errMsg) {
    errMsg.clear();
    QFile file(filename);
    if (!file.open(QIODevice::ReadOnly)) {
        return detail::setReplayError(
            errMsg,
            QString("Failed to open replay file:\n%1").arg(file.errorString()));
    }
    QDataStream ds(&file);
    detail::configureReplayStream(ds);
    return detail::readReplayHeaderStream(ds, out, errMsg);
}

/// Serialize `replay` to disk atomically in the unified `.lgr` v1 format.
inline bool saveReplay(const QString& filename, const ReplayData& replay,
                       QString& errMsg, ReplaySaveOptions options) {
    const int width = replay.initialBoard.getWidth();
    const int height = replay.initialBoard.getHeight();
    const index_t playerCount = replay.playerCount();
    if (width <= 0 || height <= 0 || width > detail::MAX_REPLAY_BOARD_DIM ||
        height > detail::MAX_REPLAY_BOARD_DIM) {
        return detail::setReplayError(errMsg,
                                      "Invalid board dimensions for replay.");
    }
    if (playerCount <= 0 || playerCount > detail::MAX_REPLAY_PLAYERS) {
        return detail::setReplayError(errMsg,
                                      "Invalid player count for replay.");
    }
    if (!isValidModifiers(replay.modifiers)) {
        return detail::setReplayError(errMsg,
                                      "Invalid game modifiers for replay.");
    }
    if (replay.totalHalfTurns() > detail::MAX_REPLAY_HALF_TURNS) {
        return detail::setReplayError(
            errMsg, "Replay length exceeds supported maximum.");
    }

    const bool includeChat = options.includeChat && replay.hasChat();
    const bool includeQueues =
        options.includeMoveQueues && replay.hasMoveQueues();
    const quint32 flags =
        (includeChat ? detail::REPLAY_FLAG_HAS_CHAT : 0u) |
        (includeQueues ? detail::REPLAY_FLAG_HAS_MOVE_QUEUES : 0u);
    const bool compactCoords = width <= 255 && height <= 255;

    QByteArray rawPayload;
    {
        QDataStream ps(&rawPayload, QIODevice::WriteOnly);
        detail::configureReplayStream(ps);

        bool ok =
            detail::writeChunk(ps, detail::CHUNK_INIT, [&](QDataStream& cs) {
                return detail::writeBoard(cs, replay.initialBoard);
            });
        ok = ok &&
             detail::writeChunk(ps, detail::CHUNK_MOVE, [&](QDataStream& cs) {
                 return detail::writeExecutedMoves(cs, replay.halfTurnMoves,
                                                   compactCoords);
             });
        if (ok && includeChat) {
            ok = detail::writeChunk(
                ps, detail::CHUNK_CHAT, [&](QDataStream& cs) {
                    return detail::writeChatLog(cs, replay.chatMessages);
                });
        }
        if (ok && includeQueues) {
            ok = detail::writeChunk(
                ps, detail::CHUNK_QUEU, [&](QDataStream& cs) {
                    return detail::writeMoveQueues(cs, replay.halfTurnQueues,
                                                   replay.halfTurnMoves,
                                                   playerCount, compactCoords);
                });
        }
        if (!ok || static_cast<quint32>(rawPayload.size()) >
                       detail::MAX_REPLAY_UNCOMPRESSED_BYTES) {
            return detail::setReplayError(
                errMsg, "Failed to serialize replay payload.");
        }
    }

    const QByteArray compressed = qCompress(rawPayload, 9);
    if (compressed.isEmpty() || static_cast<quint32>(compressed.size()) >
                                    detail::MAX_REPLAY_COMPRESSED_BYTES) {
        return detail::setReplayError(
            errMsg, "Compressed replay payload exceeds supported maximum.");
    }

    QSaveFile file(filename);
    if (!file.open(QIODevice::WriteOnly)) {
        return detail::setReplayError(
            errMsg, QString("Failed to open replay file for writing:\n%1")
                        .arg(file.errorString()));
    }

    QDataStream ds(&file);
    detail::configureReplayStream(ds);

    const qint64 recordedAtUtcMs =
        replay.metadata.recordedAt.isValid()
            ? replay.metadata.recordedAt.toUTC().toMSecsSinceEpoch()
            : 0;
    const quint16 rulesVersion = replay.metadata.rulesVersion != 0
                                     ? replay.metadata.rulesVersion
                                     : REPLAY_RULES_VERSION;

    ds << detail::MAGIC_REPLAY << detail::REPLAY_FORMAT_VERSION << rulesVersion
       << flags;
    bool headerOk = detail::writeUtf8(ds, replay.metadata.appVersion);
    ds << recordedAtUtcMs;
    headerOk = headerOk && detail::writeUtf8(ds, replay.metadata.mapTitle) &&
               detail::writeUtf8(ds, replay.metadata.mapAuthor);
    ds << static_cast<quint32>(
              std::max<uint32_t>(replay.metadata.initialSpeed, 1u))
       << static_cast<quint32>(replay.totalHalfTurns())
       << static_cast<qint32>(replay.metadata.winner);
    ds.writeRawData(
        reinterpret_cast<const char*>(replay.metadata.finalStateHash.data()),
        static_cast<int>(replay.metadata.finalStateHash.size()));
    ds << static_cast<quint32>(packModifiers(replay.modifiers))
       << static_cast<quint8>(playerCount);

    for (const ReplayPlayerInfo& player : replay.players) {
        headerOk = headerOk && detail::writeUtf8(ds, player.name);
        ds << static_cast<quint8>(player.kind);
    }

    ds << static_cast<quint16>(width) << static_cast<quint16>(height);
    detail::writeBytes(ds, compressed);

    if (!headerOk || ds.status() != QDataStream::Ok || !file.commit()) {
        file.cancelWriting();
        return detail::setReplayError(errMsg,
                                      "Failed to write replay file to disk.");
    }

    errMsg.clear();
    return true;
}

/// Convenience overload preserving whatever optional sections `replay` carries.
inline bool saveReplay(const QString& filename, const ReplayData& replay,
                       QString& errMsg) {
    return saveReplay(filename, replay, errMsg,
                      {replay.hasChat(), replay.hasMoveQueues()});
}

/// Load a unified `.lgr` v1 replay file from disk.
inline ReplayData loadReplay(const QString& filename, QString& errMsg) {
    errMsg.clear();
    auto fail = [&](const QString& msg) -> ReplayData {
        errMsg = msg;
        return {};
    };

    QFile file(filename);
    if (!file.open(QIODevice::ReadOnly)) {
        return fail(
            QString("Failed to open replay file:\n%1").arg(file.errorString()));
    }

    QDataStream ds(&file);
    detail::configureReplayStream(ds);

    ReplayHeaderInfo header;
    if (!detail::readReplayHeaderStream(ds, header, errMsg)) return {};

    QByteArray compressed;
    if (!detail::readBytes(ds, compressed,
                           detail::MAX_REPLAY_COMPRESSED_BYTES) ||
        !ds.atEnd()) {
        return fail("Invalid or corrupted replay payload.");
    }
    if (compressed.size() < 4) {
        return fail("Replay payload is truncated or corrupted.");
    }
    const quint32 expectedPayloadBytes = qFromBigEndian<quint32>(
        reinterpret_cast<const uchar*>(compressed.constData()));
    if (expectedPayloadBytes == 0 ||
        expectedPayloadBytes > detail::MAX_REPLAY_UNCOMPRESSED_BYTES) {
        return fail("Replay payload size exceeds supported maximum.");
    }

    const QByteArray rawPayload = qUncompress(compressed);
    if (rawPayload.isEmpty()) {
        return fail("Failed to decompress replay payload. File is corrupted.");
    }

    ReplayData replay;
    replay.metadata = std::move(header.metadata);
    replay.modifiers = header.modifiers;
    replay.players = std::move(header.players);

    const index_t playerCount = replay.playerCount();
    const bool compactCoords = header.width <= 255 && header.height <= 255;

    QDataStream ps(rawPayload);
    detail::configureReplayStream(ps);

    bool hasInit = false, hasMove = false, hasChat = false, hasQueue = false;
    QByteArray deferredQueueChunk;

    auto decodeSection = [&](const QByteArray& body, bool& seen,
                             const char* name, auto&& reader) -> bool {
        if (seen) {
            return detail::setReplayError(
                errMsg, QString("Duplicate %1 section.").arg(name));
        }
        QDataStream cs(body);
        detail::configureReplayStream(cs);
        if (!reader(cs) || !cs.atEnd()) {
            if (errMsg.isEmpty()) {
                errMsg = QString("Trailing bytes in %1 section.").arg(name);
            }
            return false;
        }
        seen = true;
        return true;
    };

    while (!ps.atEnd()) {
        quint32 tag = 0, bodyLen = 0;
        ps >> tag >> bodyLen;
        if (ps.status() != QDataStream::Ok) {
            return fail("Corrupted chunk header in replay payload.");
        }
        if (static_cast<qint64>(bodyLen) >
            ps.device()->size() - ps.device()->pos()) {
            return fail("Truncated chunk body in replay payload.");
        }

        if (tag != detail::CHUNK_INIT && tag != detail::CHUNK_MOVE &&
            tag != detail::CHUNK_CHAT && tag != detail::CHUNK_QUEU) {
            if (detail::isCriticalChunkTag(tag)) {
                return fail("Replay contains an unsupported required section.");
            }
            if (bodyLen > 0 && ps.skipRawData(static_cast<int>(bodyLen)) !=
                                   static_cast<int>(bodyLen)) {
                return fail("Failed to skip optional replay section.");
            }
            continue;
        }

        QByteArray body(static_cast<qsizetype>(bodyLen), Qt::Uninitialized);
        if (bodyLen > 0 &&
            ps.readRawData(body.data(), static_cast<int>(bodyLen)) !=
                static_cast<int>(bodyLen)) {
            return fail("Failed to read replay section data.");
        }

        if (tag == detail::CHUNK_INIT) {
            if (!decodeSection(
                    body, hasInit, "initial board", [&](QDataStream& cs) {
                        return detail::readBoard(cs, replay.initialBoard,
                                                 header.height, header.width,
                                                 playerCount, errMsg);
                    })) {
                return {};
            }
        } else if (tag == detail::CHUNK_MOVE) {
            if (header.totalHalfTurns > static_cast<quint32>(body.size())) {
                return fail("Replay length is inconsistent with move data.");
            }
            if (!decodeSection(
                    body, hasMove, "move table", [&](QDataStream& cs) {
                        return detail::readExecutedMoves(
                            cs, replay.halfTurnMoves, header.totalHalfTurns,
                            playerCount, compactCoords, errMsg);
                    })) {
                return {};
            }
        } else if (tag == detail::CHUNK_CHAT) {
            if (!decodeSection(body, hasChat, "chat", [&](QDataStream& cs) {
                    return detail::readChatLog(cs, replay.chatMessages,
                                               header.totalHalfTurns,
                                               playerCount, errMsg);
                })) {
                return {};
            }
            replay.includesChat = true;
        } else if (tag == detail::CHUNK_QUEU) {
            if (hasQueue) return fail("Duplicate move queue section.");
            deferredQueueChunk = std::move(body);
            hasQueue = true;
        }
    }

    if (!hasInit || !hasMove) {
        return fail("Replay is missing required board or move sections.");
    }

    if (hasQueue) {
        bool queueDecoded = false;
        if (!decodeSection(deferredQueueChunk, queueDecoded, "move queue",
                           [&](QDataStream& cs) {
                               return detail::readMoveQueues(
                                   cs, replay.halfTurnQueues,
                                   replay.halfTurnMoves, header.totalHalfTurns,
                                   playerCount, compactCoords, errMsg);
                           })) {
            return {};
        }
        replay.includesMoveQueues = true;
    }

    return replay;
}

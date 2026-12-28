// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

/**
 * @file map.hpp
 *
 * LocalGen Module: core
 *
 * Map I/O
 *
 * Supports: `.lg` (v5); `.lgmp` (v6); and `.json` (official).
 */

#include <QByteArray>
#include <QDataStream>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QSaveFile>
#include <QString>
#include <QStringTokenizer>
#include <QStringView>
#include <cassert>
#include <string>
#include <string_view>
#include <utility>

#include "board.hpp"

struct MapMetadata {
    QString title;
    QString author;
    QDateTime creationDateTime;
    QString description;
};

struct MapDocument {
    MapMetadata metadata;
    Board board;
};

inline constexpr int MAP_V6_VALUE_BIAS = 16384;
inline constexpr int MAP_V6_MIN_VALUE = -MAP_V6_VALUE_BIAS;
inline constexpr int MAP_V6_MAX_VALUE = 32767 - MAP_V6_VALUE_BIAS;

namespace detail {

template <typename WriteFn>
inline bool saveMapFileAtomically(const QString& filename,
                                  QIODevice::OpenMode mode, QString& errMsg,
                                  WriteFn&& writeFn) {
    auto fmtErr = [](const QString& prefix, const QString& detail) {
        return detail.isEmpty() ? prefix + u'.'
                                : prefix + QLatin1StringView(": ") + detail;
    };
    errMsg.clear();
    QSaveFile mapFile(filename);
    if (!mapFile.open(mode)) {
        errMsg = fmtErr(QStringLiteral("Failed to open map file"),
                        mapFile.errorString());
        return false;
    }
    if (!writeFn(mapFile) || !mapFile.flush() ||
        mapFile.error() != QFileDevice::NoError || !mapFile.commit()) {
        const QString detailErr = mapFile.errorString();
        mapFile.cancelWriting();
        errMsg = fmtErr(QStringLiteral("Failed to write map file"), detailErr);
        return false;
    }
    return true;
}

inline constexpr quint32 MAGIC_6 = 0x4C47364D;
inline constexpr int V5_TYPE_CODES[TILE_TYPE_COUNT] = {3, 0, 2, 4, 1, 5, 6, 7};
inline constexpr tile_type_e V5_TILE_TYPES[TILE_TYPE_COUNT] = {
    TILE_BLANK, TILE_SWAMP,  TILE_MOUNTAIN, TILE_SPAWN,
    TILE_CITY,  TILE_DESERT, TILE_LOOKOUT,  TILE_OBSERVATORY};

constexpr intmax_t PMod(intmax_t& x) noexcept {
    intmax_t res = x & 63;  // 63 = 0b111111
    x >>= 6;
    return res;
}

inline constexpr int CHAR_AD = 48;

constexpr std::string v5Zip(const Board& board) {
    const int height = board.getHeight(), width = board.getWidth();

    std::string strZip;
    strZip.reserve(4 + 10 * std::size_t(height * width));
    intmax_t k1 = height, k2 = width;
    strZip.push_back(PMod(k1) + CHAR_AD);
    strZip.push_back(PMod(k1) + CHAR_AD);
    strZip.push_back(PMod(k2) + CHAR_AD);
    strZip.push_back(PMod(k2) + CHAR_AD);

    for (int i = 1; i <= height; i++)
        for (int j = 1; j <= width; j++) {
            const Tile& tile = board.tileAt(i, j);
            strZip.push_back(tile.occupier + CHAR_AD);

            assert(tile.type >= 0 && tile.type < TILE_TYPE_COUNT);
            const int type = V5_TYPE_CODES[tile.type];
            const char ch = (type << 2) + (tile.lit << 1);
            k1 = tile.type == TILE_SPAWN ? 0 : tile.army;

            const bool negative = k1 < 0;
            if (negative) k1 = -k1;

            strZip.push_back(ch + CHAR_AD + negative);

            for (k2 = 1; k2 <= 8; k2++) strZip.push_back(PMod(k1) + CHAR_AD);
        }
    return strZip;
}

constexpr Board v5Unzip(std::string_view s, int height, int width) {
    auto dec = [&](std::size_t i) noexcept { return s[i] - CHAR_AD; };

    Board board(height, width);
    std::size_t k = 4;
    for (int i = 1; i <= height; i++)
        for (int j = 1; j <= width; j++, k += 8) {
            Tile& tile = board.tileAt(i, j);
            tile.occupier = dec(k++);
            if (tile.occupier == 0) tile.occupier = -1;
            int meta = dec(k++), type = meta >> 2;
            bool f = meta & 1;
            tile.lit = (meta >> 1) & 1;
            tile.type = type >= 0 && type < TILE_TYPE_COUNT
                            ? V5_TILE_TYPES[type]
                            : TILE_BLANK;

            if (tile.type != TILE_SPAWN) {
                army_t army = 0;
                for (int p = 7; p >= 0; p--) army = (army << 6) + dec(k + p);
                tile.army = f ? -army : army;
            }
        }

    return board;
}

}  // namespace detail

inline Board openMap_v5(const QString& filename, QString& errMsg) {
    QFile mapFile(filename);
    if (!mapFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        errMsg = "Failed to open map file.";
        return {};
    }
    QByteArray encoded = mapFile.readLine();
    while (!encoded.isEmpty() &&
           (encoded.endsWith('\n') || encoded.endsWith('\r'))) {
        encoded.chop(1);
    }
    if (encoded.size() < 4) {
        errMsg = "Invalid or truncated v5 map file.";
        return {};
    }
    int d[4];
    for (int i = 0; i < 4; ++i) {
        d[i] = static_cast<unsigned char>(encoded[i]) - detail::CHAR_AD;
        if (d[i] < 0 || d[i] >= 64) {
            errMsg = "Invalid v5 map dimensions.";
            return {};
        }
    }
    const int height = (d[1] << 6) + d[0], width = (d[3] << 6) + d[2];
    const qsizetype expectedSize =
        4 + 10 * static_cast<qsizetype>(height) * width;
    if (height <= 0 || width <= 0 || encoded.size() < expectedSize) {
        errMsg = "Invalid or truncated v5 map data.";
        return {};
    }
    return detail::v5Unzip(
        std::string_view(encoded.constData(), std::size_t(encoded.size())),
        height, width);
}

inline MapDocument openMap_v6(const QString& filename, QString& errMsg) {
    QFile mapFile(filename);
    if (!mapFile.open(QIODevice::ReadOnly)) {
        errMsg = "Failed to open map file.";
        return {};
    }

    QDataStream ds(&mapFile);
    ds.setVersion(QDataStream::Qt_6_7);
    ds.setByteOrder(QDataStream::BigEndian);

    quint32 magic = 0;
    ds >> magic;
    if (magic != detail::MAGIC_6) {
        errMsg = "Invalid map file: bad magic number.";
        return {};
    }

    QString mapTitle, author, description;
    QDateTime creationDateTime;
    ds >> mapTitle >> author >> creationDateTime >> description;

    quint16 w16, h16;
    QByteArray compressed;
    ds >> w16 >> h16 >> compressed;

    if (ds.status() != QDataStream::Ok) {
        errMsg = "Invalid or corrupted map file format.";
        return {};
    }

    if (!creationDateTime.isValid()) {
        errMsg =
            "Invalid .lgmp metadata: creation datetime is"
            " missing or corrupted.";
        return {};
    }

    MapMetadata metadata{std::move(mapTitle), std::move(author),
                         std::move(creationDateTime), std::move(description)};

    // decompress map data
    const int width = w16, height = h16;
    if (!isValidBoardSize(width, height)) {
        errMsg = "Invalid map dimensions.";
        return {};
    }
    const QByteArray raw = qUncompress(compressed);
    if (raw.isEmpty()) {
        errMsg = "Failed to decompress map data. The file is corrupted.";
        return {};
    }

    const qsizetype expectedBits = width * height * 19LL;
    const qsizetype expectedBytes = (expectedBits + 7) / 8;
    if (raw.size() != expectedBytes) {
        errMsg = "Decompressed data size mismatch. The file is corrupted.";
        return {};
    }

    const auto* bytes = reinterpret_cast<const uchar*>(raw.constData());

    // unpack tile from 19 bits
    constexpr auto unpackTile = [](quint32 p) noexcept {
        Tile tile;
        tile.type = static_cast<tile_type_e>((p >> 16) & 0x7);
        tile.lit = ((p >> 15) & 0x1);
        int val = (p & 0x7FFF) - MAP_V6_VALUE_BIAS;
        if (tile.type == TILE_SPAWN)
            tile.spawnTeam = val;
        else
            tile.army = val;
        return tile;
    };

    Board board(height, width);
    qsizetype offset = 0;
    for (int r = 1; r <= height; ++r) {
        for (int c = 1; c <= width; ++c) {
            quint32 packed = 0;
            for (int b = 0; b < 19; ++b, ++offset)
                if (bytes[offset >> 3] & (1u << (offset & 7)))
                    packed |= (1u << b);
            board.tileAt(r, c) = unpackTile(packed);
        }
    }

    return {std::move(metadata), std::move(board)};
}

inline MapDocument openOfficialMap(const QByteArray& data, QString& errMsg) {
    QJsonParseError error;
    QJsonDocument doc = QJsonDocument::fromJson(data, &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject()) {
        errMsg = "This is not a valid JSON file.";
        return {};
    }

    QJsonObject obj = doc.object();
    int width = obj.value(QLatin1StringView("width")).toInt(),
        height = obj.value(QLatin1StringView("height")).toInt();
    const QString mapStr = obj.value(QLatin1StringView("map")).toString();
    if (!isValidBoardSize(width, height) || mapStr.isEmpty()) {
        errMsg = "Missing or invalid map configuration.";
        return {};
    }

    const QString mapTitle = obj.value(QLatin1StringView("title")).toString();
    const QString author = obj.value(QLatin1StringView("username")).toString();
    const QString description =
        obj.value(QLatin1StringView("description")).toString().trimmed();
    const QString createdAt =
        obj.value(QLatin1StringView("created_at")).toString();

    if (mapTitle.isEmpty() || createdAt.isEmpty()) {
        errMsg =
            "Missing required metadata. Official JSON maps must include "
            "non-empty title and created_at fields.";
        return {};
    }

    QDateTime creationDateTime = QDateTime::fromString(createdAt, Qt::ISODate);

    if (!creationDateTime.isValid()) {
        errMsg =
            "Invalid created_at metadata. Expected an ISO-8601 datetime "
            "string.";
        return {};
    }
    creationDateTime = creationDateTime.toLocalTime();

    const QStringView mapView(mapStr);
    const qsizetype tileCount = mapView.count(u',') + 1;
    if (tileCount != width * height) {
        errMsg = QString(
                     "Inconsistent map data: number of tiles "
                     "(%1) does not match width*height (%2).")
                     .arg(tileCount)
                     .arg(width * height);
        return {};
    }

    Board board(height, width);
    const auto tileCodes = mapView.tokenize(u',');
    auto tileIt = tileCodes.begin();
    for (int r = 0; r < height; ++r) {
        for (int c = 0; c < width; ++c, ++tileIt) {
            QStringView tileCode = tileIt->trimmed();
            auto& tile = board.tileAt(r + 1, c + 1);
            if (tileCode.startsWith(u"L_")) {
                tile.lit = true;
                tileCode = tileCode.mid(2);
            }
            if (tileCode.isEmpty()) {
                tile.type = TILE_BLANK;
                continue;
            }
            bool ok;
            int army = tileCode.toInt(&ok);
            if (ok) {
                tile.type = TILE_CITY;
                tile.army = army;
                continue;
            }
            switch (tileCode.at(0).unicode()) {
                case 'g':
                    tile.type = TILE_SPAWN;
                    tile.spawnTeam = tileCode.length() == 1
                                         ? 0
                                         : tileCode.at(1).unicode() - 'A' + 1;
                    continue;
                case 'm': tile.type = TILE_MOUNTAIN; continue;
                case 'l': tile.type = TILE_LOOKOUT; continue;
                case 'o': tile.type = TILE_OBSERVATORY; continue;
                case 'd': tile.type = TILE_DESERT; continue;
                case 's': tile.type = TILE_SWAMP; continue;
                case 'n':
                    tile.type = TILE_NEUTRAL;
                    tile.army = tileCode.mid(1).toInt(&ok);
                    if (ok) continue;
                default:
                    tile.type = TILE_BLANK;
                    tile.occupier = -2;  // mark as unrecognized tile
            }
        }
    }

    MapMetadata metadata{mapTitle, author, creationDateTime, description};
    return {std::move(metadata), std::move(board)};
}

inline MapDocument openOfficialMap(const QString& filename, QString& errMsg) {
    QFile mapFile(filename);
    if (!mapFile.open(QIODevice::ReadOnly)) {
        errMsg = "Failed to open map file.";
        return {};
    }
    return openOfficialMap(mapFile.readAll(), errMsg);
}

inline MapDocument openMap(const QString& filename, QString& errMsg,
                           QString* format = nullptr) {
    errMsg.clear();
    const QString ext = QFileInfo(filename).suffix().toLower();
    if (format) *format = ext;
    if (ext == u"lgmp") return openMap_v6(filename, errMsg);
    if (ext == u"lg") return MapDocument{.board = openMap_v5(filename, errMsg)};
    if (ext == u"json") return openOfficialMap(filename, errMsg);
    errMsg = QStringLiteral("Unsupported map extension '") +
             (ext.isEmpty() ? QString() : QStringLiteral(".") + ext) +
             QStringLiteral("' (expected .lgmp, .lg, or .json).");
    return {};
}

inline bool saveMap_v5(const QString& filename, const Board& board,
                       QString& errMsg) {
    const std::string encoded = detail::v5Zip(board);
    return detail::saveMapFileAtomically(
        filename, QIODevice::WriteOnly | QIODevice::Text, errMsg,
        [&](QSaveFile& f) {
            const auto size = static_cast<qint64>(encoded.size());
            return f.write(encoded.data(), size) == size;
        });
}

inline bool saveMap_v6(const QString& filename, const MapDocument& doc,
                       QString& errMsg) {
    const Board& board = doc.board;
    const MapMetadata& metadata = doc.metadata;
    const int width = board.getWidth(), height = board.getHeight();

    // 19 bits per tile, thus packed into uint32
    constexpr auto packTile = [](const Tile& tile) noexcept -> quint32 {
        // [18..16] type (3) | [15] lit | [14..0] army+MAP_V6_VALUE_BIAS
        int type = tile.type, lit = tile.lit,
            val = tile.type == TILE_SPAWN ? tile.spawnTeam : tile.army;
        return (type << 16) | (lit << 15) | (val + MAP_V6_VALUE_BIAS);
    };

    QByteArray raw((height * width * 19LL + 7) / 8, '\0');
    auto* bytes = reinterpret_cast<uchar*>(raw.data());
    qsizetype offset = 0;
    for (int r = 1; r <= height; ++r) {
        for (int c = 1; c <= width; ++c) {
            quint32 packed = packTile(board.tileAt(r, c));
            for (int b = 0; b < 19; ++b, ++offset) {
                if ((packed >> b) & 1)
                    bytes[offset >> 3] |= (1u << (offset & 7));
            }
        }
    }
    QByteArray compressed = qCompress(raw, 9);
    if (compressed.isEmpty()) {
        errMsg = QStringLiteral("Failed to compress map data.");
        return false;
    }

    return detail::saveMapFileAtomically(
        filename, QIODevice::WriteOnly, errMsg, [&](QSaveFile& f) {
            QDataStream ds(&f);
            ds.setVersion(QDataStream::Qt_6_7);
            ds.setByteOrder(QDataStream::BigEndian);
            ds << detail::MAGIC_6 << metadata.title << metadata.author
               << metadata.creationDateTime << metadata.description;
            ds << quint16(width) << quint16(height) << compressed;
            return ds.status() == QDataStream::Ok;
        });
}

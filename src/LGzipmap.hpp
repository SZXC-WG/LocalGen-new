/* This is LGzipmap.hpp file of LocalGen.                                */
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

#ifndef LGZIPMAP_HPP_
#define LGZIPMAP_HPP_

#include "LGdef.hpp"

std::string encodeMap() {
    const size_t encodedSize =
        4 + 10ULL * static_cast<size_t>(mapH) * static_cast<size_t>(mapW);
    if (mapH < 1 || mapW < 1 || encodedSize >= LEN_ZIP) return {};

    std::string encoded;
    encoded.reserve(encodedSize);
    encoded.push_back(static_cast<char>((mapH & 63) + CHAR_AD));
    encoded.push_back(static_cast<char>(((mapH >> 6) & 63) + CHAR_AD));
    encoded.push_back(static_cast<char>((mapW & 63) + CHAR_AD));
    encoded.push_back(static_cast<char>(((mapW >> 6) & 63) + CHAR_AD));

    for (int i = 1; i <= mapH; ++i) {
        for (int j = 1; j <= mapW; ++j) {
            const Tile& tile = gameMap[i][j];
            encoded.push_back(static_cast<char>(tile.player + CHAR_AD));

            unsigned long long army =
                tile.army < 0 ? 0ULL - static_cast<unsigned long long>(tile.army)
                              : static_cast<unsigned long long>(tile.army);
            const int headerBits = (tile.type << 2) + (tile.lit << 1) +
                                   static_cast<int>(tile.army < 0);
            encoded.push_back(static_cast<char>(headerBits + CHAR_AD));
            for (int digit = 0; digit < 8; ++digit) {
                encoded.push_back(static_cast<char>((army & 63ULL) + CHAR_AD));
                army >>= 6;
            }
        }
    }
    return encoded;
}

bool decodeMap(std::string_view encoded) {
    while (!encoded.empty() &&
           (encoded.back() == '\r' || encoded.back() == '\n')) {
        encoded.remove_suffix(1);
    }
    if (encoded.size() < 4) {
        mapH = mapW = 0;
        return false;
    }
    const auto digit = [&encoded](size_t index) {
        return static_cast<unsigned char>(encoded[index]) - CHAR_AD;
    };
    if (digit(0) > 63 || digit(1) > 63 || digit(2) > 63 || digit(3) > 63) {
        mapH = mapW = 0;
        return false;
    }

    const int decodedHeight = (digit(1) << 6) + digit(0);
    const int decodedWidth = (digit(3) << 6) + digit(2);
    if (decodedHeight < 1 || decodedHeight > MAX_MAP_SIZE ||
        decodedWidth < 1 || decodedWidth > MAX_MAP_SIZE) {
        mapH = mapW = 0;
        return false;
    }
    const size_t expectedSize =
        4 + 10ULL * static_cast<size_t>(decodedHeight) *
                static_cast<size_t>(decodedWidth);
    if (encoded.size() != expectedSize) {
        mapH = mapW = 0;
        return false;
    }

    mapH = decodedHeight;
    mapW = decodedWidth;
    size_t pos = 4;
    for (int i = 1; i <= mapH; ++i) {
        for (int j = 1; j <= mapW; ++j) {
            Tile& tile = gameMap[i][j];
            tile.player = digit(pos++);
            int header = digit(pos++);
            const bool negativeArmy = (header & 1) != 0;
            header >>= 1;
            tile.lit = (header & 1) != 0;
            tile.type = header >> 1;
            tile.army = 0;
            for (int digitIndex = 7; digitIndex >= 0; --digitIndex) {
                tile.army = (tile.army << 6) + digit(pos + digitIndex);
            }
            pos += 8;
            if (negativeArmy) tile.army = -tile.army;
        }
    }
    return true;
}

#endif  // LGZIPMAP_HPP_

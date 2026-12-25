/* This is LGmaps.hpp file of LocalGen.                                  */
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

#ifndef LGMAPS_HPP_
#define LGMAPS_HPP_

#include "LGdef.hpp"
#include "glib/GLIB_HEAD.hpp"

namespace {

/// Reuses scaled copies of the tile images until their target size changes.
struct ScaledMapImages {
    int width = -1;
    int height = -1;
    bool lightOverlay = false;
    std::array<PIMAGE, 14> image{};

    void update(int newWidth, int newHeight, bool useLightOverlay) {
        if (width == newWidth && height == newHeight &&
            lightOverlay == useLightOverlay)
            return;
        for (int i = 1; i <= 13; ++i) {
            if (image[i] != nullptr) delimage(image[i]);
            image[i] = nullptr;
        }
        width = newWidth;
        height = newHeight;
        lightOverlay = useLightOverlay;
        for (int i = 1; i <= 13; ++i) {
            image[i] = newimage();
            images::copy(image[i], uiImages[i]);
            images::zoom(image[i], width, height);
        }
        if (useLightOverlay) {
            images::copy(image[7], uiImages[8]);
            images::zoom(image[7], width / 3, height / 3);
        }
    }
};

ScaledMapImages& mapImages() {
    static ScaledMapImages cache;
    return cache;
}

ScaledMapImages& paletteImages() {
    static ScaledMapImages cache;
    return cache;
}

}  // namespace

inline TileView view(int visibilityMask, int x, int y) {
    if (isVisible(x, y, visibilityMask)) {
        return TileView{true, gameMap[x][y].player, gameMap[x][y].type,
                         gameMap[x][y].army};
    } else {
        TileView ret;
        ret.visible = false;
        ret.player = -1;
        if (impassable(gameMap[x][y].type) ||
            gameMap[x][y].type == BLOCK_CITY) {
            ret.type = BLOCK_OBSTACLE;
        } else if (gameMap[x][y].type == BLOCK_DESERT) {
            ret.type = BLOCK_PLAIN;
        } else {
            ret.type = gameMap[x][y].type;
        }
        ret.army = 0;
        return ret;
    }
}
inline TileView view(int visibilityMask, Coord position) {
    return view(visibilityMask, position.x, position.y);
}

/// Whether (x, y) is inside the playable area.
inline bool inMap(int x, int y) { return x >= 1 && x <= mapH && y >= 1 && y <= mapW; }

/// Player controlling the lookout at (x, y): the strongest 4-adjacent owner.
int lookoutController(int x, int y) {
    if (gameMap[x][y].type != BLOCK_LOOKOUT) return -1;
    int ret = 0, troop = 0;
    for (int i = -1; i <= 1; ++i) {
        for (int j = -1; j <= 1; ++j) {
            if (i * j == 0 && inMap(x + i, y + j)) {
                if (gameMap[x + i][y + j].player != 0) {
                    if (gameMap[x + i][y + j].army > troop) {
                        troop = gameMap[x + i][y + j].army;
                        ret = gameMap[x + i][y + j].player;
                    }
                }
            }
        }
    }
    return ret;
}
/// Whether the players in visibilityMask can see (x, y).
bool isVisible(int x, int y, int visibilityMask) {
    if (gameMap[x][y].lit) return true;
    if (visibilityMask & (1 << gameMap[x][y].player)) return true;
    if (!LGset::game::config.modifier.MistyVeil ||
        (LGset::game::config.modifier.Watchtower && gameMap[x][y].type == BLOCK_CITY)) {
        for (int i = -1; i <= 1; ++i)
            for (int j = -1; j <= 1; ++j)
                if (inMap(x + i, y + j) && visibilityMask & (1 << gameMap[x + i][y + j].player))
                    return true;
    }
    for (int i = 0; i < 8; ++i) {
        if (inMap(x - i - 1, y) && gameMap[x - i][y].type == BLOCK_OBSERVATORY) {
            if (visibilityMask & (1 << gameMap[x - i - 1][y].player)) return true;
        }
        if (inMap(x + i + 1, y) && gameMap[x + i][y].type == BLOCK_OBSERVATORY) {
            if (visibilityMask & (1 << gameMap[x + i + 1][y].player)) return true;
        }
        if (inMap(x, y - i - 1) && gameMap[x][y - i].type == BLOCK_OBSERVATORY) {
            if (visibilityMask & (1 << gameMap[x][y - i - 1].player)) return true;
        }
        if (inMap(x, y + i + 1) && gameMap[x][y + i].type == BLOCK_OBSERVATORY) {
            if (visibilityMask & (1 << gameMap[x][y + i + 1].player)) return true;
        }
    }
    for (int i = -2; i <= 2; ++i) {
        for (int j = -2; j <= 2; ++j) {
            if (inMap(x + i, y + j) && gameMap[x + i][y + j].type == BLOCK_LOOKOUT) {
                if (visibilityMask & (1 << lookoutController(x + i, y + j))) return true;
            }
        }
    }
    if (LGset::game::config.modifier.Watchtower) {
        for (int i = -4; i <= 4; ++i) {
            for (int j = -4 + abs(i); j <= 4 - abs(i); ++j) {
                if (!inMap(x + i, y + j)) continue;
                if ((gameMap[x + i][y + j].type == 3 ||
                     gameMap[x + i][y + j].type == 4)) {
                    if (visibilityMask & (1 << gameMap[x + i][y + j].player)) return true;
                }
            }
        }
    }
    return false;
}
void printBlockNum(bool visible, long long army, int cellRow,
                   int cellColumn) {
    if (!visible) return;
    int luX = LGGraphics::windowData.mapOffsetX +
              int(blockWidth + LGGraphics::zoomX(2)) * (cellColumn - 1);
    int luY = LGGraphics::windowData.mapOffsetY +
              int(blockHeight + LGGraphics::zoomY(2)) * (cellRow - 1);
    string out = to_string(army);
    if (textwidth(out.c_str()) <= blockWidth - 2)
        outtextxy(luX + blockWidth / 2, luY + blockHeight / 2, out.c_str());
    else {
        while (out.size() > 1ull &&
               textwidth((out + ".."s).c_str()) > blockWidth - 2)
            out.pop_back();
        outtextxy(luX + blockWidth / 2, luY + blockHeight / 2,
                  (out + ".."s).c_str());
    }
}

void printMap(int visibilityMask, Coord focusPosition) {
    static const color_t cscol = 0xff808080, plcol = 0xffdcdcdc,
                         mtcol = 0xffbbbbbb, unseen = 0xff3c3c3c;
    setcolor(WHITE);
    int blockFontSize =
        std::min(std::max(int(0.375 * blockHeight /* from the site */),
                          static_cast<int>(LGset::app::config.blockMinFontSize)),
                 static_cast<int>(LGset::app::config.blockMaxFontSize));
    // setfont(20, 0, LGset::app::config.mainFontName.c_str());
    // xyprintf(5 * LGGraphics::windowData.zoomX, 800 *
    // LGGraphics::windowData.zoomY,
    //          "block font size: %d px\n", blockFontSize);
    setfont(-blockFontSize, 0, LGset::app::config.mainFontName.c_str());
    settextjustify(CENTER_TEXT, CENTER_TEXT);
    auto& imageCache = mapImages();
    imageCache.update(blockWidth, blockHeight, true);
    const auto& npimg = imageCache.image;
    for (int cellRow = 1; cellRow <= mapH; cellRow++) {
        for (int cellColumn = 1; cellColumn <= mapW; cellColumn++) {
            const bool visible =
                isVisible(cellRow, cellColumn, visibilityMask);
            if (visible) {
                if (gameMap[cellRow][cellColumn].player == 0) {
                    if (gameMap[cellRow][cellColumn].type == 0 &&
                        gameMap[cellRow][cellColumn].army == 0)
                        setfillcolor(plcol);
                    else if (gameMap[cellRow][cellColumn].type == 0)
                        setfillcolor(cscol);
                    else if (gameMap[cellRow][cellColumn].type == 1)
                        setfillcolor(cscol);
                    else if (gameMap[cellRow][cellColumn].type == 2)
                        setfillcolor(mtcol);
                    else if (gameMap[cellRow][cellColumn].type == 3)
                        setfillcolor(LGGraphics::mainColor);
                    else if (gameMap[cellRow][cellColumn].type == 4)
                        setfillcolor(cscol);
                    else if (gameMap[cellRow][cellColumn].type == 5 &&
                             gameMap[cellRow][cellColumn].army == 0)
                        setfillcolor(plcol);
                    else if (gameMap[cellRow][cellColumn].type == 5)
                        setfillcolor(cscol);
                    else if (gameMap[cellRow][cellColumn].type == 6)
                        setfillcolor(mtcol);
                    else if (gameMap[cellRow][cellColumn].type == 7)
                        setfillcolor(mtcol);
                } else
                    setfillcolor(playerInfo[gameMap[cellRow][cellColumn].player].color);
            } else
                setfillcolor(unseen);
            bar(LGGraphics::windowData.mapOffsetX +
                    int(blockWidth + LGGraphics::zoomX(2)) * (cellColumn - 1),
                LGGraphics::windowData.mapOffsetY +
                    int(blockHeight + LGGraphics::zoomY(2)) * (cellRow - 1),
                LGGraphics::windowData.mapOffsetX +
                    int(blockWidth + LGGraphics::zoomX(2)) * cellColumn -
                    LGGraphics::zoomX(2),
                LGGraphics::windowData.mapOffsetY +
                    int(blockHeight + LGGraphics::zoomY(2)) * cellRow -
                    LGGraphics::zoomX(2));
            // ege_fillrect(widthPerBlock * (cellColumn - 1), heightPerBlock * (cellRow -
            // 1), widthPerBlock, heightPerBlock);
            switch (gameMap[cellRow][cellColumn].type) {
                case 0: {
                    /* plain */
                    if (gameMap[cellRow][cellColumn].army != 0)
                        printBlockNum(visible,
                                      gameMap[cellRow][cellColumn].army,
                                      cellRow, cellColumn);
                    break;
                }
                case 1: {
                    /* swamp */
                    putimage_withalpha(
                        nullptr, npimg[4],
                        LGGraphics::windowData.mapOffsetX +
                            int(blockWidth + LGGraphics::zoomX(2)) * (cellColumn - 1),
                        LGGraphics::windowData.mapOffsetY +
                            int(blockHeight + LGGraphics::zoomY(2)) *
                                (cellRow - 1));
                    if (gameMap[cellRow][cellColumn].army != 0)
                        printBlockNum(visible,
                                      gameMap[cellRow][cellColumn].army,
                                      cellRow, cellColumn);
                    break;
                }
                case 2: {
                    /* mountain */
                    if (visible)
                        putimage_withalpha(
                            nullptr, npimg[3],
                            LGGraphics::windowData.mapOffsetX +
                                int(blockWidth + LGGraphics::zoomX(2)) *
                                    (cellColumn - 1),
                            LGGraphics::windowData.mapOffsetY +
                                int(blockHeight + LGGraphics::zoomY(2)) *
                                    (cellRow - 1));
                    else
                        putimage_withalpha(
                            nullptr, npimg[5],
                            LGGraphics::windowData.mapOffsetX +
                                int(blockWidth + LGGraphics::zoomX(2)) *
                                    (cellColumn - 1),
                            LGGraphics::windowData.mapOffsetY +
                                int(blockHeight + LGGraphics::zoomY(2)) *
                                    (cellRow - 1));
                    break;
                }
                case 3: {
                    /* general */
                    if (visible)
                        putimage_withalpha(
                            nullptr, npimg[2],
                            LGGraphics::windowData.mapOffsetX +
                                int(blockWidth + LGGraphics::zoomX(2)) *
                                    (cellColumn - 1),
                            LGGraphics::windowData.mapOffsetY +
                                int(blockHeight + LGGraphics::zoomY(2)) *
                                    (cellRow - 1));
                    printBlockNum(visible,
                                  gameMap[cellRow][cellColumn].army,
                                  cellRow, cellColumn);
                    break;
                }
                case 4: {
                    /* city */
                    if (visible)
                        putimage_withalpha(
                            nullptr, npimg[1],
                            LGGraphics::windowData.mapOffsetX +
                                int(blockWidth + LGGraphics::zoomX(2)) *
                                    (cellColumn - 1),
                            LGGraphics::windowData.mapOffsetY +
                                int(blockHeight + LGGraphics::zoomY(2)) *
                                    (cellRow - 1));
                    else
                        putimage_withalpha(
                            nullptr, npimg[5],
                            LGGraphics::windowData.mapOffsetX +
                                int(blockWidth + LGGraphics::zoomX(2)) *
                                    (cellColumn - 1),
                            LGGraphics::windowData.mapOffsetY +
                                int(blockHeight + LGGraphics::zoomY(2)) *
                                    (cellRow - 1));
                    printBlockNum(visible,
                                  gameMap[cellRow][cellColumn].army,
                                  cellRow, cellColumn);
                    break;
                }
                case 5: {
                    /* swamp */
                    putimage_withalpha(
                        nullptr, npimg[11],
                        LGGraphics::windowData.mapOffsetX +
                            int(blockWidth + LGGraphics::zoomX(2)) * (cellColumn - 1),
                        LGGraphics::windowData.mapOffsetY +
                            int(blockHeight + LGGraphics::zoomY(2)) *
                                (cellRow - 1));
                    if (gameMap[cellRow][cellColumn].army != 0)
                        printBlockNum(visible,
                                      gameMap[cellRow][cellColumn].army,
                                      cellRow, cellColumn);
                    break;
                }
                case 6: {
                    /* lookout */
                    if (visible)
                        putimage_withalpha(
                            nullptr, npimg[12],
                            LGGraphics::windowData.mapOffsetX +
                                int(blockWidth + LGGraphics::zoomX(2)) *
                                    (cellColumn - 1),
                            LGGraphics::windowData.mapOffsetY +
                                int(blockHeight + LGGraphics::zoomY(2)) *
                                    (cellRow - 1));
                    else
                        putimage_withalpha(
                            nullptr, npimg[5],
                            LGGraphics::windowData.mapOffsetX +
                                int(blockWidth + LGGraphics::zoomX(2)) *
                                    (cellColumn - 1),
                            LGGraphics::windowData.mapOffsetY +
                                int(blockHeight + LGGraphics::zoomY(2)) *
                                    (cellRow - 1));
                    break;
                }
                case 7: {
                    /* observatory */
                    if (visible)
                        putimage_withalpha(
                            nullptr, npimg[13],
                            LGGraphics::windowData.mapOffsetX +
                                int(blockWidth + LGGraphics::zoomX(2)) *
                                    (cellColumn - 1),
                            LGGraphics::windowData.mapOffsetY +
                                int(blockHeight + LGGraphics::zoomY(2)) *
                                    (cellRow - 1));
                    else
                        putimage_withalpha(
                            nullptr, npimg[5],
                            LGGraphics::windowData.mapOffsetX +
                                int(blockWidth + LGGraphics::zoomX(2)) *
                                    (cellColumn - 1),
                            LGGraphics::windowData.mapOffsetY +
                                int(blockHeight + LGGraphics::zoomY(2)) *
                                    (cellRow - 1));
                    break;
                }
            }
            if (LGgame::inCreate && gameMap[cellRow][cellColumn].lit) {
                if (gameMap[cellRow][cellColumn].type == 0 &&
                    gameMap[cellRow][cellColumn].army == 0) {
                    putimage_withalpha(
                        nullptr, npimg[8],
                        LGGraphics::windowData.mapOffsetX +
                            int(blockWidth + LGGraphics::zoomX(2)) * (cellColumn - 1),
                        LGGraphics::windowData.mapOffsetY +
                            int(blockHeight + LGGraphics::zoomY(2)) *
                                (cellRow - 1));
                } else {
                    putimage_withalpha(
                        nullptr, npimg[7],
                        LGGraphics::windowData.mapOffsetX +
                            int(blockWidth + LGGraphics::zoomX(2)) * (cellColumn - 1),
                        LGGraphics::windowData.mapOffsetY +
                            int(blockHeight + LGGraphics::zoomY(2)) *
                                (cellRow - 1));
                }
            }
        }
    }
    if ((~focusPosition.x) || (~focusPosition.y)) {
        setcolor(WHITE);
        setlinewidth(2);
        rectangle(LGGraphics::windowData.mapOffsetX +
                      int(blockWidth + LGGraphics::zoomX(2)) * (focusPosition.y - 1) - 1,
                  LGGraphics::windowData.mapOffsetY +
                      int(blockHeight + LGGraphics::zoomY(2)) * (focusPosition.x - 1) - 1,
                  LGGraphics::windowData.mapOffsetX +
                      int(blockWidth + LGGraphics::zoomX(2)) * focusPosition.y - 1,
                  LGGraphics::windowData.mapOffsetY +
                      int(blockHeight + LGGraphics::zoomY(2)) * focusPosition.x - 1);
        setfillcolor(0x80000000);
        if (focusPosition.x > 1)
            ege_fillrect(
                LGGraphics::windowData.mapOffsetX +
                    int(blockWidth + LGGraphics::zoomX(2)) * (focusPosition.y - 1),
                LGGraphics::windowData.mapOffsetY +
                    int(blockHeight + LGGraphics::zoomY(2)) * (focusPosition.x - 2),
                int(blockWidth), int(blockHeight));
        if (focusPosition.y > 1)
            ege_fillrect(
                LGGraphics::windowData.mapOffsetX +
                    int(blockWidth + LGGraphics::zoomX(2)) * (focusPosition.y - 2),
                LGGraphics::windowData.mapOffsetY +
                    int(blockHeight + LGGraphics::zoomY(2)) * (focusPosition.x - 1),
                int(blockWidth), int(blockHeight));
        if (focusPosition.x < mapH)
            ege_fillrect(
                LGGraphics::windowData.mapOffsetX +
                    int(blockWidth + LGGraphics::zoomX(2)) * (focusPosition.y - 1),
                LGGraphics::windowData.mapOffsetY +
                    int(blockHeight + LGGraphics::zoomY(2)) * focusPosition.x,
                int(blockWidth), int(blockHeight));
        if (focusPosition.y < mapW)
            ege_fillrect(
                LGGraphics::windowData.mapOffsetX +
                    int(blockWidth + LGGraphics::zoomX(2)) * focusPosition.y,
                LGGraphics::windowData.mapOffsetY +
                    int(blockHeight + LGGraphics::zoomY(2)) * (focusPosition.x - 1),
                int(blockWidth), int(blockHeight));
        // putimage_withalpha(
        //     nullptr, npimg[6],
        //     LGGraphics::windowData.mapOffsetX +
        //         int(blockWidth + LGGraphics::zoomX(2)) * (focusPosition.y - 1),
        //     LGGraphics::windowData.mapOffsetY +
        //         int(blockHeight + LGGraphics::zoomX(2)) * (focusPosition.x - 1));
    }
    settextjustify(LEFT_TEXT, TOP_TEXT);
}

void drawMapTypeOptions(int selectedType, int top) {
    static const color_t col = 0xffdcdcdc, plcol = 0xff3c3c3c,
                         selcol = theme::primary;
    auto& imageCache = paletteImages();
    imageCache.update(LGGraphics::zoomX(40), LGGraphics::zoomY(40), false);
    const auto& npimg = imageCache.image;
    setcolor(WHITE);
    setfont(LGGraphics::zoomY(14), 0, "Segoe UI");
    settextjustify(CENTER_TEXT, CENTER_TEXT);
    setfillcolor(col);
    bar(0, top, LGGraphics::zoomX(40), top + LGGraphics::zoomY(400));
    setfillcolor(selcol);
    bar(0, top + selectedType * LGGraphics::zoomY(40), LGGraphics::zoomX(40),
        top + LGGraphics::zoomY(40) + selectedType * LGGraphics::zoomY(40));
    setfillcolor(plcol);
    bar(LGGraphics::zoomX(5), top + LGGraphics::zoomY(165), LGGraphics::zoomX(35),
        top + LGGraphics::zoomY(195));
    putimage_withalpha(nullptr, npimg[3], 0, top);
    putimage_withalpha(nullptr, npimg[4], 0, top + LGGraphics::zoomY(40));
    putimage_withalpha(nullptr, npimg[2], 0, top + LGGraphics::zoomY(80));
    putimage_withalpha(nullptr, npimg[1], 0, top + LGGraphics::zoomY(120));
    putimage_withalpha(nullptr, npimg[8], 0, top + LGGraphics::zoomY(200));
    putimage_withalpha(nullptr, npimg[7], 0, top + LGGraphics::zoomY(240));
    putimage_withalpha(nullptr, npimg[11], 0, top + LGGraphics::zoomY(280));
    putimage_withalpha(nullptr, npimg[12], 0, top + LGGraphics::zoomY(320));
    putimage_withalpha(nullptr, npimg[13], 0, top + LGGraphics::zoomY(360));
    xyprintf(LGGraphics::zoomX(20), top + LGGraphics::zoomY(180), "40");
    settextjustify(LEFT_TEXT, TOP_TEXT);
}

void createRandomMap(int height = -1, int width = -1) {
    std::mt19937 mtrd(
        std::chrono::system_clock::now().time_since_epoch().count());
    int i, j;

    if (height < 0)
        mapH = mtrd() % 50 + 1;
    else
        mapH = height;
    if (width < 0)
        mapW = mtrd() % 50 + 1;
    else
        mapW = width;

    for (i = 1; i <= mapH; i++)
        for (j = 1; j <= mapW; j++) {
            int x = 0, f;
            if (i - 2 > 0 && gameMap[i - 2][j].type == 2) x = 1;
            if (j - 2 > 0 && gameMap[i][j - 2].type == 2) x = 1;
            if (i - 2 > 0 && j + 2 <= mapW && gameMap[i - 2][j + 2].type == 2)
                x = 1;
            if (i - 2 > 0 && j - 2 > 0 && gameMap[i - 2][j - 2].type == 2)
                x = 1;
            gameMap[i][j].lit = (mtrd() % 114514 == 1);
            if (x) {
                f = mtrd() % 4;
                if (f < 2) {
                    gameMap[i][j].type = f;
                    gameMap[i][j].army = mtrd() % 2;

                    if (gameMap[i][j].army)
                        gameMap[i][j].army = mtrd() % 100 + 1;
                } else {
                    gameMap[i][j].type = f + 1;
                    gameMap[i][j].army = mtrd() % 2;

                    if (gameMap[i][j].army)
                        gameMap[i][j].army = mtrd() % 100 + 1;
                }
            } else {
                gameMap[i][j].type = mtrd() % 5;
                gameMap[i][j].army = mtrd() % 2;

                if (gameMap[i][j].army) gameMap[i][j].army = mtrd() % 100 + 1;
            }
        }
}
void createStandardMap(int height = -1, int width = -1) {
    // 7/8 mountain 1/2 swamp 9 plain 1 city 1 general
    // 1/2 swamp 16/17 plain 1 city 1 general
    std::mt19937 mtrd(
        std::chrono::system_clock::now().time_since_epoch().count());
    int i, j;

    if (height < 0)
        mapH = mtrd() % 50 + 1;
    else
        mapH = height;
    if (width < 0)
        mapW = mtrd() % 50 + 1;
    else
        mapW = width;

    for (i = 1; i <= mapH; i++)
        for (j = 1; j <= mapW; j++) {
            int x1 = 0, x2 = 0, f;
            if (i - 2 > 0 && gameMap[i - 2][j].type == 2) x1 = 1;
            if (j - 2 > 0 && gameMap[i][j - 2].type == 2) x1 = 1;
            if (i - 2 > 0 && j + 2 <= mapW && gameMap[i - 2][j + 2].type == 2)
                x1 = 1;
            if (i - 2 > 0 && j - 2 > 0 && gameMap[i - 2][j - 2].type == 2)
                x1 = 1;
            if (i - 1 > 0 && gameMap[i - 1][j].type == 1) x2 = 1;
            if (j - 1 > 0 && gameMap[i][j - 1].type == 1) x2 = 1;

            gameMap[i][j].army = 0;
            gameMap[i][j].lit = 0;
            f = mtrd() % 20;

            if (!x1) {
                if (f < 8 - x2)
                    gameMap[i][j].type = 2;
                else if (f < 9)
                    gameMap[i][j].type = 1;
                else if (f < 18)
                    gameMap[i][j].type = 0;
                else if (f < 19)
                    gameMap[i][j].type = 3;
                else
                    gameMap[i][j].type = 4, gameMap[i][j].army = 40;
            } else {
                if (f < 1 + x2)
                    gameMap[i][j].type = 1;
                else if (f < 18)
                    gameMap[i][j].type = 0;
                else if (f < 19)
                    gameMap[i][j].type = 3;
                else
                    gameMap[i][j].type = 4, gameMap[i][j].army = 40;
            }
        }
}
void createMazeMap(int height, int width, int ringTYPE, int routeTYPE = 0) {
    mapH = height, mapW = width;
    for (int i = 1; i <= height; ++i)
        for (int j = 1; j <= width; ++j) gameMap[i][j].army = 0;
    for (int i = 1; i <= height; ++i)
        for (int j = 1; j <= width; ++j) gameMap[i][j].type = 2;
    for (int i = 1; i <= height; ++i)
        for (int j = 1; j <= width; ++j) gameMap[i][j].lit = false;
    for (int i = 1; i <= height; ++i)
        for (int j = 1; j <= width; ++j) gameMap[i][j].player = 0;
    std::mt19937 mtrd(
        std::chrono::system_clock::now().time_since_epoch().count());
    static Coord p[10005];
    static std::function<bool(int, int)> adjacent = [](int i, int j) -> bool {
        return (abs(p[i].x - p[j].x) + abs(p[i].y - p[j].y) == 2);
    };
    static int c, m, f[10005];
    static std::function<int(int)> getf = [](int u) -> int {
        return f[u] = (f[u] == u ? u : getf(f[u]));
    };
    static std::function<void(int, int)> unite = [](int u, int v) -> void {
        int x = getf(u), y = getf(v);
        f[x] = (x == y ? f[x] : y);
    };
    static struct edge {
        int u, v;
    } e[10005];
    static int ec[10005], mec[10005];
    static bool vs[10005][10005];
    c = 0;
    for (int i = 1; i <= height; i += 2)
        for (int j = 1; j <= width; j += 2) {
            p[++c] = Coord{i, j};
            mec[c] = 4;
            if (i - 2 < 0) --mec[c];
            if (i + 2 > height) --mec[c];
            if (j - 2 < 0) --mec[c];
            if (j + 2 > width) --mec[c];
            ec[c] = 0;
            gameMap[i][j].type = 0;
        }
    for (int i = 1; i <= c; ++i)
        for (int j = 1; j <= c; ++j) vs[i][j] = false;
    m = c - 1;
    if (ringTYPE == 1) ++m;
    if (ringTYPE == 2) m += height + width;
    std::iota(f + 1, f + c + 1, 1);
    for (int i = 1; i < c; ++i) {
        int u, v;
        while (1) {
            u = mtrd() % c + 1, v = mtrd() % c + 1;
            if (adjacent(u, v) && getf(u) != getf(v)) break;
        }
        unite(u, v);
        e[i] = edge{u, v};
        ++ec[u], ++ec[v];
        vs[u][v] = vs[v][u] = true;
    }
    for (int i = c; i <= m; ++i) {
        int u, v;
        while (1) {
            u = mtrd() % c + 1, v = mtrd() % c + 1;
            if (adjacent(u, v) && !vs[u][v]) break;
        }
        e[i] = edge{u, v};
        ++ec[u], ++ec[v];
    }
    for (int i = 1; i <= m; ++i) {
        Coord a = p[e[i].u], b = p[e[i].v];
        Coord focusPosition = Coord{(a.x + b.x) >> 1, (a.y + b.y) >> 1};
        gameMap[focusPosition.x][focusPosition.y].type = 4;
        gameMap[focusPosition.x][focusPosition.y].army = 40;
    }
    for (int i = 1; i <= c; ++i) {
        gameMap[p[i].x][p[i].y].type = routeTYPE;
        if (ec[i] == 1) gameMap[p[i].x][p[i].y].type = 3;
    }
}
void createFullCityMap(int height, int width, long long armyMN, long long armyMX,
                       int playerCount) {
    std::mt19937 mtrd(
        std::chrono::system_clock::now().time_since_epoch().count());
    std::uniform_int_distribution<long long> rd(armyMN, armyMX);
    mapH = height, mapW = width;
    for (int i = 1; i <= mapH; ++i) {
        for (int j = 1; j <= mapW; ++j) {
            gameMap[i][j].type = 4;
            gameMap[i][j].army = rd(mtrd);
            gameMap[i][j].player = 0;
            gameMap[i][j].lit = 0;
        }
    }
    for (int i = 1; i <= playerCount; ++i) {
        int x, y;
        do x = mtrd() % mapH + 1, y = mtrd() % mapW + 1;
        while (gameMap[x][y].type != 4);
        gameMap[x][y].type = 3;
        gameMap[x][y].army = 0;
    }
}
void createFullPlainMap(int height, int width) {
    mapH = height, mapW = width;
    for (int i = 1; i <= mapH; ++i) {
        for (int j = 1; j <= mapW; ++j) {
            gameMap[i][j].type = 0;
            gameMap[i][j].player = 0;
            gameMap[i][j].army = 0;
            gameMap[i][j].lit = 0;
        }
    }
}

void getAllFiles(string path, std::vector<string>& files, string fileExt) {
    intptr_t hFile = 0;
    struct _finddata_t fileinfo;
    string p;
    if ((hFile = _findfirst(p.assign(path).append("\\*" + fileExt).c_str(),
                            &fileinfo)) != -1) {
        do files.push_back(p.assign(path).append("\\").append(fileinfo.name));
        while (_findnext(hFile, &fileinfo) == 0);
        _findclose(hFile);
    }
}

extern int mapCount;
/*
struct MapInfoS { int id; string chineseName; string englishName; string author; int hei;
int wid; int generalCount; int swampCount; int cityCount; int mountainCount; int
plainCount; MapInfoS() = default; ~MapInfoS() = default; };
*/
void initMaps() {
    mapCount = 8;
    mapInfo[1] =
        MapInfoS{1,    L"随机", L"Random", L"LocalGen", 50,   50,
                 2500, 2500,    2500,      2500,        2500, string()};
    mapInfo[2] =
        MapInfoS{2,    L"标准", L"Standard", L"LocalGen", 50,   50,
                 2500, 2500,    2500,        2500,        2500, string()};
    mapInfo[3] = MapInfoS{3,
                          L"单路（无环）迷宫",
                          L"Single-Path Maze",
                          L"LocalGen",
                          50,
                          50,
                          2500,
                          2500,
                          2500,
                          2500,
                          2500,
                          string()};
    mapInfo[4] = MapInfoS{4,           L"多环迷宫", L"Multi-Ring Maze",
                          L"LocalGen", 50,          50,
                          2500,        2500,        2500,
                          2500,        2500,        string()};
    mapInfo[5] = MapInfoS{5,
                          L"单路（无环）沼泽迷宫",
                          L"Single-Path Swamp Maze",
                          L"LocalGen",
                          50,
                          50,
                          2500,
                          2500,
                          2500,
                          2500,
                          2500,
                          string()};
    mapInfo[6] = MapInfoS{6,
                          L"多环沼泽迷宫",
                          L"Multi-Ring Swamp Maze",
                          L"LocalGen",
                          50,
                          50,
                          2500,
                          2500,
                          2500,
                          2500,
                          2500,
                          string()};
    mapInfo[7] = MapInfoS{
        7, L"全塔", L"Full Tower/City", L"LocalGen", 50, 50, 2500, 0, 2500, 0,
        0, string()};
    mapInfo[8] =
        MapInfoS{8, L"大平原", L"Great Plains", L"LocalGen", 50, 50, 2500, 0, 0,
                 0, 2500,      string()};
    std::vector<string> files;
    getAllFiles("maps", files, ".ini");
    for (const auto& iniFile : files) {
        string s = iniFile.substr(0, iniFile.size() - 4);
        wstring chineseName;
        wstring englishName, author;
        std::wifstream iniFS(iniFile);
        std::getline(iniFS, chineseName);
        chineseName = decodeUtf8Text(chineseName);
        std::getline(iniFS, englishName);
        std::getline(iniFS, author);
        iniFS.close();
        ++mapCount;
        mapInfo[mapCount].id = mapCount;
        mapInfo[mapCount].chineseName = chineseName;
        mapInfo[mapCount].englishName = englishName;
        mapInfo[mapCount].mapFile = s + ".lg";
        mapInfo[mapCount].author = author;
        std::ifstream lgFS(mapInfo[mapCount].mapFile);
        std::string encoded;
        std::getline(lgFS, encoded);
        if (!decodeMap(encoded)) continue;
        mapInfo[mapCount].height = mapH, mapInfo[mapCount].width = mapW;
        for (int i = 1; i <= mapH; ++i) {
            for (int j = 1; j <= mapW; ++j) {
                switch (gameMap[i][j].type) {
                    case 0: ++mapInfo[mapCount].plainCount; break;
                    case 1: ++mapInfo[mapCount].swampCount; break;
                    case 2: ++mapInfo[mapCount].mountainCount; break;
                    case 3: ++mapInfo[mapCount].generalCount; break;
                    case 4: ++mapInfo[mapCount].cityCount; break;
                }
            }
        }
    }
}
void readMap(int mid) {
    std::ifstream input(mapInfo[mid].mapFile, std::ios::binary);
    if (!input) return;
    std::string encoded;
    if (std::getline(input, encoded)) decodeMap(encoded);
}

#endif  // LGMAPS_HPP_

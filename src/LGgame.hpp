/* This is LGgame.hpp file of LocalGen.                                  */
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

#ifndef LGGAME_HPP_
#define LGGAME_HPP_

#include "LGbot.hpp"
#include "LGdef.hpp"
#include "LGreplay.hpp"
#include "LGview.hpp"

inline bool LGgame::unpassable(int t) {
    return t == BLOCK_MOUNTAIN || t == BLOCK_LOOKOUT || t == BLOCK_OBSERVATORY;
}

void LGgame::capture(int p1, int p2) {
    if (p2 == 1) {
        std::chrono::nanoseconds bg =
            std::chrono::steady_clock::now().time_since_epoch();
        if ((!inReplay) && (!inServer))
            MessageBoxW(nullptr,
                        wstring(L"YOU ARE KILLED BY PLAYER " +
                                playerInfo[p1].name + L" AT TURN " +
                                to_wstring((LGgame::curTurn + 1) >> 1) + L".")
                            .c_str(),
                        L"", MB_OK | MB_SYSTEMMODAL);
        std::chrono::nanoseconds ed =
            std::chrono::steady_clock::now().time_since_epoch();
        LGgame::beginTime += ed - bg;
    }
    LGgame::isAlive[p2] = 0;
    for (int i = 1; i <= mapH; ++i) {
        for (int j = 1; j <= mapW; ++j) {
            if (gameMap[i][j].player == p2 && gameMap[i][j].type != BLOCK_GENERAL) {
                gameMap[i][j].player = p1;
                gameMap[i][j].army = (gameMap[i][j].army + 1) >> 1;
            }
        }
    }
    gmt(genCoo[p2]) = BLOCK_CITY;
    if (LGset::modifier::Leapfrog) {
        // modifier Leap Frog
        gmt(genCoo[p1]) = BLOCK_CITY;
        gmt(genCoo[p2]) = BLOCK_GENERAL;
        genCoo[p1] = genCoo[p2];
    }
    lastTurn[p2] = coordS{-1, -1};
}

/**
 * @brief Turn a key code into a queued move.
 *
 * @param id  player id
 * @param mv  -1 no-op; 0 focus back to the general; 1..4 move army
 *            up/left/down/right; 5..8 move the focus only
 * @param coo in/out: the player's focus coordinate
 *
 * @return 0 applied, 1 out of bounds or unpassable, -1 unknown key code
 */
int LGgame::analyzeMove(int id, int mv, coordS& coo) {
    switch (mv) {
        case -1: break;
        case 0:
            coo = LGgame::genCoo[id];
            lastTurn[id] = coo;
            break;
        case 1 ... 4: {
            coordS newCoo{coo.x + dx[mv], coo.y + dy[mv]};
            if (newCoo.x < 1 || newCoo.x > mapH || newCoo.y < 1 ||
                newCoo.y > mapW || unpassable(gameMap[newCoo.x][newCoo.y].type))
                return 1;
            moveS insMv{
                id,
                true,
                coo,
                newCoo,
            };
            LGgame::inlineMove.push_back(insMv);
            coo = newCoo;
            lastTurn[id] = coo;
            break;
        }
        case 5 ... 8: {
            coordS newCoo{coo.x + dx[mv - 4], coo.y + dy[mv - 4]};
            if (newCoo.x < 1 || newCoo.x > mapH || newCoo.y < 1 ||
                newCoo.y > mapW)
                return 1;
            coo = newCoo;
            lastTurn[id] = coo;
            break;
        }
        default: return -1;
    }
    return 0;
}
/**
 * @brief Check whether a move may be queued.
 *
 * @return 0 valid; 2 out of bounds or (when takeArmy) unpassable; 3 takeArmy
 *         but not 4-adjacent; 4 from == to; 5 invalid player. 1 is unused.
 */
int LGgame::checkMove(moveS mv) {
    if (mv.id < 1 || mv.id > LGgame::playerCnt) return 5;
    if (mv.from == mv.to) return 4;
    if (mv.from.x < 1 || mv.from.x > mapH || mv.from.y < 1 || mv.from.y > mapW)
        return 2;
    if (mv.to.x < 1 || mv.to.x > mapH || mv.to.y < 1 || mv.to.y > mapW)
        return 2;
    if (unpassable(gameMap[mv.from.x][mv.from.y].type) && mv.takeArmy) return 2;
    if (unpassable(gameMap[mv.to.x][mv.to.y].type) && mv.takeArmy) return 2;
    if (abs(mv.to.x - mv.from.x) + abs(mv.to.y - mv.from.y) > 1 && mv.takeArmy)
        return 3;  // focus change
    return 0;
}
/**
 * @brief Resolve every queued move against the current map.
 *
 * The queue is drained from the front on odd turns and from the back on even
 * turns. Moves are not validated here; callers must run checkMove() first.
 *
 * A focus change only updates playerCoo. Otherwise 1 army stays behind on
 * `from` and the rest is added to `to` if the player owns it, or subtracted
 * from it otherwise; the tile changes hands only when the defender's army
 * goes strictly below zero. Capturing a general calls capture().
 */
void LGgame::flushMove() {
    while (!LGgame::inlineMove.empty()) {
        moveS cur;
        if (LGgame::curTurn & 1) {
            cur = LGgame::inlineMove.front();
            LGgame::inlineMove.pop_front();
        } else {
            cur = LGgame::inlineMove.back();
            LGgame::inlineMove.pop_back();
        }
        if (!cur.takeArmy) {
            LGgame::playerCoo[cur.id] = cur.to;
            continue;
        }
        if (!LGgame::isAlive[cur.id]) continue;
        if (gameMap[cur.from.x][cur.from.y].player != cur.id &&
            !LGset::enableGodPower)
            continue;
        if (gameMap[cur.to.x][cur.to.y].player == cur.id) {
            gameMap[cur.to.x][cur.to.y].army +=
                gameMap[cur.from.x][cur.from.y].army - 1;
            gameMap[cur.from.x][cur.from.y].army = 1;
        } else {
            gameMap[cur.to.x][cur.to.y].army -=
                gameMap[cur.from.x][cur.from.y].army - 1;
            gameMap[cur.from.x][cur.from.y].army = 1;
            if (gameMap[cur.to.x][cur.to.y].army < 0) {
                gameMap[cur.to.x][cur.to.y].army =
                    -gameMap[cur.to.x][cur.to.y].army;
                int p = gameMap[cur.to.x][cur.to.y].player;
                gameMap[cur.to.x][cur.to.y].player = cur.id;
                if (gameMap[cur.to.x][cur.to.y].type == BLOCK_GENERAL) {
                    /* general */
                    capture(cur.id, p);
                }
            }
        }
        LGgame::playerCoo[cur.id] = cur.to;
    }
}
// general init
void LGgame::initGenerals(coordS coos[]) {
    std::deque<coordS> gens;
    for (int i = 1; i <= mapH; ++i)
        for (int j = 1; j <= mapW; ++j)
            if (gameMap[i][j].type == BLOCK_GENERAL) gens.push_back(coordS{i, j});
    while (gens.size() < static_cast<std::size_t>(LGgame::playerCnt)) {
        std::mt19937 p(
            std::chrono::system_clock::now().time_since_epoch().count());
        int x, y;
        do x = p() % mapH + 1, y = p() % mapW + 1;
        while (gameMap[x][y].type != BLOCK_PLAIN || gameMap[x][y].army != 0);
        gens.push_back(coordS{x, y});
        gameMap[x][y].type = BLOCK_GENERAL;
        gameMap[x][y].army = 0;
    }
    sort(gens.begin(), gens.end(),
         [](coordS a, coordS b) { return a.x == b.x ? a.y < b.y : a.x < b.x; });
    std::shuffle(
        gens.begin(), gens.end(),
        std::mt19937(
            std::chrono::system_clock::now().time_since_epoch().count()));
    for (int i = 1; i <= LGgame::playerCnt; ++i) {
        coos[i] = lastTurn[i] = LGgame::genCoo[i] = gens[i - 1];
        gameMap[coos[i].x][coos[i].y].player = i;
        gameMap[coos[i].x][coos[i].y].army = 0;
    }
    for (int i = 1; i <= mapH; ++i)
        for (int j = 1; j <= mapW; ++j)
            if (gameMap[i][j].type == BLOCK_GENERAL &&
                gameMap[i][j].player == 0)
                gameMap[i][j].type = BLOCK_PLAIN;
    if (LGset::gameMode == 1) {
        for (int i = 1; i <= LGgame::playerCnt; ++i)
            gmt(LGgame::genCoo[i]) = BLOCK_CITY, gma(LGgame::genCoo[i]) = 1;
    } else if (LGset::gameMode == 2) {
        for (int i = 1; i <= LGgame::playerCnt; ++i)
            gmt(LGgame::genCoo[i]) = BLOCK_PLAIN, gma(LGgame::genCoo[i]) = 1;
    }
}
void LGgame::updateMap() {
    ++LGgame::curTurn;
    for (int i = 1; i <= mapH; ++i) {
        for (int j = 1; j <= mapW; ++j) {
            if (gameMap[i][j].player != 0) {
                switch (gameMap[i][j].type) {
                    case BLOCK_PLAIN: {
                        /* plain */
                        if (LGgame::curTurn %
                                LGset::plainRate[LGset::gameMode] ==
                            0)
                            ++gameMap[i][j].army;
                        break;
                    }
                    case BLOCK_SWAMP: {
                        /* swamp */
                        if (gameMap[i][j].army > 0)
                            if (!(--gameMap[i][j].army))
                                gameMap[i][j].player = 0;
                        break;
                    }
                    case BLOCK_MOUNTAIN: /* mountain */ break; /* ??? */
                    case BLOCK_GENERAL: {
                        /* general */
                        ++gameMap[i][j].army;
                        if (LGgame::curTurn %
                                LGset::plainRate[LGset::gameMode] ==
                            0)
                            ++gameMap[i][j].army;
                        break;
                    }
                    case BLOCK_CITY: {
                        /* city */
                        ++gameMap[i][j].army;
                        if (LGgame::curTurn %
                                LGset::plainRate[LGset::gameMode] ==
                            0)
                            ++gameMap[i][j].army;
                        break;
                    }
                }
            } else if (LGset::game::modifier::NeutralResist) {
                switch (gameMap[i][j].type) {
                    case BLOCK_PLAIN: {
                        /* plain */
                        if (LGgame::curTurn %
                                (2 * LGset::plainRate[LGset::gameMode]) ==
                            0)
                            ++gameMap[i][j].army;
                        break;
                    }
                    case BLOCK_SWAMP: {
                        /* swamp */
                        if (gameMap[i][j].army > 0)
                            if (!(--gameMap[i][j].army))
                                gameMap[i][j].player = 0;
                        break;
                    }
                    case BLOCK_MOUNTAIN: /* mountain */ break; /* ??? */
                    case BLOCK_GENERAL: {
                        /* general */
                        ++gameMap[i][j].army;
                        break;
                    }
                    case BLOCK_CITY: {
                        /* city */
                        if (LGgame::curTurn % 3 == 0) ++gameMap[i][j].army;
                        break;
                    }
                    default: break;
                }
            }
        }
    }
}

void LGgame::statistics() {
    for (int i = 1; i <= LGgame::playerCnt; ++i)
        gameStats[i].push_back(turnStatS());
    for (int i = 1; i <= LGgame::playerCnt; ++i) gameStats[i].back().id = i;
    for (int i = 1; i <= LGgame::playerCnt; ++i)
        gameStats[i].back().focus = LGgame::playerFocus[i];
    for (int i = 1; i <= LGgame::playerCnt; ++i)
        gameStats[i].back().coo = LGgame::playerCoo[i];
    for (int i = 1; i <= mapH; ++i) {
        for (int j = 1; j <= mapW; ++j) {
            if (gmp(i, j) == 0) continue;
            gameStats[gmp(i, j)].back().army += gma(i, j);
            if (gmt(i, j) == BLOCK_PLAIN)
                gameStats[gmp(i, j)].back().plain += 1;
            else if (gmt(i, j) == BLOCK_SWAMP)
                gameStats[gmp(i, j)].back().swamp += 1;
            else if (gmt(i, j) == BLOCK_MOUNTAIN)
                gameStats[gmp(i, j)].back().mount += 1;
            else if (gmt(i, j) == BLOCK_GENERAL)
                /* a general counts as a city */
                gameStats[gmp(i, j)].back().city += 1;
            else if (gmt(i, j) == BLOCK_CITY)
                gameStats[gmp(i, j)].back().city += 1;
            else if (gmt(i, j) == BLOCK_DESERT)
                gameStats[gmp(i, j)].back().desert += 1;
        }
    }
}

// ranklist printings
void LGgame::ranklist(bool print) { LGview::ranklist(print); }

void LGgame::printAnalysis() { LGview::printAnalysis(); }


namespace LGgame {
void init(int chtC, int pC, int gS) {
    cheatCode = chtC;
    playerCnt = pC;
    gameSpeed = gS;
    inReplay = false;
    inCreate = false;
    for (int i = 1; i <= pC; ++i) isAlive[i] = 1;
}
};  // namespace LGgame

namespace LGlocal {
int GAME() {
    // gong sound
    if (LGset::enableGongSound) {
        MUSIC gongsound;
        gongsound.OpenFile("sound/gong.mp3");
        if (gongsound.IsOpen()) {
            gongsound.Play();
            while (gongsound.GetPlayStatus() == MUSIC_MODE_PLAY);
            gongsound.Close();
        }
    }

    cleardevice();
    setrendermode(RENDER_MANUAL);
    LGGraphics::inputMapData(std::min(900 / mapH, 900 / mapW),
                             std::min(900 / mapH, 900 / mapW), mapH, mapW);
    LGGraphics::init();

    button::Rect speedUpBut, speedDownBut;
    speedUpBut.move(LGGraphics::zoomX(0), LGGraphics::zoomY(0))
        .size(LGGraphics::zoomX(25), LGGraphics::zoomY(25))
        .addtext(L"∧")
        .fontname(LGset::mainFontName)
        .fontsize(20 * LGGraphics::windowData.zoomY, 0)
        .textalign(CENTER_TEXT, CENTER_TEXT)
        .bgcolor(0xffffffff)
        .enableTextShadow = false;
    speedUpBut.enableButtonShadow = false;
    speedUpBut.event([]() { LGgame::gameSpeed += 1; });
    speedDownBut.move(LGGraphics::zoomX(0), LGGraphics::zoomY(25))
        .size(LGGraphics::zoomX(25), LGGraphics::zoomY(25))
        .addtext(L"∨")
        .fontname(LGset::mainFontName)
        .fontsize(20 * LGGraphics::windowData.zoomY, 0)
        .textalign(CENTER_TEXT, CENTER_TEXT)
        .bgcolor(0xffffffff)
        .enableTextShadow = false;
    speedDownBut.enableButtonShadow = false;
    speedDownBut.event(
        []() { LGgame::gameSpeed = max(LGgame::gameSpeed - 1, 1); });

    // init robots
    std::mt19937 mtrd(std::random_device{}());
    std::uniform_int_distribution<int> botid_dis(0, 799);
    LGgame::robotId[1] = -100;
    for (int i = 2; i <= LGgame::playerCnt; ++i) {
        // LGgame::robotId[i] = mtrd() % 100 + 300 + (i % 3) * 100;
        LGgame::robotId[i] = botid_dis(mtrd);
        // LGgame::robotId[i] = mtrd() % 400 + 300;
        // LGgame::robotId[i] = mtrd() % 200 + 300;
        // LGgame::robotId[i] = mtrd() % 100 + 400;
        // LGgame::robotId[i] = mtrd() % 100 + 300;
        while (((LGset::gameMode == 1 || LGset::gameMode == 2) &&
                (200 <= LGgame::robotId[i] && LGgame::robotId[i] < 300)) ||
               (LGset::gameMode != 0 &&
                (700 <= LGgame::robotId[i] && LGgame::robotId[i] < 800)))
            LGgame::robotId[i] = botid_dis(mtrd);
        // LGgame::robotId[i] = mtrd() % 100 + 400 + (i % 3) * 100;
        // LGgame::robotId[i] = mtrd() % 100 + 400;
        // LGgame::robotId[i] = mtrd() % 200 + 300;
        // LGgame::robotId[i] = mtrd() % 100 + 300;
        if (300 <= LGgame::robotId[i] && LGgame::robotId[i] < 400)
            zlyBot::initBot(i);
        if (400 <= LGgame::robotId[i] && LGgame::robotId[i] < 500)
            szlyBot::initBot(i);
        if (500 <= LGgame::robotId[i] && LGgame::robotId[i] < 600)
            zlyBot_v2::initBot(i);
        if (600 <= LGgame::robotId[i] && LGgame::robotId[i] < 700)
            gcBot::initBot(i);
        if (700 <= LGgame::robotId[i] && LGgame::robotId[i] < 800)
            zlyBot_v2_1::initBot(i);
    }

    // init generals
    LGgame::initGenerals(LGgame::playerCoo);

    for (int i = 1; i <= LGgame::playerCnt; ++i)
        LGgame::playerFocus[i] = LGgame::playerCoo[i] = LGgame::genCoo[i];
    std::deque<moveS> movement;
    LGgame::updateMap();
    Zip();
    LGreplay::wreplay.initReplay();
    printMap(LGgame::cheatCode, LGgame::playerCoo[1]);
    LGgame::curTurn = 0;
    bool gameEnd = 0;
    LGgame::beginTime = std::chrono::steady_clock::now().time_since_epoch();
    flushkey();
    flushmouse();
    int midact = 0;
    LGGraphics::windowData.maplocX = -(LGgame::genCoo[1].y) * blockWidth +
                                     800 * LGGraphics::windowData.zoomX;
    LGGraphics::windowData.maplocY = -(LGgame::genCoo[1].x) * blockHeight +
                                     450 * LGGraphics::windowData.zoomY;
    int smsx = 0, smsy = 0;
    bool moved = false;
    std::chrono::steady_clock::duration prsttm;
    bool toNextTurn = true, gamePaused = false;
    std::chrono::nanoseconds pauseBeginTime, pauseEndTime;
    bool shiftPressed = false;
    LGgame::statistics();
    delay_ms(0);
    for (; is_run();) {
        while (mousemsg()) {
            mouse_msg msg = getmouse();
            if (msg.is_wheel()) {
                int msx = msg.x, msy = msg.y;
                int blx =
                    (msg.y - LGGraphics::windowData.maplocY) / blockHeight;
                int bly = (msg.x - LGGraphics::windowData.maplocX) / blockWidth;
                blockWidth += msg.wheel / 120 * 2;
                blockHeight += msg.wheel / 120 * 2;
                blockWidth = max(blockWidth, 10);
                blockHeight = max(blockHeight, 10);
                LGGraphics::windowData.maplocX = msx - bly * blockWidth;
                LGGraphics::windowData.maplocY = msy - blx * blockHeight;
            }
            if (msg.is_move()) {
                if (midact == 1) {
                    int delta_x = msg.x - smsx, delta_y = msg.y - smsy;
                    if (hypot(delta_x, delta_y) > 5.0) {
                        LGGraphics::windowData.maplocX += delta_x;
                        LGGraphics::windowData.maplocY += delta_y;
                        smsx = msg.x, smsy = msg.y;
                        moved = true;
                    }
                }
            } else if (msg.is_left()) {
                if (msg.is_down()) {
                    prsttm =
                        std::chrono::steady_clock::now().time_since_epoch();
                    midact = 1;
                    smsx = msg.x, smsy = msg.y;
                    moved = false;
                } else {
                    midact = 0;
                    std::chrono::steady_clock::duration now =
                        std::chrono::steady_clock::now().time_since_epoch();
                    if (!moved && now - prsttm < 200ms) {
                        if (msg.x >= LGGraphics::windowData.maplocX &&
                            msg.y >= LGGraphics::windowData.maplocY &&
                            msg.x <=
                                LGGraphics::windowData.maplocX +
                                    int(blockWidth + LGGraphics::zoomX(2)) *
                                        mapW &&
                            msg.y <=
                                LGGraphics::windowData.maplocY +
                                    int(blockHeight + LGGraphics::zoomY(2)) *
                                        mapH) {
                            int lin =
                                (msg.y + blockHeight + LGGraphics::zoomX(2) -
                                 1 - LGGraphics::windowData.maplocY) /
                                int(blockHeight + LGGraphics::zoomX(2));
                            int col =
                                (msg.x + blockWidth + LGGraphics::zoomY(2) - 1 -
                                 LGGraphics::windowData.maplocX) /
                                int(blockWidth + LGGraphics::zoomY(2));
                            moveS mv{1, false, LGgame::playerFocus[1],
                                     coordS{lin, col}};
                            if (!LGgame::checkMove(mv)) {
                                LGgame::inlineMove.push_back(mv);
                                LGgame::playerFocus[1] = mv.to;
                            }
                        }
                    }
                }
            }
            speedUpBut.detect(msg);
            speedDownBut.detect(msg);
            if (speedUpBut.status == 2) speedUpBut.clickEvent();
            if (speedDownBut.status == 2) speedDownBut.clickEvent();
        }
        while (kbmsg()) {
            key_msg ch = getkey();
            if (ch.key == key_space) {
                if (!gamePaused) {
                    pauseBeginTime =
                        std::chrono::steady_clock::now().time_since_epoch();
                    gamePaused = true;
                } else {
                    gamePaused = false;
                    pauseEndTime =
                        std::chrono::steady_clock::now().time_since_epoch();
                    LGgame::beginTime += pauseEndTime - pauseBeginTime;
                }
            }
            if (ch.key == key_shift) {
                if (ch.msg == key_msg_up)
                    shiftPressed = false;
                else if (ch.msg == key_msg_down)
                    shiftPressed = true;
            }
            if (ch.msg == key_msg_up) continue;
            switch (ch.key) {
                case int('w'):
                case key_up:   { /*[UP]*/
                    coordS to = coordS{LGgame::playerFocus[1].x + dx[1],
                                       LGgame::playerFocus[1].y + dy[1]};
                    moveS mv =
                        moveS{1, !shiftPressed, LGgame::playerFocus[1], to};
                    if (!LGgame::checkMove(mv)) {
                        movement.push_back(mv);
                        LGgame::playerFocus[1] = to;
                    }
                } break;
                case int('a'):
                case key_left: { /*[LEFT]*/
                    coordS to = coordS{LGgame::playerFocus[1].x + dx[2],
                                       LGgame::playerFocus[1].y + dy[2]};
                    moveS mv =
                        moveS{1, !shiftPressed, LGgame::playerFocus[1], to};
                    if (!LGgame::checkMove(mv)) {
                        movement.push_back(mv);
                        LGgame::playerFocus[1] = to;
                    }
                } break;
                case int('s'):
                case key_down: { /*[DOWN]*/
                    coordS to = coordS{LGgame::playerFocus[1].x + dx[3],
                                       LGgame::playerFocus[1].y + dy[3]};
                    moveS mv =
                        moveS{1, !shiftPressed, LGgame::playerFocus[1], to};
                    if (!LGgame::checkMove(mv)) {
                        movement.push_back(mv);
                        LGgame::playerFocus[1] = to;
                    }
                } break;
                case int('d'):
                case key_right: { /*[RIGHT]*/
                    coordS to = coordS{LGgame::playerFocus[1].x + dx[4],
                                       LGgame::playerFocus[1].y + dy[4]};
                    moveS mv =
                        moveS{1, !shiftPressed, LGgame::playerFocus[1], to};
                    if (!LGgame::checkMove(mv)) {
                        movement.push_back(mv);
                        LGgame::playerFocus[1] = to;
                    }
                } break;

                case int('g'): {
                    movement.push_back(
                        {1, false, LGgame::playerFocus[1], LGgame::genCoo[1]});
                    LGgame::playerFocus[1] = LGgame::playerCoo[1] =
                        LGgame::genCoo[1];
                    movement.clear();
                } break;
                case int('e'): {
                    if (!movement.empty()) {
                        moveS mv = movement.back();
                        movement.pop_back();
                        LGgame::playerFocus[1] = mv.from;
                    }
                } break;
                case int('q'): {
                    movement.clear();
                    LGgame::playerFocus[1] = LGgame::playerCoo[1];
                } break;
                case 27: { /*[ESC]*/
                    MessageBoxW(getHWnd(),
                                wstring(L"YOU HAVE QUITTED THE GAME.").c_str(),
                                L"EXIT", MB_OK | MB_SYSTEMMODAL);
                    closegraph();
                    return 0;
                }
                case int('\b'): {
                    if (!LGgame::isAlive[1]) break;
                    std::chrono::nanoseconds bg =
                        std::chrono::steady_clock::now().time_since_epoch();
                    int confirmSur = MessageBoxW(
                        getHWnd(),
                        wstring(L"ARE YOU SURE TO SURRENDER?").c_str(),
                        L"CONFIRM SURRENDER", MB_YESNO | MB_SYSTEMMODAL);
                    std::chrono::nanoseconds ed =
                        std::chrono::steady_clock::now().time_since_epoch();
                    LGgame::beginTime += ed - bg;
                    if (confirmSur == 7) break;
                    LGgame::isAlive[1] = 0;
                    for (int i = 1; i <= mapH; ++i) {
                        for (int j = 1; j <= mapW; ++j) {
                            if (gameMap[i][j].player == 1) {
                                gameMap[i][j].player = 0;
                                if (gameMap[i][j].type == BLOCK_GENERAL)
                                    gameMap[i][j].type = BLOCK_CITY;
                            }
                        }
                    }
                    lastTurn[1] = coordS{-1, -1};
                    break;
                }
            }
        }
        if (gamePaused) toNextTurn = false;
        if (toNextTurn) {
            LGgame::updateMap();
            LGreplay::wreplay.newTurn();
            moveS mv;
            while (!movement.empty() && LGgame::checkMove(movement.front()))
                movement.pop_front();
            if (!movement.empty()) {
                mv = movement.front();
                LGreplay::Movement mov(mv);
                LGreplay::wreplay.newMove(mov);
                LGgame::inlineMove.push_back(mv);
                movement.pop_front();
            }
            for (int i = 2; i <= LGgame::playerCnt; ++i) {
                if (!LGgame::isAlive[i]) continue;
                switch (LGgame::robotId[i]) {
                    case 0 ... 99:
                        mv = smartRandomBot::calcNextMove(
                            i, LGgame::playerFocus[i]);
                        if (!LGgame::checkMove(mv)) {
                            LGreplay::Movement mov(mv);
                            LGreplay::wreplay.newMove(mov);
                            LGgame::inlineMove.push_back(mv);
                            LGgame::playerFocus[i] = mv.to;
                        }
                        break;
                    case 100 ... 199:
                        mv = xrzBot::calcNextMove(i, LGgame::playerFocus[i]);
                        if (!LGgame::checkMove(mv)) {
                            LGreplay::Movement mov(mv);
                            LGreplay::wreplay.newMove(mov);
                            LGgame::inlineMove.push_back(mv);
                            LGgame::playerFocus[i] = mv.to;
                        }
                        break;
                    case 200 ... 299:
                        mv = xiaruizeBot::calcNextMove(i,
                                                       LGgame::playerFocus[i]);
                        if (!LGgame::checkMove(mv)) {
                            LGreplay::Movement mov(mv);
                            LGreplay::wreplay.newMove(mov);
                            LGgame::inlineMove.push_back(mv);
                            LGgame::playerFocus[i] = mv.to;
                        }
                        break;
                    case 300 ... 399:
                        mv = zlyBot::calcNextMove(i, LGgame::playerFocus[i]);
                        if (!LGgame::checkMove(mv)) {
                            LGreplay::Movement mov(mv);
                            LGreplay::wreplay.newMove(mov);
                            LGgame::inlineMove.push_back(mv);
                            LGgame::playerFocus[i] = mv.to;
                        }
                        break;
                    case 400 ... 499:
                        mv = szlyBot::calcNextMove(i, LGgame::playerFocus[i]);
                        if (!LGgame::checkMove(mv)) {
                            LGreplay::Movement mov(mv);
                            LGreplay::wreplay.newMove(mov);
                            LGgame::inlineMove.push_back(mv);
                            LGgame::playerFocus[i] = mv.to;
                        }
                        break;
                    case 500 ... 599:
                        mv = zlyBot_v2::calcNextMove(i, LGgame::playerFocus[i]);
                        if (!LGgame::checkMove(mv)) {
                            LGreplay::Movement mov(mv);
                            LGreplay::wreplay.newMove(mov);
                            LGgame::inlineMove.push_back(mv);
                            LGgame::playerFocus[i] = mv.to;
                        }
                        break;
                    case 600 ... 699:
                        mv = gcBot::calcNextMove(i, LGgame::playerFocus[i]);
                        if (!LGgame::checkMove(mv)) {
                            LGreplay::Movement mov(mv);
                            LGreplay::wreplay.newMove(mov);
                            LGgame::inlineMove.push_back(mv);
                            LGgame::playerFocus[i] = mv.to;
                        }
                        break;
                    case 700 ... 799:
                        mv = zlyBot_v2_1::calcNextMove(i,
                                                       LGgame::playerFocus[i]);
                        if (!LGgame::checkMove(mv)) {
                            LGreplay::Movement mov(mv);
                            LGreplay::wreplay.newMove(mov);
                            LGgame::inlineMove.push_back(mv);
                            LGgame::playerFocus[i] = mv.to;
                        }
                        break;
                }
            }
            LGgame::flushMove();
            LGgame::statistics();
            if (LGset::gameMode != 0) {
                if (LGset::gameMode == 1) {
                    for (int id = 1; id <= LGgame::playerCnt; ++id) {
                        if (LGgame::gameStats[id].back().city <= 0) {
                            LGgame::isAlive[id] = 0;
                            for (int i = 1; i <= mapH; ++i)
                                for (int j = 1; j <= mapW; ++j)
                                    if (gmp(i, j) == id) gmp(i, j) = 0;
                        }
                    }
                } else if (LGset::gameMode == 2) {
                    for (int id = 1; id <= LGgame::playerCnt; ++id) {
                        if (LGgame::gameStats[id].back().gtot() <= 0)
                            LGgame::isAlive[id] = 0;
                    }
                }
            }
        }
        if (LGgame::cheatCode != 1048575) {
            int alldead = 0;
            for (int i = 1; i <= LGgame::playerCnt && !alldead; ++i) {
                if (LGgame::cheatCode & (1 << i))
                    if (LGgame::isAlive[i]) alldead = 1;
            }
            if (!alldead) {
                LGgame::cheatCode = 1048575;
                std::chrono::nanoseconds bg =
                    std::chrono::steady_clock::now().time_since_epoch();
                MessageBoxW(
                    nullptr,
                    L"ALL THE PLAYERS YOU SELECTED TO BE SEEN ARE "
                    L"DEAD.\nTHE OVERALL CHEAT MODE WILL BE SWITCHED ON.",
                    L"TIP", MB_OK | MB_SYSTEMMODAL);
                std::chrono::nanoseconds ed =
                    std::chrono::steady_clock::now().time_since_epoch();
                LGgame::beginTime += ed - bg;
            }
        }
        if (!gameEnd) {
            int ed = 0;
            for (int i = 1; i <= LGgame::playerCnt; ++i)
                ed |= (LGgame::isAlive[i] << i);
            if (__builtin_popcount(ed) == 1) {
                std::chrono::nanoseconds bg =
                    std::chrono::steady_clock::now().time_since_epoch();
                MessageBoxW(nullptr,
                            (L"PLAYER " + playerInfo[std::__lg(ed)].name +
                             L" WON!" + L"\n" + L"THE GAME WILL CONTINUE." +
                             L"\n" + L"YOU CAN PRESS [ESC] TO EXIT.")
                                .c_str(),
                            L"GAME OVER", MB_OK | MB_SYSTEMMODAL);
                std::chrono::nanoseconds eed =
                    std::chrono::steady_clock::now().time_since_epoch();
                LGgame::beginTime += eed - bg;
                gameEnd = 1;
                LGgame::cheatCode = 1048575;
            }
        }
        if (1) {
            toNextTurn = true;
            std::chrono::nanoseconds timePassed =
                std::chrono::steady_clock::now().time_since_epoch() -
                LGgame::beginTime;
            int needFlushToTurn = ceill(timePassed.count() / 1'000'000'000.0L *
                                        LGgame::gameSpeed);
            int lackTurn = needFlushToTurn - LGgame::curTurn;
            if (lackTurn <= 0 || gamePaused) {
                cleardevice();
                printMap(LGgame::cheatCode, LGgame::playerFocus[1]);
            }
            LGgame::ranklist(lackTurn <= 0 || gamePaused);
            if (lackTurn <= 0 || gamePaused) {
                speedUpBut.display();
                speedDownBut.display();
                if (LGset::enableAnalysisInGame) LGgame::printAnalysis();
                int screenszr = 1600 * LGGraphics::windowData.zoomX;
                static int fpslen;
                static int turnlen;
                static int rspeedlen;
                setfillcolor(LGGraphics::bgColor);
                bar(screenszr - rspeedlen - 10 - fpslen - 10 - turnlen - 10, 0,
                    screenszr, 20 * LGGraphics::windowData.zoomY);
                setfont(20 * LGGraphics::windowData.zoomY, 0,
                        LGset::mainFontName.c_str());
                timePassed =
                    std::chrono::steady_clock::now().time_since_epoch() -
                    LGgame::beginTime;
                fpslen = textwidth((L"FPS: " + to_wstring(getfps())).c_str());
                turnlen = textwidth(
                    (L"Turn " + to_wstring((LGgame::curTurn + 1) >> 1) + L".")
                        .c_str());
                rspeedlen = textwidth(
                    (L"Real Speed: " +
                     to_wstring(LGgame::curTurn * 1.0L /
                                (timePassed.count() / 1'000'000'000.0L)))
                        .c_str());
                setfillcolor(RED);
                setfillcolor(GREEN);
                bar(screenszr - rspeedlen - 10, 0, screenszr,
                    20 * LGGraphics::windowData.zoomY);
                rectangle(screenszr - rspeedlen - 10, 0, screenszr,
                          20 * LGGraphics::windowData.zoomY);
                setfillcolor(RED);
                bar(screenszr - rspeedlen - 10 - fpslen - 10, 0,
                    screenszr - rspeedlen - 10,
                    20 * LGGraphics::windowData.zoomY);
                rectangle(screenszr - rspeedlen - 10 - fpslen - 10, 0,
                          screenszr - rspeedlen - 10,
                          20 * LGGraphics::windowData.zoomY);
                setfillcolor(BLUE);
                bar(screenszr - rspeedlen - 10 - fpslen - 10 - turnlen - 10, 0,
                    screenszr - rspeedlen - 10 - fpslen - 10,
                    20 * LGGraphics::windowData.zoomY);
                rectangle(
                    screenszr - rspeedlen - 10 - fpslen - 10 - turnlen - 10, 0,
                    screenszr - rspeedlen - 10 - fpslen - 10,
                    20 * LGGraphics::windowData.zoomY);
                settextjustify(CENTER_TEXT, TOP_TEXT);
                xyprintf(screenszr - rspeedlen / 2 - 5, 0, L"Real Speed: %Lf",
                         LGgame::curTurn * 1.0L /
                             (timePassed.count() / 1'000'000'000.0L) / 2.0L);
                xyprintf(screenszr - rspeedlen - 10 - fpslen / 2 - 5, 0,
                         L"FPS: %f", getfps());
                xyprintf(
                    screenszr - rspeedlen - 10 - fpslen - 10 - turnlen / 2 - 5,
                    0, L"Turn %d.", (LGgame::curTurn + 1) >> 1);
                timePassed =
                    std::chrono::steady_clock::now().time_since_epoch() -
                    LGgame::beginTime;
                needFlushToTurn = ceil(timePassed.count() / 1'000'000'000.0L *
                                       LGgame::gameSpeed);
                lackTurn = LGgame::curTurn - needFlushToTurn;
                if (lackTurn <= 0 || gamePaused) toNextTurn = false;
            }
        }
    }
    return 0;
}
}  // namespace LGlocal

#endif  // LGGAME_HPP_

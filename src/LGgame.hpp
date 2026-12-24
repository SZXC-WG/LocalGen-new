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

inline bool LGgame::impassable(int blockType) {
    return blockType == BLOCK_MOUNTAIN || blockType == BLOCK_LOOKOUT ||
           blockType == BLOCK_OBSERVATORY;
}

void LGgame::capture(int capturer, int capturedPlayer) {
    if (capturedPlayer == 1) {
        if ((!inReplay) && (!inServer)) {
            wstring msg = L"YOU ARE KILLED BY PLAYER " +
                          playerInfo[capturer].name + L" AT TURN " +
                          to_wstring((LGgame::curTurn + 1) >> 1) + L".";
            LGnotice::toast(L"ELIMINATED", msg, 3);
        }
    }
    LGgame::isAlive[capturedPlayer] = 0;
    for (int i = 1; i <= mapH; ++i) {
        for (int j = 1; j <= mapW; ++j) {
            if (gameMap[i][j].player == capturedPlayer &&
                gameMap[i][j].type != BLOCK_GENERAL) {
                gameMap[i][j].player = capturer;
                gameMap[i][j].army = (gameMap[i][j].army + 1) >> 1;
            }
        }
    }
    mapTypeAt(generalPositions[capturedPlayer]) = BLOCK_CITY;
    if (LGset::game::config.modifier.Leapfrog) {
        // modifier Leap Frog
        mapTypeAt(generalPositions[capturer]) = BLOCK_CITY;
        mapTypeAt(generalPositions[capturedPlayer]) = BLOCK_GENERAL;
        generalPositions[capturer] = generalPositions[capturedPlayer];
    }
    lastTurnPositions[capturedPlayer] = Coord{-1, -1};
}

/**
 * @brief Turn a key code into a queued move.
 *
 * @param playerId  player playerId
 * @param moveCode  -1 no-op; 0 focus back to the general; 1..4 move army
 *            up/left/down/right; 5..8 move the focus only
 * @param focusPosition in/out: the player's focus coordinate
 *
 * @return 0 applied, 1 out of bounds or impassable, -1 unknown key code
 */
int LGgame::analyzeMove(int playerId, int moveCode, Coord& focusPosition) {
    switch (moveCode) {
        case -1: break;
        case 0:
            focusPosition = LGgame::generalPositions[playerId];
            lastTurnPositions[playerId] = focusPosition;
            break;
        case 1 ... 4: {
            Coord targetPosition{focusPosition.x + dx[moveCode], focusPosition.y + dy[moveCode]};
            if (targetPosition.x < 1 || targetPosition.x > mapH || targetPosition.y < 1 ||
                targetPosition.y > mapW || impassable(gameMap[targetPosition.x][targetPosition.y].type))
                return 1;
            Move queuedMove{
                playerId,
                true,
                focusPosition,
                targetPosition,
            };
            LGgame::pendingMoves.push_back(queuedMove);
            focusPosition = targetPosition;
            lastTurnPositions[playerId] = focusPosition;
            break;
        }
        case 5 ... 8: {
            Coord targetPosition{focusPosition.x + dx[moveCode - 4], focusPosition.y + dy[moveCode - 4]};
            if (targetPosition.x < 1 || targetPosition.x > mapH || targetPosition.y < 1 ||
                targetPosition.y > mapW)
                return 1;
            focusPosition = targetPosition;
            lastTurnPositions[playerId] = focusPosition;
            break;
        }
        default: return -1;
    }
    return 0;
}
/**
 * @brief Check whether a move may be queued.
 *
 * @return 0 valid; 2 out of bounds or (when takeArmy) impassable; 3 takeArmy
 *         but not 4-adjacent; 4 from == to; 5 invalid player. 1 is unused.
 */
int LGgame::checkMove(Move mv) {
    if (mv.id < 1 || mv.id > LGgame::playerCount) return 5;
    if (mv.from == mv.to) return 4;
    if (mv.from.x < 1 || mv.from.x > mapH || mv.from.y < 1 || mv.from.y > mapW)
        return 2;
    if (mv.to.x < 1 || mv.to.x > mapH || mv.to.y < 1 || mv.to.y > mapW)
        return 2;
    if (impassable(gameMap[mv.from.x][mv.from.y].type) && mv.takeArmy) return 2;
    if (impassable(gameMap[mv.to.x][mv.to.y].type) && mv.takeArmy) return 2;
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
 * A focus change only updates playerPositions. Otherwise 1 army stays behind on
 * `from` and the rest is added to `to` if the player owns it, or subtracted
 * from it otherwise; the tile changes hands only when the defender's army
 * goes strictly below zero. Capturing a general calls capture().
 */
void LGgame::resolveMoves() {
    while (!LGgame::pendingMoves.empty()) {
        Move currentMove;
        if (LGgame::curTurn & 1) {
            currentMove = LGgame::pendingMoves.front();
            LGgame::pendingMoves.pop_front();
        } else {
            currentMove = LGgame::pendingMoves.back();
            LGgame::pendingMoves.pop_back();
        }
        if (!currentMove.takeArmy) {
            LGgame::playerPositions[currentMove.id] = currentMove.to;
            continue;
        }
        if (!LGgame::isAlive[currentMove.id]) continue;
        if (gameMap[currentMove.from.x][currentMove.from.y].player != currentMove.id &&
            !LGset::game::config.enableGodPower)
            continue;
        if (gameMap[currentMove.to.x][currentMove.to.y].player == currentMove.id) {
            gameMap[currentMove.to.x][currentMove.to.y].army +=
                gameMap[currentMove.from.x][currentMove.from.y].army - 1;
            gameMap[currentMove.from.x][currentMove.from.y].army = 1;
        } else {
            gameMap[currentMove.to.x][currentMove.to.y].army -=
                gameMap[currentMove.from.x][currentMove.from.y].army - 1;
            gameMap[currentMove.from.x][currentMove.from.y].army = 1;
            if (gameMap[currentMove.to.x][currentMove.to.y].army < 0) {
                gameMap[currentMove.to.x][currentMove.to.y].army =
                    -gameMap[currentMove.to.x][currentMove.to.y].army;
                int p = gameMap[currentMove.to.x][currentMove.to.y].player;
                gameMap[currentMove.to.x][currentMove.to.y].player = currentMove.id;
                if (gameMap[currentMove.to.x][currentMove.to.y].type == BLOCK_GENERAL) {
                    /* general */
                    capture(currentMove.id, p);
                }
            }
        }
        LGgame::playerPositions[currentMove.id] = currentMove.to;
    }
}
// general init
void LGgame::initGenerals(Coord generalCoordinates[]) {
    std::deque<Coord> gens;
    for (int i = 1; i <= mapH; ++i)
        for (int j = 1; j <= mapW; ++j)
            if (gameMap[i][j].type == BLOCK_GENERAL)
                gens.push_back(Coord{i, j});
    while (gens.size() < static_cast<std::size_t>(LGgame::playerCount)) {
        std::mt19937 p(
            std::chrono::system_clock::now().time_since_epoch().count());
        int x, y;
        do x = p() % mapH + 1, y = p() % mapW + 1;
        while (gameMap[x][y].type != BLOCK_PLAIN || gameMap[x][y].army != 0);
        gens.push_back(Coord{x, y});
        gameMap[x][y].type = BLOCK_GENERAL;
        gameMap[x][y].army = 0;
    }
    std::ranges::sort(gens, [](const Coord& a, const Coord& b) {
        return a.x == b.x ? a.y < b.y : a.x < b.x;
    });
    std::ranges::shuffle(
        gens,
        std::mt19937(
            std::chrono::system_clock::now().time_since_epoch().count()));
    for (int i = 1; i <= LGgame::playerCount; ++i) {
        generalCoordinates[i] = lastTurnPositions[i] = LGgame::generalPositions[i] = gens[i - 1];
        gameMap[generalCoordinates[i].x][generalCoordinates[i].y].player = i;
        gameMap[generalCoordinates[i].x][generalCoordinates[i].y].army = 0;
    }
    for (int i = 1; i <= mapH; ++i)
        for (int j = 1; j <= mapW; ++j)
            if (gameMap[i][j].type == BLOCK_GENERAL &&
                gameMap[i][j].player == 0)
                gameMap[i][j].type = BLOCK_PLAIN;
    if (LGset::game::config.gameMode == 1) {
        for (int i = 1; i <= LGgame::playerCount; ++i)
            mapTypeAt(LGgame::generalPositions[i]) = BLOCK_CITY, mapArmyAt(LGgame::generalPositions[i]) = 1;
    } else if (LGset::game::config.gameMode == 2) {
        for (int i = 1; i <= LGgame::playerCount; ++i)
            mapTypeAt(LGgame::generalPositions[i]) = BLOCK_PLAIN, mapArmyAt(LGgame::generalPositions[i]) = 1;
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
                                LGset::game::config.plainRate[LGset::game::config.gameMode] ==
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
                    case BLOCK_GENERAL:  {
                        /* general */
                        ++gameMap[i][j].army;
                        if (LGgame::curTurn %
                                LGset::game::config.plainRate[LGset::game::config.gameMode] ==
                            0)
                            ++gameMap[i][j].army;
                        break;
                    }
                    case BLOCK_CITY: {
                        /* city */
                        ++gameMap[i][j].army;
                        if (LGgame::curTurn %
                                LGset::game::config.plainRate[LGset::game::config.gameMode] ==
                            0)
                            ++gameMap[i][j].army;
                        break;
                    }
                }
            } else if (LGset::game::config.modifier.NeutralResist) {
                switch (gameMap[i][j].type) {
                    case BLOCK_PLAIN: {
                        /* plain */
                        if (LGgame::curTurn %
                                (2 * LGset::game::config.plainRate[LGset::game::config.gameMode]) ==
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
                    case BLOCK_GENERAL:  {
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
    for (int i = 1; i <= LGgame::playerCount; ++i)
        gameStatistics[i].push_back(turnStatS());
    for (int i = 1; i <= LGgame::playerCount; ++i) gameStatistics[i].back().id = i;
    for (int i = 1; i <= LGgame::playerCount; ++i)
        gameStatistics[i].back().focus = LGgame::playerFocus[i];
    for (int i = 1; i <= LGgame::playerCount; ++i)
        gameStatistics[i].back().position = LGgame::playerPositions[i];
    for (int i = 1; i <= mapH; ++i) {
        for (int j = 1; j <= mapW; ++j) {
            if (mapPlayerAt(i, j) == 0) continue;
            gameStatistics[mapPlayerAt(i, j)].back().army += mapArmyAt(i, j);
            if (mapTypeAt(i, j) == BLOCK_PLAIN)
                gameStatistics[mapPlayerAt(i, j)].back().plain += 1;
            else if (mapTypeAt(i, j) == BLOCK_SWAMP)
                gameStatistics[mapPlayerAt(i, j)].back().swamp += 1;
            else if (mapTypeAt(i, j) == BLOCK_MOUNTAIN)
                gameStatistics[mapPlayerAt(i, j)].back().mount += 1;
            else if (mapTypeAt(i, j) == BLOCK_GENERAL)
                /* a general counts as a city */
                gameStatistics[mapPlayerAt(i, j)].back().city += 1;
            else if (mapTypeAt(i, j) == BLOCK_CITY)
                gameStatistics[mapPlayerAt(i, j)].back().city += 1;
            else if (mapTypeAt(i, j) == BLOCK_DESERT)
                gameStatistics[mapPlayerAt(i, j)].back().desert += 1;
        }
    }
}

/**
 * @brief Apply the gameMode elimination rules.
 *
 * @pre statistics() has run for the current turn.
 */
void LGgame::applyElimination() {
    if (LGset::game::config.gameMode == 1) {
        for (int id = 1; id <= LGgame::playerCount; ++id) {
            if (LGgame::gameStatistics[id].back().city <= 0) {
                LGgame::isAlive[id] = 0;
                for (int i = 1; i <= mapH; ++i)
                    for (int j = 1; j <= mapW; ++j)
                        if (mapPlayerAt(i, j) == id) mapPlayerAt(i, j) = 0;
            }
        }
    } else if (LGset::game::config.gameMode == 2) {
        for (int id = 1; id <= LGgame::playerCount; ++id)
            if (LGgame::gameStatistics[id].back().totalLand() <= 0)
                LGgame::isAlive[id] = 0;
    }
}

/**
 * @brief Queue a move from every living bot player.
 *
 * @param recordReplay also write each accepted move to the replay
 */
void LGgame::queueBotMoves(bool recordReplay) {
    for (int i = 2; i <= LGgame::playerCount; ++i) {
        if (!LGgame::isAlive[i]) continue;
        if (const LGbot::Entry* bot = LGbot::find(LGgame::robotId[i])) {
            Move mv = bot->calc(i, LGgame::playerFocus[i]);
            if (!LGgame::checkMove(mv)) {
                if (recordReplay) {
                    LGreplay::Movement mov(mv);
                    LGreplay::replayRecorder.newMove(mov);
                }
                LGgame::pendingMoves.push_back(mv);
                LGgame::playerFocus[i] = mv.to;
            }
        }
    }
}

// ranklist printings
void LGgame::ranklist(bool print) { LGview::ranklist(print); }

void LGgame::printAnalysis() { LGview::printAnalysis(); }

namespace LGgame {
void init(int initialCheatCode, int playerCountValue, int gameSpeedValue) {
    cheatCode = initialCheatCode;
    playerCount = playerCountValue;
    gameSpeed = min(max(gameSpeedValue, 1), MAX_GAME_SPEED);
    inReplay = false;
    inCreate = false;
    for (int i = 1; i <= playerCountValue; ++i) isAlive[i] = 1;
}
};  // namespace LGgame

namespace LGlocal {
int runLocalGame() {
    // gong sound
    if (LGset::app::config.enableGongSound) {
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
    LGGraphics::setMapMetrics(std::min(900 / mapH, 900 / mapW),
                             std::min(900 / mapH, 900 / mapW), mapH, mapW);
    LGGraphics::init();

    button::Rect speedUpBut, speedDownBut;
    speedUpBut.move(LGGraphics::zoomX(0), LGGraphics::zoomY(0))
        .size(LGGraphics::zoomX(25), LGGraphics::zoomY(25))
        .addtext(L"∧")
        .fontname(LGset::app::config.mainFontName)
        .fontsize(20 * LGGraphics::windowData.zoomY, 0)
        .textalign(CENTER_TEXT, CENTER_TEXT)
        .bgcolor(theme::panel)
        .textcolor(theme::text)
        .radius(max(3, int(7 * min(LGGraphics::windowData.zoomX,
                                    LGGraphics::windowData.zoomY))))
        .frame(1)
        .enableTextShadow = false;
    speedUpBut.enableButtonShadow = false;
    speedUpBut.event([]() {
        LGgame::gameSpeed = min(LGgame::gameSpeed + 1, MAX_GAME_SPEED);
    });
    speedDownBut.move(LGGraphics::zoomX(0), LGGraphics::zoomY(25))
        .size(LGGraphics::zoomX(25), LGGraphics::zoomY(25))
        .addtext(L"∨")
        .fontname(LGset::app::config.mainFontName)
        .fontsize(20 * LGGraphics::windowData.zoomY, 0)
        .textalign(CENTER_TEXT, CENTER_TEXT)
        .bgcolor(theme::panel)
        .textcolor(theme::text)
        .radius(max(3, int(7 * min(LGGraphics::windowData.zoomX,
                                    LGGraphics::windowData.zoomY))))
        .frame(1)
        .enableTextShadow = false;
    speedDownBut.enableButtonShadow = false;
    speedDownBut.event(
        []() { LGgame::gameSpeed = max(LGgame::gameSpeed - 1, 1); });

    // init robots
    std::mt19937 mtrd(std::random_device{}());
    std::uniform_int_distribution<int> botid_dis(0, 799);
    LGgame::robotId[1] = -100;
    for (int i = 2; i <= LGgame::playerCount; ++i) {
        // LGgame::robotId[i] = mtrd() % 100 + 300 + (i % 3) * 100;
        LGgame::robotId[i] = botid_dis(mtrd);
        // LGgame::robotId[i] = mtrd() % 400 + 300;
        // LGgame::robotId[i] = mtrd() % 200 + 300;
        // LGgame::robotId[i] = mtrd() % 100 + 400;
        // LGgame::robotId[i] = mtrd() % 100 + 300;
        while (((LGset::game::config.gameMode == 1 || LGset::game::config.gameMode == 2) &&
                (200 <= LGgame::robotId[i] && LGgame::robotId[i] < 300)) ||
               (LGset::game::config.gameMode != 0 &&
                (700 <= LGgame::robotId[i] && LGgame::robotId[i] < 800)))
            LGgame::robotId[i] = botid_dis(mtrd);
        // LGgame::robotId[i] = mtrd() % 100 + 400 + (i % 3) * 100;
        // LGgame::robotId[i] = mtrd() % 100 + 400;
        // LGgame::robotId[i] = mtrd() % 200 + 300;
        // LGgame::robotId[i] = mtrd() % 100 + 300;
        LGbot::initBot(i, LGgame::robotId[i]);
    }

    // init generals
    LGgame::initGenerals(LGgame::playerPositions);

    for (int i = 1; i <= LGgame::playerCount; ++i)
        LGgame::playerFocus[i] = LGgame::playerPositions[i] = LGgame::generalPositions[i];
    std::deque<Move> movement;
    LGgame::updateMap();
    encodeMap();
    LGreplay::replayRecorder.initReplay();
    printMap(LGgame::cheatCode, LGgame::playerPositions[1]);
    LGgame::curTurn = 0;
    bool gameEnd = 0;
    LGgame::gameStartTime = std::chrono::steady_clock::now().time_since_epoch();
    flushkey();
    flushmouse();
    int mouseHeld = 0;
    LGGraphics::windowData.mapOffsetX = -(LGgame::generalPositions[1].y) * blockWidth +
                                     800 * LGGraphics::windowData.zoomX;
    LGGraphics::windowData.mapOffsetY = -(LGgame::generalPositions[1].x) * blockHeight +
                                     450 * LGGraphics::windowData.zoomY;
    int lastMouseX = 0, lastMouseY = 0;
    bool moved = false;
    std::chrono::steady_clock::duration pressTime;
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
                    (msg.y - LGGraphics::windowData.mapOffsetY) / blockHeight;
                int bly = (msg.x - LGGraphics::windowData.mapOffsetX) / blockWidth;
                blockWidth += msg.wheel / 120 * 2;
                blockHeight += msg.wheel / 120 * 2;
                blockWidth = max(blockWidth, 10);
                blockHeight = max(blockHeight, 10);
                LGGraphics::windowData.mapOffsetX = msx - bly * blockWidth;
                LGGraphics::windowData.mapOffsetY = msy - blx * blockHeight;
            }
            if (msg.is_move()) {
                if (mouseHeld == 1) {
                    int delta_x = msg.x - lastMouseX, delta_y = msg.y - lastMouseY;
                    if (hypot(delta_x, delta_y) > 5.0) {
                        LGGraphics::windowData.mapOffsetX += delta_x;
                        LGGraphics::windowData.mapOffsetY += delta_y;
                        lastMouseX = msg.x, lastMouseY = msg.y;
                        moved = true;
                    }
                }
            } else if (msg.is_left()) {
                if (msg.is_down()) {
                    pressTime =
                        std::chrono::steady_clock::now().time_since_epoch();
                    mouseHeld = 1;
                    lastMouseX = msg.x, lastMouseY = msg.y;
                    moved = false;
                } else {
                    mouseHeld = 0;
                    std::chrono::steady_clock::duration now =
                        std::chrono::steady_clock::now().time_since_epoch();
                    if (!moved && now - pressTime < 200ms) {
                        if (msg.x >= LGGraphics::windowData.mapOffsetX &&
                            msg.y >= LGGraphics::windowData.mapOffsetY &&
                            msg.x <=
                                LGGraphics::windowData.mapOffsetX +
                                    int(blockWidth + LGGraphics::zoomX(2)) *
                                        mapW &&
                            msg.y <=
                                LGGraphics::windowData.mapOffsetY +
                                    int(blockHeight + LGGraphics::zoomY(2)) *
                                        mapH) {
                            int lin =
                                (msg.y + blockHeight + LGGraphics::zoomX(2) -
                                 1 - LGGraphics::windowData.mapOffsetY) /
                                int(blockHeight + LGGraphics::zoomX(2));
                            int col =
                                (msg.x + blockWidth + LGGraphics::zoomY(2) - 1 -
                                 LGGraphics::windowData.mapOffsetX) /
                                int(blockWidth + LGGraphics::zoomY(2));
                            Move mv{1, false, LGgame::playerFocus[1],
                                     Coord{lin, col}};
                            if (!LGgame::checkMove(mv)) {
                                LGreplay::Movement mov(mv);
                                LGreplay::replayRecorder.newMove(mov);
                                LGgame::pendingMoves.push_back(mv);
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
                    LGgame::gameStartTime += pauseEndTime - pauseBeginTime;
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
                    Coord to = Coord{LGgame::playerFocus[1].x + dx[1],
                                       LGgame::playerFocus[1].y + dy[1]};
                    Move mv =
                        Move{1, !shiftPressed, LGgame::playerFocus[1], to};
                    if (!LGgame::checkMove(mv)) {
                        movement.push_back(mv);
                        LGgame::playerFocus[1] = to;
                    }
                } break;
                case int('a'):
                case key_left: { /*[LEFT]*/
                    Coord to = Coord{LGgame::playerFocus[1].x + dx[2],
                                       LGgame::playerFocus[1].y + dy[2]};
                    Move mv =
                        Move{1, !shiftPressed, LGgame::playerFocus[1], to};
                    if (!LGgame::checkMove(mv)) {
                        movement.push_back(mv);
                        LGgame::playerFocus[1] = to;
                    }
                } break;
                case int('s'):
                case key_down: { /*[DOWN]*/
                    Coord to = Coord{LGgame::playerFocus[1].x + dx[3],
                                       LGgame::playerFocus[1].y + dy[3]};
                    Move mv =
                        Move{1, !shiftPressed, LGgame::playerFocus[1], to};
                    if (!LGgame::checkMove(mv)) {
                        movement.push_back(mv);
                        LGgame::playerFocus[1] = to;
                    }
                } break;
                case int('d'):
                case key_right: { /*[RIGHT]*/
                    Coord to = Coord{LGgame::playerFocus[1].x + dx[4],
                                       LGgame::playerFocus[1].y + dy[4]};
                    Move mv =
                        Move{1, !shiftPressed, LGgame::playerFocus[1], to};
                    if (!LGgame::checkMove(mv)) {
                        movement.push_back(mv);
                        LGgame::playerFocus[1] = to;
                    }
                } break;

                case int('g'): {
                    movement.push_back(
                        {1, false, LGgame::playerFocus[1], LGgame::generalPositions[1]});
                    LGgame::playerFocus[1] = LGgame::playerPositions[1] =
                        LGgame::generalPositions[1];
                    movement.clear();
                } break;
                case int('e'): {
                    if (!movement.empty()) {
                        Move mv = movement.back();
                        movement.pop_back();
                        LGgame::playerFocus[1] = mv.from;
                    }
                } break;
                case int('q'): {
                    movement.clear();
                    LGgame::playerFocus[1] = LGgame::playerPositions[1];
                } break;
                case 27: { /*[ESC]*/
                    LGnotice::alert(L"EXIT",
                                    L"YOU HAVE QUITTED THE GAME.");
                    closegraph();
                    return 0;
                }
                case int('\b'): {
                    if (!LGgame::isAlive[1]) break;
                    std::chrono::nanoseconds bg =
                        std::chrono::steady_clock::now().time_since_epoch();
                    const bool confirmSur = LGnotice::confirm(
                        L"CONFIRM SURRENDER", L"ARE YOU SURE TO SURRENDER?");
                    std::chrono::nanoseconds aliveMask =
                        std::chrono::steady_clock::now().time_since_epoch();
                    LGgame::gameStartTime += aliveMask - bg;
                    if (!confirmSur) break;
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
                    lastTurnPositions[1] = Coord{-1, -1};
                    break;
                }
            }
        }
        if (gamePaused) toNextTurn = false;
        if (toNextTurn) {
            LGgame::updateMap();
            LGreplay::replayRecorder.newTurn();
            Move mv;
            while (!movement.empty() && LGgame::checkMove(movement.front()))
                movement.pop_front();
            if (!movement.empty()) {
                mv = movement.front();
                LGreplay::Movement mov(mv);
                LGreplay::replayRecorder.newMove(mov);
                LGgame::pendingMoves.push_back(mv);
                movement.pop_front();
            }
            LGgame::queueBotMoves(true);
            LGgame::resolveMoves();
            LGgame::statistics();
            LGgame::applyElimination();
        }
        if (LGgame::cheatCode != 1048575) {
            int alldead = 0;
            for (int i = 1; i <= LGgame::playerCount && !alldead; ++i) {
                if (LGgame::cheatCode & (1 << i))
                    if (LGgame::isAlive[i]) alldead = 1;
            }
            if (!alldead) {
                LGgame::cheatCode = 1048575;
                LGnotice::toast(
                    L"TIP",
                    L"ALL THE PLAYERS YOU SELECTED TO BE SEEN ARE "
                    L"DEAD.\nTHE OVERALL CHEAT MODE WILL BE SWITCHED ON.",
                    2);
            }
        }
        if (!gameEnd) {
            int aliveMask = 0;
            for (int i = 1; i <= LGgame::playerCount; ++i)
                aliveMask |= (LGgame::isAlive[i] << i);
            if (__builtin_popcount(aliveMask) == 1) {
                std::chrono::nanoseconds bg =
                    std::chrono::steady_clock::now().time_since_epoch();
                LGnotice::alert(
                    L"GAME OVER",
                    L"PLAYER " + playerInfo[std::__lg(aliveMask)].name + L" WON!\n" +
                        L"THE GAME WILL CONTINUE.\n" +
                        L"YOU CAN PRESS [ESC] TO EXIT.");
                std::chrono::nanoseconds eed =
                    std::chrono::steady_clock::now().time_since_epoch();
                LGgame::gameStartTime += eed - bg;
                gameEnd = 1;
                LGgame::cheatCode = 1048575;
            }
        }
        if (1) {
            toNextTurn = true;
            std::chrono::nanoseconds timePassed =
                std::chrono::steady_clock::now().time_since_epoch() -
                LGgame::gameStartTime;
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
                if (LGset::app::config.enableAnalysisInGame) LGgame::printAnalysis();
                LGview::drawHudBar(
                    {(LGgame::curTurn + 1) >> 1,
                     (LGgame::curTurn & 1 ? '\0' : '.'), true, true,
                     LGgame::curTurn * 1.0L /
                         (timePassed.count() / 1'000'000'000.0L) / 2.0L,
                     LGgame::curTurn * 1.0L /
                         (timePassed.count() / 1'000'000'000.0L)});
                timePassed =
                    std::chrono::steady_clock::now().time_since_epoch() -
                    LGgame::gameStartTime;
                needFlushToTurn = ceil(timePassed.count() / 1'000'000'000.0L *
                                       LGgame::gameSpeed);
                lackTurn = LGgame::curTurn - needFlushToTurn;
                if (lackTurn <= 0 || gamePaused) toNextTurn = false;
            }
        }
        LGnotice::paint();
        // EGE 25.11 no longer refreshes the window from mousemsg()/kbmsg().
        // The main game loop has no delay_fps call, so explicitly flush the
        // completed frame here (delay_ms(0) is non-delaying but does refresh).
        delay_ms(0);
    }
    return 0;
}
}  // namespace LGlocal

#endif  // LGGAME_HPP_

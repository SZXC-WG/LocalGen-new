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

inline bool game::impassable(int blockType) {
    return blockType == BLOCK_MOUNTAIN || blockType == BLOCK_LOOKOUT ||
           blockType == BLOCK_OBSERVATORY;
}

void game::capture(int capturer, int capturedPlayer) {
    if (capturedPlayer == 1) {
        if ((!inReplay) && (!inServer)) {
            wstring msg = L"YOU ARE KILLED BY PLAYER " +
                          playerInfo[capturer].name + L" AT TURN " +
                          to_wstring((game::curTurn + 1) >> 1) + L".";
            ui::notice::toast(L"ELIMINATED", msg, 3);
        }
    }
    game::isAlive[capturedPlayer] = 0;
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
    if (game::config.modifier.Leapfrog) {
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
int game::analyzeMove(int playerId, int moveCode, Coord& focusPosition) {
    switch (moveCode) {
        case -1: break;
        case 0:
            focusPosition = game::generalPositions[playerId];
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
            game::pendingMoves.push_back(queuedMove);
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
int game::checkMove(Move mv) {
    if (mv.id < 1 || mv.id > game::playerCount) return 5;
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
void game::resolveMoves() {
    while (!game::pendingMoves.empty()) {
        Move currentMove;
        if (game::curTurn & 1) {
            currentMove = game::pendingMoves.front();
            game::pendingMoves.pop_front();
        } else {
            currentMove = game::pendingMoves.back();
            game::pendingMoves.pop_back();
        }
        if (!currentMove.takeArmy) {
            game::playerPositions[currentMove.id] = currentMove.to;
            continue;
        }
        if (!game::isAlive[currentMove.id]) continue;
        if (gameMap[currentMove.from.x][currentMove.from.y].player != currentMove.id &&
            !game::config.enableGodPower)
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
        game::playerPositions[currentMove.id] = currentMove.to;
    }
}
// general init
void game::initGenerals(Coord generalCoordinates[]) {
    std::deque<Coord> gens;
    for (int i = 1; i <= mapH; ++i)
        for (int j = 1; j <= mapW; ++j)
            if (gameMap[i][j].type == BLOCK_GENERAL)
                gens.push_back(Coord{i, j});
    while (gens.size() < static_cast<std::size_t>(game::playerCount)) {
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
    for (int i = 1; i <= game::playerCount; ++i) {
        generalCoordinates[i] = lastTurnPositions[i] = game::generalPositions[i] = gens[i - 1];
        gameMap[generalCoordinates[i].x][generalCoordinates[i].y].player = i;
        gameMap[generalCoordinates[i].x][generalCoordinates[i].y].army = 0;
    }
    for (int i = 1; i <= mapH; ++i)
        for (int j = 1; j <= mapW; ++j)
            if (gameMap[i][j].type == BLOCK_GENERAL &&
                gameMap[i][j].player == 0)
                gameMap[i][j].type = BLOCK_PLAIN;
    if (game::config.gameMode == 1) {
        for (int i = 1; i <= game::playerCount; ++i)
            mapTypeAt(game::generalPositions[i]) = BLOCK_CITY, mapArmyAt(game::generalPositions[i]) = 1;
    } else if (game::config.gameMode == 2) {
        for (int i = 1; i <= game::playerCount; ++i)
            mapTypeAt(game::generalPositions[i]) = BLOCK_PLAIN, mapArmyAt(game::generalPositions[i]) = 1;
    }
}
void game::updateMap() {
    ++game::curTurn;
    const auto& config = game::config;
    const int plainRate = config.plainRate[config.gameMode];
    const bool productionTurn = game::curTurn % plainRate == 0;
    const bool neutralProductionTurn =
        game::curTurn % (2 * plainRate) == 0;
    const bool neutralResist = config.modifier.NeutralResist;
    for (int i = 1; i <= mapH; ++i) {
        for (int j = 1; j <= mapW; ++j) {
            Tile& tile = gameMap[i][j];
            if (tile.player != 0) {
                switch (tile.type) {
                    case BLOCK_PLAIN: {
                        /* plain */
                        if (productionTurn) ++tile.army;
                        break;
                    }
                    case BLOCK_SWAMP: {
                        /* swamp */
                        if (tile.army > 0)
                            if (!(--tile.army)) tile.player = 0;
                        break;
                    }
                    case BLOCK_MOUNTAIN: /* mountain */ break; /* ??? */
                    case BLOCK_GENERAL:  {
                        /* general */
                        ++tile.army;
                        if (productionTurn) ++tile.army;
                        break;
                    }
                    case BLOCK_CITY: {
                        /* city */
                        ++tile.army;
                        if (productionTurn) ++tile.army;
                        break;
                    }
                }
            } else if (neutralResist) {
                switch (tile.type) {
                    case BLOCK_PLAIN: {
                        /* plain */
                        if (neutralProductionTurn) ++tile.army;
                        break;
                    }
                    case BLOCK_SWAMP: {
                        /* swamp */
                        if (tile.army > 0)
                            if (!(--tile.army)) tile.player = 0;
                        break;
                    }
                    case BLOCK_MOUNTAIN: /* mountain */ break; /* ??? */
                    case BLOCK_GENERAL:  {
                        /* general */
                        ++tile.army;
                        break;
                    }
                    case BLOCK_CITY: {
                        /* city */
                        if (game::curTurn % 3 == 0) ++tile.army;
                        break;
                    }
                    default: break;
                }
            }
        }
    }
}

void game::statistics() {
    for (int i = 1; i <= game::playerCount; ++i) {
        gameStatistics[i].push_back(turnStatS());
        auto& stat = gameStatistics[i].back();
        stat.id = i;
        stat.focus = game::playerFocus[i];
        stat.position = game::playerPositions[i];
    }
    for (int i = 1; i <= mapH; ++i) {
        for (int j = 1; j <= mapW; ++j) {
            const Tile& tile = gameMap[i][j];
            if (tile.player == 0) continue;
            auto& stat = gameStatistics[tile.player].back();
            stat.army += tile.army;
            switch (tile.type) {
                case BLOCK_PLAIN: ++stat.plain; break;
                case BLOCK_SWAMP: ++stat.swamp; break;
                case BLOCK_MOUNTAIN: ++stat.mount; break;
                // A general counts as a city.
                case BLOCK_GENERAL:
                case BLOCK_CITY: ++stat.city; break;
                case BLOCK_DESERT: ++stat.desert; break;
                default: break;
            }
        }
    }
}

/**
 * @brief Apply the gameMode elimination rules.
 *
 * @pre statistics() has run for the current turn.
 */
void game::applyElimination() {
    if (game::config.gameMode == 1) {
        for (int id = 1; id <= game::playerCount; ++id) {
            if (game::gameStatistics[id].back().city <= 0) {
                game::isAlive[id] = 0;
                for (int i = 1; i <= mapH; ++i)
                    for (int j = 1; j <= mapW; ++j)
                        if (mapPlayerAt(i, j) == id) mapPlayerAt(i, j) = 0;
            }
        }
    } else if (game::config.gameMode == 2) {
        for (int id = 1; id <= game::playerCount; ++id)
            if (game::gameStatistics[id].back().totalLand() <= 0)
                game::isAlive[id] = 0;
    }
}

/**
 * @brief Queue a move from every living bot player.
 *
 * @param recordReplay also write each accepted move to the replay
 */
void game::queueBotMoves(bool recordReplay) {
    for (int i = 2; i <= game::playerCount; ++i) {
        if (!game::isAlive[i]) continue;
        if (const bot::Entry* bot = bot::find(game::robotId[i])) {
            Move mv = bot->calc(i, game::playerFocus[i]);
            if (!game::checkMove(mv)) {
                if (recordReplay) {
                    replay::Movement mov(mv);
                    replay::replayRecorder.newMove(mov);
                }
                game::pendingMoves.push_back(mv);
                game::playerFocus[i] = mv.to;
            }
        }
    }
}

// ranklist printings
void game::ranklist(bool print) { ui::view::ranklist(print); }

void game::printAnalysis() { ui::view::printAnalysis(); }

namespace game {
void init(int initialCheatCode, int playerCountValue, int gameSpeedValue) {
    cheatCode = initialCheatCode;
    playerCount = playerCountValue;
    gameSpeed = min(max(gameSpeedValue, 1), MAX_GAME_SPEED);
    inReplay = false;
    inCreate = false;
    for (int i = 1; i <= playerCountValue; ++i) isAlive[i] = 1;
}
};  // namespace game

namespace game::local {
int runLocalGame() {
    // gong sound
    if (app::config.enableGongSound) {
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
    ui::setMapMetrics(std::min(900 / mapH, 900 / mapW),
                             std::min(900 / mapH, 900 / mapW), mapH, mapW);
    ui::init();

    button::Rect speedUpBut, speedDownBut;
    speedUpBut.move(ui::zoomX(0), ui::zoomY(0))
        .size(ui::zoomX(25), ui::zoomY(25))
        .addtext(L"∧")
        .fontname(app::config.mainFontName)
        .fontsize(20 * ui::windowData.zoomY, 0)
        .textalign(CENTER_TEXT, CENTER_TEXT)
        .bgcolor(theme::panel)
        .textcolor(theme::text)
        .radius(max(3, int(7 * min(ui::windowData.zoomX,
                                    ui::windowData.zoomY))))
        .frame(1)
        .enableTextShadow = false;
    speedUpBut.enableButtonShadow = false;
    speedUpBut.event([]() {
        game::gameSpeed = min(game::gameSpeed + 1, MAX_GAME_SPEED);
    });
    speedDownBut.move(ui::zoomX(0), ui::zoomY(25))
        .size(ui::zoomX(25), ui::zoomY(25))
        .addtext(L"∨")
        .fontname(app::config.mainFontName)
        .fontsize(20 * ui::windowData.zoomY, 0)
        .textalign(CENTER_TEXT, CENTER_TEXT)
        .bgcolor(theme::panel)
        .textcolor(theme::text)
        .radius(max(3, int(7 * min(ui::windowData.zoomX,
                                    ui::windowData.zoomY))))
        .frame(1)
        .enableTextShadow = false;
    speedDownBut.enableButtonShadow = false;
    speedDownBut.event(
        []() { game::gameSpeed = max(game::gameSpeed - 1, 1); });

    // init robots
    std::mt19937 mtrd(std::random_device{}());
    std::uniform_int_distribution<int> botid_dis(0, 799);
    game::robotId[1] = -100;
    for (int i = 2; i <= game::playerCount; ++i) {
        // game::robotId[i] = mtrd() % 100 + 300 + (i % 3) * 100;
        game::robotId[i] = botid_dis(mtrd);
        // game::robotId[i] = mtrd() % 400 + 300;
        // game::robotId[i] = mtrd() % 200 + 300;
        // game::robotId[i] = mtrd() % 100 + 400;
        // game::robotId[i] = mtrd() % 100 + 300;
        while (((game::config.gameMode == 1 || game::config.gameMode == 2) &&
                (200 <= game::robotId[i] && game::robotId[i] < 300)) ||
               (game::config.gameMode != 0 &&
                (700 <= game::robotId[i] && game::robotId[i] < 800)))
            game::robotId[i] = botid_dis(mtrd);
        // game::robotId[i] = mtrd() % 100 + 400 + (i % 3) * 100;
        // game::robotId[i] = mtrd() % 100 + 400;
        // game::robotId[i] = mtrd() % 200 + 300;
        // game::robotId[i] = mtrd() % 100 + 300;
        bot::initBot(i, game::robotId[i]);
    }

    // init generals
    game::initGenerals(game::playerPositions);

    for (int i = 1; i <= game::playerCount; ++i)
        game::playerFocus[i] = game::playerPositions[i] = game::generalPositions[i];
    std::deque<Move> movement;
    game::updateMap();
    replay::replayRecorder.initReplay();
    printMap(game::cheatCode, game::playerPositions[1]);
    game::curTurn = 0;
    bool gameEnd = 0;
    game::gameStartTime = std::chrono::steady_clock::now().time_since_epoch();
    flushkey();
    flushmouse();
    int mouseHeld = 0;
    ui::windowData.mapOffsetX = -(game::generalPositions[1].y) * blockWidth +
                                     800 * ui::windowData.zoomX;
    ui::windowData.mapOffsetY = -(game::generalPositions[1].x) * blockHeight +
                                     450 * ui::windowData.zoomY;
    int lastMouseX = 0, lastMouseY = 0;
    bool moved = false;
    std::chrono::steady_clock::duration pressTime;
    bool toNextTurn = true, gamePaused = false;
    std::chrono::nanoseconds pauseBeginTime, pauseEndTime;
    bool shiftPressed = false;
    game::statistics();
    delay_ms(0);
    for (; is_run();) {
        while (mousemsg()) {
            mouse_msg msg = getmouse();
            if (msg.is_wheel()) {
                int msx = msg.x, msy = msg.y;
                int blx =
                    (msg.y - ui::windowData.mapOffsetY) / blockHeight;
                int bly = (msg.x - ui::windowData.mapOffsetX) / blockWidth;
                blockWidth += msg.wheel / 120 * 2;
                blockHeight += msg.wheel / 120 * 2;
                blockWidth = max(blockWidth, 10);
                blockHeight = max(blockHeight, 10);
                ui::windowData.mapOffsetX = msx - bly * blockWidth;
                ui::windowData.mapOffsetY = msy - blx * blockHeight;
            }
            if (msg.is_move()) {
                if (mouseHeld == 1) {
                    int delta_x = msg.x - lastMouseX, delta_y = msg.y - lastMouseY;
                    if (hypot(delta_x, delta_y) > 5.0) {
                        ui::windowData.mapOffsetX += delta_x;
                        ui::windowData.mapOffsetY += delta_y;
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
                        if (msg.x >= ui::windowData.mapOffsetX &&
                            msg.y >= ui::windowData.mapOffsetY &&
                            msg.x <=
                                ui::windowData.mapOffsetX +
                                    int(blockWidth + ui::zoomX(2)) *
                                        mapW &&
                            msg.y <=
                                ui::windowData.mapOffsetY +
                                    int(blockHeight + ui::zoomY(2)) *
                                        mapH) {
                            int lin =
                                (msg.y + blockHeight + ui::zoomX(2) -
                                 1 - ui::windowData.mapOffsetY) /
                                int(blockHeight + ui::zoomX(2));
                            int col =
                                (msg.x + blockWidth + ui::zoomY(2) - 1 -
                                 ui::windowData.mapOffsetX) /
                                int(blockWidth + ui::zoomY(2));
                            Move mv{1, false, game::playerFocus[1],
                                     Coord{lin, col}};
                            if (!game::checkMove(mv)) {
                                replay::Movement mov(mv);
                                replay::replayRecorder.newMove(mov);
                                game::pendingMoves.push_back(mv);
                                game::playerFocus[1] = mv.to;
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
                    game::gameStartTime += pauseEndTime - pauseBeginTime;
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
                    Coord to = Coord{game::playerFocus[1].x + dx[1],
                                       game::playerFocus[1].y + dy[1]};
                    Move mv =
                        Move{1, !shiftPressed, game::playerFocus[1], to};
                    if (!game::checkMove(mv)) {
                        movement.push_back(mv);
                        game::playerFocus[1] = to;
                    }
                } break;
                case int('a'):
                case key_left: { /*[LEFT]*/
                    Coord to = Coord{game::playerFocus[1].x + dx[2],
                                       game::playerFocus[1].y + dy[2]};
                    Move mv =
                        Move{1, !shiftPressed, game::playerFocus[1], to};
                    if (!game::checkMove(mv)) {
                        movement.push_back(mv);
                        game::playerFocus[1] = to;
                    }
                } break;
                case int('s'):
                case key_down: { /*[DOWN]*/
                    Coord to = Coord{game::playerFocus[1].x + dx[3],
                                       game::playerFocus[1].y + dy[3]};
                    Move mv =
                        Move{1, !shiftPressed, game::playerFocus[1], to};
                    if (!game::checkMove(mv)) {
                        movement.push_back(mv);
                        game::playerFocus[1] = to;
                    }
                } break;
                case int('d'):
                case key_right: { /*[RIGHT]*/
                    Coord to = Coord{game::playerFocus[1].x + dx[4],
                                       game::playerFocus[1].y + dy[4]};
                    Move mv =
                        Move{1, !shiftPressed, game::playerFocus[1], to};
                    if (!game::checkMove(mv)) {
                        movement.push_back(mv);
                        game::playerFocus[1] = to;
                    }
                } break;

                case int('g'): {
                    movement.push_back(
                        {1, false, game::playerFocus[1], game::generalPositions[1]});
                    game::playerFocus[1] = game::playerPositions[1] =
                        game::generalPositions[1];
                    movement.clear();
                } break;
                case int('e'): {
                    if (!movement.empty()) {
                        Move mv = movement.back();
                        movement.pop_back();
                        game::playerFocus[1] = mv.from;
                    }
                } break;
                case int('q'): {
                    movement.clear();
                    game::playerFocus[1] = game::playerPositions[1];
                } break;
                case 27: { /*[ESC]*/
                    ui::notice::alert(L"EXIT",
                                    L"YOU HAVE QUITTED THE GAME.");
                    closegraph();
                    return 0;
                }
                case int('\b'): {
                    if (!game::isAlive[1]) break;
                    std::chrono::nanoseconds bg =
                        std::chrono::steady_clock::now().time_since_epoch();
                    const bool confirmSur = ui::notice::confirm(
                        L"CONFIRM SURRENDER", L"ARE YOU SURE TO SURRENDER?");
                    std::chrono::nanoseconds aliveMask =
                        std::chrono::steady_clock::now().time_since_epoch();
                    game::gameStartTime += aliveMask - bg;
                    if (!confirmSur) break;
                    game::isAlive[1] = 0;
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
            game::updateMap();
            replay::replayRecorder.newTurn();
            Move mv;
            while (!movement.empty() && game::checkMove(movement.front()))
                movement.pop_front();
            if (!movement.empty()) {
                mv = movement.front();
                replay::Movement mov(mv);
                replay::replayRecorder.newMove(mov);
                game::pendingMoves.push_back(mv);
                movement.pop_front();
            }
            game::queueBotMoves(true);
            game::resolveMoves();
            game::statistics();
            game::applyElimination();
        }
        if (game::cheatCode != 1048575) {
            int alldead = 0;
            for (int i = 1; i <= game::playerCount && !alldead; ++i) {
                if (game::cheatCode & (1 << i))
                    if (game::isAlive[i]) alldead = 1;
            }
            if (!alldead) {
                game::cheatCode = 1048575;
                ui::notice::toast(
                    L"TIP",
                    L"ALL THE PLAYERS YOU SELECTED TO BE SEEN ARE "
                    L"DEAD.\nTHE OVERALL CHEAT MODE WILL BE SWITCHED ON.",
                    2);
            }
        }
        if (!gameEnd) {
            int aliveMask = 0;
            for (int i = 1; i <= game::playerCount; ++i)
                aliveMask |= (game::isAlive[i] << i);
            if (__builtin_popcount(aliveMask) == 1) {
                std::chrono::nanoseconds bg =
                    std::chrono::steady_clock::now().time_since_epoch();
                ui::notice::alert(
                    L"GAME OVER",
                    L"PLAYER " + playerInfo[std::__lg(aliveMask)].name + L" WON!\n" +
                        L"THE GAME WILL CONTINUE.\n" +
                        L"YOU CAN PRESS [ESC] TO EXIT.");
                std::chrono::nanoseconds eed =
                    std::chrono::steady_clock::now().time_since_epoch();
                game::gameStartTime += eed - bg;
                gameEnd = 1;
                game::cheatCode = 1048575;
            }
        }
        if (1) {
            toNextTurn = true;
            std::chrono::nanoseconds timePassed =
                std::chrono::steady_clock::now().time_since_epoch() -
                game::gameStartTime;
            int needFlushToTurn = ceill(timePassed.count() / 1'000'000'000.0L *
                                        game::gameSpeed);
            int lackTurn = needFlushToTurn - game::curTurn;
            if (lackTurn <= 0 || gamePaused) {
                cleardevice();
                printMap(game::cheatCode, game::playerFocus[1]);
            }
            game::ranklist(lackTurn <= 0 || gamePaused);
            if (lackTurn <= 0 || gamePaused) {
                speedUpBut.display();
                speedDownBut.display();
                if (app::config.enableAnalysisInGame) game::printAnalysis();
                ui::view::drawHudBar(
                    {(game::curTurn + 1) >> 1,
                     (game::curTurn & 1 ? '\0' : '.'), true, true,
                     game::curTurn * 1.0L /
                         (timePassed.count() / 1'000'000'000.0L) / 2.0L,
                     game::curTurn * 1.0L /
                         (timePassed.count() / 1'000'000'000.0L)});
                timePassed =
                    std::chrono::steady_clock::now().time_since_epoch() -
                    game::gameStartTime;
                needFlushToTurn = ceil(timePassed.count() / 1'000'000'000.0L *
                                       game::gameSpeed);
                lackTurn = game::curTurn - needFlushToTurn;
                if (lackTurn <= 0 || gamePaused) toNextTurn = false;
            }
        }
        ui::notice::paint();
        // EGE 25.11 no longer refreshes the window from mousemsg()/kbmsg().
        // The main game loop has no delay_fps call, so explicitly flush the
        // completed frame here (delay_ms(0) is non-delaying but does refresh).
        delay_ms(0);
    }
    return 0;
}
}  // namespace game::local

#endif  // LGGAME_HPP_

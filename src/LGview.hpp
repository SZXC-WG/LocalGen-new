/* This is LGview.hpp file of LocalGen.                                   */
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

#ifndef LGVIEW_HPP_
#define LGVIEW_HPP_

#include "LGbot.hpp"
#include "LGdef.hpp"

/**
 * @brief EGE rendering of the in-game overlays.
 */
namespace LGview {

/**
 * @brief One row of the ranking table.
 */
struct RankRow {
    int id;
    long long army;
    int plain, city, tot, inc;
    long long armyInHand;
};

/**
 * @brief Fill rows[1..LGgame::playerCnt] from the latest turn statistics.
 *
 * Pure data: no EGE calls. Requires gameStats[i] to be non-empty for every
 * player, i.e. statistics() must have run for the current turn.
 */
inline void computeRanking(RankRow* rows) {
    for (int i = 1; i <= LGgame::playerCnt; ++i) {
        rows[i].id = i;
        rows[i].army = LGgame::gameStats[i].back().army;
        rows[i].armyInHand = LGgame::gameStats[i].back().gaih();
        rows[i].plain = LGgame::gameStats[i].back().plain;
        rows[i].city = LGgame::gameStats[i].back().city;
        rows[i].inc = LGgame::gameStats[i].back().plain /
                          LGset::plainRate[LGset::gameMode] +
                      LGgame::gameStats[i].back().city -
                      LGgame::gameStats[i].back().swamp;
        rows[i].tot = LGgame::gameStats[i].back().gtot();
    }
}

/**
 * @brief Draw the ranking table. Requires an open EGE window.
 *
 * @param rklst    rows[1..LGgame::playerCnt], already sorted by army
 * @param printBot whether to show the BOT NAME column
 * @param printAIH whether to show the AIH (army in hand) column
 */
inline void drawRanking(const RankRow* rklst, bool printBot, bool printAIH) {
    static int nlen = -10, alen = -10, plen = -10, clen = -10, tlen = -10,
               inclen = -10, aihlen = -10, botlen = -10;
    nlen = textwidth(L"PLAYER");
    if (!LGset::modifier::SilentWar) alen = textwidth(L"ARMY");
    if (!LGset::modifier::SilentWar) plen = textwidth(L"PLAIN");
    if (!LGset::modifier::SilentWar) clen = textwidth(L"CITY");
    if (!LGset::modifier::SilentWar) tlen = textwidth(L"TOT");
    if (!LGset::modifier::SilentWar) inclen = textwidth(L"INC");
    if (!LGset::modifier::SilentWar && printAIH) aihlen = textwidth(L"AIH");
    if (printBot) botlen = textwidth(L"BOT NAME");
    for (int i = 1; i <= LGgame::playerCnt; ++i) {
        nlen = max(nlen, textwidth(playerInfo[rklst[i].id].name.c_str()));
        if (!LGset::modifier::SilentWar)
            alen = max(alen, textwidth(to_string(rklst[i].army).c_str()));
        if (!LGset::modifier::SilentWar)
            plen = max(plen, textwidth(to_string(rklst[i].plain).c_str()));
        if (!LGset::modifier::SilentWar)
            clen = max(clen, textwidth(to_string(rklst[i].city).c_str()));
        if (!LGset::modifier::SilentWar)
            tlen = max(tlen, textwidth(to_string(rklst[i].tot).c_str()));
        if (!LGset::modifier::SilentWar)
            inclen = max(inclen, textwidth(to_string(rklst[i].inc).c_str()));
        if (!LGset::modifier::SilentWar && printAIH)
            aihlen =
                max(aihlen, textwidth(to_string(rklst[i].armyInHand).c_str()));
        if (printBot)
            botlen = max(
                botlen,
                textwidth(
                    botName[LGgame::robotId[rklst[i].id] / 100 + 1].c_str()));
    }
    int ed = 1600 * LGGraphics::windowData.zoomX;
    int s8 = ed - botlen - 10;
    int s7 = s8 - aihlen - 10;
    int s6 = s7 - inclen - 10;
    int s5 = s6 - tlen - 10;
    int s4 = s5 - clen - 10;
    int s3 = s4 - plen - 10;
    int s2 = s3 - alen - 10;
    int s1 = s2 - nlen - 10;
    int prhei = 20 * LGGraphics::windowData.zoomY;
    setcolor(WHITE);
    settextjustify(CENTER_TEXT, TOP_TEXT);
    setfillcolor(LGGraphics::bgColor);
    setlinewidth(1);
    bar(s1, prhei * 1, ed, prhei * 2);
    rectangle(s1, prhei, s2, prhei + prhei);
    rectangle(s2, prhei, s3, prhei + prhei);
    rectangle(s3, prhei, s4, prhei + prhei);
    rectangle(s4, prhei, s5, prhei + prhei);
    rectangle(s5, prhei, s6, prhei + prhei);
    rectangle(s6, prhei, s7, prhei + prhei);
    rectangle(s7, prhei, s8, prhei + prhei);
    rectangle(s8, prhei, ed, prhei + prhei);
    xyprintf((s1 + s2) / 2, prhei, L"PLAYER");
    if (!LGset::modifier::SilentWar) xyprintf((s2 + s3) / 2, prhei, L"ARMY");
    if (!LGset::modifier::SilentWar) xyprintf((s3 + s4) / 2, prhei, L"PLAIN");
    if (!LGset::modifier::SilentWar) xyprintf((s4 + s5) / 2, prhei, L"CITY");
    if (!LGset::modifier::SilentWar) xyprintf((s5 + s6) / 2, prhei, L"TOT");
    if (!LGset::modifier::SilentWar) xyprintf((s6 + s7) / 2, prhei, L"INC");
    if (!LGset::modifier::SilentWar && printAIH)
        xyprintf((s7 + s8) / 2, prhei, L"AIH");
    if (printBot) xyprintf((s8 + ed) / 2, prhei, L"BOT NAME");
    for (int i = 1; i <= LGgame::playerCnt; i++) {
        setfillcolor(playerInfo[rklst[i].id].color);
        if (!LGgame::isAlive[rklst[i].id]) setfillcolor(0xff808080);
        bar(s1, prhei * (i + 1), ed, prhei * (i + 2));
        rectangle(s1, prhei * (i + 1), s2, prhei * (i + 2));
        if (!LGset::modifier::SilentWar)
            rectangle(s2, prhei * (i + 1), s3, prhei * (i + 2));
        if (!LGset::modifier::SilentWar)
            rectangle(s3, prhei * (i + 1), s4, prhei * (i + 2));
        if (!LGset::modifier::SilentWar)
            rectangle(s4, prhei * (i + 1), s5, prhei * (i + 2));
        if (!LGset::modifier::SilentWar)
            rectangle(s5, prhei * (i + 1), s6, prhei * (i + 2));
        if (!LGset::modifier::SilentWar)
            rectangle(s6, prhei * (i + 1), s7, prhei * (i + 2));
        if (!LGset::modifier::SilentWar && printAIH)
            rectangle(s7, prhei * (i + 1), s8, prhei * (i + 2));
        if (printBot) rectangle(s8, prhei * (i + 1), ed, prhei * (i + 2));
        xyprintf((s1 + s2) / 2, prhei * (i + 1),
                 playerInfo[rklst[i].id].name.c_str());
        if (!LGset::modifier::SilentWar)
            xyprintf((s2 + s3) / 2, prhei * (i + 1),
                     to_string(rklst[i].army).c_str());
        if (!LGset::modifier::SilentWar)
            xyprintf((s3 + s4) / 2, prhei * (i + 1),
                     to_string(rklst[i].plain).c_str());
        if (!LGset::modifier::SilentWar)
            xyprintf((s4 + s5) / 2, prhei * (i + 1),
                     to_string(rklst[i].city).c_str());
        if (!LGset::modifier::SilentWar)
            xyprintf((s5 + s6) / 2, prhei * (i + 1),
                     to_string(rklst[i].tot).c_str());
        if (!LGset::modifier::SilentWar)
            xyprintf((s6 + s7) / 2, prhei * (i + 1),
                     to_string(rklst[i].inc).c_str());
        if (!LGset::modifier::SilentWar && printAIH)
            xyprintf((s7 + s8) / 2, prhei * (i + 1),
                     to_string(rklst[i].armyInHand).c_str());
        if (printBot)
            xyprintf((s8 + ed) / 2, prhei * (i + 1),
                     botName[LGgame::robotId[rklst[i].id] / 100 + 1].c_str());
    }
}

/**
 * @brief Compute, sort and draw the ranking table.
 *
 * @param print when false nothing is drawn.
 */
inline void ranklist(bool print) {
    const bool printBot =
        !(LGgame::inReplay | LGgame::inServer | LGgame::inClient);
    const bool printAIH = !(LGgame::inReplay);
    setfont(20 * LGGraphics::windowData.zoomY, 0, LGset::mainFontName.c_str());
    setfillcolor(LGGraphics::bgColor);
    if (!print) return;

    RankRow rklst[64];
    computeRanking(rklst);
    std::sort(rklst + 1, rklst + LGgame::playerCnt + 1,
              [](const RankRow& a, const RankRow& b) { return a.army > b.army; });
    drawRanking(rklst, printBot, printAIH);
}


/**
 * @brief Parameters of the status bar.
 */
struct HudBar {
    int turn;                ///< turn number in the turn box
    char turnSuffix;         ///< printed after the turn, '.' or '\0'
    bool wide;               ///< wide strings instead of narrow ones
    bool showSpeed;          ///< draw the real-speed box
    long double speedShown;  ///< printed in the real-speed box
    long double speedWidth;  ///< value the real-speed box is sized for
};

/**
 * @brief Draw the FPS / turn / real-speed status bar.
 */
inline void drawHudBar(const HudBar& hud) {
    static int fpslen, turnlen, rspeedlen;
    const int right = 1600 * LGGraphics::windowData.zoomX;
    const int h = 20 * LGGraphics::windowData.zoomY;
    const int sp = hud.showSpeed ? rspeedlen + 10 : 0;

    setfillcolor(LGGraphics::bgColor);
    bar(right - sp - fpslen - 10 - turnlen - 10, 0, right, h);
    setfont(h, 0, LGset::mainFontName.c_str());

    if (hud.wide) {
        fpslen = textwidth((L"FPS: " + to_wstring(getfps())).c_str());
        turnlen = textwidth((L"Turn " + to_wstring(hud.turn) + L".").c_str());
        if (hud.showSpeed)
            rspeedlen =
                textwidth((L"Real Speed: " + to_wstring(hud.speedWidth)).c_str());
    } else {
        fpslen = textwidth(("FPS: " + to_string(getfps())).c_str());
        turnlen = textwidth(("Turn " + to_string(hud.turn) + ".").c_str());
        if (hud.showSpeed)
            rspeedlen =
                textwidth(("Real Speed: " + to_string(hud.speedWidth)).c_str());
    }

    if (hud.showSpeed) {
        setfillcolor(GREEN);
        bar(right - sp, 0, right, h);
        rectangle(right - sp, 0, right, h);
    }
    setfillcolor(RED);
    bar(right - sp - fpslen - 10, 0, right - sp, h);
    rectangle(right - sp - fpslen - 10, 0, right - sp, h);
    setfillcolor(BLUE);
    bar(right - sp - fpslen - 10 - turnlen - 10, 0, right - sp - fpslen - 10, h);
    rectangle(right - sp - fpslen - 10 - turnlen - 10, 0,
              right - sp - fpslen - 10, h);

    settextjustify(CENTER_TEXT, TOP_TEXT);
    if (hud.wide) {
        if (hud.showSpeed)
            xyprintf(right - rspeedlen / 2 - 5, 0, L"Real Speed: %Lf",
                     hud.speedShown);
        xyprintf(right - sp - fpslen / 2 - 5, 0, L"FPS: %f", getfps());
        xyprintf(right - sp - fpslen - 10 - turnlen / 2 - 5, 0, L"Turn %d%c",
                 hud.turn, hud.turnSuffix);
    } else {
        if (hud.showSpeed)
            xyprintf(right - rspeedlen / 2 - 5, 0, "Real Speed: %Lf",
                     hud.speedShown);
        xyprintf(right - sp - fpslen / 2 - 5, 0, "FPS: %f", getfps());
        xyprintf(right - sp - fpslen - 10 - turnlen / 2 - 5, 0, "Turn %d%c",
                 hud.turn, hud.turnSuffix);
    }
}

/**
 * @brief Draw the three analysis graphs (land / army / city).
 *
 * Incremental: each call draws only the segment added since the previous
 * call, using function-local state that is never reset.
 */
inline void printAnalysis() {
#define _log(b, x) \
    (((x) != -1) ? (((x) == 0) ? (0) : (log(x) / log(b) + 1)) : -1)
    static constexpr double lB = 1.00001;
    static int XTurn = 1, XTurnINC = 1;
    static int YMaxLand = 50;
    static int YMaxArmy = 1;
    static int YMaxCity = 1;
    static double landX[64], landY[64], armyX[64], armyY[64], cityX[64],
        cityY[64];
    static PIMAGE landI = newimage(600 * LGGraphics::windowData.zoomX,
                                   200 * LGGraphics::windowData.zoomY),
                  armyI = newimage(600 * LGGraphics::windowData.zoomX,
                                   200 * LGGraphics::windowData.zoomY),
                  cityI = newimage(600 * LGGraphics::windowData.zoomX,
                                   200 * LGGraphics::windowData.zoomY);
    setbkcolor(LGGraphics::bgColor, landI);
    setbkcolor(LGGraphics::bgColor, armyI);
    setbkcolor(LGGraphics::bgColor, cityI);
    setbkcolor_f(LGGraphics::bgColor, landI);
    setbkcolor_f(LGGraphics::bgColor, armyI);
    setbkcolor_f(LGGraphics::bgColor, cityI);
    const int graphRDX = 600 * LGGraphics::windowData.zoomX,
              graphRDY = 200 * LGGraphics::windowData.zoomY;
    static const auto ulLand = [&]() -> long long {
        long long upperLimit = 0;
        for (int i = LGgame::playerCnt; i >= 1; --i)
            for (const auto& x : LGgame::gameStats[i])
                upperLimit = max(upperLimit, (long long)x.gtot());
        return upperLimit;
    };
    static const auto ulArmy = [&]() -> long long {
        long long upperLimit = 0;
        for (int i = LGgame::playerCnt; i >= 1; --i)
            for (const auto& x : LGgame::gameStats[i]) upperLimit = max(upperLimit, x.army);
        return upperLimit;
    };
    static const auto ulCity = [&]() -> long long {
        long long upperLimit = 0;
        for (int i = LGgame::playerCnt; i >= 1; --i)
            for (const auto& x : LGgame::gameStats[i])
                upperLimit = max(
                    upperLimit,
                    (long long)(x.city +
                                x.plain / LGset::plainRate[LGset::gameMode]));
        return upperLimit;
    };
    static const auto redrawLand = [&]() -> void {
        cleardevice(landI);
        setlinewidth(2, landI);
        setcolor(0xffffffff, landI);
        rectangle(0, 0, graphRDX, graphRDY, landI);
        setlinewidth(1, landI);
        for (int i = LGgame::playerCnt; i >= 1; --i) {
            setcolor(playerInfo[i].color, landI);
            double cx = 0, cy = 0;
            for (int j = 0; j <= LGgame::curTurn; ++j) {
                int ct = j;
                long long a;
                a = LGgame::gameStats[i][j].gtot();
                double nx =
                    _log(lB, ct) * (graphRDX - 0) * 1.0 / _log(lB, XTurn);
                double ny =
                    _log(lB, a) * (graphRDY - 0) * 1.0 / _log(lB, YMaxLand);
                if (nx - cx <= 1 && !(ny == 0 && cy != 0)) continue;
                line(0 + cx, graphRDY - cy, 0 + nx, graphRDY - ny, landI);
                cx = nx, cy = ny;
            }
            landX[i] = cx, landY[i] = cy;
        }
    };
    static const auto redrawArmy = [&]() -> void {
        cleardevice(armyI);
        setlinewidth(2, armyI);
        setcolor(0xffffffff, armyI);
        rectangle(0, 0, graphRDX, graphRDY, armyI);
        setlinewidth(1, armyI);
        for (int i = LGgame::playerCnt; i >= 1; --i) {
            setcolor(playerInfo[i].color, armyI);
            double cx = 0, cy = 0;
            for (int j = 0; j <= LGgame::curTurn; ++j) {
                int ct = j;
                long long a;
                a = LGgame::gameStats[i][j].army;
                double nx =
                    _log(lB, ct) * (graphRDX - 0) * 1.0 / _log(lB, XTurn);
                double ny =
                    _log(lB, a) * (graphRDY - 0) * 1.0 / _log(lB, YMaxArmy);
                if (nx - cx <= 1 && !(ny == 0 && cy != 0)) continue;
                line(0 + cx, graphRDY - cy, 0 + nx, graphRDY - ny, armyI);
                cx = nx, cy = ny;
            }
            armyX[i] = cx, armyY[i] = cy;
        }
    };
    static auto redrawCity = [&]() -> void {
        cleardevice(cityI);
        setlinewidth(2, cityI);
        setcolor(0xffffffff, cityI);
        rectangle(0, 0, graphRDX, graphRDY, cityI);
        setlinewidth(1, cityI);
        for (int i = LGgame::playerCnt; i >= 1; --i) {
            setcolor(playerInfo[i].color, cityI);
            double cx = 0, cy = 0;
            for (int j = 0; j <= LGgame::curTurn; ++j) {
                int ct = j;
                long long a;
                a = LGgame::gameStats[i][j].city +
                    LGgame::gameStats[i][j].plain / LGset::plainRate[LGset::gameMode];
                double nx =
                    _log(lB, ct) * (graphRDX - 0) * 1.0 / _log(lB, XTurn);
                double ny =
                    _log(lB, a) * (graphRDY - 0) * 1.0 / _log(lB, YMaxCity);
                if (nx - cx <= 1 && !(ny == 0 && cy != 0)) continue;
                line(0 + cx, graphRDY - cy, 0 + nx, graphRDY - ny, cityI);
                cx = nx, cy = ny;
            }
            cityX[i] = cx, cityY[i] = cy;
        }
    };
    bool flagLand, flagArmy, flagcity;
    flagLand = flagArmy = flagcity = false;
    while (XTurn < LGgame::curTurn) {
        XTurn += XTurnINC;
        if (XTurn >= XTurnINC * 10) XTurnINC *= 10;
        flagLand = flagArmy = flagcity = true;
    }
    while (YMaxLand < ulLand()) {
        YMaxLand += 50;
        flagLand = true;
    }
    while (YMaxArmy < ulArmy()) {
        YMaxArmy *= 2;
        flagArmy = true;
    }
    while (YMaxCity < ulCity()) {
        YMaxCity += 50;
        flagcity = true;
    }
    if (flagLand)
        redrawLand();
    else {
        for (int i = LGgame::playerCnt; i >= 1; --i) {
            setcolor(playerInfo[i].color, landI);
            double cx = 0, cy = 0;
            int ct = LGgame::curTurn;
            long long a;
            a = LGgame::gameStats[i].back().gtot();
            cx = _log(lB, ct) * (graphRDX - 0) * 1.0 / _log(lB, XTurn);
            cy = _log(lB, a) * (graphRDY - 0) * 1.0 / _log(lB, YMaxLand);
            if (cx - landX[i] <= 1 && !(cy == 0 && landY[i] != 0)) continue;
            line(0 + landX[i], graphRDY - landY[i], 0 + cx, graphRDY - cy,
                 landI);
            landX[i] = cx, landY[i] = cy;
        }
    }
    if (flagArmy)
        redrawArmy();
    else {
        for (int i = LGgame::playerCnt; i >= 1; --i) {
            setcolor(playerInfo[i].color, armyI);
            double cx = 0, cy = 0;
            int ct = LGgame::curTurn;
            long long a;
            a = LGgame::gameStats[i].back().army;
            cx = _log(lB, ct) * (graphRDX - 0) * 1.0 / _log(lB, XTurn);
            cy = _log(lB, a) * (graphRDY - 0) * 1.0 / _log(lB, YMaxArmy);
            if (cx - armyX[i] <= 1 && !(cy == 0 && armyY[i] != 0)) continue;
            line(0 + armyX[i], graphRDY - armyY[i], 0 + cx, graphRDY - cy,
                 armyI);
            armyX[i] = cx, armyY[i] = cy;
        }
    }
    if (flagcity)
        redrawCity();
    else {
        for (int i = LGgame::playerCnt; i >= 1; --i) {
            setcolor(playerInfo[i].color, cityI);
            double cx = 0, cy = 0;
            int ct = LGgame::curTurn;
            long long a;
            a = LGgame::gameStats[i].back().city +
                LGgame::gameStats[i].back().plain / LGset::plainRate[LGset::gameMode];
            cx = _log(lB, ct) * (graphRDX - 0) * 1.0 / _log(lB, XTurn);
            cy = _log(lB, a) * (graphRDY - 0) * 1.0 / _log(lB, YMaxCity);
            if (cx - cityX[i] <= 1 && !(cy == 0 && cityY[i] != 0)) continue;
            line(0 + cityX[i], graphRDY - cityY[i], 0 + cx, graphRDY - cy,
                 cityI);
            cityX[i] = cx, cityY[i] = cy;
        }
    }
    putimage(1000 * LGGraphics::windowData.zoomX,
             300 * LGGraphics::windowData.zoomY, landI);
    putimage(1000 * LGGraphics::windowData.zoomX,
             500 * LGGraphics::windowData.zoomY, armyI);
    putimage(1000 * LGGraphics::windowData.zoomX,
             700 * LGGraphics::windowData.zoomY, cityI);
#undef _log
}

}  // namespace LGview

#endif  // LGVIEW_HPP_

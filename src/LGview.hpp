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

#include <iomanip>
#include <sstream>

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
    const double zx = LGGraphics::windowData.zoomX;
    const double zy = LGGraphics::windowData.zoomY;
    const int fontH = max(10, int(20 * zy));
    const int rowH = max(1, int(23 * zy));
    const int hpad = max(4, int(10 * zx));
    const int gap = max(2, int(8 * zx));
    const bool stats = !LGset::modifier::SilentWar;

    setfont(fontH, 0, LGset::mainFontName.c_str());
    int nlen = textwidth(L"PLAYER");
    int alen = 0, plen = 0, clen = 0, tlen = 0, inclen = 0, aihlen = 0,
        botlen = 0;
    for (int i = 1; i <= LGgame::playerCnt; ++i) {
        nlen = max(nlen, textwidth(playerInfo[rklst[i].id].name.c_str()));
        if (stats) {
            alen = max(alen, textwidth(to_string(rklst[i].army).c_str()));
            plen = max(plen, textwidth(to_string(rklst[i].plain).c_str()));
            clen = max(clen, textwidth(to_string(rklst[i].city).c_str()));
            tlen = max(tlen, textwidth(to_string(rklst[i].tot).c_str()));
            inclen = max(inclen, textwidth(to_string(rklst[i].inc).c_str()));
            if (printAIH)
                aihlen = max(
                    aihlen,
                    textwidth(to_string(rklst[i].armyInHand).c_str()));
        }
        if (printBot)
            botlen = max(
                botlen,
                textwidth(
                    botName[LGgame::robotId[rklst[i].id] / 100 + 1].c_str()));
    }
    if (stats) {
        alen = max(alen, textwidth(L"ARMY"));
        plen = max(plen, textwidth(L"PLAIN"));
        clen = max(clen, textwidth(L"CITY"));
        tlen = max(tlen, textwidth(L"TOT"));
        inclen = max(inclen, textwidth(L"INC"));
        if (printAIH) aihlen = max(aihlen, textwidth(L"AIH"));
    }
    if (printBot) botlen = max(botlen, textwidth(L"BOT NAME"));

    enum Kind { NAME, ARMY, PLAIN, CITY, TOT, INC, AIH, BOT };
    int kinds[8], wds[8], nc = 0;
    auto addCol = [&](int kind, int textW) {
        kinds[nc] = kind;
        wds[nc] = textW + hpad;
        ++nc;
    };
    addCol(NAME, nlen);
    if (stats) {
        addCol(ARMY, alen);
        addCol(PLAIN, plen);
        addCol(CITY, clen);
        addCol(TOT, tlen);
        addCol(INC, inclen);
        if (printAIH) addCol(AIH, aihlen);
    }
    if (printBot) addCol(BOT, botlen);

    int totalW = 2 * hpad;
    for (int j = 0; j < nc; ++j) totalW += wds[j] + (j ? gap : 0);
    const int right = int(1600 * zx) - int(8 * zx);
    const int left = right - totalW;
    const int top = int(24 * zy);
    const int totalH = rowH * (LGgame::playerCnt + 1);
    const int radius = max(2, int(10 * min(zx, zy)));

    int cx[8], run = left + hpad;
    for (int j = 0; j < nc; ++j) {
        cx[j] = run + wds[j] / 2;
        run += wds[j] + gap;
    }

    draw::fillRoundRect(left, top, totalW, totalH, radius, theme::panel);
    draw::fillRoundRect(left, top, totalW, rowH, radius, theme::panelHi);
    ege::setfillcolor(theme::panelHi);
    ege::bar(left, top + rowH - radius, left + totalW, top + rowH);

    const wchar_t* titles[8] = {L"PLAYER", L"ARMY",   L"PLAIN", L"CITY",
                                L"TOT",    L"INC",    L"AIH",   L"BOT NAME"};
    settextjustify(CENTER_TEXT, CENTER_TEXT);
    setcolor(theme::textMuted);
    for (int j = 0; j < nc; ++j)
        xyprintf(cx[j], top + rowH / 2, L"%ls", titles[kinds[j]]);

    for (int i = 1; i <= LGgame::playerCnt; ++i) {
        const int y = top + rowH * i;
        const int id = rklst[i].id;
        const bool alive = LGgame::isAlive[id];
        if (i % 2 == 0)
            draw::fillRoundRect(left + 1, y, totalW - 2, rowH - 1, 0,
                                theme::lighten(theme::panel, 16));
        const int barW = max(2, int(4 * zx));
        const int barH = max(2, rowH - 8);
        draw::accentBar(left + 4, y + (rowH - barH) / 2, barW, barH,
                        alive ? playerInfo[id].color : theme::border);

        setcolor(alive ? theme::text : theme::textMuted);
        for (int j = 0; j < nc; ++j) {
            const int my = y + rowH / 2;
            switch (kinds[j]) {
                case NAME:
                    xyprintf(cx[j], my, L"%ls", playerInfo[id].name.c_str());
                    break;
                case ARMY: {
                    const string s = to_string(rklst[i].army);
                    xyprintf(cx[j], my, "%s", s.c_str());
                    break;
                }
                case PLAIN: {
                    const string s = to_string(rklst[i].plain);
                    xyprintf(cx[j], my, "%s", s.c_str());
                    break;
                }
                case CITY: {
                    const string s = to_string(rklst[i].city);
                    xyprintf(cx[j], my, "%s", s.c_str());
                    break;
                }
                case TOT: {
                    const string s = to_string(rklst[i].tot);
                    xyprintf(cx[j], my, "%s", s.c_str());
                    break;
                }
                case INC: {
                    const string s = to_string(rklst[i].inc);
                    xyprintf(cx[j], my, "%s", s.c_str());
                    break;
                }
                case AIH: {
                    const string s = to_string(rklst[i].armyInHand);
                    xyprintf(cx[j], my, "%s", s.c_str());
                    break;
                }
                case BOT:
                    xyprintf(cx[j], my, "%s",
                             botName[LGgame::robotId[id] / 100 + 1].c_str());
                    break;
            }
        }
    }

    ege::setcolor(theme::border);
    ege::setlinewidth(1);
    ege::line(left, top + rowH, left + totalW, top + rowH);
    draw::strokeRoundRect(left, top, totalW, totalH, radius, theme::border, 1);
    settextjustify(LEFT_TEXT, TOP_TEXT);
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
    const double zx = LGGraphics::windowData.zoomX;
    const double zy = LGGraphics::windowData.zoomY;
    const int h = max(12, int(20 * zy));
    const int right = int(1600 * zx) - int(8 * zx);
    const int gap = max(4, int(10 * zx));
    const int pad = max(4, int(10 * zx));

    setfont(h, 0, LGset::mainFontName.c_str());
    wstring turnText = L"Turn " + to_wstring(hud.turn);
    if (hud.turnSuffix) turnText += hud.turnSuffix;
    wstring fpsText = L"FPS " + to_wstring(int(getfps() + 0.5f));
    wstring speedText;
    if (hud.showSpeed) {
        std::wostringstream os;
        os << std::fixed << std::setprecision(2) << L"Speed " << hud.speedShown;
        speedText = os.str();
    }

    const int wTurn = textwidth(turnText.c_str());
    const int wFps = textwidth(fpsText.c_str());
    const int wSpeed = hud.showSpeed ? textwidth(speedText.c_str()) : 0;
    const int totalW = pad + wTurn + gap + wFps +
                       (hud.showSpeed ? gap + wSpeed : 0) + pad;
    const int left = right - totalW;

    draw::fillRoundRect(left, 0, totalW, h, h / 2, theme::panelHi);
    draw::strokeRoundRect(left, 0, totalW, h, h / 2, theme::border, 1);

    int x = left + pad;
    const int cy = h / 2;
    settextjustify(LEFT_TEXT, CENTER_TEXT);
    setcolor(theme::text);
    xyprintf(x, cy, L"%ls", turnText.c_str());
    x += wTurn + gap;
    setcolor(theme::textMuted);
    xyprintf(x, cy, L"%ls", fpsText.c_str());
    x += wFps;
    if (hud.showSpeed) {
        x += gap;
        setcolor(theme::success);
        xyprintf(x, cy, L"%ls", speedText.c_str());
    }
    settextjustify(LEFT_TEXT, TOP_TEXT);
}
/**
 * @brief Draw the three analysis graphs: land, army and income.
 *
 * Land is gtot() (every owned tile).  Army is the total army count.  Income
 * is city + plain / plainRate[gameMode] -- the city-equivalent growth used
 * by the ranking "INC" column before swamp drain is subtracted.  It is not
 * a plain city count.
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
    ege::ege_enable_aa(true, landI);
    ege::ege_enable_aa(true, armyI);
    ege::ege_enable_aa(true, cityI);
    setbkcolor(theme::panel, landI);
    setbkcolor(theme::panel, armyI);
    setbkcolor(theme::panel, cityI);
    setbkcolor_f(theme::panel, landI);
    setbkcolor_f(theme::panel, armyI);
    setbkcolor_f(theme::panel, cityI);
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
        setcolor(theme::border, landI);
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
                ege::ege_line(0 + cx, graphRDY - cy, 0 + nx, graphRDY - ny, landI);
                cx = nx, cy = ny;
            }
            landX[i] = cx, landY[i] = cy;
        }
    };
    static const auto redrawArmy = [&]() -> void {
        cleardevice(armyI);
        setlinewidth(2, armyI);
        setcolor(theme::border, armyI);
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
                ege::ege_line(0 + cx, graphRDY - cy, 0 + nx, graphRDY - ny, armyI);
                cx = nx, cy = ny;
            }
            armyX[i] = cx, armyY[i] = cy;
        }
    };
    static auto redrawCity = [&]() -> void {
        cleardevice(cityI);
        setlinewidth(2, cityI);
        setcolor(theme::border, cityI);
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
                ege::ege_line(0 + cx, graphRDY - cy, 0 + nx, graphRDY - ny, cityI);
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
            ege::ege_line(0 + landX[i], graphRDY - landY[i], 0 + cx, graphRDY - cy,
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
            ege::ege_line(0 + armyX[i], graphRDY - armyY[i], 0 + cx, graphRDY - cy,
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
            ege::ege_line(0 + cityX[i], graphRDY - cityY[i], 0 + cx, graphRDY - cy,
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
    {
        const int gx = int(1000 * LGGraphics::windowData.zoomX);
        setbkcolor(theme::panel);
        setbkmode(TRANSPARENT);
        settextjustify(LEFT_TEXT, TOP_TEXT);
        setfont(-int(17 * LGGraphics::windowData.zoomY), 0,
                LGset::mainFontName.c_str());
        setcolor(theme::textMuted);
        xyprintf(gx + int(14 * LGGraphics::windowData.zoomX),
                 int(308 * LGGraphics::windowData.zoomY), L"LAND");
        xyprintf(gx + int(14 * LGGraphics::windowData.zoomX),
                 int(508 * LGGraphics::windowData.zoomY), L"ARMY");
        xyprintf(gx + int(14 * LGGraphics::windowData.zoomX),
                 int(708 * LGGraphics::windowData.zoomY),
                 L"INCOME  (city + plain / rate)");
        setbkcolor(LGGraphics::bgColor);
        setbkcolor_f(LGGraphics::bgColor);
    }
#undef _log
}

}  // namespace LGview

#endif  // LGVIEW_HPP_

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
#include <cmath>
#include <ranges>
#include <span>
#include <sstream>

/**
 * @brief EGE rendering of the in-game overlays.
 */
namespace ui::view {

/**
 * @brief One row of the ranking table.
 */
struct RankRow {
    index_t id;
    army_t army;
    int plain, city, landTotal, income;
    army_t armyInHand;
};

/**
 * @brief Fill rows[1..game::playerCount] from the latest turn statistics.
 *
 * Pure data: no EGE calls. Requires gameStatistics[i] to be non-empty for every
 * player, i.e. statistics() must have run for the current turn.
 */
inline void computeRanking(RankRow* rows) {
    const int plainRate =
        game::config.plainRate[static_cast<std::size_t>(game::config.mode)];
    for (int i = 1; i <= game::playerCount; ++i) {
        const auto& stat = game::gameStatistics[i].back();
        auto& row = rows[i];
        row.id = i;
        row.army = stat.army;
        row.armyInHand = stat.armyInHand();
        row.plain = stat.plain;
        row.city = stat.city;
        row.income = stat.plain / plainRate + stat.city - stat.swamp;
        row.landTotal = stat.totalLand();
    }
}

/**
 * @brief Draw the ranking table. Requires an open EGE window.
 *
 * @param rklst    rows[1..game::playerCount], already sorted by army
 * @param showBotNames whether to show the BOT NAME column
 * @param showArmyInHand whether to show the AIH (army in hand) column
 */
inline void drawRanking(const RankRow* rklst, bool showBotNames, bool showArmyInHand) {
    const double zx = ui::windowData.zoomX;
    const double zy = ui::windowData.zoomY;
    const int fontH = max(10, int(20 * zy));
    const int rowHeight = max(1, int(23 * zy));
    const int hpad = max(4, int(10 * zx));
    const int gap = max(2, int(8 * zx));
    const bool stats = !game::config.modifier.SilentWar;

    setfont(fontH, 0, app::config.mainFontName.c_str());
    int nlen = textwidth(L"PLAYER");
    int alen = 0, plen = 0, clen = 0, tlen = 0, inclen = 0, aihlen = 0,
        botlen = 0;
    for (int i = 1; i <= game::playerCount; ++i) {
        nlen = max(nlen, textwidth(playerInfo[rklst[i].id].name.c_str()));
        if (stats) {
            alen = max(alen, textwidth(to_string(rklst[i].army).c_str()));
            plen = max(plen, textwidth(to_string(rklst[i].plain).c_str()));
            clen = max(clen, textwidth(to_string(rklst[i].city).c_str()));
            tlen = max(tlen, textwidth(to_string(rklst[i].landTotal).c_str()));
            inclen = max(inclen, textwidth(to_string(rklst[i].income).c_str()));
            if (showArmyInHand)
                aihlen = max(
                    aihlen,
                    textwidth(to_string(rklst[i].armyInHand).c_str()));
        }
        if (showBotNames)
            botlen = max(
                botlen,
                textwidth(
                    botName[game::robotId[rklst[i].id] / 100 + 1].c_str()));
    }
    if (stats) {
        alen = max(alen, textwidth(L"ARMY"));
        plen = max(plen, textwidth(L"PLAIN"));
        clen = max(clen, textwidth(L"CITY"));
        tlen = max(tlen, textwidth(L"TOT"));
        inclen = max(inclen, textwidth(L"INC"));
        if (showArmyInHand) aihlen = max(aihlen, textwidth(L"AIH"));
    }
    if (showBotNames) botlen = max(botlen, textwidth(L"BOT NAME"));

    enum Kind { NAME, ARMY, PLAIN, CITY, TOT, INC, AIH, BOT };
    std::array<int, 8> columnKinds{}, columnWidths{};
    int columnCount = 0;
    auto addCol = [&](int kind, int textW) {
        columnKinds[columnCount] = kind;
        columnWidths[columnCount] = textW + hpad;
        ++columnCount;
    };
    addCol(NAME, nlen);
    if (stats) {
        addCol(ARMY, alen);
        addCol(PLAIN, plen);
        addCol(CITY, clen);
        addCol(TOT, tlen);
        addCol(INC, inclen);
        if (showArmyInHand) addCol(AIH, aihlen);
    }
    if (showBotNames) addCol(BOT, botlen);

    int totalW = 2 * hpad;
    for (int j = 0; j < columnCount; ++j) totalW += columnWidths[j] + (j ? gap : 0);
    const int right = int(1600 * zx) - int(8 * zx);
    const int left = right - totalW;
    const int top = int(24 * zy);
    const int totalH = rowHeight * (game::playerCount + 1);
    const int radius = max(2, int(10 * min(zx, zy)));

    std::array<int, 8> cx{};
    int run = left + hpad;
    for (int j = 0; j < columnCount; ++j) {
        cx[j] = run + columnWidths[j] / 2;
        run += columnWidths[j] + gap;
    }

    draw::fillRoundRect(left, top, totalW, totalH, radius, theme::panel);
    draw::fillRoundRect(left, top, totalW, rowHeight, radius, theme::panelHi);
    ege::setfillcolor(theme::panelHi);
    ege::bar(left, top + rowHeight - radius, left + totalW, top + rowHeight);

    const std::array<const wchar_t*, 8> titles = {
        L"PLAYER", L"ARMY", L"PLAIN", L"CITY",
        L"TOT",    L"INC",  L"AIH",   L"BOT NAME"};
    settextjustify(CENTER_TEXT, CENTER_TEXT);
    setcolor(theme::textMuted);
    for (int j = 0; j < columnCount; ++j)
        draw::formattedText(cx[j], top + rowHeight / 2, L"{}", titles[columnKinds[j]]);

    for (int i = 1; i <= game::playerCount; ++i) {
        const int y = top + rowHeight * i;
        const int id = rklst[i].id;
        const bool alive = game::isAlive[id];
        if (i % 2 == 0)
            draw::fillRoundRect(left + 1, y, totalW - 2, rowHeight - 1, 0,
                                theme::lighten(theme::panel, 16));
        const int barW = max(2, int(4 * zx));
        const int barH = max(2, rowHeight - 8);
        draw::accentBar(left + 4, y + (rowHeight - barH) / 2, barW, barH,
                        alive ? playerInfo[id].color : theme::border);

        setcolor(alive ? theme::text : theme::textMuted);
        for (int j = 0; j < columnCount; ++j) {
            const int centerY = y + rowHeight / 2;
            switch (columnKinds[j]) {
                case NAME:
                    draw::formattedText(cx[j], centerY, L"{}", playerInfo[id].name.c_str());
                    break;
                case ARMY: {
                    const string s = to_string(rklst[i].army);
                    draw::formattedText(cx[j], centerY, "{}", s.c_str());
                    break;
                }
                case PLAIN: {
                    const string s = to_string(rklst[i].plain);
                    draw::formattedText(cx[j], centerY, "{}", s.c_str());
                    break;
                }
                case CITY: {
                    const string s = to_string(rklst[i].city);
                    draw::formattedText(cx[j], centerY, "{}", s.c_str());
                    break;
                }
                case TOT: {
                    const string s = to_string(rklst[i].landTotal);
                    draw::formattedText(cx[j], centerY, "{}", s.c_str());
                    break;
                }
                case INC: {
                    const string s = to_string(rklst[i].income);
                    draw::formattedText(cx[j], centerY, "{}", s.c_str());
                    break;
                }
                case AIH: {
                    const string s = to_string(rklst[i].armyInHand);
                    draw::formattedText(cx[j], centerY, "{}", s.c_str());
                    break;
                }
                case BOT:
                    draw::formattedText(cx[j], centerY, "{}",
                             botName[game::robotId[id] / 100 + 1].c_str());
                    break;
            }
        }
    }

    ege::setcolor(theme::border);
    ege::setlinewidth(1);
    ege::line(left, top + rowHeight, left + totalW, top + rowHeight);
    draw::strokeRoundRect(left, top, totalW, totalH, radius, theme::border, 1);
    settextjustify(LEFT_TEXT, TOP_TEXT);
}

/**
 * @brief Compute, sort and draw the ranking table.
 *
 * @param print when false nothing is drawn.
 */
inline void ranklist(bool print) {
    const bool showBotNames =
        !(game::inReplay | game::inServer | game::inClient);
    const bool showArmyInHand = !(game::inReplay);
    setfont(20 * ui::windowData.zoomY, 0, app::config.mainFontName.c_str());
    setfillcolor(ui::bgColor);
    if (!print) return;

    RankRow rklst[64];
    computeRanking(rklst);
    std::ranges::sort(std::span<RankRow>(rklst + 1, game::playerCount),
                      [](const RankRow& a, const RankRow& b) {
                          return a.army > b.army;
                      });
    drawRanking(rklst, showBotNames, showArmyInHand);
}
/**
 * @brief Parameters of the status bar.
 */
struct HudBar {
    turn_t turn;             ///< turn number in the turn box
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
    const double zx = ui::windowData.zoomX;
    const double zy = ui::windowData.zoomY;
    const int h = max(12, int(20 * zy));
    const int right = int(1600 * zx) - int(8 * zx);
    const int gap = max(4, int(10 * zx));
    const int pad = max(4, int(10 * zx));

    setfont(h, 0, app::config.mainFontName.c_str());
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
    draw::formattedText(x, cy, L"{}", turnText.c_str());
    x += wTurn + gap;
    setcolor(theme::textMuted);
    draw::formattedText(x, cy, L"{}", fpsText.c_str());
    x += wFps;
    if (hud.showSpeed) {
        x += gap;
        setcolor(theme::success);
        draw::formattedText(x, cy, L"{}", speedText.c_str());
    }
    settextjustify(LEFT_TEXT, TOP_TEXT);
}
/**
 * @brief Draw the three analysis graphs: land, army and income.
 *
 * Land is totalLand() (every owned tile).  Army is the total army count.  Income
 * is city + plain / plainRate[mode] -- the city-equivalent growth used
 * by the ranking "INC" column before swamp drain is subtracted.  It is not
 * a plain city count.
 *
 * Incremental: each call draws only the segment added since the previous
 * call, using function-local state that is never reset.
 */
inline double logCoordinate(double base, double value) {
    if (value == -1) return -1;
    if (value == 0) return 0;
    return std::log(value) / std::log(base) + 1;
}

inline void printAnalysis() {
    static constexpr double lB = 1.00001;
    static int XTurn = 1, XTurnINC = 1;
    static int YMaxLand = 50;
    static int YMaxArmy = 1;
    static int YMaxCity = 1;
    static std::array<double, 64> landX{}, landY{}, armyX{}, armyY{}, cityX{},
        cityY{};
    static PIMAGE landI = newimage(600 * ui::windowData.zoomX,
                                   200 * ui::windowData.zoomY),
                  armyI = newimage(600 * ui::windowData.zoomX,
                                   200 * ui::windowData.zoomY),
                  cityI = newimage(600 * ui::windowData.zoomX,
                                   200 * ui::windowData.zoomY);
    ege::ege_enable_aa(true, landI);
    ege::ege_enable_aa(true, armyI);
    ege::ege_enable_aa(true, cityI);
    setbkcolor(theme::panel, landI);
    setbkcolor(theme::panel, armyI);
    setbkcolor(theme::panel, cityI);
    setbkcolor_f(theme::panel, landI);
    setbkcolor_f(theme::panel, armyI);
    setbkcolor_f(theme::panel, cityI);
    const int graphRDX = 600 * ui::windowData.zoomX,
              graphRDY = 200 * ui::windowData.zoomY;
    static int trackedPlayers = 0;
    static std::array<size_t, 64> processedStats{};
    static long long maxLand = 0, maxCity = 0;
    static army_t maxArmy = 0;
    bool resetTotals = trackedPlayers != game::playerCount;
    for (int i = 1; i <= game::playerCount; ++i)
        resetTotals |=
            game::gameStatistics[i].size() < processedStats[i];
    if (resetTotals) {
        trackedPlayers = game::playerCount;
        processedStats.fill(0);
        maxLand = maxCity = 0;
        maxArmy = 0;
    }
    const int plainRate =
        game::config.plainRate[static_cast<std::size_t>(game::config.mode)];
    for (int i = 1; i <= game::playerCount; ++i) {
        const auto& stats = game::gameStatistics[i];
        for (size_t j = processedStats[i]; j < stats.size(); ++j) {
            const auto& stat = stats[j];
            maxLand = max(maxLand, static_cast<long long>(stat.totalLand()));
            maxArmy = max(maxArmy, stat.army);
            maxCity = max(
                maxCity,
                static_cast<long long>(stat.city + stat.plain / plainRate));
        }
        processedStats[i] = stats.size();
    }
    static const auto redrawLand = [&]() -> void {
        cleardevice(landI);
        setlinewidth(2, landI);
        setcolor(theme::border, landI);
        rectangle(0, 0, graphRDX, graphRDY, landI);
        setlinewidth(1, landI);
        for (int i = game::playerCount; i >= 1; --i) {
            setcolor(playerInfo[i].color, landI);
            double cx = 0, cy = 0;
            for (int j = 0; j <= game::curTurn; ++j) {
                int ct = j;
                long long a;
                a = game::gameStatistics[i][j].totalLand();
                double nx =
                    logCoordinate(lB, ct) * (graphRDX - 0) * 1.0 / logCoordinate(lB, XTurn);
                double ny =
                    logCoordinate(lB, a) * (graphRDY - 0) * 1.0 / logCoordinate(lB, YMaxLand);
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
        for (int i = game::playerCount; i >= 1; --i) {
            setcolor(playerInfo[i].color, armyI);
            double cx = 0, cy = 0;
            for (int j = 0; j <= game::curTurn; ++j) {
                int ct = j;
                army_t a;
                a = game::gameStatistics[i][j].army;
                double nx =
                    logCoordinate(lB, ct) * (graphRDX - 0) * 1.0 / logCoordinate(lB, XTurn);
                double ny =
                    logCoordinate(lB, a) * (graphRDY - 0) * 1.0 / logCoordinate(lB, YMaxArmy);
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
        for (int i = game::playerCount; i >= 1; --i) {
            setcolor(playerInfo[i].color, cityI);
            double cx = 0, cy = 0;
            for (int j = 0; j <= game::curTurn; ++j) {
                int ct = j;
                long long a;
                a = game::gameStatistics[i][j].city +
                    game::gameStatistics[i][j].plain /
                        game::config.plainRate
                            [static_cast<std::size_t>(game::config.mode)];
                double nx =
                    logCoordinate(lB, ct) * (graphRDX - 0) * 1.0 / logCoordinate(lB, XTurn);
                double ny =
                    logCoordinate(lB, a) * (graphRDY - 0) * 1.0 / logCoordinate(lB, YMaxCity);
                if (nx - cx <= 1 && !(ny == 0 && cy != 0)) continue;
                ege::ege_line(0 + cx, graphRDY - cy, 0 + nx, graphRDY - ny, cityI);
                cx = nx, cy = ny;
            }
            cityX[i] = cx, cityY[i] = cy;
        }
    };
    bool flagLand, flagArmy, flagcity;
    flagLand = flagArmy = flagcity = false;
    while (XTurn < game::curTurn) {
        XTurn += XTurnINC;
        if (XTurn >= XTurnINC * 10) XTurnINC *= 10;
        flagLand = flagArmy = flagcity = true;
    }
    while (YMaxLand < maxLand) {
        YMaxLand += 50;
        flagLand = true;
    }
    while (YMaxArmy < maxArmy) {
        YMaxArmy *= 2;
        flagArmy = true;
    }
    while (YMaxCity < maxCity) {
        YMaxCity += 50;
        flagcity = true;
    }
    if (flagLand)
        redrawLand();
    else {
        for (int i = game::playerCount; i >= 1; --i) {
            setcolor(playerInfo[i].color, landI);
            double cx = 0, cy = 0;
            int ct = game::curTurn;
            long long a;
            a = game::gameStatistics[i].back().totalLand();
            cx = logCoordinate(lB, ct) * (graphRDX - 0) * 1.0 / logCoordinate(lB, XTurn);
            cy = logCoordinate(lB, a) * (graphRDY - 0) * 1.0 / logCoordinate(lB, YMaxLand);
            if (cx - landX[i] <= 1 && !(cy == 0 && landY[i] != 0)) continue;
            ege::ege_line(0 + landX[i], graphRDY - landY[i], 0 + cx, graphRDY - cy,
                 landI);
            landX[i] = cx, landY[i] = cy;
        }
    }
    if (flagArmy)
        redrawArmy();
    else {
        for (int i = game::playerCount; i >= 1; --i) {
            setcolor(playerInfo[i].color, armyI);
            double cx = 0, cy = 0;
            int ct = game::curTurn;
            army_t a;
            a = game::gameStatistics[i].back().army;
            cx = logCoordinate(lB, ct) * (graphRDX - 0) * 1.0 / logCoordinate(lB, XTurn);
            cy = logCoordinate(lB, a) * (graphRDY - 0) * 1.0 / logCoordinate(lB, YMaxArmy);
            if (cx - armyX[i] <= 1 && !(cy == 0 && armyY[i] != 0)) continue;
            ege::ege_line(0 + armyX[i], graphRDY - armyY[i], 0 + cx, graphRDY - cy,
                 armyI);
            armyX[i] = cx, armyY[i] = cy;
        }
    }
    if (flagcity)
        redrawCity();
    else {
        for (int i = game::playerCount; i >= 1; --i) {
            setcolor(playerInfo[i].color, cityI);
            double cx = 0, cy = 0;
            int ct = game::curTurn;
            long long a;
            a = game::gameStatistics[i].back().city +
                game::gameStatistics[i].back().plain /
                    game::config.plainRate
                        [static_cast<std::size_t>(game::config.mode)];
            cx = logCoordinate(lB, ct) * (graphRDX - 0) * 1.0 / logCoordinate(lB, XTurn);
            cy = logCoordinate(lB, a) * (graphRDY - 0) * 1.0 / logCoordinate(lB, YMaxCity);
            if (cx - cityX[i] <= 1 && !(cy == 0 && cityY[i] != 0)) continue;
            ege::ege_line(0 + cityX[i], graphRDY - cityY[i], 0 + cx, graphRDY - cy,
                 cityI);
            cityX[i] = cx, cityY[i] = cy;
        }
    }
    putimage(1000 * ui::windowData.zoomX,
             300 * ui::windowData.zoomY, landI);
    putimage(1000 * ui::windowData.zoomX,
             500 * ui::windowData.zoomY, armyI);
    putimage(1000 * ui::windowData.zoomX,
             700 * ui::windowData.zoomY, cityI);
    {
        const int gx = int(1000 * ui::windowData.zoomX);
        setbkcolor(theme::panel);
        setbkmode(TRANSPARENT);
        settextjustify(LEFT_TEXT, TOP_TEXT);
        setfont(-int(17 * ui::windowData.zoomY), 0,
                app::config.mainFontName.c_str());
        setcolor(theme::textMuted);
        draw::formattedText(gx + int(14 * ui::windowData.zoomX),
                 int(308 * ui::windowData.zoomY), L"LAND");
        draw::formattedText(gx + int(14 * ui::windowData.zoomX),
                 int(508 * ui::windowData.zoomY), L"ARMY");
        draw::formattedText(gx + int(14 * ui::windowData.zoomX),
                 int(708 * ui::windowData.zoomY),
                 L"INCOME  (city + plain / rate)");
        setbkcolor(ui::bgColor);
        setbkcolor_f(ui::bgColor);
    }
}

}  // namespace ui::view

#endif  // LGVIEW_HPP_

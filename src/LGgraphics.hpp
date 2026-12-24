/* This is LGgraphics.hpp file of LocalGen.                              */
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

#ifndef LGGRAPHICS_HPP_
#define LGGRAPHICS_HPP_

#include "LGdef.hpp"
#include "glib/GLIB_HEAD.hpp"

bool FullScreen(HWND hwnd, int fullscreenWidth, int fullscreenHeight,
                int colourBits, int refreshRate) {
    DEVMODE fullscreenSettings;
    bool isChangeSuccessful;
    RECT windowBoundary;

    EnumDisplaySettings(nullptr, 0, &fullscreenSettings);
    fullscreenSettings.dmPelsWidth = fullscreenWidth;
    fullscreenSettings.dmPelsHeight = fullscreenHeight;
    fullscreenSettings.dmBitsPerPel = colourBits;
    fullscreenSettings.dmDisplayFrequency = refreshRate;
    fullscreenSettings.dmFields =
        DM_PELSWIDTH | DM_PELSHEIGHT | DM_BITSPERPEL | DM_DISPLAYFREQUENCY;

    SetWindowLongPtr(hwnd, GWL_EXSTYLE, WS_EX_APPWINDOW);
    SetWindowLongPtr(hwnd, GWL_STYLE,
                     GetWindowLongPtr(hwnd, GWL_STYLE) ^ WS_CAPTION);
    SetWindowPos(hwnd, HWND_NOTOPMOST, 0, 0, fullscreenWidth, fullscreenHeight,
                 SWP_SHOWWINDOW);
    isChangeSuccessful =
        ChangeDisplaySettings(&fullscreenSettings, CDS_FULLSCREEN) ==
        DISP_CHANGE_SUCCESSFUL;

    return isChangeSuccessful;
}

inline void ege_circle(int x, int y, int r) {
    ege_ellipse(x - r, y - r, r << 1, r << 1);
}
inline void ege_fillcircle(int x, int y, int r) {
    ege_fillellipse(x - r, y - r, r << 1, r << 1);
}

namespace LGGraphics {
// The bundled logo PNG is 1440x1440; these are the fixed on-screen sizes.
constexpr int logoIconSize = 256;
constexpr double logoWelcomeScale = 1.8;

void setMapMetrics(int blockHeight, int blockWidth, int mapHeightValue,
                    int mapWidthValue) {
    windowData.heightPerBlock = blockHeight;
    windowData.widthPerBlock = blockWidth;
    windowData.mapHeight = mapHeightValue;
    windowData.mapWidth = mapWidthValue;
    return;
}
void initWindowSize() {
    initgraph(800, 600, INIT_RENDERMANUAL | INIT_UNICODE);
    ege_enable_aa(true, nullptr);
    setcaption(
        (L"LocalGen v" + version.wstr() + L" Window Size Selection").c_str());
    setbkcolor(bgColor);
    setbkcolor_f(bgColor);
    bool changeMade = true;
    cleardevice();
    setbkmode(TRANSPARENT);
    settextjustify(CENTER_TEXT, CENTER_TEXT);
    setfont(-80, 0, LGset::app::config.mainFontName.c_str(), 0, 0, FW_BOLD, 0, 0, 0);
    setcolor(mainColor);
    xyprintf(252, 82, L"Local");
    setcolor(WHITE);
    xyprintf(250, 80, L"Local");
    setcolor(mainColor);
    xyprintf(252, 152, L"generals.io");
    setcolor(WHITE);
    xyprintf(250, 150, L"generals.io");
    images::zoom(iconImg, logoIconSize, logoIconSize);
    putimage_withalpha(nullptr, iconImg, 500, 10, 0, 0, getwidth(iconImg),
                       getheight(iconImg));
    setfont(20, 0, "Lucida Fax");
    xyprintf(500 + getwidth(iconImg) / 2, 10 + getheight(iconImg) + 20 / 2 + 10,
             L"version %ls (%d)", version.wstr().c_str(), VER_BUILD);
    delimage(iconImg);
    setfont(50, 0, LGset::app::config.mainFontName.c_str());
    setcolor(mainColor);
    xyprintf(251, 251, L"Please Select Window Size:");
    setcolor(WHITE);
    xyprintf(250, 250, L"Please Select Window Size:");
    settextjustify(LEFT_TEXT, TOP_TEXT);
    std::array<button::Rect, 13> windowSizeButtons;
    constexpr std::array<int, 12> windowWidths = {
        480, 640, 800, 854, 960, 1024, 1280, 1366, 1600, 1920, 2160, 3840};
    constexpr int windowSizeCount = static_cast<int>(windowWidths.size());
    for (int i = 0; i < windowSizeCount; ++i) {
        windowSizeButtons[i].enableShadow = 0;
        windowSizeButtons[i].size(400.0 / 3.0, 50);
        windowSizeButtons[i].bgcolor(bgColor);
        windowSizeButtons[i].textcolor(WHITE);
        windowSizeButtons[i].fontname(LGset::app::config.mainFontName.c_str());
        windowSizeButtons[i].fontsize(20, 0);
        windowSizeButtons[i].move(50 + i % 3 * 400.0 / 3.0, 280 + i / 3 * 50);
        windowSizeButtons[i].addtext(to_wstring(windowWidths[i]) + L" × " +
                         to_wstring(windowWidths[i] * 9 / 16));
        windowSizeButtons[i].clickEvent = [i]() -> void { selectedWindowSizeIndex = i; };
        windowSizeButtons[i].textalign(CENTER_TEXT, CENTER_TEXT);
        windowSizeButtons[i].display();
    }
    {
        int i = 12;
        windowSizeButtons[i].enableShadow = 0;
        windowSizeButtons[i].size(400, 50);
        windowSizeButtons[i].bgcolor(bgColor);
        windowSizeButtons[i].textcolor(WHITE);
        windowSizeButtons[i].fontname(LGset::app::config.mainFontName.c_str());
        windowSizeButtons[i].fontsize(30, 0);
        windowSizeButtons[i].move(50, 280 + i / 3 * 50);
        windowSizeButtons[i].addtext(L"Full Screen (" +
                         to_wstring(GetSystemMetrics(SM_CXSCREEN)) + L" × " +
                         to_wstring(GetSystemMetrics(SM_CYSCREEN)) + L")");
        windowSizeButtons[i].clickEvent = [i]() -> void { selectedWindowSizeIndex = i; };
        windowSizeButtons[i].textalign(CENTER_TEXT, CENTER_TEXT);
        windowSizeButtons[i].display();
    }
    for (; is_run(); delay_fps(60)) {
        while (mousemsg()) {
            mouse_msg msg = getmouse();
            for (int i = 0; i <= windowSizeCount; ++i) {
                if (windowSizeButtons[i].detect(msg) && windowSizeButtons[i].status == 2) {
                    windowSizeButtons[i].clickEvent();
                    changeMade = false;
                    break;
                }
            }
            if (!changeMade) break;
        }
        for (int i = 0; i <= windowSizeCount; ++i) windowSizeButtons[i].display();
        if (!changeMade) break;
    }
    flushmouse();
finishSelect:
    if (selectedWindowSizeIndex == windowSizeCount) {
        movewindow(0, 0, false);
        resizewindow(-1, -1);
        FullScreen(getHWnd());
        int w = getmaxx(), h = getmaxy();
        windowData.zoomX = static_cast<double>(w) / 1600.0;
        windowData.zoomY = static_cast<double>(h) / 900.0;
    } else {
        windowData.zoomX = windowData.zoomY =
            static_cast<double>(windowWidths[selectedWindowSizeIndex]) /
            1600.0;
        int nScreenWidth, nScreenHeight;
        nScreenWidth = GetSystemMetrics(SM_CXSCREEN);
        nScreenHeight = GetSystemMetrics(SM_CYSCREEN);
        initgraph(1600 * windowData.zoomX, 900 * windowData.zoomY,
                  RENDER_MANUAL);
    }
    setcaption((L"LocalGen v" + version.wstr()).c_str());
}

void initname() {
    cleardevice();
    int screenWidth = windowData.zoomX * 1600, screenHeight = windowData.zoomY * 900;
    sys_edit nameBox;
    button::Rect submitButton;
    setfillcolor(WHITE);
    bar(screenWidth / 2 - 120, screenHeight / 2 - 80, screenWidth / 2 + 120, screenHeight / 2 + 80);
    setcolor(BLACK);
    setfont(30, 0, LGset::app::config.mainFontName.c_str());
    settextjustify(CENTER_TEXT, CENTER_TEXT);
    xyprintf(screenWidth / 2, screenHeight / 2 - 60, "Enter your username:");
    nameBox.create();
    nameBox.size(220, 40);
    nameBox.move(screenWidth / 2 - 110, screenHeight / 2 - 40);
    nameBox.setfont(30, 0, LGset::app::config.mainFontName.c_str());
    nameBox.setcolor(mainColor);
    nameBox.settext("Anonymous");
    nameBox.visible(true);
    submitButton.size(100, 40)
        .move(screenWidth / 2 - 50, screenHeight / 2 + 30)
        .fontname(LGset::app::config.mainFontName.c_str())
        .fontsize(zoomY(40), 0)
        .bgcolor(mainColor)
        .textcolor(WHITE)
        .textalign(CENTER_TEXT, CENTER_TEXT)
        .addtext(L"Submit");
    for (; is_run(); delay_fps(120)) {
        submitButton.detect().display();
        if (submitButton.status == 2) {
            std::array<char, 100> s{};
            nameBox.gettext(static_cast<int>(s.size()), s.data());
            username = s.data();
            if (checkValidUsername(username))
                return;
            else {
                setfillcolor(errorColor);
                bar(screenWidth / 2 - 110, screenHeight / 2 + 5, screenWidth / 2 + 110,
                    screenHeight / 2 + 25);
                setcolor(BLACK);
                setfont(15, 0, LGset::app::config.mainFontName.c_str());
                xyprintf(screenWidth / 2, screenHeight / 2 + 15,
                         "Username must be between 3 and 16 letters.");
            }
        }
    }
}

void WelcomePage() {
    initWindowSize();
    init();
    // printf("before pages.");
    initPages();
    {
        std::wifstream pnfin("_players.ini");
        if (!pnfin.fail()) {
            for (int i = 1; i <= 16; ++i) {
                wstring name, col;
                getline(pnfin, name);
                if (pnfin.fail()) break;
                name = decodeUtf8Text(name);
                playerInfo[i].name = name;
                getline(pnfin, col);
                color_t c = std::stoul(col, nullptr, 0);
                playerInfo[i].color = c;
                if (pnfin.fail()) break;
            }
            pnfin.close();
        }
    }
WelcomePageStartLabel:;
    setbkmode(TRANSPARENT);
    setbkcolor(bgColor);
    setbkcolor_f(bgColor);
    // initname();
    cleardevice();
    PIMAGE zfavi = newimage();
    getimage(zfavi, "PNG", "IMAGE_FAVICON");
    images::zoom(zfavi, logoIconSize * logoWelcomeScale * windowData.zoomX,
                 logoIconSize * logoWelcomeScale * windowData.zoomY);
    putimage_withalpha(nullptr, zfavi, 100 * windowData.zoomX,
                       50 * windowData.zoomY, 0, 0, getwidth(zfavi),
                       getheight(zfavi));
    delimage(zfavi);
    settextjustify(CENTER_TEXT, TOP_TEXT);
    setfont(150 * windowData.zoomY, 0, LGset::app::config.mainFontName.c_str(), 0, 0,
            FW_BOLD, 0, 0, 0);
    setcolor(theme::text);
    xyprintf(330 * windowData.zoomX, 500 * windowData.zoomY, "Local");
    setcolor(theme::primary);
    xyprintf(330 * windowData.zoomX, 600 * windowData.zoomY, "generals.io");
    setcolor(theme::textMuted);
    setfont(zoomY(26), 0, LGset::app::config.mainFontName.c_str());
    xyprintf(330 * windowData.zoomX, 755 * windowData.zoomY,
             "a local & online board game");
    setfont(zoomY(22), 0, "Lucida Fax");
    xyprintf(330 * windowData.zoomX, 820 * windowData.zoomY, "version %ls (%d)",
             version.wstr().c_str(), VER_BUILD);
    button::Rect local, web, replay, createmap;
    button::Circ configButton, repo;
    const double z = min(windowData.zoomX, windowData.zoomY);
    auto styleMenu = [z](button::Rect& b) {
        b.textalign(CENTER_TEXT, CENTER_TEXT)
            .textcolor(theme::text)
            .fontname(LGset::app::config.mainFontName.c_str())
            .bgcolor(theme::panel)
            .radius(int(18 * z))
            .frame(max(1, int(2 * z)));
    };
    styleMenu(local);
    local.size(600 * windowData.zoomX, 96 * windowData.zoomY)
        .move(700 * windowData.zoomX, 105 * windowData.zoomY)
        .addtext(L"Local game")
        .fontsize(38 * windowData.zoomY, 0)
        .display();
    styleMenu(web);
    web.size(600 * windowData.zoomX, 96 * windowData.zoomY)
        .move(700 * windowData.zoomX, 225 * windowData.zoomY)
        .addtext(L"Web game  ·  beta")
        .fontsize(38 * windowData.zoomY, 0)
        .display();
    styleMenu(replay);
    replay.size(600 * windowData.zoomX, 96 * windowData.zoomY)
        .move(700 * windowData.zoomX, 345 * windowData.zoomY)
        .addtext(L"Load replay  ·  beta")
        .fontsize(38 * windowData.zoomY, 0)
        .display();
    styleMenu(createmap);
    createmap.size(600 * windowData.zoomX, 96 * windowData.zoomY)
        .move(700 * windowData.zoomX, 465 * windowData.zoomY)
        .addtext(L"Map creator")
        .fontsize(38 * windowData.zoomY, 0)
        .display();
    configButton.radius(50 * min(windowData.zoomX, windowData.zoomY))
        .move(1450 * windowData.zoomX, 150 * windowData.zoomY)
        .bgimage(uiImages[9])  // settings (options.png)
        .bgsize(75 * windowData.zoomX, 75 * windowData.zoomY)
        .textalign(CENTER_TEXT, CENTER_TEXT)
        .bgcolor(WHITE)
        .framecolor(false, theme::border)
        .frame(max(1, int(2 * z)))
        .enableButtonShadow = false;
    configButton.display();
    repo.radius(50 * min(windowData.zoomX, windowData.zoomY))
        .move(1450 * windowData.zoomX, 525 * windowData.zoomY)
        .bgimage(uiImages[10])  // github repo (github.png)
        .bgsize(75 * windowData.zoomX, 75 * windowData.zoomY)
        .textalign(CENTER_TEXT, CENTER_TEXT)
        .bgcolor(WHITE)
        .framecolor(false, theme::border)
        .frame(max(1, int(2 * z)))
        .event([]() -> void {
            system("start http://github.com/SZXC-WG/LocalGen-new");
        })
        .enableButtonShadow = false;
    repo.display();

    // Rect cbox_test;
    // cbox_test
    // .size(20 * windowData.zoomX, 20 * windowData.zoomY)
    // .move(20 * windowData.zoomX, 20 * windowData.zoomY)
    // .bgcolor(bgColor)
    // .framecolor(0xffffffff)
    // .fillcolor(0xffffffff)
    // .frame(5 * windowData.zoomX);

    delay_ms(0);
    int action = 0;
    for (; is_run(); delay_fps(120)) {
        action = 0;
        while (mousemsg()) {
            mouse_msg msg = getmouse();
            local.detect(msg);
            web.detect(msg);
            replay.detect(msg);
            createmap.detect(msg);
            configButton.detect(msg);
            repo.detect(msg);
            if (local.status == 2) {
                action = 1;
                break;
            }
            if (web.status == 2) {
                action = 2;
                break;
            }
            if (replay.status == 2) {
                action = 3;
                break;
            }
            if (createmap.status == 2) {
                action = 4;
                break;
            }
            if (configButton.status == 2) {
                action = 5;
                break;
            }
            if (repo.status == 2) {
                action = 6;
                break;
            }
        }
        local.display();
        web.display();
        replay.display();
        createmap.display();
        configButton.display();
        repo.display();
        LGnotice::paint();
        if (action == 1) {
            flushmouse();
            localOptions();
            break;
        }
        if (action == 2) {
            flushmouse();
            webOptions();
            break;
        }
        if (action == 3) {
            flushmouse();
            replayPage();
            break;
        }
        if (action == 4) {
            flushmouse();
            createMapPage();
            break;
        }
        if (action == 5) {
            flushmouse();
            configPage();
            goto WelcomePageStartLabel;
        }
        if (action == 6) {
            flushmouse();
            repo.clickEvent();
            repo.status = 1;
        }
    }
    settextjustify(LEFT_TEXT, TOP_TEXT);
    exit(0);
}

void configPage() {
    cleardevice();
    flushkey();
    LGset::load(LGset::app::config, LGset::game::config);
    button::Circ* modes[3] = {nullptr, nullptr, nullptr};
    int modeCount = 0;
    for (auto& it : p_config.gContent())
        if (it.iType == page::ItemType::BUTTON_CIRC && modeCount < 3)
            modes[modeCount++] = it.info.cButton;
    auto applyClicks = [&]() {
        for (const auto& it : p_config.gContent()) {
            switch (it.iType) {
                case page::ItemType::SUBPAGE: {
                    it.info.subPage;
                } break;
                case page::ItemType::BUTTON_RECT: {
                    if (it.info.rButton->status == 2) {
                        it.info.rButton->clickEvent();
                        it.info.rButton->status = 0;
                    }
                } break;
                case page::ItemType::BUTTON_CIRC: {
                    if (it.info.cButton->status == 2) {
                        it.info.cButton->clickEvent();
                        it.info.cButton->status = 0;
                    }
                } break;
                case page::ItemType::CHKBOX_RECT: {
                    if (it.info.rChkBox->status == 2) {
                        it.info.rChkBox->changeState();
                        it.info.rChkBox->status = 0;
                    }
                } break;
                case page::ItemType::CHKBOX_RECT_WITH_TEXT: {
                    if (it.info.cBText->checkBox.status == 2) {
                        it.info.cBText->checkBox.changeState();
                        it.info.cBText->checkBox.status = 0;
                    }
                } break;
            }
        }
    };
    for (; is_run(); delay_fps(120)) {
        while (kbmsg()) {
            key_msg msg = getkey();
            if (msg.key == 27) {
                LGset::save(LGset::app::config, LGset::game::config);
                return;
            }
        }
        while (mousemsg()) {
            mouse_msg msg = getmouse();
            p_config.detect(msg);
            // Apply the click immediately: a down and its matching up can
            // both already be in the queue in one frame.
            applyClicks();
            // printf("mouse msg:\n");
            // #define TF(v) ((v)?("TRUE"):("FALSE"))
            // printf("is_left(): %s\n", TF(msg.is_left()));
            // printf("is_down(): %s\n", TF(msg.is_down()));
            // fflush(stdout);
        }
        cleardevice();
        p_config.display(nullptr);
        for (int i = 0; i < modeCount; ++i) {
            const bool selected = LGset::game::config.gameMode == i;
            modes[i]
                ->bgcolor(selected ? theme::primary : theme::panel)
                .textcolor(selected ? theme::bg : theme::text)
                .framecolor(false, selected ? theme::primaryHi : theme::border)
                .frame(selected ? max(1, int(2 * windowData.zoomY)) : 1);
        }
        LGnotice::paint();
    }
}

void testPage() {
    cleardevice();
    int screenWidth = windowData.zoomX * 1600, screenHeight = windowData.zoomY * 900;
    for (int i = 1; i <= 12; ++i) LGgame::team[i].clear();
    int team = 1;
    // receive team id and player names from server
    LGgame::playerNames[1] = username;
    LGgame::team[1].push_back(1);
    LGgame::playerNames[2] = "LocalGen";
    LGgame::playerNames[3] = "123123123123";
    LGgame::playerNames[4] = "234234234234";
    LGgame::playerNames[5] = "345345345345";
    LGgame::playerNames[6] = "456456456456";
    LGgame::playerNames[7] = "567567567567";
    LGgame::playerNames[8] = "678678678678";
    LGgame::playerNames[9] = "789789789789";
    LGgame::playerNames[10] = "890890890890";
    LGgame::playerNames[11] = "901901901901";
    LGgame::team[2].push_back(2);
    LGgame::team[3].push_back(3);
    LGgame::team[4].push_back(4);
    LGgame::team[5].push_back(5);
    LGgame::team[6].push_back(6);
    LGgame::team[7].push_back(7);
    LGgame::team[8].push_back(8);
    LGgame::team[9].push_back(9);
    LGgame::team[9].push_back(10);
    LGgame::team[9].push_back(11);
    button::Rect teamButton[13], selectButton, forceStart;
    for (int i = 1; i <= 12; ++i) {
        teamButton[i]
            .size(50, 30)
            .move(screenWidth / 2 + (i - 7) * 50, 70)
            .addtext(to_wstring(i))
            .textalign(CENTER_TEXT, CENTER_TEXT)
            .bgcolor(WHITE)
            .textcolor(mainColor)
            .fontname(LGset::app::config.mainFontName.c_str())
            .fontsize(25, 0)
            .framecolor(false, mainColor);
    }
    selectButton.size(240, 30)
        .move(screenWidth / 2 - 120, 30)
        .addtext(L"Select a custom map")
        .textalign(CENTER_TEXT, CENTER_TEXT)
        .bgcolor(WHITE)
        .textcolor(mainColor)
        .fontname(LGset::app::config.mainFontName.c_str())
        .fontsize(25, 0)
        .framecolor(false, mainColor);
    forceStart  // need an on/off button
        .size(220, 50)
        .move(screenWidth / 2 - 110, screenHeight - 80)
        .addtext(L"Force Start 0/1")
        .textalign(CENTER_TEXT, CENTER_TEXT)
        .bgcolor(WHITE)
        .textcolor(mainColor)
        .fontname(LGset::app::config.mainFontName.c_str())
        .fontsize(zoomY(40), 0)
        .framecolor(false, mainColor);
    for (; is_run(); delay_fps(120)) {
        for (int i = 1; i <= 12; ++i) teamButton[i].detect().display();
        selectButton.detect().display();
        for (int i = 1; i <= 12; ++i) {
            if (teamButton[i].status == 2) {
                //
            }
        }
        if (selectButton.status == 2) {
            //
        }
        std::array<int, 13> width{}, irow{}, rowWidth{}, rowHeight{}, begWid{};
        int totRows = 0;
        rowWidth[0] = 3000;
        for (int i = 1; i <= 12; ++i) {
            width[i] = 0;
            if (LGgame::team[i].size() == 0) continue;
            setfont(25, 0, LGset::app::config.mainFontName.c_str());
            width[i] = textwidth(("Team " + to_string(i)).c_str());
            setfont(15, 0, LGset::app::config.mainFontName.c_str());
            for (auto x : LGgame::team[i])
                width[i] =
                    max(width[i], textwidth(LGgame::playerNames[x].c_str()));
            if (rowWidth[totRows] + (width[i] + 35) > screenWidth - 100) {
                ++totRows;
                rowWidth[totRows] = 10;
                rowHeight[totRows] = 0;
            }
            irow[i] = totRows;
            rowWidth[totRows] += width[i] + 35;
            rowHeight[totRows] =
                max(rowHeight[totRows], int(32 + 15 * LGgame::team[i].size()));
        }
        rowHeight[0] = 10;
        for (int i = 1; i <= totRows; ++i) {
            rowHeight[i] = rowHeight[i - 1] + rowHeight[i] + 10;
            begWid[i] = (screenWidth - rowWidth[i]) / 2 - 10;
        }
        setfillcolor(0xff333333);
        bar(50, 110, screenWidth - 50, 110 + rowHeight[totRows]);
        for (int i = 12; i; --i) {
            if (LGgame::team[i].size() == 0) continue;
            setfillcolor(bgColor);
            bar(rowWidth[irow[i]] - width[i] - 25 + begWid[irow[i]],
                rowHeight[irow[i] - 1] + 110,
                rowWidth[irow[i]] + begWid[irow[i]],
                rowHeight[irow[i] - 1] + 15 * LGgame::team[i].size() + 32 +
                    110);
            setcolor(WHITE);
            setfont(25, 0, LGset::app::config.mainFontName.c_str());
            settextjustify(CENTER_TEXT, CENTER_TEXT);
            xyprintf(rowWidth[irow[i]] - (width[i] + 25) / 2 + begWid[irow[i]],
                     rowHeight[irow[i] - 1] + 12 + 110,
                     ("Team " + to_string(i)).c_str());
            setfont(15, 0, LGset::app::config.mainFontName.c_str());
            settextjustify(LEFT_TEXT, TOP_TEXT);
            for (int j = 0; j < LGgame::team[i].size(); ++j) {
                setfillcolor(playerInfo[LGgame::team[i][j]].color);
                bar(rowWidth[irow[i]] - width[i] - 25 + 5 + 2 + begWid[irow[i]],
                    rowHeight[irow[i] - 1] + 5 + 20 + j * 15 + 2 + 110,
                    rowWidth[irow[i]] - width[i] - 25 + 5 + 13 +
                        begWid[irow[i]],
                    rowHeight[irow[i] - 1] + 5 + 20 + j * 15 + 13 + 110);
                xyprintf(
                    rowWidth[irow[i]] - width[i] - 25 + 20 + begWid[irow[i]],
                    rowHeight[irow[i] - 1] + 5 + 20 + j * 15 + 110,
                    LGgame::playerNames[LGgame::team[i][j]].c_str());
            }
            rowWidth[irow[i]] -= width[i] + 35;
        }
    }
}

void localOptions() {
    // testPage();
    cleardevice();
    setbkmode(TRANSPARENT);
    setbkcolor(bgColor);
    setbkcolor_f(bgColor);

/** Select a map **/

    button::Rect mapbut[505];
    int shiftval = 0;
    const double z = min(windowData.zoomX, windowData.zoomY);
    const int top = 100;
    const int rowHeight = 158, cardH = 142, colW = 300, cardW = 282;
    const int maxShift = max(0, ((mapCount + 4) / 5) * rowHeight - (900 - top));
    auto cardX = [](int i) { return ((i - 1) % 5 * 300 + 50); };
    auto cardY = [](int i) { return ((i - 1) / 5 * 158 + 100); };
    for (int i = 1; i <= mapCount; ++i) {
        mapbut[i]
            .size(int(cardW * windowData.zoomX), int(cardH * windowData.zoomY))
            .bgcolor(theme::panel)
            .textcolor(theme::text)
            .radius(int(14 * z))
            .frame(1);
    }

    delay_ms(50);
    flushmouse();
    flushkey();
    mapSelected = 0;
    for (; is_run(); delay_fps(120)) {
        cleardevice();
        while (mousemsg()) {
            mouse_msg msg = getmouse();
            if (msg.is_wheel()) {
                shiftval += msg.wheel;
                if (shiftval > 0) shiftval = 0;
                if (shiftval < -maxShift) shiftval = -maxShift;
                continue;
            }
            for (int i = 1; i <= mapCount; ++i) mapbut[i].status = 0;
            if (msg.x < 50 * windowData.zoomX ||
                msg.x > 1550 * windowData.zoomX ||
                msg.y < top * windowData.zoomY ||
                msg.y > 900 * windowData.zoomY)
                continue;
            int id =
                int((msg.y / windowData.zoomY - top - shiftval) / rowHeight) * 5 +
                int((msg.x / windowData.zoomX - 50) / colW) + 1;
            if (id < 1 || id > mapCount) continue;
            if (msg.is_left() && msg.is_down()) {
                mapbut[id].status = 2;
                mapSelected = id;
                break;
            }
            mapbut[id].status = 1;
        }
        if (mapSelected) break;

        for (int i = 1; i <= mapCount; ++i) {
            const int x = int(cardX(i) * windowData.zoomX);
            const int y = int((cardY(i) + shiftval) * windowData.zoomY);
            const int w = int(cardW * windowData.zoomX);
            const int h = int(cardH * windowData.zoomY);
            mapbut[i].move(x, y).display();

            const MapInfoS& mi = mapInfo[i];
            const int cx = x + w / 2;
            settextjustify(CENTER_TEXT, TOP_TEXT);
            setcolor(theme::text);
            int titleH = int(21 * windowData.zoomY);
            setfont(-titleH, 0, LGset::app::config.mainFontName.c_str());
            if (textwidth(mi.chineseName.c_str()) > w - 18) {
                titleH = titleH * 3 / 4;
                setfont(-titleH, 0, LGset::app::config.mainFontName.c_str());
            }
            xyprintf(cx, y + int(11 * windowData.zoomY), L"%ls",
                     mi.chineseName.c_str());
            setcolor(theme::textMuted);
            setfont(-int(13 * windowData.zoomY), 0,
                    LGset::app::config.mainFontName.c_str());
            xyprintf(cx, y + int(40 * windowData.zoomY), L"%ls",
                     mi.englishName.c_str());
            setcolor(theme::border);
            setlinewidth(1);
            line(x + int(16 * windowData.zoomX), y + int(63 * windowData.zoomY),
                 x + w - int(16 * windowData.zoomX),
                 y + int(63 * windowData.zoomY));
            setcolor(theme::textMuted);
            const wstring gen =
                ~mi.generalCount ? to_wstring(mi.generalCount) : wstring(L"2~12");
            const wstring plain =
                ~mi.plainCount ? to_wstring(mi.plainCount) : wstring(L"?");
            const wstring city =
                ~mi.cityCount ? to_wstring(mi.cityCount) : wstring(L"?");
            const wstring mount =
                ~mi.mountainCount ? to_wstring(mi.mountainCount) : wstring(L"?");
            const wstring swamp =
                ~mi.swampCount ? to_wstring(mi.swampCount) : wstring(L"?");
            const wstring heightText =
                ~mi.height ? to_wstring(mi.height) : wstring(L"?");
            const wstring widthText =
                ~mi.width ? to_wstring(mi.width) : wstring(L"?");
            const int sy = y + int(72 * windowData.zoomY);
            xyprintf(cx, sy, L"GEN %ls  ·  PLAIN %ls", gen.c_str(),
                     plain.c_str());
            xyprintf(cx, sy + int(21 * windowData.zoomY),
                     L"CITY %ls  ·  MTN %ls", city.c_str(), mount.c_str());
            xyprintf(cx, sy + int(42 * windowData.zoomY),
                     L"SWAMP %ls  ·  SIZE %ls×%ls", swamp.c_str(), heightText.c_str(),
                     widthText.c_str());
            settextjustify(LEFT_TEXT, TOP_TEXT);
        }

        // Redraw the header over cards that scroll underneath it.
        setfillcolor(bgColor);
        bar(0, 0, int(1600 * windowData.zoomX), int(top * windowData.zoomY));
        const double zx = windowData.zoomX, zy = windowData.zoomY;
        draw::accentBar(int(50 * zx), int(29 * zy), int(5 * zx), int(38 * zy),
                        theme::primary);
        setcolor(theme::text);
        setfont(-int(35 * zy), 0, LGset::app::config.mainFontName.c_str());
        settextjustify(LEFT_TEXT, TOP_TEXT);
        xyprintf(int(66 * zx), int(23 * zy), "Map library");
        setcolor(theme::textMuted);
        setfont(-int(16 * zy), 0, LGset::app::config.mainFontName.c_str());
        xyprintf(int(67 * zx), int(66 * zy),
                 "Choose a map to start a local game");
        settextjustify(RIGHT_TEXT, TOP_TEXT);
        xyprintf(int(1550 * zx), int(38 * zy),
                 L"Scroll to browse  ·  Click to play");
        setcolor(theme::border);
        setlinewidth(max(1, int(1 * zy)));
        line(int(50 * zx), int(97 * zy), int(1550 * zx), int(97 * zy));
        settextjustify(LEFT_TEXT, TOP_TEXT);
        LGnotice::paint();
    }
    flushmouse();
    flushkey();

    /** game options **/

    doMapSelect();

    LGgame::init(cheatCode, optionPlayerCount, optionGameSpeed * 2);
    int ret = LGlocal::runLocalGame();
}

void webOptions() {
    cleardevice();
    setbkmode(TRANSPARENT);
    setbkcolor(bgColor);
    setbkcolor_f(bgColor);

    button::Rect serverBox;
    button::Rect clientBox;
    button::Rect mapbut[505];
    int shiftval = 0, ret;
    const double zx = windowData.zoomX, zy = windowData.zoomY;
    const double z = min(zx, zy);

    serverBox.size(int(360 * zx), int(150 * zy))
        .move(int(360 * zx), int(360 * zy))
        .textalign(CENTER_TEXT, CENTER_TEXT)
        .fontname(LGset::app::config.mainFontName.c_str())
        .fontsize(int(36 * zy), 0)
        .radius(int(18 * z))
        .frame(1)
        .bgcolor(theme::panel)
        .textcolor(theme::text)
        .addtext(L"Host a game");
    clientBox.size(int(360 * zx), int(150 * zy))
        .move(int(880 * zx), int(360 * zy))
        .textalign(CENTER_TEXT, CENTER_TEXT)
        .fontname(LGset::app::config.mainFontName.c_str())
        .fontsize(int(36 * zy), 0)
        .radius(int(18 * z))
        .frame(1)
        .bgcolor(theme::panel)
        .textcolor(theme::text)
        .addtext(L"Join a game");

    int action = 0;
    for (; is_run(); delay_fps(120)) {
        action = 0;
        while (mousemsg()) {
            mouse_msg msg = getmouse();
            serverBox.detect(msg);
            clientBox.detect(msg);
            if (serverBox.status == 2) {
                action = 1;
                break;
            }
            if (clientBox.status == 2) {
                action = 2;
                break;
            }
        }

        cleardevice();
        draw::accentBar(int(60 * zx), int(36 * zy), int(5 * zx), int(36 * zy),
                        theme::primary);
        settextjustify(LEFT_TEXT, TOP_TEXT);
        setcolor(theme::text);
        setfont(-int(37 * zy), 0, LGset::app::config.mainFontName.c_str());
        xyprintf(int(80 * zx), int(24 * zy), "Web game");
        setcolor(theme::textMuted);
        setfont(-int(17 * zy), 0, LGset::app::config.mainFontName.c_str());
        xyprintf(int(81 * zx), int(68 * zy),
                 "Host a match for friends on your network, or join one.");
        setcolor(theme::textMuted);
        xyprintf(int(360 * zx), int(300 * zy),
                 "HOST  -  players connect to this computer");
        xyprintf(int(880 * zx), int(300 * zy),
                 "JOIN  -  connect to a host's server");
        serverBox.display();
        clientBox.display();
        LGnotice::paint();

        if (action) break;
    }
    if (action == 2) {
        ret = LGclient::runClientGame();
        return;
    }
    if (action != 1) return;

    const int top = 100;
    const int rowHeight = 158, cardH = 142, colW = 300, cardW = 282;
    const int maxShift = max(0, ((mapCount + 4) / 5) * rowHeight - (900 - top));
    auto cardX = [](int i) { return ((i - 1) % 5 * 300 + 50); };
    auto cardY = [](int i) { return ((i - 1) / 5 * 158 + 100); };
    for (int i = 1; i <= mapCount; ++i) {
        mapbut[i]
            .size(int(cardW * zx), int(cardH * zy))
            .bgcolor(theme::panel)
            .textcolor(theme::text)
            .radius(int(14 * z))
            .frame(1);
    }

    delay_ms(50);
    flushmouse();
    flushkey();
    mapSelected = 0;
    for (; is_run(); delay_fps(120)) {
        cleardevice();
        while (mousemsg()) {
            mouse_msg msg = getmouse();
            if (msg.is_wheel()) {
                shiftval += msg.wheel;
                if (shiftval > 0) shiftval = 0;
                if (shiftval < -maxShift) shiftval = -maxShift;
                continue;
            }
            for (int i = 1; i <= mapCount; ++i) mapbut[i].status = 0;
            if (msg.x < 50 * windowData.zoomX ||
                msg.x > 1550 * windowData.zoomX ||
                msg.y < top * windowData.zoomY ||
                msg.y > 900 * windowData.zoomY)
                continue;
            int id =
                int((msg.y / windowData.zoomY - top - shiftval) / rowHeight) * 5 +
                int((msg.x / windowData.zoomX - 50) / colW) + 1;
            if (id < 1 || id > mapCount) continue;
            if (msg.is_left() && msg.is_down()) {
                mapbut[id].status = 2;
                mapSelected = id;
                break;
            }
            mapbut[id].status = 1;
        }
        if (mapSelected) break;

        for (int i = 1; i <= mapCount; ++i) {
            const int x = int(cardX(i) * windowData.zoomX);
            const int y = int((cardY(i) + shiftval) * windowData.zoomY);
            const int w = int(cardW * windowData.zoomX);
            const int h = int(cardH * windowData.zoomY);
            mapbut[i].move(x, y).display();

            const MapInfoS& mi = mapInfo[i];
            const int cx = x + w / 2;
            settextjustify(CENTER_TEXT, TOP_TEXT);
            setcolor(theme::text);
            int titleH = int(21 * windowData.zoomY);
            setfont(-titleH, 0, LGset::app::config.mainFontName.c_str());
            if (textwidth(mi.chineseName.c_str()) > w - 18) {
                titleH = titleH * 3 / 4;
                setfont(-titleH, 0, LGset::app::config.mainFontName.c_str());
            }
            xyprintf(cx, y + int(11 * windowData.zoomY), L"%ls",
                     mi.chineseName.c_str());
            setcolor(theme::textMuted);
            setfont(-int(13 * windowData.zoomY), 0,
                    LGset::app::config.mainFontName.c_str());
            xyprintf(cx, y + int(40 * windowData.zoomY), L"%ls",
                     mi.englishName.c_str());
            setcolor(theme::border);
            setlinewidth(1);
            line(x + int(16 * windowData.zoomX), y + int(63 * windowData.zoomY),
                 x + w - int(16 * windowData.zoomX),
                 y + int(63 * windowData.zoomY));
            setcolor(theme::textMuted);
            const wstring gen =
                ~mi.generalCount ? to_wstring(mi.generalCount) : wstring(L"2~12");
            const wstring plain =
                ~mi.plainCount ? to_wstring(mi.plainCount) : wstring(L"?");
            const wstring city =
                ~mi.cityCount ? to_wstring(mi.cityCount) : wstring(L"?");
            const wstring mount =
                ~mi.mountainCount ? to_wstring(mi.mountainCount) : wstring(L"?");
            const wstring swamp =
                ~mi.swampCount ? to_wstring(mi.swampCount) : wstring(L"?");
            const wstring heightText =
                ~mi.height ? to_wstring(mi.height) : wstring(L"?");
            const wstring widthText =
                ~mi.width ? to_wstring(mi.width) : wstring(L"?");
            const int sy = y + int(72 * windowData.zoomY);
            xyprintf(cx, sy, L"GEN %ls  ·  PLAIN %ls", gen.c_str(),
                     plain.c_str());
            xyprintf(cx, sy + int(21 * windowData.zoomY),
                     L"CITY %ls  ·  MTN %ls", city.c_str(), mount.c_str());
            xyprintf(cx, sy + int(42 * windowData.zoomY),
                     L"SWAMP %ls  ·  SIZE %ls×%ls", swamp.c_str(), heightText.c_str(),
                     widthText.c_str());
            settextjustify(LEFT_TEXT, TOP_TEXT);
        }

        // Redraw the header over cards that scroll underneath it.
        setfillcolor(bgColor);
        bar(0, 0, int(1600 * windowData.zoomX), int(top * windowData.zoomY));
        draw::accentBar(int(50 * zx), int(29 * zy), int(5 * zx), int(38 * zy),
                        theme::primary);
        setcolor(theme::text);
        setfont(-int(35 * zy), 0, LGset::app::config.mainFontName.c_str());
        settextjustify(LEFT_TEXT, TOP_TEXT);
        xyprintf(int(66 * zx), int(23 * zy), "Map library");
        setcolor(theme::textMuted);
        setfont(-int(16 * zy), 0, LGset::app::config.mainFontName.c_str());
        xyprintf(int(67 * zx), int(66 * zy), "Choose a map to host a game");
        settextjustify(RIGHT_TEXT, TOP_TEXT);
        xyprintf(int(1550 * zx), int(38 * zy),
                 L"Scroll to browse  ·  Click to play");
        setcolor(theme::border);
        setlinewidth(max(1, int(1 * zy)));
        line(int(50 * zx), int(97 * zy), int(1550 * zx), int(97 * zy));
        settextjustify(LEFT_TEXT, TOP_TEXT);
        LGnotice::paint();
    }
    flushmouse();
    flushkey();
    if (!mapSelected) return;

    doMapSelect();

    LGgame::init(cheatCode, optionPlayerCount, optionGameSpeed);
    ret = LGserver::runHostGame();
    return;
}

void replayPage() {
    cleardevice();
    setrendermode(RENDER_MANUAL);
    if (!LGreplay::replayEngine.initReplay()) return;
    printMap(1048575, {-1, -1});

    const double zx = windowData.zoomX, zy = windowData.zoomY;
    const double z = min(zx, zy);
    button::Rect jumpbut;
    ThemedEdit jumpbox;
    button::Rect jumpsmbut;
    button::Rect prevBut, nextBut;
    button::Rect hintBar;

    jumpbut.textalign(CENTER_TEXT, CENTER_TEXT)
        .bgcolor(theme::panel)
        .textcolor(theme::text)
        .move(int(8 * zx), int(4 * zy))
        .fontname(LGset::app::config.mainFontName.c_str())
        .fontsize(int(21 * zy), 0)
        .size(int(150 * zx), int(26 * zy))
        .radius(int(8 * z))
        .frame(1)
        .addtext(L"Jump to turn");
    jumpbut.enableTextShadow = false;
    jumpbox.create(false);
    jumpbox.size(int(70 * zx), int(26 * zy));
    jumpbox.move(int(158 * zx), int(4 * zy));
    jumpbox.setfont(int(20 * zy), 0, LGset::app::config.mainFontName.c_str());
    jumpbox.setbgcolor(theme::panelHi);
    jumpbox.setcolor(theme::text);
    jumpbox.visible(true);
    jumpbox.useThemeBorder(int(8 * z));
    jumpsmbut.textalign(CENTER_TEXT, CENTER_TEXT)
        .bgcolor(theme::primary)
        .textcolor(theme::bg)
        .move(int(228 * zx), int(4 * zy))
        .fontname(LGset::app::config.mainFontName.c_str())
        .fontsize(int(20 * zy), 0)
        .size(int(46 * zx), int(26 * zy))
        .radius(int(8 * z))
        .frame(1)
        .addtext(L"->");
    jumpsmbut.enableTextShadow = false;
    jumpsmbut.enableButtonShadow = false;

    prevBut.textalign(CENTER_TEXT, CENTER_TEXT)
        .bgcolor(theme::panel)
        .textcolor(theme::text)
        .move(int(286 * zx), int(4 * zy))
        .fontname(LGset::app::config.mainFontName.c_str())
        .fontsize(int(19 * zy), 0)
        .size(int(64 * zx), int(26 * zy))
        .radius(int(8 * z))
        .frame(1)
        .addtext(L"Prev");
    prevBut.enableTextShadow = false;
    nextBut.textalign(CENTER_TEXT, CENTER_TEXT)
        .bgcolor(theme::panel)
        .textcolor(theme::text)
        .move(int(356 * zx), int(4 * zy))
        .fontname(LGset::app::config.mainFontName.c_str())
        .fontsize(int(19 * zy), 0)
        .size(int(64 * zx), int(26 * zy))
        .radius(int(8 * z))
        .frame(1)
        .addtext(L"Next");
    nextBut.enableTextShadow = false;
    hintBar.textalign(CENTER_TEXT, CENTER_TEXT)
        .bgcolor(theme::panel)
        .textcolor(theme::textMuted)
        .move(int(432 * zx), int(4 * zy))
        .fontname(LGset::app::config.mainFontName.c_str())
        .fontsize(int(15 * zy), 0)
        .size(int(456 * zx), int(26 * zy))
        .radius(int(8 * z))
        .frame(1)
        .addtext(L"Left / Right step  ·  wheel zoom  ·  drag pan  ·  Esc exit");
    hintBar.enableTextShadow = false;
    hintBar.enableButtonShadow = false;

    int lastMouseX = 0, lastMouseY = 0, mouseHeld = 0;
    for (; is_run();) {
        bool doJump = false;
        while (mousemsg()) {
            mouse_msg msg = getmouse();
            jumpsmbut.detect(msg);
            prevBut.detect(msg);
            nextBut.detect(msg);
            if (jumpsmbut.status == 2) {
                doJump = true;
                jumpsmbut.status = 1;
            }
            if (prevBut.status == 2) {
                LGreplay::replayEngine.stepBackward();
                prevBut.status = 1;
            }
            if (nextBut.status == 2) {
                LGreplay::replayEngine.stepForward();
                nextBut.status = 1;
            }
            if (msg.is_wheel()) LGGraphics::zoomBlocks(msg.wheel);
            if (msg.is_move()) {
                if (mouseHeld == 1) LGGraphics::dragMap(msg, lastMouseX, lastMouseY, nullptr);
            } else if (msg.is_left()) {
                if (msg.is_down()) {
                    mouseHeld = 1;
                    lastMouseX = msg.x, lastMouseY = msg.y;
                } else
                    mouseHeld = 0;
            }
        }
        while (kbmsg()) {
            key_msg ch = getkey();
            if (ch.msg == key_msg_up) continue;
            switch (ch.key) {
                case key_esc: { /*[ESC]*/ closegraph(); return;
                }
                case key_left:  LGreplay::replayEngine.stepBackward(); break;
                case key_right: LGreplay::replayEngine.stepForward(); break;
            }
        }
        if (doJump) {
            std::array<char, 101> s{};
            jumpbox.gettext(static_cast<int>(s.size()) - 1, s.data());
            if (const auto toTurn = parseInteger(s.data());
                toTurn && *toTurn >= 0 &&
                *toTurn <= LGreplay::replayEngine.totalTurns)
                LGreplay::replayEngine.seekTo(*toTurn);
        }
        cleardevice();
        printMap(1048575, {-1, -1});
        LGview::drawHudBar(
            {LGreplay::replayEngine.curTurn, '.', false, false, 0, 0});
        LGgame::ranklist(true);
        jumpbut.display();
        jumpsmbut.display();
        prevBut.display();
        nextBut.display();
        hintBar.display();
        jumpbox.drawThemeBorder();
        LGnotice::paint();
        delay_ms(0);
    }
}

void createMapPage() {
    LGgame::inCreate = 1;
    cleardevice();
    setrendermode(RENDER_MANUAL);
    settextjustify(LEFT_TEXT, TOP_TEXT);
    int screenWidth = windowData.zoomX * 1600, screenHeight = windowData.zoomY * 900;
    ThemedEdit citynumBox, plainnumBox, savenameBox;
    button::Rect saveButton, cancelButton, loadButton;
    citynumBox.create();
    citynumBox.size(zoomX(80), zoomY(30));
    citynumBox.move(screenWidth / 2 + zoomX(30), screenHeight - zoomY(110));
    citynumBox.setfont(zoomY(20), 0, LGset::app::config.mainFontName.c_str());
    citynumBox.setbgcolor(theme::panelHi);
    citynumBox.setcolor(theme::text);
    citynumBox.settext("40");
    citynumBox.useThemeBorder(int(8 * windowData.zoomY));
    plainnumBox.create();
    plainnumBox.size(zoomX(80), zoomY(30));
    plainnumBox.move(screenWidth / 2 + zoomX(60), screenHeight - zoomY(110));
    plainnumBox.setfont(zoomY(20), 0, LGset::app::config.mainFontName.c_str());
    plainnumBox.setbgcolor(theme::panelHi);
    plainnumBox.setcolor(theme::text);
    plainnumBox.settext("40");
    plainnumBox.useThemeBorder(int(8 * windowData.zoomY));
    savenameBox.create();
    savenameBox.size(zoomX(100), zoomY(40));
    savenameBox.move(screenWidth / 2 + zoomX(20), screenHeight / 2 - zoomY(20));
    savenameBox.setfont(zoomY(30), 0, LGset::app::config.mainFontName.c_str());
    savenameBox.setbgcolor(theme::panelHi);
    savenameBox.setcolor(theme::text);
    savenameBox.settext("map");
    savenameBox.useThemeBorder(int(8 * windowData.zoomY));
    saveButton.size(zoomX(90), zoomY(40))
        .move(screenWidth / 2 - zoomX(100), screenHeight / 2 + zoomY(30))
        .fontname(LGset::app::config.mainFontName.c_str())
        .fontsize(zoomY(40), 0)
        .bgcolor(mainColor)
        .textcolor(WHITE)
        .textalign(CENTER_TEXT, CENTER_TEXT)
        .addtext(L"Save");
    cancelButton.size(zoomX(90), zoomY(40))
        .move(screenWidth / 2 + zoomX(10), screenHeight / 2 + zoomY(30))
        .fontname(LGset::app::config.mainFontName.c_str())
        .fontsize(zoomY(40), 0)
        .bgcolor(mainColor)
        .textcolor(WHITE)
        .textalign(CENTER_TEXT, CENTER_TEXT)
        .addtext(L"Cancel");
    loadButton.size(zoomX(90), zoomY(40))
        .move(screenWidth / 2 - zoomX(100), screenHeight / 2 + zoomY(30))
        .fontname(LGset::app::config.mainFontName.c_str())
        .fontsize(zoomY(40), 0)
        .bgcolor(mainColor)
        .textcolor(WHITE)
        .textalign(CENTER_TEXT, CENTER_TEXT)
        .addtext(L"Load");
    mapW = mapH = 10;
    for (int i = 1; i <= mapH; ++i)
        for (int j = 1; j <= mapW; ++j) gameMap[i][j] = {0, 0, 0, 0};
    {
        const int stepX = int(blockWidth + zoomX(2));
        const int stepY = int(blockHeight + zoomY(2));
        windowData.mapOffsetX = (screenWidth - (mapW * stepX - int(zoomX(2)))) / 2;
        windowData.mapOffsetY = (screenHeight - (mapH * stepY - int(zoomY(2)))) / 2;
    }
    printMap(1048575, {-1, -1});
    drawMapTypeOptions(0, screenHeight / 2 - zoomY(140));
    setfillcolor(mainColor);
    int lastMouseX = 0, lastMouseY = 0, mouseHeld = 0, type = 0, citynum = 40, plainnum = 40;
    bool moved = false, saved = false;
    std::chrono::steady_clock::duration pressTime;
    for (; is_run(); delay_fps(120)) {
        while (mousemsg()) {
            mouse_msg msg = getmouse();
            if (msg.is_wheel()) LGGraphics::zoomBlocks(msg.wheel);
            if (msg.is_move()) {
                if (mouseHeld == 1) LGGraphics::dragMap(msg, lastMouseX, lastMouseY, &moved);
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
                        if (msg.x < zoomX(40) &&
                            msg.y >= screenHeight / 2 - zoomY(200) &&
                            msg.y < screenHeight / 2 + zoomY(200))
                            type =
                                (msg.y - (screenHeight / 2 - zoomY(200))) / zoomY(40);
                        else if (msg.x >= screenWidth / 2 - zoomX(145) &&
                                 msg.x < screenWidth / 2 - zoomX(5) &&
                                 msg.y >= screenHeight - zoomY(60) &&
                                 msg.y < screenHeight - zoomY(20)) {
                            settextjustify(CENTER_TEXT, CENTER_TEXT);
                            setfillcolor(theme::panel);
                            setcolor(theme::text);
                            bar(screenWidth / 2 - zoomX(130), screenHeight / 2 - zoomY(80),
                                screenWidth / 2 + zoomX(130), screenHeight / 2 + zoomY(80));
                            setfont(zoomY(40), 0, LGset::app::config.mainFontName.c_str());
                            xyprintf(screenWidth / 2, screenHeight / 2 - zoomY(50),
                                     "Save map");
                            xyprintf(screenWidth / 2 - zoomX(55), screenHeight / 2,
                                     "Map name:");
                            savenameBox.visible(true);
                            savenameBox.drawThemeBorder();
                            setfillcolor(mainColor);
                            saveButton.display();
                            cancelButton.display();
                            delay_ms(0);
                            for (; is_run(); delay_fps(120)) {
                                saveButton.detect().display();
                                cancelButton.detect().display();
                                if (saveButton.status == 2) {
                                    std::array<char, 100> s{};
                                    savenameBox.gettext(static_cast<int>(s.size()),
                                                        s.data());
                                    string ss = s.data();
                                    std::ofstream output(
                                        "maps/" + ss + ".lg",
                                        std::ios::binary | std::ios::trunc);
                                    output << encodeMap();
                                    saved = true;
                                    LGgame::inCreate = 0;
                                    return;
                                }
                                if (cancelButton.status == 2) break;
                            }
                            savenameBox.visible(false);
                        } else if (msg.x >= screenWidth / 2 + zoomX(5) &&
                                   msg.x < screenWidth / 2 + zoomX(145) &&
                                   msg.y >= screenHeight - zoomY(60) &&
                                   msg.y < screenHeight - zoomY(20)) {
                            settextjustify(CENTER_TEXT, CENTER_TEXT);
                            setfillcolor(theme::panel);
                            setcolor(theme::text);
                            bar(screenWidth / 2 - zoomX(130), screenHeight / 2 - zoomY(80),
                                screenWidth / 2 + zoomX(130), screenHeight / 2 + zoomY(80));
                            setfont(zoomY(40), 0, LGset::app::config.mainFontName.c_str());
                            xyprintf(screenWidth / 2, screenHeight / 2 - zoomY(50),
                                     "Load map");
                            xyprintf(screenWidth / 2 - zoomX(55), screenHeight / 2,
                                     "Map name:");
                            savenameBox.visible(true);
                            savenameBox.drawThemeBorder();
                            setfillcolor(mainColor);
                            loadButton.display();
                            cancelButton.display();
                            delay_ms(0);
                            for (; is_run(); delay_fps(120)) {
                                loadButton.detect().display();
                                cancelButton.detect().display();
                                if (loadButton.status == 2) {
                                    std::array<char, 100> s{};
                                    savenameBox.gettext(static_cast<int>(s.size()),
                                                        s.data());
                                    string ss = s.data();
                                    std::ifstream input(
                                        "maps/" + ss + ".lg", std::ios::binary);
                                    if (!input) {
                                        LGnotice::toast(L"MAP NOT FOUND",
                                                        L"Map not found!", 3);
                                        LGnotice::paint();
                                        continue;
                                    }
                                    std::string encoded;
                                    std::getline(input, encoded);
                                    if (decodeMap(encoded)) break;
                                }
                                if (cancelButton.status == 2) break;
                                LGnotice::paint();
                            }
                            savenameBox.visible(false);
                        } else if (msg.x >= screenWidth / 2 - zoomX(200) &&
                                   msg.x < screenWidth / 2 - zoomX(170) &&
                                   msg.y >= zoomY(10) && msg.y < zoomY(40)) {
                            if (mapH > 1) --mapH;
                        } else if (msg.x >= screenWidth / 2 - zoomX(50) &&
                                   msg.x < screenWidth / 2 - zoomY(20) &&
                                   msg.y >= zoomY(10) && msg.y < zoomY(40)) {
                            if (mapH < MAX_MAP_SIZE) {
                                ++mapH;
                                for (int i = 1; i <= mapW; ++i)
                                    gameMap[mapH][i] = {0, 0, 0, 0};
                            }
                        } else if (msg.x >= screenWidth / 2 + zoomX(20) &&
                                   msg.x < screenWidth / 2 + zoomX(50) &&
                                   msg.y >= zoomY(10) && msg.y < zoomY(40)) {
                            if (mapW > 1) --mapW;
                        } else if (msg.x >= screenWidth / 2 + zoomX(170) &&
                                   msg.x < screenWidth / 2 + zoomX(200) &&
                                   msg.y >= zoomY(10) && msg.y < zoomY(40)) {
                            if (mapW < MAX_MAP_SIZE) {
                                ++mapW;
                                for (int i = 1; i <= mapH; ++i)
                                    gameMap[i][mapW] = {0, 0, 0, 0};
                            }
                        } else if (msg.x >= LGGraphics::windowData.mapOffsetX &&
                                   msg.y >= LGGraphics::windowData.mapOffsetY &&
                                   msg.x <= LGGraphics::windowData.mapOffsetX +
                                                int(blockWidth +
                                                    LGGraphics::zoomX(2)) *
                                                    mapW &&
                                   msg.y <= LGGraphics::windowData.mapOffsetY +
                                                int(blockHeight +
                                                    LGGraphics::zoomY(2)) *
                                                    mapH) {
                            int lin =
                                (msg.y + blockHeight + LGGraphics::zoomX(2) -
                                 1 - LGGraphics::windowData.mapOffsetY) /
                                int(blockHeight + LGGraphics::zoomX(2));
                            int col =
                                (msg.x + blockWidth + LGGraphics::zoomY(2) - 1 -
                                 LGGraphics::windowData.mapOffsetX) /
                                int(blockWidth + LGGraphics::zoomY(2));
                            switch (type) {
                                case 0:
                                    gameMap[lin][col].player = 0;
                                    gameMap[lin][col].type = 2;
                                    gameMap[lin][col].army = 0;
                                    break;
                                case 1:
                                    gameMap[lin][col].player = 0;
                                    gameMap[lin][col].type = 1;
                                    gameMap[lin][col].army = 0;
                                    break;
                                case 2:
                                    gameMap[lin][col].player = 0;
                                    gameMap[lin][col].type = 3;
                                    gameMap[lin][col].army = 0;
                                    break;
                                case 3:
                                    gameMap[lin][col].player = 0;
                                    gameMap[lin][col].type = 4;
                                    gameMap[lin][col].army = citynum;
                                    break;
                                case 4:
                                    gameMap[lin][col].player = 0;
                                    gameMap[lin][col].type = 0;
                                    gameMap[lin][col].army = plainnum;
                                    break;
                                case 5:
                                    gameMap[lin][col].lit =
                                        !gameMap[lin][col].lit;
                                    break;
                                case 6:
                                    gameMap[lin][col].player = 0;
                                    gameMap[lin][col].type = 0;
                                    gameMap[lin][col].army = 0;
                                    break;
                                case 7:
                                    gameMap[lin][col].player = 0;
                                    gameMap[lin][col].type = 5;
                                    gameMap[lin][col].army = 0;
                                    break;
                                case 8:
                                    gameMap[lin][col].player = 0;
                                    gameMap[lin][col].type = 6;
                                    gameMap[lin][col].army = 0;
                                    break;
                                case 9:
                                    gameMap[lin][col].player = 0;
                                    gameMap[lin][col].type = 7;
                                    gameMap[lin][col].army = 0;
                                    break;
                                default: break;
                            }
                        }
                    }
                }
            }
        }
        while (kbmsg()) {
            key_msg key = getkey();
            if (key.msg != key_msg_down) continue;
            switch (key.key) {
                case key_f1:   type = 0; break;
                case key_f2:   type = 1; break;
                case key_f3:   type = 2; break;
                case key_f4:   type = 3; break;
                case key_f5:   type = 4; break;
                case key_f6:   type = 5; break;
                case key_f7:   type = 6; break;
                case key_f8:   type = 7; break;
                case key_f9:   type = 8; break;
                case key_f10:  type = 9; break;
                case key_up:   type = (type + 9) % 10; break;
                case key_down: type = (type + 1) % 10; break;
                default:       break;
            }
        }
        cleardevice();
        printMap(1048575, {-1, -1});
        drawMapTypeOptions(type, screenHeight / 2 - zoomY(200));
        settextjustify(CENTER_TEXT, CENTER_TEXT);
        setcolor(theme::text);
        setfillcolor(theme::panel);
        setfont(zoomY(20), 0, LGset::app::config.mainFontName.c_str());
        if (type == 0) {
            bar(screenWidth / 2 - zoomX(105), screenHeight - zoomY(110), screenWidth / 2 + zoomX(105),
                screenHeight - zoomY(80));
            xyprintf(screenWidth / 2, screenHeight - zoomY(95),
                     "Click a tile to place a mountain.");
        }
        if (type == 1) {
            bar(screenWidth / 2 - zoomX(105), screenHeight - zoomY(130), screenWidth / 2 + zoomX(105),
                screenHeight - zoomY(80));
            xyprintf(screenWidth / 2, screenHeight - zoomY(115),
                     "Click a tile to place a swamp.");
            xyprintf(screenWidth / 2, screenHeight - zoomY(95),
                     "Swamps drain 1 army per turn.");
        }
        if (type == 5) {
            bar(screenWidth / 2 - zoomX(95), screenHeight - zoomY(110), screenWidth / 2 + zoomX(95),
                screenHeight - zoomY(80));
            xyprintf(screenWidth / 2, screenHeight - zoomY(95),
                     "Click a tile to toggle light tile.");
        }
        if (type == 6) {
            bar(screenWidth / 2 - zoomX(80), screenHeight - zoomY(110), screenWidth / 2 + zoomX(80),
                screenHeight - zoomY(80));
            xyprintf(screenWidth / 2, screenHeight - zoomY(95), "Click a tile to remove it.");
        }
        if (type == 3) {
            citynumBox.visible(true);
            bar(screenWidth / 2 - zoomX(85), screenHeight - zoomY(110), screenWidth / 2 + zoomX(5),
                screenHeight - zoomY(80));
            xyprintf(screenWidth / 2 - zoomX(40), screenHeight - zoomY(95), "City Strength:");
            std::array<char, 10> s{};
            citynumBox.gettext(static_cast<int>(s.size()), s.data());
            if (const auto value = parseInteger(s.data())) citynum = *value;
        } else
            citynumBox.visible(false);
        if (type == 4) {
            plainnumBox.visible(true);
            bar(screenWidth / 2 - zoomX(115), screenHeight - zoomY(110), screenWidth / 2 + zoomX(35),
                screenHeight - zoomY(80));
            xyprintf(screenWidth / 2 - zoomX(40), screenHeight - zoomY(95),
                     "Neutral Army Strength:");
            std::array<char, 10> s{};
            plainnumBox.gettext(static_cast<int>(s.size()), s.data());
            if (const auto value = parseInteger(s.data())) plainnum = *value;
        } else
            plainnumBox.visible(false);
        citynumBox.drawThemeBorder();
        plainnumBox.drawThemeBorder();
        setcolor(theme::text);
        setfont(zoomY(30), 0, LGset::app::config.mainFontName.c_str());
        const int mcRadius = int(9 * windowData.zoomY);
        const int hx = screenWidth / 2 - int(zoomX(200)), hy = int(zoomY(10));
        const int hw = int(zoomX(180)), hh = int(zoomY(30));
        draw::fillRoundRect(hx, hy, hw, hh, mcRadius, theme::panel);
        draw::strokeRoundRect(hx, hy, hw, hh, mcRadius, theme::border, 1);
        setcolor(theme::text);
        xyprintf(screenWidth / 2 - zoomX(110), zoomY(25), "Height: %d", mapH);
        xyprintf(screenWidth / 2 - zoomX(185), zoomY(25), "-");
        xyprintf(screenWidth / 2 - zoomX(35), zoomY(25), "+");
        const int wx = screenWidth / 2 + int(zoomX(20));
        draw::fillRoundRect(wx, hy, hw, hh, mcRadius, theme::panel);
        draw::strokeRoundRect(wx, hy, hw, hh, mcRadius, theme::border, 1);
        setcolor(theme::text);
        xyprintf(screenWidth / 2 + zoomX(110), zoomY(25), "Width: %d", mapW);
        xyprintf(screenWidth / 2 + zoomX(35), zoomY(25), "-");
        xyprintf(screenWidth / 2 + zoomX(185), zoomY(25), "+");
        const int footerX = screenWidth / 2 - int(zoomX(155));
        const int footerY = screenHeight - int(zoomY(70));
        draw::fillRoundRect(footerX, footerY, int(zoomX(310)), int(zoomY(60)),
                            mcRadius, theme::panel);
        draw::strokeRoundRect(footerX, footerY, int(zoomX(310)), int(zoomY(60)),
                              mcRadius, theme::border, 1);
        setcolor(theme::bg);
        setfont(zoomY(40), 0, LGset::app::config.mainFontName.c_str());
        const int saveX = screenWidth / 2 - int(zoomX(145));
        const int buttonY = screenHeight - int(zoomY(60));
        draw::fillRoundRect(saveX, buttonY, int(zoomX(140)), int(zoomY(40)),
                            mcRadius, theme::primary);
        draw::strokeRoundRect(saveX, buttonY, int(zoomX(140)), int(zoomY(40)),
                              mcRadius, theme::border, 1);
        setcolor(theme::bg);
        xyprintf(screenWidth / 2 - zoomX(75), screenHeight - zoomY(40), "Save map");
        const int loadX = screenWidth / 2 + int(zoomX(5));
        draw::fillRoundRect(loadX, buttonY, int(zoomX(140)), int(zoomY(40)),
                            mcRadius, theme::primary);
        draw::strokeRoundRect(loadX, buttonY, int(zoomX(140)), int(zoomY(40)),
                              mcRadius, theme::border, 1);
        setcolor(theme::bg);
        xyprintf(screenWidth / 2 + zoomX(75), screenHeight - zoomY(40), "Load map");
        settextjustify(LEFT_TEXT, TOP_TEXT);
        LGnotice::paint();
    }
}

void doMapSelect() {
    cleardevice();
    setrendermode(RENDER_MANUAL);
    const double zx = windowData.zoomX, zy = windowData.zoomY;
    const double z = min(zx, zy);

    if (mapSelected < 9) {
        int height = max(1, mapInfo[mapSelected].height);
        int width = max(1, mapInfo[mapSelected].width);
        int armymin = 1, armymax = 100;
        ThemedEdit heiinput, widinput, amninput, amxinput;
        button::Rect nextButton;

        const int fieldX = int(1180 * zx);
        const int fieldW = int(300 * zx), fieldH = int(50 * zy);
        auto setupField = [&](ThemedEdit& box, int y) {
            box.create();
            box.move(fieldX, int(y * zy));
            box.size(fieldW, fieldH);
            box.setbgcolor(theme::panelHi);
            box.setcolor(theme::text);
            box.setfont(int(30 * zy), 0, LGset::app::config.mainFontName.c_str());
            box.visible(true);
            box.useThemeBorder(int(8 * z));
        };
        setupField(heiinput, 170);
        setupField(widinput, 240);
        heiinput.settext(to_string(height).c_str());
        widinput.settext(to_string(width).c_str());
        if (mapSelected == MAP_CITY_ID) {
            setupField(amninput, 310);
            setupField(amxinput, 380);
            amninput.settext(to_string(armymin).c_str());
            amxinput.settext(to_string(armymax).c_str());
        }
        nextButton.size(int(300 * zx), int(56 * zy))
            .move(fieldX, int(506 * zy))
            .textalign(CENTER_TEXT, CENTER_TEXT)
            .fontname(LGset::app::config.mainFontName.c_str())
            .fontsize(int(24 * zy), 0)
            .bgcolor(theme::primary)
            .textcolor(theme::bg)
            .radius(int(12 * z))
            .frame(1)
            .addtext(L"Continue");
        nextButton.enableTextShadow = false;
        nextButton.enableButtonShadow = false;

        wstring error;
        bool done = false;
        delay_ms(40);
        flushmouse();
        flushkey();
        for (; is_run(); delay_fps(60)) {
            while (mousemsg()) {
                mouse_msg msg = getmouse();
                nextButton.detect(msg);
                if (nextButton.status != 2) continue;

                std::array<char, 64> hs{}, ws{}, ns{}, xs{};
                heiinput.gettext(static_cast<int>(hs.size()), hs.data());
                widinput.gettext(static_cast<int>(ws.size()), ws.data());
                const auto nh = parseInteger(hs.data());
                const auto nw = parseInteger(ws.data());
                const bool hOK = nh && *nh >= 1 && *nh <= MAX_MAP_SIZE;
                const bool wOK = nw && *nw >= 1 && *nw <= MAX_MAP_SIZE;
                if (!hOK || !wOK) {
                    error = L"Height and width must be between 1 and 100.";
                } else if (mapSelected == MAP_CITY_ID) {
                    amninput.gettext(static_cast<int>(ns.size()), ns.data());
                    amxinput.gettext(static_cast<int>(xs.size()), xs.data());
                    const auto nmin = parseInteger(ns.data());
                    const auto nmax = parseInteger(xs.data());
                    if (!nmin || !nmax) {
                        error = L"Army limits must be whole numbers.";
                    } else if (*nmin > *nmax) {
                        error = L"Minimum army cannot exceed maximum army.";
                    } else {
                        height = *nh, width = *nw;
                        armymin = *nmin, armymax = *nmax;
                        done = true;
                    }
                } else {
                    height = *nh, width = *nw;
                    done = true;
                }
                nextButton.status = 1;
                if (done) break;
            }
            if (done) break;

            cleardevice();
            draw::accentBar(int(60 * zx), int(36 * zy), int(5 * zx),
                            int(36 * zy), theme::primary);
            settextjustify(LEFT_TEXT, TOP_TEXT);
            setcolor(theme::text);
            setfont(-int(37 * zy), 0, LGset::app::config.mainFontName.c_str());
            xyprintf(int(80 * zx), int(24 * zy), "Map setup");
            setcolor(theme::textMuted);
            setfont(-int(17 * zy), 0, LGset::app::config.mainFontName.c_str());
            xyprintf(int(81 * zx), int(68 * zy),
                     "Review the map and adjust its generation parameters.");

            draw::strokeRoundRect(int(40 * zx), int(112 * zy), int(680 * zx),
                                  int(470 * zy), int(22 * z), theme::border, 1);
            draw::strokeRoundRect(int(740 * zx), int(112 * zy), int(820 * zx),
                                  int(470 * zy), int(22 * z), theme::border, 1);

            const MapInfoS& mi = mapInfo[mapSelected];
            setcolor(theme::primary);
            setfont(-int(18 * zy), 0, LGset::app::config.mainFontName.c_str());
            xyprintf(int(70 * zx), int(132 * zy), "MAP DETAILS");

            setcolor(theme::text);
            setfont(-int(34 * zy), 0, LGset::app::config.mainFontName.c_str());
            if (textwidth(mi.chineseName.c_str()) > int(610 * zx))
                setfont(-int(26 * zy), 0, LGset::app::config.mainFontName.c_str());
            xyprintf(int(70 * zx), int(162 * zy), L"%ls", mi.chineseName.c_str());
            setcolor(theme::textMuted);
            setfont(-int(20 * zy), 0, LGset::app::config.mainFontName.c_str());
            xyprintf(int(70 * zx), int(210 * zy), L"%ls", mi.englishName.c_str());
            setcolor(theme::border);
            setlinewidth(1);
            line(int(70 * zx), int(244 * zy), int(690 * zx), int(244 * zy));

            setcolor(theme::textMuted);
            setfont(-int(21 * zy), 0, LGset::app::config.mainFontName.c_str());
            xyprintf(int(70 * zx), int(262 * zy), L"Author: %ls",
                     mi.author.c_str());
            xyprintf(int(70 * zx), int(296 * zy), L"Size: %d × %d", mi.height,
                     mi.width);
            xyprintf(int(70 * zx), int(330 * zy), L"General Count: %d",
                     mi.generalCount);
            xyprintf(int(70 * zx), int(364 * zy), L"Plain Count: %d",
                     mi.plainCount);
            xyprintf(int(70 * zx), int(398 * zy), L"City Count: %d",
                     mi.cityCount);
            xyprintf(int(70 * zx), int(432 * zy), L"Mountain Count: %d",
                     mi.mountainCount);
            xyprintf(int(70 * zx), int(466 * zy), L"Swamp Count: %d",
                     mi.swampCount);

            setcolor(theme::primary);
            setfont(-int(18 * zy), 0, LGset::app::config.mainFontName.c_str());
            xyprintf(int(770 * zx), int(132 * zy), "GENERATION PARAMETERS");

            setcolor(theme::text);
            setfont(-int(25 * zy), 0, LGset::app::config.mainFontName.c_str());
            xyprintf(int(770 * zx), int(181 * zy), L"Height   (1 - 100)");
            xyprintf(int(770 * zx), int(251 * zy), L"Width    (1 - 100)");
            if (mapSelected == MAP_CITY_ID) {
                xyprintf(int(770 * zx), int(321 * zy), L"Minimum army");
                xyprintf(int(770 * zx), int(391 * zy), L"Maximum army");
            }
            setcolor(theme::textMuted);
            setfont(-int(16 * zy), 0, LGset::app::config.mainFontName.c_str());
            if (mapSelected == MAP_CITY_ID)
                xyprintf(int(770 * zx), int(455 * zy),
                         "Army values are used for every city on this map.");
            else
                xyprintf(int(770 * zx), int(455 * zy),
                         "This map will be generated from your settings.");
            if (!error.empty()) {
                setcolor(theme::danger);
                setfont(-int(19 * zy), 0, LGset::app::config.mainFontName.c_str());
                xyprintf(int(770 * zx), int(498 * zy), L"%ls", error.c_str());
            }
            nextButton.display();
            heiinput.drawThemeBorder();
            widinput.drawThemeBorder();
            if (mapSelected == MAP_CITY_ID) {
                amninput.drawThemeBorder();
                amxinput.drawThemeBorder();
            }
            LGnotice::paint();
        }

        heiinput.visible(false);
        widinput.visible(false);
        amninput.visible(false);
        amxinput.visible(false);
        settextjustify(LEFT_TEXT, TOP_TEXT);

        auto generateMap = [&]() {
            switch (mapSelected) {
                case MAP_RANDOM_ID:   createRandomMap(height, width); break;
                case MAP_STANDARD_ID: createStandardMap(height, width); break;
                case MAP_SP_MAZE_ID:  createMazeMap(height, width, 0, 0); break;
                case MAP_MR_MAZE_ID:  createMazeMap(height, width, 2, 0); break;
                case MAP_SP_SMAZE_ID: createMazeMap(height, width, 0, 1); break;
                case MAP_MR_SMAZE_ID: createMazeMap(height, width, 2, 1); break;
                case MAP_CITY_ID:
                    createFullCityMap(height, width, armymin, armymax, optionPlayerCount);
                    break;
                case MAP_PLAIN_ID:
                    createFullPlainMap(height, width, optionPlayerCount);
                    break;
            }
        };
        // Generate before opening the setup screen so it can show a real
        // preview.  The two player-count dependent generators re-run through
        // refreshPreview whenever the setup screen changes the count.
        optionPlayerCount = LGset::app::config.defaultPlayerNum;
        generateMap();
        std::function<void()> refreshPreview;
        if (mapSelected == MAP_CITY_ID || mapSelected == MAP_PLAIN_ID)
            refreshPreview = [&]() { generateMap(); };
        importGameConfig(true, refreshPreview);
        return;
    }

    readMap(mapSelected);
    importGameConfig(true);
    settextjustify(LEFT_TEXT, TOP_TEXT);
}

/**
 * @brief Rebuild the small map preview and its terrain tile counts.
 */
void paintMapPreview(PIMAGE img, int width, int height,
                     std::span<int, 8> terrainCounts) {
    for (int i = 0; i < 8; ++i) terrainCounts[i] = 0;
    if (!img || width <= 0 || height <= 0 || mapH <= 0 || mapW <= 0) return;
    ege::setbkcolor(theme::bg, img);
    ege::cleardevice(img);
    const double sx = double(width) / mapW;
    const double sy = double(height) / mapH;
    for (int i = 1; i <= mapH; ++i) {
        const int y0 = int((i - 1) * sy);
        int y1 = int(i * sy);
        if (y1 <= y0) y1 = y0 + 1;
        if (y1 > height) y1 = height;
        for (int j = 1; j <= mapW; ++j) {
            const int x0 = int((j - 1) * sx);
            int x1 = int(j * sx);
            if (x1 <= x0) x1 = x0 + 1;
            if (x1 > width) x1 = width;
            const Tile& cell = gameMap[i][j];
            const int t = int(cell.type);
            if (t >= 0 && t < 8) ++terrainCounts[t];
            color_t c;
            if (cell.player > 0)
                c = playerInfo[cell.player].color;
            else {
                switch (t) {
                    case 0:
                        c = theme::mix(theme::panel, theme::text, 62);
                        break;
                    case 1:
                        c = theme::mix(theme::panel, theme::success, 150);
                        break;
                    case 2: c = theme::textMuted; break;
                    case 3: c = theme::primary; break;
                    case 4: c = theme::warning; break;
                    case 5:
                        c = theme::mix(theme::warning, theme::panel, 110);
                        break;
                    case 6:  c = theme::primaryHi; break;
                    case 7:  c = theme::primaryLo; break;
                    default: c = theme::border; break;
                }
            }
            ege::setfillcolor(c, img);
            ege::bar(x0, y0, x1 - 1, y1 - 1, img);
        }
    }
}

void importGameConfig(bool hasPreview, std::function<void()> refreshPreview) {
    ThemedEdit speedBox;
    button::Rect speedSubmit;
    button::Rect plCntBox[20]; /* 2~16 */
    button::Rect checkBox[20]; /* 1~16 */
    button::Rect checkOA;
    button::Rect gameBox;
    optionPlayerCount = LGset::app::config.defaultPlayerNum;
    optionGameSpeed = LGset::app::config.defaultSpeed;
    cheatCode = 0b00000000000000010;

    const double zx = windowData.zoomX, zy = windowData.zoomY;
    const double z = min(zx, zy);
    const int chipW = int(68 * zx), chipH = int(46 * zy);

    std::array<int, 8> tileCount{};
    const bool importedMap = hasPreview && mapSelected == 0;
    const wstring mapName =
        importedMap ? wstring(L"Imported map") : mapInfo[mapSelected].chineseName;
    const wstring mapEng =
        importedMap ? wstring(L"Custom map") : mapInfo[mapSelected].englishName;
    const wstring mapAuth =
        importedMap ? wstring(L"") : mapInfo[mapSelected].author;
    const int shownH = hasPreview ? mapH : mapInfo[mapSelected].height;
    const int shownW = hasPreview ? mapW : mapInfo[mapSelected].width;

    PIMAGE previewImg = nullptr;
    const int thumbW = int(128 * zx), thumbH = int(128 * zy);
    if (hasPreview && mapH > 0 && mapW > 0) {
        previewImg = ege::newimage(thumbW, thumbH);
        paintMapPreview(previewImg, thumbW, thumbH, tileCount);
    } else if (hasPreview) {
        for (int i = 1; i <= mapH; ++i)
            for (int j = 1; j <= mapW; ++j) {
                const int t = int(gameMap[i][j].type);
                if (t >= 0 && t < 8) ++tileCount[t];
            }
    }
    int maxPlayers =
        mapInfo[mapSelected].generalCount + mapInfo[mapSelected].plainCount;
    if (importedMap) maxPlayers = tileCount[3] + tileCount[0];
    int previewPlayers = optionPlayerCount;
    for (int i = 2; i <= 16; ++i) {
        int rowNum = (i - 2) / 8;
        int colNum = (i - 2) % 8;
        plCntBox[i]
            .size(chipW, chipH)
            .move(int((62 + 76 * colNum) * zx), int((175 + 54 * rowNum) * zy))
            .textalign(CENTER_TEXT, CENTER_TEXT)
            .fontname(LGset::app::config.mainFontName.c_str())
            .fontsize(int(24 * zy), 0)
            .bgcolor(theme::panel)
            .textcolor(theme::text)
            .radius(int(10 * z))
            .frame(1)
            .addtext(to_wstring(i));
        plCntBox[i].enableButtonShadow = false;
        plCntBox[i].enableTextShadow = false;
    }
    speedSubmit.size(int(118 * zx), int(48 * zy))
        .move(int(338 * zx), int(386 * zy))
        .textalign(CENTER_TEXT, CENTER_TEXT)
        .fontname(LGset::app::config.mainFontName.c_str())
        .fontsize(int(23 * zy), 0)
        .bgcolor(theme::primary)
        .textcolor(theme::bg)
        .radius(int(10 * z))
        .frame(1)
        .addtext(L"Apply");
    speedSubmit.enableButtonShadow = false;
    speedSubmit.enableTextShadow = false;
    speedBox.create();
    speedBox.move(int(62 * zx), int(386 * zy));
    speedBox.size(int(258 * zx), int(48 * zy));
    speedBox.setbgcolor(theme::panelHi);
    speedBox.setcolor(theme::text);
    speedBox.setfont(int(30 * zy), 0, LGset::app::config.mainFontName.c_str());
    speedBox.visible(true);
    speedBox.settext(to_string(optionGameSpeed).c_str());
    speedBox.useThemeBorder(int(8 * z));

    for (int i = 1; i <= 16; ++i) {
        int rowNum = (i - 1) / 4;
        int colNum = (i - 1) % 4;
        checkBox[i]
            .addtext(playerInfo[i].name)
            .textalign(CENTER_TEXT, CENTER_TEXT)
            .fontname(LGset::app::config.mainFontName.c_str())
            .fontsize(int(22 * zy), 0)
            .size(int(158 * zx), int(54 * zy))
            .move(int((820 + 170 * colNum) * zx), int((186 + 70 * rowNum) * zy))
            .radius(int(12 * z));
        checkBox[i].enableButtonShadow = false;
        checkBox[i].enableTextShadow = false;
    }
    checkOA.size(int(670 * zx), int(56 * zy))
        .move(int(820 * zx), int(470 * zy))
        .addtext(L"Crystal Clear")
        .textalign(CENTER_TEXT, CENTER_TEXT)
        .fontname(LGset::app::config.mainFontName.c_str())
        .fontsize(int(24 * zy), 0)
        .radius(int(12 * z));
    checkOA.enableButtonShadow = false;
    checkOA.enableTextShadow = false;
    gameBox.size(int(250 * zx), int(64 * zy))
        .move(int(1300 * zx), int(790 * zy))
        .addtext(L"Start game")
        .textalign(CENTER_TEXT, CENTER_TEXT)
        .fontname(LGset::app::config.mainFontName.c_str())
        .fontsize(int(30 * zy), 0)
        .bgcolor(theme::primary)
        .textcolor(theme::bg)
        .radius(int(16 * z))
        .frame(1);
    gameBox.enableTextShadow = false;

    setbkmode(TRANSPARENT);
    setbkcolor(bgColor);
    setbkcolor_f(bgColor);
    delay_ms(0);
    for (; is_run(); delay_fps(120)) {
        while (mousemsg()) {
            mouse_msg msg = getmouse();
            for (int i = 2; i <= 16; ++i) plCntBox[i].detect(msg);
            for (int i = 1; i <= 16; ++i) checkBox[i].detect(msg);
            checkOA.detect(msg);
            gameBox.detect(msg);
            speedSubmit.detect(msg);

            for (int i = 2; i <= 16; ++i) {
                if (plCntBox[i].status == 2) {
                    optionPlayerCount = i;
                    plCntBox[i].status = 1;
                }
            }
            optionPlayerCount = min(optionPlayerCount, maxPlayers);
            for (int i = 1; i <= optionPlayerCount; ++i) {
                if (checkBox[i].status == 2) {
                    cheatCode &= (((1 << optionPlayerCount) - 1) << 1);
                    cheatCode ^= (1 << i);
                    checkBox[i].status = 1;
                }
            }
            if (checkOA.status == 2) {
                if (cheatCode != 1048575)
                    cheatCode = 1048575;
                else
                    cheatCode = 0b0000000000010;
                checkOA.status = 1;
            }
            if (speedSubmit.status == 2) {
                std::array<char, 105> s{};
                speedBox.gettext(static_cast<int>(s.size()), s.data());
                int t = optionGameSpeed;
                const auto speed = parseInteger(s.data());
                if (speed)
                    optionGameSpeed = *speed;
                else
                    optionGameSpeed = t;
                if (optionGameSpeed <= 0 || optionGameSpeed > MAX_GAME_SPEED)
                    optionGameSpeed = t;
                speedSubmit.status = 1;
            }
            if (gameBox.status == 2) return;
        }
        optionPlayerCount = min(optionPlayerCount, maxPlayers);

        if (optionPlayerCount != previewPlayers) {
            previewPlayers = optionPlayerCount;
            if (refreshPreview && previewImg) {
                refreshPreview();
                paintMapPreview(previewImg, thumbW, thumbH, tileCount);
            }
        }
        cleardevice();
        speedBox.drawThemeBorder();
        // Section outlines.  Text is drawn directly on the window, so the
        // panels stay unfilled to keep the opaque text backdrop invisible.
        draw::strokeRoundRect(int(40 * zx), int(112 * zy), int(730 * zx),
                              int(416 * zy), int(22 * z), theme::border, 1);
        draw::strokeRoundRect(int(790 * zx), int(112 * zy), int(760 * zx),
                              int(466 * zy), int(22 * z), theme::border, 1);
        draw::strokeRoundRect(int(40 * zx), int(590 * zy), int(1510 * zx),
                              int(184 * zy), int(22 * z), theme::border, 1);

        // Map metadata and thumbnail.
        const int thumbX = int(62 * zx), thumbY = int(632 * zy);
        setcolor(theme::primary);
        setfont(-int(18 * zy), 0, LGset::app::config.mainFontName.c_str());
        xyprintf(int(62 * zx), int(602 * zy), "MAP");
        if (previewImg) {
            draw::fillRoundRect(thumbX - int(4 * zx), thumbY - int(4 * zy),
                                thumbW + int(8 * zx), thumbH + int(8 * zy),
                                int(9 * z), theme::bg, nullptr);
            ege::putimage(nullptr, thumbX, thumbY, previewImg);
            draw::strokeRoundRect(thumbX - int(3 * zx), thumbY - int(3 * zy),
                                  thumbW + int(6 * zx), thumbH + int(6 * zy),
                                  int(8 * z), theme::border, 1);
        } else {
            draw::fillRoundRect(thumbX, thumbY, thumbW, thumbH, int(8 * z),
                                theme::panel, nullptr);
            settextjustify(CENTER_TEXT, CENTER_TEXT);
            setcolor(theme::textMuted);
            setfont(-int(16 * zy), 0, LGset::app::config.mainFontName.c_str());
            xyprintf(thumbX + thumbW / 2, thumbY + thumbH / 2,
                     "No preview available");
            settextjustify(LEFT_TEXT, TOP_TEXT);
        }

        settextjustify(LEFT_TEXT, TOP_TEXT);
        setcolor(theme::text);
        setfont(-int(30 * zy), 0, LGset::app::config.mainFontName.c_str());
        xyprintf(int(216 * zx), int(597 * zy), L"%ls", mapName.c_str());
        wstring subline = mapEng;
        if (!mapAuth.empty()) subline += L"  ·  " + mapAuth;
        setcolor(theme::textMuted);
        setfont(-int(18 * zy), 0, LGset::app::config.mainFontName.c_str());
        xyprintf(int(217 * zx), int(638 * zy), L"%ls", subline.c_str());
        setcolor(theme::text);
        setfont(-int(20 * zy), 0, LGset::app::config.mainFontName.c_str());
        xyprintf(int(217 * zx), int(683 * zy),
                 L"General %d   Plain %d   City %d   Mountain %d", tileCount[3],
                 tileCount[0], tileCount[4], tileCount[2]);
        xyprintf(int(217 * zx), int(717 * zy),
                 L"Swamp %d   Desert %d   Lookout %d   Observatory %d   Size "
                 L"%d × %d",
                 tileCount[1], tileCount[5], tileCount[6], tileCount[7], shownH,
                 shownW);
        setcolor(theme::textMuted);
        setfont(-int(15 * zy), 0, LGset::app::config.mainFontName.c_str());
        if (mapSelected > 0 && mapSelected < 9)
            xyprintf(int(217 * zx), int(748 * zy),
                     "Procedural map preview, generated from your settings.");

        draw::accentBar(int(62 * zx), int(36 * zy), int(5 * zx), int(36 * zy),
                        theme::primary);
        settextjustify(LEFT_TEXT, TOP_TEXT);
        setcolor(theme::text);
        setfont(-int(37 * zy), 0, LGset::app::config.mainFontName.c_str());
        xyprintf(int(80 * zx), int(24 * zy), "Match setup");
        setcolor(theme::textMuted);
        setfont(-int(17 * zy), 0, LGset::app::config.mainFontName.c_str());
        xyprintf(
            int(81 * zx), int(68 * zy),
            "Choose players, speed and visibility before the game starts.");

        setcolor(theme::primary);
        setfont(-int(18 * zy), 0, LGset::app::config.mainFontName.c_str());
        xyprintf(int(62 * zx), int(130 * zy), "PLAYERS");
        setcolor(theme::textMuted);
        setfont(-int(16 * zy), 0, LGset::app::config.mainFontName.c_str());
        xyprintf(int(62 * zx), int(153 * zy),
                 "Choose how many players take part in this match.");
        setcolor(theme::text);
        setfont(-int(21 * zy), 0, LGset::app::config.mainFontName.c_str());
        xyprintf(int(62 * zx), int(288 * zy), "Current Count: %d", optionPlayerCount);

        setcolor(theme::primary);
        setfont(-int(18 * zy), 0, LGset::app::config.mainFontName.c_str());
        xyprintf(int(62 * zx), int(334 * zy), "GAME SPEED");
        setcolor(theme::textMuted);
        setfont(-int(16 * zy), 0, LGset::app::config.mainFontName.c_str());
        xyprintf(int(62 * zx), int(358 * zy),
                 "Higher is faster. Valid range: 1 - 1000.");
        setcolor(theme::text);
        setfont(-int(21 * zy), 0, LGset::app::config.mainFontName.c_str());
        xyprintf(int(62 * zx), int(456 * zy), "Current Speed: %d", optionGameSpeed);

        setcolor(theme::primary);
        setfont(-int(18 * zy), 0, LGset::app::config.mainFontName.c_str());
        xyprintf(int(820 * zx), int(130 * zy), "VISIBLE PLAYERS");
        setcolor(theme::textMuted);
        setfont(-int(16 * zy), 0, LGset::app::config.mainFontName.c_str());
        xyprintf(int(820 * zx), int(153 * zy),
                 "Click a player to toggle whether you can see them.");
        setcolor(theme::textMuted);
        xyprintf(int(820 * zx), int(545 * zy),
                 "Crystal Clear selects every player at once.");
        setcolor(theme::textMuted);
        setfont(-int(16 * zy), 0, LGset::app::config.mainFontName.c_str());
        xyprintf(int(62 * zx), int(816 * zy),
                 "Select the number of players and the visibility, then press "
                 "Start game.");

        for (int i = 2; i <= 16; ++i) {
            const bool selected = i == optionPlayerCount;
            plCntBox[i]
                .bgcolor(selected ? theme::primary : theme::panel)
                .textcolor(selected ? theme::bg : theme::text)
                .framecolor(false, selected ? theme::primaryHi : theme::border);
            plCntBox[i].display();
        }
        speedSubmit.display();
        for (int i = 1; i <= optionPlayerCount; ++i) {
            const bool on = (cheatCode >> i) & 1;
            const color_t pc = playerInfo[i].color;
            checkBox[i]
                .bgcolor(on ? pc : theme::panel)
                .textcolor(on ? theme::onColor(pc) : theme::text)
                .framecolor(false, on ? theme::primaryHi
                                      : theme::mix(theme::border, pc, 80));
            checkBox[i].display();
        }
        const bool all = cheatCode == 1048575;
        checkOA.bgcolor(all ? theme::primary : theme::panel)
            .textcolor(all ? theme::bg : theme::text)
            .framecolor(false, all ? theme::primaryHi : theme::border);
        checkOA.display();
        gameBox.display();
        LGnotice::paint();
    }
}

void init() {
    blockHeight = 22 * windowData.zoomY;
    blockWidth = 22 * windowData.zoomX;
    blockHeight = blockWidth = min(blockHeight, blockWidth);
    windowData.widthPerBlock = blockWidth;
    windowData.heightPerBlock = blockHeight;
    setbkmode(TRANSPARENT);
    uiImages[1] = newimage();
    getimage(uiImages[1], "PNG", "IMAGE_CITY");
    // imageOperation::zoom(uiImages[1], windowData.heightPerBlock,
    // windowData.widthPerBlock);
    uiImages[2] = newimage();
    getimage(uiImages[2], "PNG", "IMAGE_CROWN");
    // imageOperation::zoom(uiImages[2], windowData.heightPerBlock,
    // windowData.widthPerBlock);
    uiImages[3] = newimage();
    getimage(uiImages[3], "PNG", "IMAGE_MOUNTAIN");
    // imageOperation::zoom(uiImages[3], windowData.heightPerBlock,
    // windowData.widthPerBlock);
    uiImages[4] = newimage();
    getimage(uiImages[4], "PNG", "IMAGE_SWAMP");
    // imageOperation::zoom(uiImages[4], windowData.heightPerBlock,
    // windowData.widthPerBlock);
    uiImages[5] = newimage();
    getimage(uiImages[5], "PNG", "IMAGE_OBSTACLE");
    // imageOperation::zoom(uiImages[5], windowData.heightPerBlock,
    // windowData.widthPerBlock);
    uiImages[6] = newimage();
    getimage(uiImages[6], "PNG", "IMAGE_CURRENTON");
    // imageOperation::zoom(uiImages[6], windowData.heightPerBlock,
    // windowData.widthPerBlock);
    uiImages[7] = newimage();
    getimage(uiImages[7], "PNG", "IMAGE_ERASE");
    uiImages[8] = newimage();
    getimage(uiImages[8], "PNG", "IMAGE_LIGHT");
    uiImages[9] = newimage();
    getimage(uiImages[9], "PNG", "IMAGE_OPTIONS");
    uiImages[10] = newimage();
    getimage(uiImages[10], "PNG", "IMAGE_GITHUB");
    uiImages[11] = newimage();
    getimage(uiImages[11], "PNG", "IMAGE_DESERT");
    uiImages[12] = newimage();
    getimage(uiImages[12], "PNG", "IMAGE_LOOKOUT");
    uiImages[13] = newimage();
    getimage(uiImages[13], "PNG", "IMAGE_OBSERVATORY");
    for (int i = 1; i <= 10; i++) ege_enable_aa(true, uiImages[i]);
    ege_enable_aa(true);
    setbkcolor(bgColor);
    setbkcolor_f(bgColor);
    cleardevice();
}

void initPages() {
    page::Item tmp;  // temp variable for items

    // settings page
    p_config.size(zoomX(1600), zoomY(900))
        .move(zoomX(0), zoomY(0))
        .dSize(zoomX(1600), zoomY(900))
        .setBgColor(LGGraphics::bgColor);
    {
        PIMAGE bg = newimage(zoomX(1600), zoomY(900));
        ege::setbkcolor(LGGraphics::bgColor, bg);
        ege::setbkcolor_f(LGGraphics::bgColor, bg);
        ege::cleardevice(bg);
        draw::strokeRoundRect(zoomX(70), zoomY(108), zoomX(640), zoomY(330),
                              zoomX(22), theme::border, 1, bg);
        draw::strokeRoundRect(zoomX(740), zoomY(108), zoomX(820), zoomY(392),
                              zoomX(22), theme::border, 1, bg);
        page::Item backgroundItem;
        backgroundItem.iType = page::ItemType::SUBIMAGE;
        backgroundItem.locX = 0;
        backgroundItem.locY = 0;
        backgroundItem.info.subImage = bg;
        p_config.addItem(backgroundItem);
    }
    tmp.iType = page::ItemType::TEXT_LINE;
    tmp.info.lText = new text::Line;
    tmp.locX = zoomX(100);
    tmp.locY = zoomY(20);
    tmp.downLoc();
    tmp.info.lText->push_back(
        text::Single(WHITE, L"Settings", LGset::app::config.mainFontName, -zoomY(50), 0));
    p_config.addItem(tmp);
    tmp.iType = page::ItemType::TEXT_LINE;
    tmp.info.lText = new text::Line;
    tmp.locX = zoomX(100);
    tmp.locY = zoomY(80);
    tmp.downLoc();
    tmp.info.lText->push_back(
        text::Single(theme::textMuted,
                     L"Tune rules and modifiers. Press Esc to save and return.",
                     LGset::app::config.mainFontName, -zoomY(18), 0));
    p_config.addItem(tmp);
    tmp.iType = page::ItemType::CHKBOX_RECT_WITH_TEXT;
    tmp.info.cBText = new checkbox::RectWithText;
    tmp.locX = zoomX(100);
    tmp.locY = zoomY(120);
    tmp.downLoc();
    tmp.info.cBText->bgColor = LGGraphics::bgColor;
    tmp.info.cBText->boxText.push_back(
        text::Single(WHITE, L"Enable god power (originated from v1.0.0 bug)",
                     LGset::app::config.mainFontName, -zoomY(20), 0));
    tmp.info.cBText->checkBox.size(zoomX(20), zoomY(20))
        .frame(2)
        .variable(&LGset::game::config.enableGodPower)
        .bgcolor(bgColor)
        .fillcolor(theme::primary)
        .framecolor(theme::border);
    tmp.info.cBText->blankWidth = zoomX(10);
    p_config.addItem(tmp);
    tmp.iType = page::ItemType::CHKBOX_RECT_WITH_TEXT;
    tmp.info.cBText = new checkbox::RectWithText;
    tmp.locX = zoomX(100);
    tmp.locY = zoomY(150);
    tmp.downLoc();
    tmp.info.cBText->bgColor = LGGraphics::bgColor;
    tmp.info.cBText->boxText.push_back(
        text::Single(WHITE, L"Enable gong sound when starting game",
                     LGset::app::config.mainFontName, -zoomY(20), 0));
    tmp.info.cBText->checkBox.size(zoomX(20), zoomY(20))
        .frame(2)
        .variable(&LGset::app::config.enableGongSound)
        .bgcolor(bgColor)
        .fillcolor(theme::primary)
        .framecolor(theme::border);
    tmp.info.cBText->blankWidth = zoomX(10);
    p_config.addItem(tmp);
    tmp.iType = page::ItemType::CHKBOX_RECT_WITH_TEXT;
    tmp.info.cBText = new checkbox::RectWithText;
    tmp.locX = zoomX(100);
    tmp.locY = zoomY(180);
    tmp.downLoc();
    tmp.info.cBText->bgColor = LGGraphics::bgColor;
    tmp.info.cBText->boxText.push_back(text::Single(
        WHITE, L"Enable analysis in game", LGset::app::config.mainFontName, -zoomY(20), 0));
    tmp.info.cBText->checkBox.size(zoomX(20), zoomY(20))
        .frame(2)
        .variable(&LGset::app::config.enableAnalysisInGame)
        .bgcolor(bgColor)
        .fillcolor(theme::primary)
        .framecolor(theme::border);
    tmp.info.cBText->blankWidth = zoomX(10);
    p_config.addItem(tmp);
    tmp.iType = page::ItemType::TEXT_VARINT;
    tmp.info.vIText =
        new text::VarInt(&LGset::game::config.gameMode, WHITE, L"Game Mode: ",
                         LGset::app::config.mainFontName, -zoomY(20), 0);
    tmp.locX = zoomX(100);
    tmp.locY = zoomY(210);
    tmp.downLoc();
    p_config.addItem(tmp);
    tmp.iType = page::ItemType::BUTTON_CIRC;
    tmp.info.cButton = new button::Circ;
    tmp.locX = zoomX(260);
    tmp.locY = zoomY(225);  // centre
    tmp.downLoc();
    tmp.info.cButton->radius(zoomY(15));
    tmp.info.cButton->addtext(L"0")
        .bgcolor(LGGraphics::mainColor)
        .textcolor(WHITE)
        .fontsize(zoomY(20), 0)
        .textalign(CENTER_TEXT, CENTER_TEXT)
        .fontname(LGset::app::config.mainFontName);
    tmp.info.cButton->enableShadow = true;
    tmp.info.cButton->enableTextShadow = false;
    tmp.info.cButton->enableButtonShadow = false;
    tmp.info.cButton->event([&]() -> void { LGset::game::config.gameMode = 0; });
    p_config.addItem(tmp);
    tmp.info.cButton = new button::Circ;
    tmp.locX = zoomX(300);
    tmp.locY = zoomY(225);  // centre
    tmp.downLoc();
    tmp.info.cButton->radius(zoomY(15));
    tmp.info.cButton->addtext(L"1")
        .bgcolor(LGGraphics::mainColor)
        .textcolor(WHITE)
        .fontsize(zoomY(20), 0)
        .textalign(CENTER_TEXT, CENTER_TEXT)
        .fontname(LGset::app::config.mainFontName);
    tmp.info.cButton->enableShadow = true;
    tmp.info.cButton->enableTextShadow = false;
    tmp.info.cButton->enableButtonShadow = false;
    tmp.info.cButton->event([&]() -> void { LGset::game::config.gameMode = 1; });
    p_config.addItem(tmp);
    tmp.info.cButton = new button::Circ;
    tmp.locX = zoomX(340);
    tmp.locY = zoomY(225);  // centre
    tmp.downLoc();
    tmp.info.cButton->radius(zoomY(15));
    tmp.info.cButton->addtext(L"2")
        .bgcolor(LGGraphics::mainColor)
        .textcolor(WHITE)
        .fontsize(zoomY(20), 0)
        .textalign(CENTER_TEXT, CENTER_TEXT)
        .fontname(LGset::app::config.mainFontName);
    tmp.info.cButton->enableShadow = true;
    tmp.info.cButton->enableTextShadow = false;
    tmp.info.cButton->enableButtonShadow = false;
    tmp.info.cButton->event([&]() -> void { LGset::game::config.gameMode = 2; });
    p_config.addItem(tmp);
    tmp.iType = page::ItemType::TEXT_LINE;
    tmp.info.lText = new text::Line;
    tmp.locX = zoomX(800);
    tmp.locY = zoomY(110);
    tmp.downLoc();
    tmp.info.lText->push_back(
        text::Single(WHITE, L"Modifiers", LGset::app::config.mainFontName, -zoomY(35), 0));
    p_config.addItem(tmp);
    tmp.iType = page::ItemType::CHKBOX_RECT_WITH_TEXT;
    tmp.info.cBText = new checkbox::RectWithText;
    tmp.locX = zoomX(800);
    tmp.locY = zoomY(170);
    tmp.downLoc();
    tmp.info.cBText->bgColor = LGGraphics::bgColor;
    tmp.info.cBText->boxText.push_back(
        text::Single(WHITE, L"Leapfrog", LGset::app::config.mainFontName, -zoomY(20), 0));
    tmp.info.cBText->checkBox.size(zoomX(20), zoomY(20))
        .frame(2)
        .variable(&LGset::game::config.modifier.Leapfrog)
        .bgcolor(bgColor)
        .fillcolor(theme::primary)
        .framecolor(theme::border);
    tmp.info.cBText->blankWidth = zoomX(10);
    p_config.addItem(tmp);
    tmp.iType = page::ItemType::CHKBOX_RECT_WITH_TEXT;
    tmp.info.cBText = new checkbox::RectWithText;
    tmp.locX = zoomX(800);
    tmp.locY = zoomY(200);
    tmp.downLoc();
    tmp.info.cBText->bgColor = LGGraphics::bgColor;
    tmp.info.cBText->boxText.push_back(
        text::Single(theme::textMuted, L"City-State (unavailable)",
                     LGset::app::config.mainFontName, -zoomY(20), 0));
    tmp.info.cBText->checkBox.size(zoomX(20), zoomY(20))
        .frame(2)
        .variable(&LGset::game::config.modifier.CityState)
        .bgcolor(bgColor)
        .fillcolor(theme::primary)
        .framecolor(theme::border);
    tmp.info.cBText->checkBox.enabled = false;
    tmp.info.cBText->blankWidth = zoomX(10);
    p_config.addItem(tmp);
    tmp.iType = page::ItemType::CHKBOX_RECT_WITH_TEXT;
    tmp.info.cBText = new checkbox::RectWithText;
    tmp.locX = zoomX(800);
    tmp.locY = zoomY(230);
    tmp.downLoc();
    tmp.info.cBText->bgColor = LGGraphics::bgColor;
    tmp.info.cBText->boxText.push_back(
        text::Single(WHITE, L"Misty Veil", LGset::app::config.mainFontName, -zoomY(20), 0));
    tmp.info.cBText->checkBox.size(zoomX(20), zoomY(20))
        .frame(2)
        .variable(&LGset::game::config.modifier.MistyVeil)
        .bgcolor(bgColor)
        .fillcolor(theme::primary)
        .framecolor(theme::border);
    tmp.info.cBText->blankWidth = zoomX(10);
    p_config.addItem(tmp);
    tmp.iType = page::ItemType::CHKBOX_RECT_WITH_TEXT;
    tmp.info.cBText = new checkbox::RectWithText;
    tmp.locX = zoomX(800);
    tmp.locY = zoomY(260);
    tmp.downLoc();
    tmp.info.cBText->bgColor = LGGraphics::bgColor;
    tmp.info.cBText->boxText.push_back(
        text::Single(WHITE, L"Silent War", LGset::app::config.mainFontName, -zoomY(20), 0));
    tmp.info.cBText->checkBox.size(zoomX(20), zoomY(20))
        .frame(2)
        .variable(&LGset::game::config.modifier.SilentWar)
        .bgcolor(bgColor)
        .fillcolor(theme::primary)
        .framecolor(theme::border);
    tmp.info.cBText->blankWidth = zoomX(10);
    p_config.addItem(tmp);
    tmp.iType = page::ItemType::CHKBOX_RECT_WITH_TEXT;
    tmp.info.cBText = new checkbox::RectWithText;
    tmp.locX = zoomX(800);
    tmp.locY = zoomY(290);
    tmp.downLoc();
    tmp.info.cBText->bgColor = LGGraphics::bgColor;
    tmp.info.cBText->boxText.push_back(
        text::Single(WHITE, L"Watchtower", LGset::app::config.mainFontName, -zoomY(20), 0));
    tmp.info.cBText->checkBox.size(zoomX(20), zoomY(20))
        .frame(2)
        .variable(&LGset::game::config.modifier.Watchtower)
        .bgcolor(bgColor)
        .fillcolor(theme::primary)
        .framecolor(theme::border);
    tmp.info.cBText->blankWidth = zoomX(10);
    p_config.addItem(tmp);
    tmp.iType = page::ItemType::CHKBOX_RECT_WITH_TEXT;
    tmp.info.cBText = new checkbox::RectWithText;
    tmp.locX = zoomX(800);
    tmp.locY = zoomY(350);
    tmp.downLoc();
    tmp.info.cBText->bgColor = LGGraphics::bgColor;
    tmp.info.cBText->boxText.push_back(text::Single(
        WHITE, L"Neutral Resist", LGset::app::config.mainFontName, -zoomY(20), 0));
    tmp.info.cBText->checkBox.size(zoomX(20), zoomY(20))
        .frame(2)
        .variable(&LGset::game::config.modifier.NeutralResist)
        .bgcolor(bgColor)
        .fillcolor(theme::primary)
        .framecolor(theme::border);
    tmp.info.cBText->blankWidth = zoomX(10);
    p_config.addItem(tmp);
}
}  // namespace LGGraphics

inline int getHeightPerBlock() { return LGGraphics::windowData.heightPerBlock; }

inline int getWidthPerBlock() { return LGGraphics::windowData.widthPerBlock; }

#endif  // LGGRAPHICS_HPP_

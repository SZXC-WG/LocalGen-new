/* This is LGweb.hpp file of LocalGen.                                   */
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

#ifndef LGWEB_HPP_
#define LGWEB_HPP_

#include "LGdef.hpp"

/// Wire protocol version; a mismatch is rejected during the handshake.
constexpr int WEB_PROTOCOL = 2;

bool initSock() {
    WORD w_req = MAKEWORD(2, 2);
    WSADATA wsadata;
    int err = WSAStartup(w_req, &wsadata);

    if (err != 0) failSock |= 1;
    if (LOBYTE(wsadata.wVersion) != 2 || HIBYTE(wsadata.wHighVersion) != 2) {
        failSock |= 2;
        WSACleanup();
        return true;
    }
    return false;
}

void LGserver::zipSendBuf(int viewer) {
    int p = 0, i, j;
    long long k1 = LGgame::curTurn, k2;
    const int code = 1 << viewer;
    sendBuf[p++] = 44;
    sendBuf[p++] = LGgame::playerCnt + CHAR_AD;
    sendBuf[p++] = LGgame::gameSpeed + CHAR_AD;
    sendBuf[p++] = PMod(k1) + CHAR_AD;
    sendBuf[p++] = PMod(k1) + CHAR_AD;
    sendBuf[p++] = PMod(k1) + CHAR_AD;
    sendBuf[p++] = PMod(k1) + CHAR_AD;

    for (i = 1; i <= LGgame::playerCnt; i++) {
        sendBuf[p++] = LGgame::isAlive[i] + CHAR_AD;
        sendBuf[p++] = (i == viewer ? LGgame::playerCoo[i].x : -1) + CHAR_AD;
        sendBuf[p++] = (i == viewer ? LGgame::playerCoo[i].y : -1) + CHAR_AD;
    }

    k1 = mapH, k2 = mapW;
    sendBuf[p++] = PMod(k1) + CHAR_AD;
    sendBuf[p++] = PMod(k1) + CHAR_AD;
    sendBuf[p++] = PMod(k2) + CHAR_AD;
    sendBuf[p++] = PMod(k2) + CHAR_AD;

    for (i = 1; i <= mapH; i++)
        for (j = 1; j <= mapW; j++) {
            const bool seen = isVisible(i, j, code);
            sendBuf[p++] = (seen ? gameMap[i][j].player : 0) + CHAR_AD;
            sendBuf[p] = (gameMap[i][j].type << 2) + ((seen ? 1 : 0) << 1);
            k1 = seen ? gameMap[i][j].army : 0;

            if (k1 < 0) {
                k1 = -k1;
                sendBuf[p++] += CHAR_AD + 1;
            } else
                sendBuf[p++] += CHAR_AD;

            for (k2 = 1; k2 <= 8; k2++) sendBuf[p++] = PMod(k1) + CHAR_AD;
        }
    sendBuf[p] = '\0';
}

void LGserver::sockListen() {
    if (initSock()) return;

    SOCKET listenSocket = socket(AF_INET, SOCK_STREAM, 0);
    SOCKADDR_IN listenAddr;
    listenAddr.sin_family = AF_INET;
    listenAddr.sin_addr.S_un.S_addr = INADDR_ANY;
    listenAddr.sin_port = htons(SKPORT);
    int res = bind(listenSocket, (LPSOCKADDR)&listenAddr, sizeof(listenAddr));

    if (res == SOCKET_ERROR) {
        failSock |= 4;
        WSACleanup();
        return;
    }

    u_long iMode = 1;
    int lis = listen(listenSocket, 20);

    while (1) {
        SOCKET* clientSocket;

        {
            std::lock_guard<std::mutex> mGuard(mLock);
            totSock++;

            if (lisEnd) break;

            clientSocket = &serverSocket[totSock];
        }

        *clientSocket = accept(listenSocket, 0, 0);
        ioctlsocket(*clientSocket, FIONBIO, &iMode);

        {
            std::lock_guard<std::mutex> mGuard(mLock);

            if (lisEnd) break;

            sockCon[totSock] = true;
        }
    }

    closesocket(listenSocket);
    return;
}

void LGserver::procMessage(int sockID) {
    if (sockID < 1 || sockID > LGgame::playerCnt) return;
    if (recvBuf[0] == 43) {
        if (recvBuf[1] == CHAR_AD) {
            sockCon[sockID] = false;
            LGgame::isAlive[sockID] = false;
        } else {
            if (lisEnd)
                sendBuf[1] = CHAR_AD;
            else if (recvBuf[1] - CHAR_AD != WEB_PROTOCOL)
                sendBuf[1] = CHAR_AD + 1;  // version mismatch
            else
                sendBuf[1] = sockID + CHAR_AD;

            sendBuf[0] = 43;
            sendBuf[2] = '\0';
            send(serverSocket[sockID], sendBuf, sizeof(sendBuf), 0);
            if (sendBuf[1] != sockID + CHAR_AD) {
                sockCon[sockID] = false;
                return;
            }
            LGgame::isAlive[sockID] = true;
        }
    } else {
        if (recvBuf[1] != CHAR_AD)
            LGgame::analyzeMove(sockID, recvBuf[1] - CHAR_AD,
                                LGgame::playerCoo[sockID]);
        else
            LGgame::playerCoo[sockID] = {recvBuf[2] - CHAR_AD,
                                         recvBuf[3] - CHAR_AD};
    }
}

void LGserver::sockBroadcast() {
    std::lock_guard<std::mutex> mGuard(mLock);

    for (int i = 1; i < totSock; i++)
        if (sockCon[i]) send(serverSocket[i], sendBuf, sizeof(sendBuf), 0);

    memset(sendBuf, 0, sizeof(sendBuf));
}

void LGserver::sockSendMaps() {
    std::lock_guard<std::mutex> mGuard(mLock);

    for (int i = 1; i < totSock; i++)
        if (sockCon[i] && i <= LGgame::playerCnt) {
            zipSendBuf(i);
            send(serverSocket[i], sendBuf, sizeof(sendBuf), 0);
        }
}

void LGserver::sockCollect() {
    std::lock_guard<std::mutex> mGuard(mLock);

    for (int i = 1; i < totSock; i++)
        if (sockCon[i] && i <= LGgame::playerCnt) {
            int res = recv(serverSocket[i], recvBuf, sizeof(recvBuf), 0);
            if (res > 0) procMessage(i);
            memset(recvBuf, 0, sizeof(recvBuf));
        }
}

int LGserver::GAME() {
    cleardevice();
    setrendermode(RENDER_MANUAL);
    LGGraphics::inputMapData(std::min(900 / mapH, 900 / mapW),
                             std::min(900 / mapH, 900 / mapW), mapH, mapW);
    LGGraphics::init();

    lisEnd = false;
    std::mt19937 mtrd(
        std::chrono::system_clock::now().time_since_epoch().count());
    std::thread th(sockListen);
    th.detach();
    int plCnt = 0, rbCnt = LGgame::playerCnt;
    button::Rect startBox;
    lisCon = true;

    LGgame::initGenerals(LGgame::playerCoo);
    const double szx = LGGraphics::windowData.zoomX;
    const double szy = LGGraphics::windowData.zoomY;
    const double sz = min(szx, szy);
    startBox
        .size(int(240 * szx), int(64 * szy))
        .move(int(680 * szx), int(470 * szy))
        .textalign(CENTER_TEXT, CENTER_TEXT)
        .fontname(LGset::mainFontName.c_str())
        .fontsize(int(30 * szy), 0)
        .radius(int(16 * sz))
        .frame(1)
        .bgcolor(theme::primary)
        .textcolor(theme::bg)
        .addtext(L"Start game")
        .status = 0;

    for (; is_run() && lisCon; delay_fps(60)) {
        {
            std::lock_guard<std::mutex> mGuard(mLock);
            plCnt = totSock - 1;
        }

        rbCnt = LGgame::playerCnt - plCnt;
        cleardevice();
        setbkmode(TRANSPARENT);
        draw::accentBar(int(60 * szx), int(36 * szy), int(5 * szx),
                        int(36 * szy), theme::primary);
        settextjustify(LEFT_TEXT, TOP_TEXT);
        setcolor(theme::text);
        setfont(-int(37 * szy), 0, LGset::mainFontName.c_str());
        xyprintf(int(80 * szx), int(24 * szy), "Hosting a game");
        setcolor(theme::textMuted);
        setfont(-int(17 * szy), 0, LGset::mainFontName.c_str());
        xyprintf(int(81 * szx), int(68 * szy),
                 "Share this computer's address with the players, then start.");
        draw::strokeRoundRect(int(470 * szx), int(180 * szy),
                              int(660 * szx), int(370 * szy), int(22 * sz),
                              theme::border, 1);
        settextjustify(CENTER_TEXT, CENTER_TEXT);
        setcolor(theme::primary);
        setfont(-int(22 * szy), 0, LGset::mainFontName.c_str());
        xyprintf(int(800 * szx), int(230 * szy), "WAITING FOR PLAYERS");
        setcolor(theme::text);
        setfont(-int(58 * szy), 0, LGset::mainFontName.c_str());
        xyprintf(int(800 * szx), int(310 * szy), "%d / %d", plCnt,
                 LGgame::playerCnt);
        setcolor(theme::textMuted);
        setfont(-int(18 * szy), 0, LGset::mainFontName.c_str());
        xyprintf(int(800 * szx), int(390 * szy),
                 "connected players / total seats");
        xyprintf(int(800 * szx), int(420 * szy),
                 "Empty seats are filled by bots when you start.");
        startBox.display();
        settextjustify(LEFT_TEXT, TOP_TEXT);
        sockCollect();

        while (mousemsg()) {
            mouse_msg msg = getmouse();
            startBox.detect(msg);
            if (startBox.status == 2) {
                lisCon = false;
                break;
            }
        }
    }

    {
        std::lock_guard<std::mutex> mGuard(mLock);
        lisEnd = true;
    }

    LGgame::cheatCode = 1048575;

    std::uniform_int_distribution<int> botid_dis(0, 799);
    for (int i = 1; i <= LGgame::playerCnt; ++i) {
        if (i <= plCnt) {
            LGgame::robotId[i] = -100;  // human player, no bot
            continue;
        }
        LGgame::robotId[i] = botid_dis(mtrd);
        LGbot::initBot(i, LGgame::robotId[i]);
    }

    sockSendMaps();
    sendBuf[0] = 42;
    sendBuf[1] = '\0';
    sockBroadcast();
    LGgame::updateMap();
    printMap(LGgame::cheatCode, LGgame::playerCoo[1]);
    LGgame::curTurn = 0;
    bool gameEnd = 0;
    button::Rect fpsbut;
    fpsbut.move(0, 1400 * LGGraphics::windowData.zoomX);
    fpsbut.size(20 * LGGraphics::windowData.zoomY,
                200 * LGGraphics::windowData.zoomX);
    fpsbut.textalign(CENTER_TEXT, CENTER_TEXT);
    fpsbut.fontname(L"Courier New");
    fpsbut.fontsize(20 * LGGraphics::windowData.zoomY, 0);
    fpsbut.bgcolor(RED);
    fpsbut.textcolor(WHITE);
    button::Rect turnbut;
    turnbut.move(0, 1250 * LGGraphics::windowData.zoomX)
        .size(20 * LGGraphics::windowData.zoomY,
              150 * LGGraphics::windowData.zoomX)
        .textalign(CENTER_TEXT, CENTER_TEXT)
        .fontname(L"Courier New")
        .fontsize(20 * LGGraphics::windowData.zoomY, 0)
        .bgcolor(BLUE)
        .textcolor(WHITE);

    flushkey();
    flushmouse();
    LGgame::beginTime = std::chrono::steady_clock::now().time_since_epoch();
    LGgame::inServer = true;

    for (; is_run(); delay_fps(LGgame::gameSpeed)) {
        while (mousemsg()) {
            mouse_msg msg = getmouse();

            if (msg.is_wheel()) LGGraphics::zoomBlocks(msg.wheel);
            /* Server map doesn't need dragging? */
        }

        while (kbmsg()) {
            key_msg ch = getkey();

            if (ch.msg == key_msg_up) continue;
            if (ch.key == 27) {
                MessageBoxW(getHWnd(), wstring(L"YOU QUIT THE GAME.").c_str(),
                            L"EXIT", MB_OK | MB_SYSTEMMODAL);
                closegraph();
                return 0;
            }
        }

        LGgame::updateMap();
        sockCollect();

        for (int i = 1; i <= LGgame::playerCnt; ++i)
            LGgame::playerFocus[i] = LGgame::playerCoo[i];
        LGgame::queueBotMoves(false);

        LGgame::flushMove();
        LGgame::statistics();
        LGgame::applyElimination();
        sockSendMaps();

        /* Server doesn't need a game end tip. */
        // if(!gameEnd) {
        // 	int ed = 0;
        // 	for(int i = 1; i <= LGgame::playerCnt; ++i)
        // 		ed |= (LGgame::isAlive[i] << i);
        // 	if(__builtin_popcount(ed) == 1) {
        // 		MessageBoxW(nullptr,
        // 		            ("PLAYER " + playerInfo[std::__lg(ed)].name + "
        // WON!" + "\n" + 		             "THE game WILL CONTINUE." + "\n" +
        // "YOU CAN PRESS [ESC] TO EXIT.") 		            .c_str(), "game
        // END", MB_OK | MB_SYSTEMMODAL); 		gameEnd = 1;
        // LGgame::cheatCode = 1048575; 		zipSendBuf();
        // sockBroadcast();
        // 	}
        // }

        {
            std::chrono::nanoseconds timePassed =
                std::chrono::steady_clock::now().time_since_epoch() -
                LGgame::beginTime;
            int needFlushToTurn =
                ceil(timePassed.count() / 1000000000.0L * LGgame::gameSpeed);
            int lackTurn = LGgame::curTurn - needFlushToTurn;
            if (lackTurn < 0)
                ;
            else {
                while (lackTurn > 0) {
                    timePassed =
                        std::chrono::steady_clock::now().time_since_epoch() -
                        LGgame::beginTime;
                    needFlushToTurn = ceil(timePassed.count() / 1000000000.0L *
                                           LGgame::gameSpeed);
                    lackTurn = LGgame::curTurn - needFlushToTurn;
                }
                cleardevice();
                printMap(LGgame::cheatCode, LGgame::playerCoo[1]);
                LGgame::ranklist(true);
                LGview::drawHudBar(
                    {LGgame::curTurn, '.', false, true,
                     LGgame::curTurn * 1.0L /
                         (timePassed.count() / 1'000'000'000.0L),
                     LGgame::curTurn * 1.0L /
                         (timePassed.count() / 1'000'000'000.0L)});
            }
        }
    }

    sendBuf[0] = 43;
    sendBuf[1] = CHAR_AD;
    sendBuf[2] = '\0';
    sockBroadcast();
    std::lock_guard<std::mutex> mGuard(mLock);

    for (int i = 1; i < totSock; i++) closesocket(serverSocket[i]);

    return 0;
}

void LGclient::dezipRecvBuf() {
    int p = 1, i, j, k;
    const int newPlayerCnt = recvBuf[p++] - CHAR_AD;
    const int newSpeed = recvBuf[p++] - CHAR_AD;
    if (newPlayerCnt < 1 || newPlayerCnt > MAX_PLAYERS) {
        failSock = 6;
        return;
    }
    LGgame::playerCnt = newPlayerCnt;
    LGgame::gameSpeed = newSpeed;
    LGgame::curTurn = recvBuf[p++] - CHAR_AD;
    LGgame::curTurn += ((recvBuf[p++] - CHAR_AD) << 6);
    LGgame::curTurn += ((recvBuf[p++] - CHAR_AD) << 12);
    LGgame::curTurn += ((recvBuf[p++] - CHAR_AD) << 18);

    for (i = 1; i <= LGgame::playerCnt; i++) {
        LGgame::isAlive[i] = recvBuf[p++] - CHAR_AD;
        LGgame::playerCoo[i].x = recvBuf[p++] - CHAR_AD;
        LGgame::playerCoo[i].y = recvBuf[p++] - CHAR_AD;
    }

    const int newH = (recvBuf[p + 1] - CHAR_AD << 6) + recvBuf[p] - CHAR_AD;
    const int newW = (recvBuf[p + 3] - CHAR_AD << 6) + recvBuf[p + 2] - CHAR_AD;
    if (newH < 1 || newH > MAX_MAP_SIZE || newW < 1 || newW > MAX_MAP_SIZE) {
        failSock = 6;
        return;
    }
    mapH = newH, mapW = newW;
    p += 4;

    for (i = 1; i <= mapH; i++)
        for (j = 1; j <= mapW; j++) {
            gameMap[i][j].player = recvBuf[p++] - CHAR_AD;
            recvBuf[p] -= CHAR_AD;
            bool f = recvBuf[p] & 1;
            recvBuf[p] >>= 1;
            gameMap[i][j].lit = recvBuf[p] & 1;
            recvBuf[p] >>= 1;
            gameMap[i][j].type = recvBuf[p++];
            gameMap[i][j].army = 0;

            for (k = 7; k >= 0; k--)
                gameMap[i][j].army =
                    (gameMap[i][j].army << 6) + recvBuf[p + k] - CHAR_AD;

            gameMap[i][j].army = f ? (-gameMap[i][j].army) : gameMap[i][j].army;
            p += 8;
        }
}

void LGclient::sockConnect() {
    if (initSock()) return;

    clientSocket = socket(AF_INET, SOCK_STREAM, 0);
    SOCKADDR_IN connectAddr;
    connectAddr.sin_family = AF_INET;
    connectAddr.sin_addr.S_un.S_addr = inet_addr(IP);
    connectAddr.sin_port = htons(SKPORT);
    int res =
        connect(clientSocket, (LPSOCKADDR)&connectAddr, sizeof(connectAddr));
    u_long iMode = 1;
    ioctlsocket(clientSocket, FIONBIO, &iMode);

    if (res == SOCKET_ERROR) {
        failSock |= 4;
        WSACleanup();
        return;
    }
    return;
}

void LGclient::sockMessage() {
    std::lock_guard<std::mutex> mGuard(mLock);
    send(clientSocket, sendBuf, sizeof(sendBuf), 0);
    memset(sendBuf, 0, sizeof(sendBuf));
}

void LGclient::procMessage() {
    if (recvBuf[0] == 42)
        lisCon = false;
    else if (recvBuf[0] == 43) {
        if (recvBuf[1] == CHAR_AD) {
            failSock = 5;
            exitExe();
        } else
            playerNumber = recvBuf[1] - CHAR_AD;
    } else
        dezipRecvBuf();
}

bool LGclient::sockCollect() {
    std::lock_guard<std::mutex> mGuard(mLock);
    int res = recv(clientSocket, recvBuf, sizeof(recvBuf), 0);

    if (res > 0) {
        procMessage();
        return true;
    }

    memset(recvBuf, 0, sizeof(recvBuf));
    return false;
}

void LGclient::quitGame() {
    sendBuf[0] = 43;
    sendBuf[1] = CHAR_AD;
    sendBuf[2] = '\0';
    sockMessage();
}

int LGclient::GAME() {
    cleardevice();
    setrendermode(RENDER_MANUAL);
    LGGraphics::inputMapData(std::min(900 / mapH, 900 / mapW),
                             std::min(900 / mapH, 900 / mapW), mapH, mapW);
    LGGraphics::init();
    LGgame::inClient = true;
    std::mt19937 mtrd(
        std::chrono::system_clock::now().time_since_epoch().count());
    button::Rect quitBox, IPfin;
    ThemedEdit IPbox;
    int plCnt;
    lisCon = true;

    const double czx = LGGraphics::windowData.zoomX;
    const double czy = LGGraphics::windowData.zoomY;
    const double cz = min(czx, czy);

    quitBox
        .size(int(220 * czx), int(60 * czy))
        .move(int(520 * czx), int(400 * czy))
        .textalign(CENTER_TEXT, CENTER_TEXT)
        .fontname(LGset::mainFontName.c_str())
        .fontsize(int(26 * czy), 0)
        .radius(int(12 * cz))
        .frame(1)
        .bgcolor(theme::panel)
        .textcolor(theme::text)
        .addtext(L"Quit game")
        .status = 0;
    IPfin
        .size(int(220 * czx), int(60 * czy))
        .move(int(760 * czx), int(400 * czy))
        .textalign(CENTER_TEXT, CENTER_TEXT)
        .fontname(LGset::mainFontName.c_str())
        .fontsize(int(26 * czy), 0)
        .radius(int(12 * cz))
        .frame(1)
        .bgcolor(theme::primary)
        .textcolor(theme::bg)
        .addtext(L"Connect")
        .status = 0;
    IPbox.create(false);
    IPbox.move(int(520 * czx), int(260 * czy));
    IPbox.size(int(600 * czx), int(60 * czy));
    IPbox.setbgcolor(theme::panelHi);
    IPbox.setcolor(theme::text);
    IPbox.setfont(int(28 * czy), 0, LGset::mainFontName.c_str());
    IPbox.visible(true);
    IPbox.useThemeBorder(int(8 * cz));

    cleardevice();
    setbkmode(TRANSPARENT);
    draw::accentBar(int(60 * czx), int(36 * czy), int(5 * czx),
                    int(36 * czy), theme::primary);
    settextjustify(LEFT_TEXT, TOP_TEXT);
    setcolor(theme::text);
    setfont(-int(37 * czy), 0, LGset::mainFontName.c_str());
    xyprintf(int(80 * czx), int(24 * czy), "Join a game");
    setcolor(theme::textMuted);
    setfont(-int(17 * czy), 0, LGset::mainFontName.c_str());
    xyprintf(int(81 * czx), int(68 * czy),
             "Enter the host's address, then connect.");
    draw::strokeRoundRect(int(470 * czx), int(180 * czy), int(700 * czx),
                          int(330 * czy), int(22 * cz), theme::border, 1);
    setcolor(theme::primary);
    setfont(-int(18 * czy), 0, LGset::mainFontName.c_str());
    xyprintf(int(520 * czx), int(215 * czy), "HOST ADDRESS");
    setcolor(theme::textMuted);
    setfont(-int(16 * czy), 0, LGset::mainFontName.c_str());
    xyprintf(int(520 * czx), int(333 * czy),
             "The host must be running a game on the same network.");
    IPfin.display();
    quitBox.display();
    IPbox.drawThemeBorder();

    int joinAction = 0;
    for (; is_run(); delay_fps(60)) {
        while (mousemsg()) {
            mouse_msg msg = getmouse();
            quitBox.detect(msg);
            IPfin.detect(msg);
            if (quitBox.status == 2) {
                closegraph();
                return 0;
            }
            if (IPfin.status == 2) {
                joinAction = 1;
                break;
            }
        }
        if (joinAction) break;
        quitBox.display();
        IPfin.display();
    }
    if (!is_run()) return 0;
    IPbox.gettext(25, IP);

    sockConnect();
    IPbox.visible(false);
    cleardevice();
    sendBuf[0] = 43;
    sendBuf[1] = WEB_PROTOCOL + CHAR_AD;
    sendBuf[2] = '\0';
    sockMessage();

    for (; is_run() && lisCon; delay_fps(60)) {
        cleardevice();
        setbkmode(TRANSPARENT);
        draw::accentBar(int(60 * czx), int(36 * czy), int(5 * czx),
                        int(36 * czy), theme::primary);
        settextjustify(LEFT_TEXT, TOP_TEXT);
        setcolor(theme::text);
        setfont(-int(37 * czy), 0, LGset::mainFontName.c_str());
        xyprintf(int(80 * czx), int(24 * czy), "Connected");
        setcolor(theme::textMuted);
        setfont(-int(17 * czy), 0, LGset::mainFontName.c_str());
        xyprintf(int(81 * czx), int(68 * czy),
                 "Waiting for the host to start the game.");
        draw::strokeRoundRect(int(470 * czx), int(180 * czy),
                              int(700 * czx), int(330 * czy),
                              int(22 * cz), theme::border, 1);
        settextjustify(CENTER_TEXT, CENTER_TEXT);
        setcolor(theme::textMuted);
        setfont(-int(20 * czy), 0, LGset::mainFontName.c_str());
        xyprintf(int(820 * czx), int(245 * czy),
                 "YOU HAVE JOINED THE MATCH");
        setcolor(theme::primary);
        setfont(-int(54 * czy), 0, LGset::mainFontName.c_str());
        xyprintf(int(820 * czx), int(315 * czy), "Player %d", playerNumber);
        setcolor(theme::textMuted);
        setfont(-int(16 * czy), 0, LGset::mainFontName.c_str());
        xyprintf(int(820 * czx), int(370 * czy),
                 "The game starts when the host presses Start.");
        settextjustify(LEFT_TEXT, TOP_TEXT);
        quitBox.display();
        sockCollect();

        while (mousemsg()) {
            mouse_msg msg = getmouse();
            quitBox.detect(msg);
            if (quitBox.status == 2) {
                quitGame();
                closegraph();
                return 0;
            }
        }
    }

    LGgame::cheatCode = 0;  // visibility is decided by the server
    std::deque<int> movement;
    printMap(0, LGgame::playerCoo[playerNumber]);
    bool gameEnd = 0;
    int movLin, movCol;
    button::Rect fpsbut;
    fpsbut.move(0, 1400 * LGGraphics::windowData.zoomX);
    fpsbut.size(20 * LGGraphics::windowData.zoomY,
                200 * LGGraphics::windowData.zoomX);
    fpsbut.textalign(CENTER_TEXT, CENTER_TEXT);
    fpsbut.fontname(L"Courier New");
    fpsbut.fontsize(20 * LGGraphics::windowData.zoomY, 0);
    fpsbut.bgcolor(RED);
    fpsbut.textcolor(WHITE);
    button::Rect turnbut;
    turnbut.move(0, 1250 * LGGraphics::windowData.zoomX)
        .size(20 * LGGraphics::windowData.zoomY,
              150 * LGGraphics::windowData.zoomX)
        .textalign(CENTER_TEXT, CENTER_TEXT)
        .fontname(L"Courier New")
        .fontsize(20 * LGGraphics::windowData.zoomY, 0)
        .bgcolor(BLUE)
        .textcolor(WHITE);

    flushkey();
    flushmouse();
    LGgame::beginTime = std::chrono::steady_clock::now().time_since_epoch();

    int midact = 0;
    int smsx = 0, smsy = 0;
    bool moved = false;
    std::chrono::steady_clock::duration prsttm;
    for (; is_run(); delay_fps(std::min(LGgame::gameSpeed + 0.5, 120.5))) {
        movLin = LGgame::playerCoo[playerNumber].x;
        movCol = LGgame::playerCoo[playerNumber].y;

        while (mousemsg()) {
            mouse_msg msg = getmouse();

            if (msg.is_wheel()) LGGraphics::zoomBlocks(msg.wheel);
            if (msg.is_move()) {
                if (midact == 1) LGGraphics::dragMap(msg, smsx, smsy, &moved);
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
                    if (!moved && now - prsttm < 300ms) {
                        if (msg.x >= LGGraphics::windowData.maplocX &&
                            msg.y >= LGGraphics::windowData.maplocY &&
                            msg.x <= LGGraphics::windowData.maplocX +
                                         blockWidth * mapW &&
                            msg.y <= LGGraphics::windowData.maplocY +
                                         blockHeight * mapH) {
                            movLin = (msg.y - LGGraphics::windowData.maplocY +
                                      blockHeight - 1) /
                                     blockHeight;
                            movCol = (msg.x - LGGraphics::windowData.maplocX +
                                      blockWidth - 1) /
                                     blockWidth;
                            movement.clear();
                            movement.emplace_back(0);
                        }
                    }
                }
            }
        }

        while (kbmsg()) {
            key_msg ch = getkey();
            if (ch.msg == key_msg_up) continue;
            switch (ch.key) {
                case int('w'): movement.emplace_back(1); break;
                case int('a'): movement.emplace_back(2); break;
                case int('s'): movement.emplace_back(3); break;
                case int('d'): movement.emplace_back(4); break;

                case key_up:    /*[UP]*/ movement.emplace_back(5); break;
                case key_left:  /*[LEFT]*/ movement.emplace_back(6); break;
                case key_down:  /*[DOWN]*/ movement.emplace_back(7); break;
                case key_right: /*[RIGHT]*/ movement.emplace_back(8); break;

                case int('g'): movement.emplace_back(0); break;
                case int('e'):
                    if (!movement.empty()) movement.pop_back();
                    break;
                case int('q'): movement.clear(); break;
                case 27:       {
                    MessageBoxW(getHWnd(),
                                wstring(L"YOU QUIT THE GAME.").c_str(), L"EXIT",
                                MB_OK | MB_SYSTEMMODAL);
                    quitGame();
                    closegraph();
                    return 0;
                }
                case int('\b'): {
                    if (!LGgame::isAlive[playerNumber]) break;
                    int confirmSur = MessageBoxW(
                        getHWnd(),
                        wstring(L"ARE YOU SURE TO SURRENDER?").c_str(),
                        L"CONFIRM SURRENDER", MB_YESNO | MB_SYSTEMMODAL);
                    if (confirmSur == 7) break;
                    LGgame::isAlive[playerNumber] = 0;
                    quitGame();
                    closegraph();
                    return 0;
                    break;
                }
            }
        }

        if (!movement.empty()) {
            sendBuf[0] = 44;
            sendBuf[1] = movement.front() + CHAR_AD;
            sendBuf[2] = movLin + CHAR_AD;
            sendBuf[3] = movCol + CHAR_AD;
            sendBuf[4] = '\0';
            sockMessage();
            movement.pop_front();
        }
        while (!movement.empty()) movement.pop_front();

        while (sockCollect());

        if (!gameEnd) {
            int ed = 0;
            for (int i = 1; i <= LGgame::playerCnt; ++i)
                ed |= (LGgame::isAlive[i] << i);
            if (__builtin_popcount(ed) == 1) {
                MessageBoxW(nullptr,
                            (L"PLAYER " + playerInfo[std::__lg(ed)].name +
                             L" WON!" + L"\n" + L"THE GAME WILL CONTINUE." +
                             L"\n" + L"YOU CAN PRESS [ESC] TO EXIT.")
                                .c_str(),
                            L"GAME END", MB_OK | MB_SYSTEMMODAL);
                gameEnd = 1;
                int winnerNum = std::__lg(ed);
                LGgame::cheatCode = 1048575;
            }
        }
        {
            std::chrono::nanoseconds timePassed =
                std::chrono::steady_clock::now().time_since_epoch() -
                LGgame::beginTime;
            int needFlushToTurn =
                ceil(timePassed.count() / 1000000000.0L * LGgame::gameSpeed);
            int lackTurn = LGgame::curTurn - needFlushToTurn;
            if (lackTurn < 0)
                ;
            else {
                while (lackTurn > 0) {
                    timePassed =
                        std::chrono::steady_clock::now().time_since_epoch() -
                        LGgame::beginTime;
                    needFlushToTurn = ceil(timePassed.count() / 1000000000.0L *
                                           LGgame::gameSpeed);
                    lackTurn = LGgame::curTurn - needFlushToTurn;
                }
                cleardevice();
                printMap(0, LGgame::playerCoo[playerNumber]);
                LGgame::ranklist(true);
                LGview::drawHudBar(
                    {LGgame::curTurn, '.', true, true,
                     LGgame::curTurn * 1.0L /
                         (timePassed.count() / 1'000'000'000.0L),
                     LGgame::curTurn * 1.0L /
                         (timePassed.count() / 1'000'000'000.0L)});
            }
        }
    }
    return 0;
}

#endif  // LGWEB_HPP_

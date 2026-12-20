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

#include <cstdint>
#include <cstring>
#include <deque>
#include <vector>

namespace webwire {

using Bytes = std::vector<char>;

constexpr uint16_t PROTOCOL_VERSION = 3;
constexpr uint32_t MAX_FRAME_SIZE = 8u * 1024u * 1024u;

enum Message : uint8_t {
    HELLO = 1,
    WELCOME = 2,
    REJECT = 3,
    STATE = 4,
    MOVE = 5,
    LEAVE = 6,
};

template <class T>
inline void put(Bytes& b, T v) {
    const char* p = reinterpret_cast<const char*>(&v);
    b.insert(b.end(), p, p + sizeof(T));
}

struct Reader {
    const char* p;
    const char* end;
    explicit Reader(const Bytes& b) : p(b.data()), end(b.data() + b.size()) {}

    template <class T>
    bool get(T& v) {
        if (static_cast<size_t>(end - p) < sizeof(T)) return false;
        std::memcpy(&v, p, sizeof(T));
        p += sizeof(T);
        return true;
    }
    bool done() const { return p == end; }
};

inline Bytes makeFrame(uint8_t type, const Bytes& payload) {
    Bytes frame;
    frame.reserve(5 + payload.size());
    put<uint32_t>(frame, static_cast<uint32_t>(payload.size() + 1));
    frame.push_back(static_cast<char>(type));
    frame.insert(frame.end(), payload.begin(), payload.end());
    return frame;
}

/// 0 = need more data, 1 = one frame removed, -1 = malformed stream.
inline int takeFrame(Bytes& in, uint8_t& type, Bytes& payload) {
    if (in.size() < 4) return 0;
    uint32_t len;
    std::memcpy(&len, in.data(), 4);
    if (len < 1 || len > MAX_FRAME_SIZE) return -1;
    if (in.size() < static_cast<size_t>(4) + len) return 0;
    type = static_cast<uint8_t>(in[4]);
    payload.assign(in.begin() + 5, in.begin() + 4 + len);
    in.erase(in.begin(), in.begin() + 4 + len);
    return 1;
}

inline bool ensureWinsock() {
    static bool tried = false, ok = false;
    if (!tried) {
        tried = true;
        WSADATA wa{};
        ok = WSAStartup(MAKEWORD(2, 2), &wa) == 0;
    }
    return ok;
}

inline void closeSocket(SOCKET& s) {
    if (s != INVALID_SOCKET) closesocket(s);
    s = INVALID_SOCKET;
}

inline bool setNonBlocking(SOCKET s) {
    u_long one = 1;
    return ioctlsocket(s, FIONBIO, &one) == 0;
}

inline bool sendAll(SOCKET s, const char* data, size_t len) {
    size_t off = 0;
    while (off < len) {
        int n = send(s, data + off, static_cast<int>(len - off), 0);
        if (n > 0) {
            off += static_cast<size_t>(n);
            continue;
        }
        if (n == SOCKET_ERROR && WSAGetLastError() == WSAEWOULDBLOCK) {
            fd_set w;
            FD_ZERO(&w);
            FD_SET(s, &w);
            timeval tv{0, 200000};
            if (select(0, nullptr, &w, nullptr, &tv) > 0) continue;
        }
        return false;
    }
    return true;
}

inline bool sendFrame(SOCKET s, uint8_t type, const Bytes& payload) {
    Bytes frame = makeFrame(type, payload);
    return sendAll(s, frame.data(), frame.size());
}

/// Read all currently available data. Returns false on disconnect/error.
inline bool drainSocket(SOCKET s, Bytes& in) {
    for (;;) {
        char buf[16384];
        int n = recv(s, buf, sizeof(buf), 0);
        if (n > 0) {
            in.insert(in.end(), buf, buf + n);
            continue;
        }
        if (n == 0) return false;
        int err = WSAGetLastError();
        return err == WSAEWOULDBLOCK;
    }
}

}  // namespace webwire

/// Build the authoritative snapshot for one player.  Hidden tiles are masked
/// here, in the server, so a client cannot use its own settings to reveal them.
static webwire::Bytes webBuildState(int viewer) {
    using namespace webwire;
    Bytes b;
    put<uint16_t>(b, static_cast<uint16_t>(mapH));
    put<uint16_t>(b, static_cast<uint16_t>(mapW));
    put<uint32_t>(b, static_cast<uint32_t>(LGgame::curTurn));
    put<uint16_t>(b, static_cast<uint16_t>(LGgame::gameSpeed));
    put<uint8_t>(b, static_cast<uint8_t>(LGgame::playerCnt));

    for (int i = 1; i <= LGgame::playerCnt; ++i) {
        put<uint8_t>(b, static_cast<uint8_t>(LGgame::isAlive[i] ? 1 : 0));
        put<uint16_t>(b, static_cast<uint16_t>(LGgame::playerCoo[i].x));
        put<uint16_t>(b, static_cast<uint16_t>(LGgame::playerCoo[i].y));
    }

    for (int i = 1; i <= LGgame::playerCnt; ++i) {
        const auto& st = LGgame::gameStats[i].back();
        put<uint32_t>(b, static_cast<uint32_t>(st.plain));
        put<uint32_t>(b, static_cast<uint32_t>(st.city));
        put<uint32_t>(b, static_cast<uint32_t>(st.mount));
        put<uint32_t>(b, static_cast<uint32_t>(st.swamp));
        put<uint32_t>(b, static_cast<uint32_t>(st.desert));
        put<long long>(b, st.army);
    }

    for (int i = 1; i <= mapH; ++i) {
        for (int j = 1; j <= mapW; ++j) {
            const bool seen = isVisible(i, j, 1 << viewer);
            put<uint8_t>(b, seen ? 1 : 0);
            put<uint8_t>(b, static_cast<uint8_t>(seen ? gameMap[i][j].player : 0));
            put<uint8_t>(b, static_cast<uint8_t>(seen ? gameMap[i][j].type : 0));
            put<long long>(b, seen ? gameMap[i][j].army : 0ll);
        }
    }
    return b;
}

/// Replace the client's board and statistics with a server snapshot.
static bool webApplyState(const webwire::Bytes& payload) {
    using namespace webwire;
    Reader r(payload);
    uint16_t h, w, speed;
    uint32_t turn;
    uint8_t pc;
    if (!r.get(h) || !r.get(w) || !r.get(turn) || !r.get(speed) || !r.get(pc))
        return false;
    if (h < 1 || w < 1 || h > MAX_MAP_SIZE || w > MAX_MAP_SIZE || pc < 1 ||
        pc > MAX_PLAYERS)
        return false;

    std::vector<uint8_t> alive(pc + 1);
    std::vector<coordS> coos(pc + 1);
    std::vector<LGgame::turnStatS> stats(pc + 1);
    for (int i = 1; i <= pc; ++i) {
        uint8_t a;
        uint16_t x, y;
        if (!r.get(a) || !r.get(x) || !r.get(y)) return false;
        alive[i] = a;
        coos[i] = {static_cast<int>(x), static_cast<int>(y)};
    }
    for (int i = 1; i <= pc; ++i) {
        uint32_t plain, city, mount, swamp, desert;
        long long army;
        if (!r.get(plain) || !r.get(city) || !r.get(mount) ||
            !r.get(swamp) || !r.get(desert) || !r.get(army))
            return false;
        stats[i] = LGgame::turnStatS{};
        stats[i].id = i;
        stats[i].plain = static_cast<int>(plain);
        stats[i].city = static_cast<int>(city);
        stats[i].mount = static_cast<int>(mount);
        stats[i].swamp = static_cast<int>(swamp);
        stats[i].desert = static_cast<int>(desert);
        stats[i].army = army;
        stats[i].coo = stats[i].focus = coos[i];
    }

    for (int i = 1; i <= h; ++i) {
        for (int j = 1; j <= w; ++j) {
            uint8_t seen, owner, type;
            long long army;
            if (!r.get(seen) || !r.get(owner) || !r.get(type) || !r.get(army))
                return false;
            gameMap[i][j].player = owner;
            gameMap[i][j].type = type;
            gameMap[i][j].army = army;
            gameMap[i][j].lit = seen != 0;
        }
    }
    if (!r.done()) return false;

    mapH = h;
    mapW = w;
    LGgame::curTurn = static_cast<int>(turn);
    LGgame::gameSpeed = speed;
    LGgame::playerCnt = pc;
    for (int i = 1; i <= pc; ++i) {
        LGgame::isAlive[i] = alive[i] != 0;
        LGgame::playerCoo[i] = coos[i];
        LGgame::playerFocus[i] = coos[i];
        LGgame::gameStats[i].clear();
        LGgame::gameStats[i].push_back(stats[i]);
    }
    return true;
}

namespace LGserver {

namespace {
struct ServerPeer {
    SOCKET sock = INVALID_SOCKET;
    webwire::Bytes in;
    bool hello = false;
};

void closePeer(std::vector<ServerPeer>& peers, int seat) {
    webwire::closeSocket(peers[seat].sock);
    peers[seat].in.clear();
    peers[seat].hello = false;
}

webwire::Bytes rejectMessage(const char* text) {
    webwire::Bytes b;
    const size_t n = std::strlen(text);
    b.assign(text, text + n);
    return b;
}
}  // namespace

int GAME() {
    cleardevice();
    setrendermode(RENDER_MANUAL);
    LGGraphics::init();

    if (!webwire::ensureWinsock()) {
        LGnotice::alert(L"WEB HOST", L"Could not initialize Winsock.");
        return 0;
    }

    SOCKET listenSock = socket(AF_INET, SOCK_STREAM, 0);
    if (listenSock == INVALID_SOCKET) {
        LGnotice::alert(L"WEB HOST", L"Could not create a listening socket.");
        return 0;
    }
    BOOL reuse = TRUE;
    setsockopt(listenSock, SOL_SOCKET, SO_REUSEADDR,
               reinterpret_cast<const char*>(&reuse), sizeof(reuse));
    SOCKADDR_IN addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.S_un.S_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(SKPORT);
    if (bind(listenSock, reinterpret_cast<LPSOCKADDR>(&addr), sizeof(addr)) ==
            SOCKET_ERROR ||
        listen(listenSock, 8) == SOCKET_ERROR) {
        closesocket(listenSock);
        LGnotice::alert(L"WEB HOST",
                        L"Could not open port 14514 for hosting.");
        return 0;
    }
    webwire::setNonBlocking(listenSock);

    std::vector<ServerPeer> peers(LGgame::playerCnt + 1);
    int plCnt = 0;
    bool startRequested = false;
    bool cancelled = false;

    button::Rect startBox;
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

    for (; is_run() && !startRequested && !cancelled; delay_fps(60)) {
        // Accept newcomers only into a seat that is not already in use.
        for (;;) {
            int seat = 0;
            for (int i = 1; i <= LGgame::playerCnt; ++i)
                if (peers[i].sock == INVALID_SOCKET) {
                    seat = i;
                    break;
                }
            if (!seat) break;
            SOCKET s = accept(listenSock, nullptr, nullptr);
            if (s == INVALID_SOCKET) break;
            webwire::setNonBlocking(s);
            peers[seat].sock = s;
            peers[seat].in.clear();
            peers[seat].hello = false;
        }

        for (int seat = 1; seat <= LGgame::playerCnt; ++seat) {
            if (peers[seat].sock == INVALID_SOCKET) continue;
            if (!webwire::drainSocket(peers[seat].sock, peers[seat].in)) {
                closePeer(peers, seat);
                continue;
            }
            for (;;) {
                uint8_t type;
                webwire::Bytes payload;
                int fr = webwire::takeFrame(peers[seat].in, type, payload);
                if (fr == 0) break;
                if (fr < 0) {
                    closePeer(peers, seat);
                    break;
                }
                if (type == webwire::HELLO) {
                    webwire::Reader r(payload);
                    uint16_t ver = 0;
                    bool ok = r.get(ver) && r.done() &&
                              ver == webwire::PROTOCOL_VERSION;
                    if (!ok) {
                        webwire::Bytes text =
                            rejectMessage("Protocol version mismatch.");
                        webwire::sendFrame(peers[seat].sock, webwire::REJECT,
                                           text);
                        closePeer(peers, seat);
                        break;
                    }
                    if (!peers[seat].hello) {
                        peers[seat].hello = true;
                        webwire::Bytes seatPayload;
                        webwire::put<uint8_t>(
                            seatPayload, static_cast<uint8_t>(seat));
                        webwire::sendFrame(peers[seat].sock, webwire::WELCOME,
                                           seatPayload);
                    }
                } else if (type == webwire::LEAVE) {
                    closePeer(peers, seat);
                    break;
                }
            }
        }

        while (kbmsg()) {
            key_msg ch = getkey();
            if (ch.msg == key_msg_up) continue;
            if (ch.key == 27) {
                cancelled = true;
                break;
            }
        }
        if (cancelled) break;

        while (mousemsg()) {
            mouse_msg msg = getmouse();
            startBox.detect(msg);
            if (startBox.status == 2) {
                startRequested = true;
                break;
            }
        }
        if (startRequested) break;

        plCnt = 0;
        for (int i = 1; i <= LGgame::playerCnt; ++i)
            if (peers[i].sock != INVALID_SOCKET && peers[i].hello) ++plCnt;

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
        LGnotice::paint();
    }

    webwire::closeSocket(listenSock);
    for (int i = 1; i <= LGgame::playerCnt; ++i) {
        if (peers[i].sock == INVALID_SOCKET) continue;
        if (!peers[i].hello) closePeer(peers, i);
    }
    if (!startRequested || !is_run()) {
        for (int i = 1; i <= LGgame::playerCnt; ++i)
            if (peers[i].sock != INVALID_SOCKET) closePeer(peers, i);
        return 0;
    }
    // Any seat that connected but did not complete the handshake is now closed.
    for (int i = 1; i <= LGgame::playerCnt; ++i)
        if (peers[i].sock != INVALID_SOCKET && !peers[i].hello)
            closePeer(peers, i);

    LGgame::cheatCode = 1048575;
    std::mt19937 mtrd(
        std::chrono::system_clock::now().time_since_epoch().count());
    std::uniform_int_distribution<int> botid_dis(0, 799);
    for (int i = 1; i <= LGgame::playerCnt; ++i) {
        if (peers[i].sock != INVALID_SOCKET) {
            LGgame::robotId[i] = -100;  // human player, no bot
            continue;
        }
        LGgame::robotId[i] = botid_dis(mtrd);
        while (((LGset::gameMode == 1 || LGset::gameMode == 2) &&
                (200 <= LGgame::robotId[i] && LGgame::robotId[i] < 300)) ||
               (LGset::gameMode != 0 &&
                (700 <= LGgame::robotId[i] && LGgame::robotId[i] < 800)))
            LGgame::robotId[i] = botid_dis(mtrd);
        LGbot::initBot(i, LGgame::robotId[i]);
    }

    LGgame::initGenerals(LGgame::playerCoo);
    LGgame::curTurn = 0;
    LGgame::updateMap();
    LGgame::curTurn = 0;
    for (int i = 1; i <= LGgame::playerCnt; ++i)
        LGgame::playerFocus[i] = LGgame::playerCoo[i];
    LGgame::statistics();
    LGGraphics::windowData.maplocX =
        -(LGgame::playerCoo[1].y) * blockWidth + 800 * szx;
    LGGraphics::windowData.maplocY =
        -(LGgame::playerCoo[1].x) * blockHeight + 450 * szy;
    flushkey();
    flushmouse();
    LGgame::beginTime = std::chrono::steady_clock::now().time_since_epoch();
    LGgame::inServer = true;

    // Initial snapshot must be sent after the first statistics() has run:
    // several bots read gameStats[].back() on their first move.
    for (int seat = 1; seat <= LGgame::playerCnt; ++seat) {
        if (peers[seat].sock == INVALID_SOCKET) continue;
        if (!webwire::sendFrame(peers[seat].sock, webwire::STATE,
                                webBuildState(seat))) {
            closePeer(peers, seat);
            LGgame::isAlive[seat] = 0;
        }
    }

    for (; is_run(); delay_fps(LGgame::gameSpeed)) {
        while (mousemsg()) {
            mouse_msg msg = getmouse();
            if (msg.is_wheel()) LGGraphics::zoomBlocks(msg.wheel);
        }

        while (kbmsg()) {
            key_msg ch = getkey();
            if (ch.msg == key_msg_up) continue;
            if (ch.key == 27) {
                LGnotice::alert(L"EXIT", L"YOU QUIT THE GAME.");
                for (int i = 1; i <= LGgame::playerCnt; ++i)
                    if (peers[i].sock != INVALID_SOCKET)
                        closePeer(peers, i);
                closegraph();
                return 0;
            }
        }

        for (int seat = 1; seat <= LGgame::playerCnt; ++seat) {
            if (peers[seat].sock == INVALID_SOCKET) continue;
            if (!webwire::drainSocket(peers[seat].sock, peers[seat].in)) {
                closePeer(peers, seat);
                LGgame::isAlive[seat] = 0;
                continue;
            }
            for (;;) {
                uint8_t type;
                webwire::Bytes payload;
                int fr = webwire::takeFrame(peers[seat].in, type, payload);
                if (fr == 0) break;
                if (fr < 0) {
                    closePeer(peers, seat);
                    LGgame::isAlive[seat] = 0;
                    break;
                }
                if (type == webwire::LEAVE) {
                    closePeer(peers, seat);
                    LGgame::isAlive[seat] = 0;
                    break;
                }
                if (type != webwire::MOVE) continue;
                webwire::Reader r(payload);
                uint8_t code;
                uint16_t x, y;
                if (!r.get(code) || !r.get(x) || !r.get(y) || !r.done())
                    continue;
                if (code == 0) {
                    if (x >= 1 && x <= mapH && y >= 1 && y <= mapW)
                        LGgame::playerCoo[seat] = {static_cast<int>(x),
                                                   static_cast<int>(y)};
                } else {
                    LGgame::analyzeMove(seat, code == 9 ? 0 : code,
                                        LGgame::playerCoo[seat]);
                }
            }
        }

        LGgame::updateMap();
        for (int i = 1; i <= LGgame::playerCnt; ++i)
            LGgame::playerFocus[i] = LGgame::playerCoo[i];
        LGgame::queueBotMoves(false);
        LGgame::flushMove();
        LGgame::statistics();
        LGgame::applyElimination();

        for (int seat = 1; seat <= LGgame::playerCnt; ++seat) {
            if (peers[seat].sock == INVALID_SOCKET) continue;
            if (!webwire::sendFrame(peers[seat].sock, webwire::STATE,
                                    webBuildState(seat))) {
                closePeer(peers, seat);
                LGgame::isAlive[seat] = 0;
            }
        }

        {
            std::chrono::nanoseconds timePassed =
                std::chrono::steady_clock::now().time_since_epoch() -
                LGgame::beginTime;
            int needFlushToTurn =
                ceil(timePassed.count() / 1000000000.0L * LGgame::gameSpeed);
            int lackTurn = LGgame::curTurn - needFlushToTurn;
            if (lackTurn >= 0) {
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
        LGnotice::paint();
    }

    for (int i = 1; i <= LGgame::playerCnt; ++i)
        if (peers[i].sock != INVALID_SOCKET) closePeer(peers, i);
    return 0;
}

}  // namespace LGserver

namespace LGclient {

int GAME() {
    cleardevice();
    setrendermode(RENDER_MANUAL);
    LGGraphics::init();
    LGgame::inClient = true;
    LGgame::cheatCode = 0;

    if (!webwire::ensureWinsock()) {
        LGnotice::alert(L"WEB JOIN", L"Could not initialize Winsock.");
        return 0;
    }

    const double czx = LGGraphics::windowData.zoomX;
    const double czy = LGGraphics::windowData.zoomY;
    const double cz = min(czx, czy);

    button::Rect quitBox, IPfin;
    ThemedEdit IPbox;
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

    webwire::Bytes inbox;
    SOCKET sock = INVALID_SOCKET;
    bool gotWelcome = false;
    bool gotState = false;
    bool disconnected = false;

    auto drawJoin = [&]() {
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
        draw::strokeRoundRect(int(470 * czx), int(180 * czy),
                              int(700 * czx), int(330 * czy), int(22 * cz),
                              theme::border, 1);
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
        LGnotice::paint();
    };

    auto pumpClient = [&]() -> bool {
        if (!webwire::drainSocket(sock, inbox)) return false;
        for (;;) {
            uint8_t type;
            webwire::Bytes payload;
            int fr = webwire::takeFrame(inbox, type, payload);
            if (fr == 0) return true;
            if (fr < 0) return false;
            if (type == webwire::WELCOME) {
                webwire::Reader r(payload);
                uint8_t seat;
                if (!r.get(seat) || !r.done() || seat < 1 ||
                    seat > MAX_PLAYERS)
                    return false;
                playerNumber = seat;
                gotWelcome = true;
            } else if (type == webwire::REJECT) {
                return false;
            } else if (type == webwire::STATE) {
                if (!webApplyState(payload)) return false;
                gotState = true;
            }
        }
    };

    // Join form.  A failed attempt shows a toast and leaves the form usable.
    while (is_run() && sock == INVALID_SOCKET) {
        drawJoin();
        bool connectNow = false;
        for (; is_run() && !connectNow; delay_fps(60)) {
            while (mousemsg()) {
                mouse_msg msg = getmouse();
                quitBox.detect(msg);
                IPfin.detect(msg);
                if (quitBox.status == 2) {
                    closegraph();
                    return 0;
                }
                if (IPfin.status == 2) {
                    connectNow = true;
                    break;
                }
            }
            if (connectNow) break;
            drawJoin();
        }
        if (!connectNow) break;
        IPbox.gettext(25, IP);
        sock = socket(AF_INET, SOCK_STREAM, 0);
        if (sock == INVALID_SOCKET) {
            LGnotice::toast(L"CONNECTION FAILED",
                            L"Could not create a socket.", 3);
            continue;
        }
        SOCKADDR_IN dst{};
        dst.sin_family = AF_INET;
        dst.sin_addr.S_un.S_addr = inet_addr(IP);
        dst.sin_port = htons(SKPORT);
        if (connect(sock, reinterpret_cast<LPSOCKADDR>(&dst), sizeof(dst)) ==
            SOCKET_ERROR) {
            webwire::closeSocket(sock);
            LGnotice::toast(L"CONNECTION FAILED",
                            L"Could not connect to the host address.", 3);
            continue;
        }
        webwire::setNonBlocking(sock);
        webwire::Bytes hello;
        webwire::put<uint16_t>(hello, webwire::PROTOCOL_VERSION);
        if (!webwire::sendFrame(sock, webwire::HELLO, hello)) {
            webwire::closeSocket(sock);
            LGnotice::toast(L"CONNECTION FAILED",
                            L"Could not send the handshake.", 3);
            continue;
        }
        IPbox.visible(false);
        gotWelcome = false;
        gotState = false;
        inbox.clear();
        auto deadline = std::chrono::steady_clock::now() +
                        std::chrono::seconds(5);
        while (is_run() && !gotWelcome && std::chrono::steady_clock::now() <
                                           deadline) {
            cleardevice();
            setbkmode(TRANSPARENT);
            settextjustify(CENTER_TEXT, CENTER_TEXT);
            setcolor(theme::text);
            setfont(-int(32 * czy), 0, LGset::mainFontName.c_str());
            xyprintf(int(800 * czx), int(400 * czy), "Connecting...");
            if (!pumpClient()) break;
            delay_fps(60);
        }
        if (!gotWelcome) {
            webwire::closeSocket(sock);
            inbox.clear();
            IPbox.visible(true);
            LGnotice::toast(L"CONNECTION FAILED",
                            L"No valid response from the host.", 3);
            continue;
        }
    }
    if (!is_run() || sock == INVALID_SOCKET) return 0;

    // Wait for the host to start the match.  STATE is the authoritative cue.
    for (; is_run() && !gotState; delay_fps(60)) {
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
        LGnotice::paint();

        while (mousemsg()) {
            mouse_msg msg = getmouse();
            quitBox.detect(msg);
            if (quitBox.status == 2) {
                webwire::sendFrame(sock, webwire::LEAVE, {});
                webwire::closeSocket(sock);
                closegraph();
                return 0;
            }
        }
        if (!pumpClient()) {
            disconnected = true;
            break;
        }
    }
    if (!gotState) {
        if (is_run()) {
            LGnotice::alert(L"CONNECTION LOST",
                            disconnected ? L"The host disconnected."
                                         : L"The host did not start the game.");
        }
        return 0;
    }

    LGgame::cheatCode = 0;
    LGGraphics::windowData.maplocX =
        -(LGgame::playerCoo[playerNumber].y) * blockWidth + 800 * czx;
    LGGraphics::windowData.maplocY =
        -(LGgame::playerCoo[playerNumber].x) * blockHeight + 450 * czy;
    std::deque<int> movement;
    printMap(0, LGgame::playerCoo[playerNumber]);
    bool gameEnd = 0;
    int movLin = 0, movCol = 0;
    int midact = 0;
    int smsx = 0, smsy = 0;
    bool moved = false;
    std::chrono::steady_clock::duration prsttm;
    flushkey();
    flushmouse();
    LGgame::beginTime = std::chrono::steady_clock::now().time_since_epoch();

    for (; is_run(); delay_fps(std::min(LGgame::gameSpeed + 0.5, 120.5))) {
        movLin = LGgame::playerCoo[playerNumber].x;
        movCol = LGgame::playerCoo[playerNumber].y;

        while (mousemsg()) {
            mouse_msg msg = getmouse();
            if (msg.is_wheel()) LGGraphics::zoomBlocks(msg.wheel);
            if (msg.is_move()) {
                if (midact == 1)
                    LGGraphics::dragMap(msg, smsx, smsy, &moved);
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

                case key_up:    movement.emplace_back(5); break;
                case key_left:  movement.emplace_back(6); break;
                case key_down:  movement.emplace_back(7); break;
                case key_right: movement.emplace_back(8); break;

                case int('g'): movement.emplace_back(9); break;
                case int('e'):
                    if (!movement.empty()) movement.pop_back();
                    break;
                case int('q'): movement.clear(); break;
                case 27: {
                    LGnotice::alert(L"EXIT", L"YOU QUIT THE GAME.");
                    webwire::sendFrame(sock, webwire::LEAVE, {});
                    webwire::closeSocket(sock);
                    closegraph();
                    return 0;
                }
                case int('\b'): {
                    if (!LGgame::isAlive[playerNumber]) break;
                    if (!LGnotice::confirm(L"CONFIRM SURRENDER",
                                           L"ARE YOU SURE TO SURRENDER?"))
                        break;
                    webwire::sendFrame(sock, webwire::LEAVE, {});
                    webwire::closeSocket(sock);
                    closegraph();
                    return 0;
                }
            }
        }

        while (!movement.empty()) {
            int code = movement.front();
            movement.pop_front();
            webwire::Bytes payload;
            webwire::put<uint8_t>(payload, static_cast<uint8_t>(code));
            webwire::put<uint16_t>(payload, static_cast<uint16_t>(movLin));
            webwire::put<uint16_t>(payload, static_cast<uint16_t>(movCol));
            if (!webwire::sendFrame(sock, webwire::MOVE, payload)) {
                webwire::closeSocket(sock);
                LGnotice::alert(L"CONNECTION LOST",
                                L"Could not send the move.");
                return 0;
            }
        }

        if (!pumpClient()) {
            webwire::closeSocket(sock);
            LGnotice::alert(L"CONNECTION LOST", L"The host disconnected.");
            return 0;
        }

        if (!gameEnd) {
            int ed = 0;
            for (int i = 1; i <= LGgame::playerCnt; ++i)
                ed |= (LGgame::isAlive[i] << i);
            if (__builtin_popcount(ed) == 1) {
                LGnotice::alert(
                    L"GAME END",
                    L"PLAYER " + playerInfo[std::__lg(ed)].name + L" WON!\n" +
                        L"THE GAME WILL CONTINUE.\n" +
                        L"YOU CAN PRESS [ESC] TO EXIT.");
                gameEnd = 1;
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
            if (lackTurn >= 0) {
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
        LGnotice::paint();
    }

    webwire::closeSocket(sock);
    return 0;
}

}  // namespace LGclient

#endif  // LGWEB_HPP_

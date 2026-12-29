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

#include <array>
#include <bit>
#include <concepts>
#include <cstdint>
#include <deque>
#include <ranges>
#include <span>
#include <vector>

namespace web::wire {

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

template <std::integral T>
inline void writeValue(Bytes& out, T value) {
    const auto bytes = std::bit_cast<std::array<char, sizeof(T)>>(value);
    out.insert(out.end(), bytes.begin(), bytes.end());
}

template <std::integral T>
inline T readValueFrom(std::span<const char> bytes) {
    std::array<char, sizeof(T)> raw{};
    std::ranges::copy(bytes.first(sizeof(T)), raw.begin());
    return std::bit_cast<T>(raw);
}

struct Reader {
    std::span<const char> remaining;
    explicit Reader(std::span<const char> bytes) : remaining(bytes) {}

    template <std::integral T>
    bool readValue(T& value) {
        if (remaining.size() < sizeof(T)) return false;
        value = readValueFrom<T>(remaining);
        remaining = remaining.subspan(sizeof(T));
        return true;
    }
    bool atEnd() const noexcept { return remaining.empty(); }
};

inline Bytes makeFrame(uint8_t type, std::span<const char> payload) {
    Bytes frame;
    frame.reserve(5 + payload.size());
    writeValue<uint32_t>(frame, static_cast<uint32_t>(payload.size() + 1));
    frame.push_back(static_cast<char>(type));
    frame.insert(frame.end(), payload.begin(), payload.end());
    return frame;
}

/// 0 = need more data, 1 = one frame removed, -1 = malformed stream.
inline int takeFrame(Bytes& in, uint8_t& type, Bytes& payload) {
    if (in.size() < 4) return 0;
    const uint32_t len =
        readValueFrom<uint32_t>(std::span<const char>(in).first<4>());
    if (len < 1 || len > MAX_FRAME_SIZE) return -1;
    const std::size_t frameSize = 4 + static_cast<std::size_t>(len);
    if (in.size() < frameSize) return 0;
    const std::span<const char> frame(in.data(), frameSize);
    type = static_cast<uint8_t>(frame[4]);
    payload.assign(frame.begin() + 5, frame.end());
    in.erase(in.begin(),
             in.begin() + static_cast<std::ptrdiff_t>(frameSize));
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

inline bool sendAll(SOCKET s, std::span<const char> data) {
    size_t sent = 0;
    while (sent < data.size()) {
        const auto remaining = data.subspan(sent);
        int n = send(s, remaining.data(), static_cast<int>(remaining.size()), 0);
        if (n > 0) {
            sent += static_cast<size_t>(n);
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

inline bool sendFrame(SOCKET s, uint8_t type,
                      std::span<const char> payload) {
    Bytes frame = makeFrame(type, payload);
    return sendAll(s, frame);
}

/// Read all currently available data. Returns false on disconnect/error.
inline bool drainSocket(SOCKET s, Bytes& incoming) {
    for (;;) {
        std::array<char, 16384> buffer{};
        int n = recv(s, buffer.data(), static_cast<int>(buffer.size()), 0);
        if (n > 0) {
            incoming.insert(incoming.end(), buffer.begin(), buffer.begin() + n);
            continue;
        }
        if (n == 0) return false;
        int err = WSAGetLastError();
        return err == WSAEWOULDBLOCK;
    }
}

}  // namespace web::wire

/// Build the authoritative snapshot for one player.  Hidden tiles are masked
/// here, in the server, so a client cannot use its own settings to reveal them.
static web::wire::Bytes buildStateSnapshot(int viewer) {
    using namespace web::wire;
    Bytes b;
    writeValue<uint16_t>(b, static_cast<uint16_t>(mapH));
    writeValue<uint16_t>(b, static_cast<uint16_t>(mapW));
    writeValue<turn_t>(b, game::curTurn);
    writeValue<uint16_t>(b, static_cast<uint16_t>(game::gameSpeed));
    writeValue<uint8_t>(b, static_cast<uint8_t>(game::playerCount));

    for (int i = 1; i <= game::playerCount; ++i) {
        writeValue<uint8_t>(b, static_cast<uint8_t>(game::isAlive[i] ? 1 : 0));
        writeValue<uint16_t>(b, static_cast<uint16_t>(game::playerPositions[i].x));
        writeValue<uint16_t>(b, static_cast<uint16_t>(game::playerPositions[i].y));
    }

    for (int i = 1; i <= game::playerCount; ++i) {
        const auto& st = game::gameStatistics[i].back();
        writeValue<uint32_t>(b, static_cast<uint32_t>(st.plain));
        writeValue<uint32_t>(b, static_cast<uint32_t>(st.city));
        writeValue<uint32_t>(b, static_cast<uint32_t>(st.mount));
        writeValue<uint32_t>(b, static_cast<uint32_t>(st.swamp));
        writeValue<uint32_t>(b, static_cast<uint32_t>(st.desert));
        writeValue<army_t>(b, st.army);
    }

    for (int i = 1; i <= mapH; ++i) {
        for (int j = 1; j <= mapW; ++j) {
            const bool seen = isVisible(i, j, 1 << viewer);
            writeValue<uint8_t>(b, seen ? 1 : 0);
            writeValue<uint8_t>(b, static_cast<uint8_t>(seen ? gameMap[i][j].player : 0));
            writeValue<uint8_t>(b, static_cast<uint8_t>(seen ? gameMap[i][j].type : 0));
            writeValue<army_t>(b, seen ? gameMap[i][j].army : army_t{0});
        }
    }
    return b;
}

/// Replace the client's board and statistics with a server snapshot.
static bool applyStateSnapshot(const web::wire::Bytes& payload) {
    using namespace web::wire;
    Reader r(payload);
    uint16_t h, w, speed;
    turn_t turn;
    uint8_t playerCountValue;
    if (!r.readValue(h) || !r.readValue(w) || !r.readValue(turn) || !r.readValue(speed) || !r.readValue(playerCountValue))
        return false;
    if (h < 1 || w < 1 || h > MAX_MAP_SIZE || w > MAX_MAP_SIZE ||
        speed < 1 || speed > MAX_GAME_SPEED ||
        playerCountValue < 1 || playerCountValue > MAX_PLAYERS)
        return false;

    std::vector<uint8_t> alive(playerCountValue + 1);
    std::vector<Coord> positions(playerCountValue + 1);
    std::vector<game::turnStatS> playerStats(playerCountValue + 1);
    for (int i = 1; i <= playerCountValue; ++i) {
        uint8_t a;
        uint16_t x, y;
        if (!r.readValue(a) || !r.readValue(x) || !r.readValue(y)) return false;
        alive[i] = a;
        positions[i] = {static_cast<int>(x), static_cast<int>(y)};
    }
    for (int i = 1; i <= playerCountValue; ++i) {
        uint32_t plain, city, mount, swamp, desert;
        army_t army;
        if (!r.readValue(plain) || !r.readValue(city) || !r.readValue(mount) ||
            !r.readValue(swamp) || !r.readValue(desert) || !r.readValue(army))
            return false;
        playerStats[i] = game::turnStatS{};
        playerStats[i].id = i;
        playerStats[i].plain = static_cast<int>(plain);
        playerStats[i].city = static_cast<int>(city);
        playerStats[i].mount = static_cast<int>(mount);
        playerStats[i].swamp = static_cast<int>(swamp);
        playerStats[i].desert = static_cast<int>(desert);
        playerStats[i].army = army;
        playerStats[i].position = playerStats[i].focus = positions[i];
    }

    for (int i = 1; i <= h; ++i) {
        for (int j = 1; j <= w; ++j) {
            uint8_t seen, owner, type;
            army_t army;
            if (!r.readValue(seen) || !r.readValue(owner) || !r.readValue(type) || !r.readValue(army))
                return false;
            gameMap[i][j].player = owner;
            gameMap[i][j].type = type;
            gameMap[i][j].army = army;
            gameMap[i][j].lit = seen != 0;
        }
    }
    if (!r.atEnd()) return false;

    mapH = h;
    mapW = w;
    game::curTurn = static_cast<int>(turn);
    game::gameSpeed = speed;
    game::playerCount = playerCountValue;
    for (int i = 1; i <= playerCountValue; ++i) {
        game::isAlive[i] = alive[i] != 0;
        game::playerPositions[i] = positions[i];
        game::playerFocus[i] = positions[i];
        game::gameStatistics[i].clear();
        game::gameStatistics[i].push_back(playerStats[i]);
    }
    return true;
}

namespace web::server {

namespace {
struct ServerPeer {
    SOCKET sock = INVALID_SOCKET;
    web::wire::Bytes incoming;
    bool handshakeComplete = false;
};

void closePeer(std::vector<ServerPeer>& peers, int seat) {
    web::wire::closeSocket(peers[seat].sock);
    peers[seat].incoming.clear();
    peers[seat].handshakeComplete = false;
}

web::wire::Bytes rejectMessage(std::string_view text) {
    return web::wire::Bytes(text.begin(), text.end());
}
}  // namespace

int runHostGame() {
    cleardevice();
    setrendermode(RENDER_MANUAL);
    ui::init();

    if (!web::wire::ensureWinsock()) {
        ui::notice::alert(L"WEB HOST", L"Could not initialize Winsock.");
        return 0;
    }

    SOCKET listenSock = socket(AF_INET, SOCK_STREAM, 0);
    if (listenSock == INVALID_SOCKET) {
        ui::notice::alert(L"WEB HOST", L"Could not create a listening socket.");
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
        ui::notice::alert(L"WEB HOST",
                        L"Could not open port 14514 for hosting.");
        return 0;
    }
    web::wire::setNonBlocking(listenSock);

    std::vector<ServerPeer> peers(game::playerCount + 1);
    int connectedPlayerCount = 0;
    bool startRequested = false;
    bool cancelled = false;

    button::Rect startBox;
    const double szx = ui::windowData.zoomX;
    const double szy = ui::windowData.zoomY;
    const double sz = min(szx, szy);
    startBox
        .size(int(240 * szx), int(64 * szy))
        .move(int(680 * szx), int(470 * szy))
        .textalign(CENTER_TEXT, CENTER_TEXT)
        .fontname(app::config.mainFontName.c_str())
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
            const auto freeSeat = std::ranges::find_if(
                peers.begin() + 1, peers.end(), [](const ServerPeer& peer) {
                    return peer.sock == INVALID_SOCKET;
                });
            if (freeSeat == peers.end()) break;
            const int seat = static_cast<int>(freeSeat - peers.begin());
            SOCKET clientSocket = accept(listenSock, nullptr, nullptr);
            if (clientSocket == INVALID_SOCKET) break;
            web::wire::setNonBlocking(clientSocket);
            peers[seat].sock = clientSocket;
            peers[seat].incoming.clear();
            peers[seat].handshakeComplete = false;
        }

        for (int seat = 1; seat <= game::playerCount; ++seat) {
            if (peers[seat].sock == INVALID_SOCKET) continue;
            if (!web::wire::drainSocket(peers[seat].sock, peers[seat].incoming)) {
                closePeer(peers, seat);
                continue;
            }
            for (;;) {
                uint8_t type;
                web::wire::Bytes payload;
                int frameResult = web::wire::takeFrame(peers[seat].incoming, type, payload);
                if (frameResult == 0) break;
                if (frameResult < 0) {
                    closePeer(peers, seat);
                    break;
                }
                if (type == web::wire::HELLO) {
                    web::wire::Reader r(payload);
                    uint16_t ver = 0;
                    bool ok = r.readValue(ver) && r.atEnd() &&
                              ver == web::wire::PROTOCOL_VERSION;
                    if (!ok) {
                        web::wire::Bytes text =
                            rejectMessage("Protocol version mismatch.");
                        web::wire::sendFrame(peers[seat].sock, web::wire::REJECT,
                                           text);
                        closePeer(peers, seat);
                        break;
                    }
                    if (!peers[seat].handshakeComplete) {
                        peers[seat].handshakeComplete = true;
                        web::wire::Bytes seatPayload;
                        web::wire::writeValue<uint8_t>(
                            seatPayload, static_cast<uint8_t>(seat));
                        web::wire::sendFrame(peers[seat].sock, web::wire::WELCOME,
                                           seatPayload);
                    }
                } else if (type == web::wire::LEAVE) {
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

        connectedPlayerCount = static_cast<int>(std::ranges::count_if(
            peers.begin() + 1, peers.end(), [](const ServerPeer& peer) {
                return peer.sock != INVALID_SOCKET && peer.handshakeComplete;
            }));

        cleardevice();
        setbkmode(TRANSPARENT);
        draw::accentBar(int(60 * szx), int(36 * szy), int(5 * szx),
                        int(36 * szy), theme::primary);
        settextjustify(LEFT_TEXT, TOP_TEXT);
        setcolor(theme::text);
        setfont(-int(37 * szy), 0, app::config.mainFontName.c_str());
        draw::formattedText(int(80 * szx), int(24 * szy), "Hosting a game");
        setcolor(theme::textMuted);
        setfont(-int(17 * szy), 0, app::config.mainFontName.c_str());
        draw::formattedText(int(81 * szx), int(68 * szy),
                 "Share this computer's address with the players, then start.");
        draw::strokeRoundRect(int(470 * szx), int(180 * szy),
                              int(660 * szx), int(370 * szy), int(22 * sz),
                              theme::border, 1);
        settextjustify(CENTER_TEXT, CENTER_TEXT);
        setcolor(theme::primary);
        setfont(-int(22 * szy), 0, app::config.mainFontName.c_str());
        draw::formattedText(int(800 * szx), int(230 * szy), "WAITING FOR PLAYERS");
        setcolor(theme::text);
        setfont(-int(58 * szy), 0, app::config.mainFontName.c_str());
        draw::formattedText(int(800 * szx), int(310 * szy), "{} / {}", connectedPlayerCount,
                 game::playerCount);
        setcolor(theme::textMuted);
        setfont(-int(18 * szy), 0, app::config.mainFontName.c_str());
        draw::formattedText(int(800 * szx), int(390 * szy),
                 "connected players / total seats");
        draw::formattedText(int(800 * szx), int(420 * szy),
                 "Empty seats are filled by bots when you start.");
        startBox.display();
        settextjustify(LEFT_TEXT, TOP_TEXT);
        ui::notice::paint();
    }

    web::wire::closeSocket(listenSock);
    for (int i = 1; i <= game::playerCount; ++i) {
        if (peers[i].sock == INVALID_SOCKET) continue;
        if (!peers[i].handshakeComplete) closePeer(peers, i);
    }
    if (!startRequested || !is_run()) {
        for (int i = 1; i <= game::playerCount; ++i)
            if (peers[i].sock != INVALID_SOCKET) closePeer(peers, i);
        return 0;
    }
    // Any seat that connected but did not complete the handshake is now closed.
    for (int i = 1; i <= game::playerCount; ++i)
        if (peers[i].sock != INVALID_SOCKET && !peers[i].handshakeComplete)
            closePeer(peers, i);

    game::cheatCode = 1048575;
    std::mt19937 mtrd(
        std::chrono::system_clock::now().time_since_epoch().count());
    std::uniform_int_distribution<int> botid_dis(0, 799);
    for (int i = 1; i <= game::playerCount; ++i) {
        if (peers[i].sock != INVALID_SOCKET) {
            game::robotId[i] = -100;  // human player, no bot
            continue;
        }
        game::robotId[i] = botid_dis(mtrd);
        while (((game::config.mode == game::Mode::CITY ||
                 game::config.mode == game::Mode::LAND) &&
                (200 <= game::robotId[i] && game::robotId[i] < 300)) ||
               (game::config.mode != game::Mode::NORMAL &&
                (700 <= game::robotId[i] && game::robotId[i] < 800)))
            game::robotId[i] = botid_dis(mtrd);
        bot::initBot(i, game::robotId[i]);
    }

    game::initGenerals(game::playerPositions);
    game::curTurn = 0;
    game::updateMap();
    game::curTurn = 0;
    for (int i = 1; i <= game::playerCount; ++i)
        game::playerFocus[i] = game::playerPositions[i];
    game::statistics();
    ui::windowData.mapOffsetX =
        -(game::playerPositions[1].y) * tileWidth + 800 * szx;
    ui::windowData.mapOffsetY =
        -(game::playerPositions[1].x) * tileHeight + 450 * szy;
    flushkey();
    flushmouse();
    game::gameStartTime = std::chrono::steady_clock::now().time_since_epoch();
    game::inServer = true;

    // Initial snapshot must be sent after the first statistics() has run:
    // several bots read gameStatistics[].back() on their first move.
    for (int seat = 1; seat <= game::playerCount; ++seat) {
        if (peers[seat].sock == INVALID_SOCKET) continue;
        if (!web::wire::sendFrame(peers[seat].sock, web::wire::STATE,
                                buildStateSnapshot(seat))) {
            closePeer(peers, seat);
            game::isAlive[seat] = 0;
        }
    }

    for (; is_run(); delay_fps(game::gameSpeed)) {
        while (mousemsg()) {
            mouse_msg msg = getmouse();
            if (msg.is_wheel()) ui::zoomTiles(msg.wheel);
        }

        while (kbmsg()) {
            key_msg ch = getkey();
            if (ch.msg == key_msg_up) continue;
            if (ch.key == 27) {
                ui::notice::alert(L"EXIT", L"YOU QUIT THE GAME.");
                for (int i = 1; i <= game::playerCount; ++i)
                    if (peers[i].sock != INVALID_SOCKET)
                        closePeer(peers, i);
                closegraph();
                return 0;
            }
        }

        for (int seat = 1; seat <= game::playerCount; ++seat) {
            if (peers[seat].sock == INVALID_SOCKET) continue;
            if (!web::wire::drainSocket(peers[seat].sock, peers[seat].incoming)) {
                closePeer(peers, seat);
                game::isAlive[seat] = 0;
                continue;
            }
            for (;;) {
                uint8_t type;
                web::wire::Bytes payload;
                int frameResult = web::wire::takeFrame(peers[seat].incoming, type, payload);
                if (frameResult == 0) break;
                if (frameResult < 0) {
                    closePeer(peers, seat);
                    game::isAlive[seat] = 0;
                    break;
                }
                if (type == web::wire::LEAVE) {
                    closePeer(peers, seat);
                    game::isAlive[seat] = 0;
                    break;
                }
                if (type != web::wire::MOVE) continue;
                web::wire::Reader r(payload);
                uint8_t code;
                uint16_t x, y;
                if (!r.readValue(code) || !r.readValue(x) || !r.readValue(y) || !r.atEnd())
                    continue;
                if (code == 0) {
                    if (x >= 1 && x <= mapH && y >= 1 && y <= mapW)
                        game::playerPositions[seat] = {static_cast<int>(x),
                                                   static_cast<int>(y)};
                } else {
                    game::analyzeMove(seat, code == 9 ? 0 : code,
                                        game::playerPositions[seat]);
                }
            }
        }

        game::updateMap();
        for (int i = 1; i <= game::playerCount; ++i)
            game::playerFocus[i] = game::playerPositions[i];
        game::queueBotMoves(false);
        game::resolveMoves();
        game::statistics();
        game::applyElimination();

        for (int seat = 1; seat <= game::playerCount; ++seat) {
            if (peers[seat].sock == INVALID_SOCKET) continue;
            if (!web::wire::sendFrame(peers[seat].sock, web::wire::STATE,
                                    buildStateSnapshot(seat))) {
                closePeer(peers, seat);
                game::isAlive[seat] = 0;
            }
        }

        {
            std::chrono::nanoseconds timePassed =
                std::chrono::steady_clock::now().time_since_epoch() -
                game::gameStartTime;
            int needFlushToTurn =
                ceil(timePassed.count() / 1000000000.0L * game::gameSpeed);
            int lackTurn =
                static_cast<int>(game::curTurn) - needFlushToTurn;
            if (lackTurn >= 0) {
                while (lackTurn > 0) {
                    timePassed =
                        std::chrono::steady_clock::now().time_since_epoch() -
                        game::gameStartTime;
                    needFlushToTurn = ceil(timePassed.count() / 1000000000.0L *
                                           game::gameSpeed);
                    lackTurn =
                        static_cast<int>(game::curTurn) - needFlushToTurn;
                }
                cleardevice();
                printMap(game::cheatCode, game::playerPositions[1]);
                game::ranklist(true);
                ui::view::drawHudBar(
                    {game::curTurn, '.', false, true,
                     game::curTurn * 1.0L /
                         (timePassed.count() / 1'000'000'000.0L),
                     game::curTurn * 1.0L /
                         (timePassed.count() / 1'000'000'000.0L)});
            }
        }
        ui::notice::paint();
    }

    for (int i = 1; i <= game::playerCount; ++i)
        if (peers[i].sock != INVALID_SOCKET) closePeer(peers, i);
    return 0;
}

}  // namespace web::server

namespace web::client {

int runClientGame() {
    cleardevice();
    setrendermode(RENDER_MANUAL);
    ui::init();
    game::inClient = true;
    game::cheatCode = 0;

    if (!web::wire::ensureWinsock()) {
        ui::notice::alert(L"WEB JOIN", L"Could not initialize Winsock.");
        return 0;
    }

    const double clientScaleX = ui::windowData.zoomX;
    const double clientScaleY = ui::windowData.zoomY;
    const double clientScale = min(clientScaleX, clientScaleY);

    button::Rect quitBox, connectButton;
    ThemedEdit addressBox;
    quitBox
        .size(int(220 * clientScaleX), int(60 * clientScaleY))
        .move(int(520 * clientScaleX), int(400 * clientScaleY))
        .textalign(CENTER_TEXT, CENTER_TEXT)
        .fontname(app::config.mainFontName.c_str())
        .fontsize(int(26 * clientScaleY), 0)
        .radius(int(12 * clientScale))
        .frame(1)
        .bgcolor(theme::panel)
        .textcolor(theme::text)
        .addtext(L"Quit game")
        .status = 0;
    connectButton
        .size(int(220 * clientScaleX), int(60 * clientScaleY))
        .move(int(760 * clientScaleX), int(400 * clientScaleY))
        .textalign(CENTER_TEXT, CENTER_TEXT)
        .fontname(app::config.mainFontName.c_str())
        .fontsize(int(26 * clientScaleY), 0)
        .radius(int(12 * clientScale))
        .frame(1)
        .bgcolor(theme::primary)
        .textcolor(theme::bg)
        .addtext(L"Connect")
        .status = 0;
    addressBox.create(false);
    addressBox.move(int(520 * clientScaleX), int(260 * clientScaleY));
    addressBox.size(int(600 * clientScaleX), int(60 * clientScaleY));
    addressBox.setbgcolor(theme::panelHi);
    addressBox.setcolor(theme::text);
    addressBox.setfont(int(28 * clientScaleY), 0, app::config.mainFontName.c_str());
    addressBox.visible(true);
    addressBox.useThemeBorder(int(8 * clientScale));

    web::wire::Bytes inbox;
    SOCKET sock = INVALID_SOCKET;
    bool gotWelcome = false;
    bool gotState = false;
    bool disconnected = false;

    auto drawJoin = [&]() {
        cleardevice();
        setbkmode(TRANSPARENT);
        draw::accentBar(int(60 * clientScaleX), int(36 * clientScaleY), int(5 * clientScaleX),
                        int(36 * clientScaleY), theme::primary);
        settextjustify(LEFT_TEXT, TOP_TEXT);
        setcolor(theme::text);
        setfont(-int(37 * clientScaleY), 0, app::config.mainFontName.c_str());
        draw::formattedText(int(80 * clientScaleX), int(24 * clientScaleY), "Join a game");
        setcolor(theme::textMuted);
        setfont(-int(17 * clientScaleY), 0, app::config.mainFontName.c_str());
        draw::formattedText(int(81 * clientScaleX), int(68 * clientScaleY),
                 "Enter the host's address, then connect.");
        draw::strokeRoundRect(int(470 * clientScaleX), int(180 * clientScaleY),
                              int(700 * clientScaleX), int(330 * clientScaleY), int(22 * clientScale),
                              theme::border, 1);
        setcolor(theme::primary);
        setfont(-int(18 * clientScaleY), 0, app::config.mainFontName.c_str());
        draw::formattedText(int(520 * clientScaleX), int(215 * clientScaleY), "HOST ADDRESS");
        setcolor(theme::textMuted);
        setfont(-int(16 * clientScaleY), 0, app::config.mainFontName.c_str());
        draw::formattedText(int(520 * clientScaleX), int(333 * clientScaleY),
                 "The host must be running a game on the same network.");
        connectButton.display();
        quitBox.display();
        addressBox.drawThemeBorder();
        ui::notice::paint();
    };

    auto pumpClient = [&]() -> bool {
        if (!web::wire::drainSocket(sock, inbox)) return false;
        for (;;) {
            uint8_t type;
            web::wire::Bytes payload;
            int frameResult = web::wire::takeFrame(inbox, type, payload);
            if (frameResult == 0) return true;
            if (frameResult < 0) return false;
            if (type == web::wire::WELCOME) {
                web::wire::Reader r(payload);
                uint8_t seat;
                if (!r.readValue(seat) || !r.atEnd() || seat < 1 ||
                    seat > MAX_PLAYERS)
                    return false;
                playerNumber = seat;
                gotWelcome = true;
            } else if (type == web::wire::REJECT) {
                return false;
            } else if (type == web::wire::STATE) {
                if (!applyStateSnapshot(payload)) return false;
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
                connectButton.detect(msg);
                if (quitBox.status == 2) {
                    closegraph();
                    return 0;
                }
                if (connectButton.status == 2) {
                    connectNow = true;
                    break;
                }
            }
            if (connectNow) break;
            drawJoin();
        }
        if (!connectNow) break;
        std::string hostAddress(25, '\0');
        addressBox.gettext(static_cast<int>(hostAddress.size()),
                           hostAddress.data());
        hostAddress.resize(hostAddress.find('\0'));
        sock = socket(AF_INET, SOCK_STREAM, 0);
        if (sock == INVALID_SOCKET) {
            ui::notice::toast(L"CONNECTION FAILED",
                            L"Could not create a socket.", 3);
            continue;
        }
        SOCKADDR_IN dst{};
        dst.sin_family = AF_INET;
        dst.sin_addr.S_un.S_addr = inet_addr(hostAddress.c_str());
        dst.sin_port = htons(SKPORT);
        if (connect(sock, reinterpret_cast<LPSOCKADDR>(&dst), sizeof(dst)) ==
            SOCKET_ERROR) {
            web::wire::closeSocket(sock);
            ui::notice::toast(L"CONNECTION FAILED",
                            L"Could not connect to the host address.", 3);
            continue;
        }
        web::wire::setNonBlocking(sock);
        web::wire::Bytes handshakePayload;
        web::wire::writeValue<uint16_t>(handshakePayload, web::wire::PROTOCOL_VERSION);
        if (!web::wire::sendFrame(sock, web::wire::HELLO, handshakePayload)) {
            web::wire::closeSocket(sock);
            ui::notice::toast(L"CONNECTION FAILED",
                            L"Could not send the handshake.", 3);
            continue;
        }
        addressBox.visible(false);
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
            setfont(-int(32 * clientScaleY), 0, app::config.mainFontName.c_str());
            draw::formattedText(int(800 * clientScaleX), int(400 * clientScaleY), "Connecting...");
            if (!pumpClient()) break;
            delay_fps(60);
        }
        if (!gotWelcome) {
            web::wire::closeSocket(sock);
            inbox.clear();
            addressBox.visible(true);
            ui::notice::toast(L"CONNECTION FAILED",
                            L"No valid response from the host.", 3);
            continue;
        }
    }
    if (!is_run() || sock == INVALID_SOCKET) return 0;

    // Wait for the host to start the match.  STATE is the authoritative cue.
    for (; is_run() && !gotState; delay_fps(60)) {
        cleardevice();
        setbkmode(TRANSPARENT);
        draw::accentBar(int(60 * clientScaleX), int(36 * clientScaleY), int(5 * clientScaleX),
                        int(36 * clientScaleY), theme::primary);
        settextjustify(LEFT_TEXT, TOP_TEXT);
        setcolor(theme::text);
        setfont(-int(37 * clientScaleY), 0, app::config.mainFontName.c_str());
        draw::formattedText(int(80 * clientScaleX), int(24 * clientScaleY), "Connected");
        setcolor(theme::textMuted);
        setfont(-int(17 * clientScaleY), 0, app::config.mainFontName.c_str());
        draw::formattedText(int(81 * clientScaleX), int(68 * clientScaleY),
                 "Waiting for the host to start the game.");
        draw::strokeRoundRect(int(470 * clientScaleX), int(180 * clientScaleY),
                              int(700 * clientScaleX), int(330 * clientScaleY),
                              int(22 * clientScale), theme::border, 1);
        settextjustify(CENTER_TEXT, CENTER_TEXT);
        setcolor(theme::textMuted);
        setfont(-int(20 * clientScaleY), 0, app::config.mainFontName.c_str());
        draw::formattedText(int(820 * clientScaleX), int(245 * clientScaleY),
                 "YOU HAVE JOINED THE MATCH");
        setcolor(theme::primary);
        setfont(-int(54 * clientScaleY), 0, app::config.mainFontName.c_str());
        draw::formattedText(int(820 * clientScaleX), int(315 * clientScaleY), "Player {}", playerNumber);
        setcolor(theme::textMuted);
        setfont(-int(16 * clientScaleY), 0, app::config.mainFontName.c_str());
        draw::formattedText(int(820 * clientScaleX), int(370 * clientScaleY),
                 "The game starts when the host presses Start.");
        settextjustify(LEFT_TEXT, TOP_TEXT);
        quitBox.display();
        ui::notice::paint();

        while (mousemsg()) {
            mouse_msg msg = getmouse();
            quitBox.detect(msg);
            if (quitBox.status == 2) {
                web::wire::sendFrame(sock, web::wire::LEAVE, {});
                web::wire::closeSocket(sock);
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
            ui::notice::alert(L"CONNECTION LOST",
                            disconnected ? L"The host disconnected."
                                         : L"The host did not start the game.");
        }
        return 0;
    }

    game::cheatCode = 0;
    ui::windowData.mapOffsetX =
        -(game::playerPositions[playerNumber].y) * tileWidth + 800 * clientScaleX;
    ui::windowData.mapOffsetY =
        -(game::playerPositions[playerNumber].x) * tileHeight + 450 * clientScaleY;
    std::deque<int> movement;
    printMap(0, game::playerPositions[playerNumber]);
    bool gameEnd = 0;
    int moveRow = 0, moveColumn = 0;
    int mouseHeld = 0;
    int lastMouseX = 0, lastMouseY = 0;
    bool moved = false;
    std::chrono::steady_clock::duration pressTime;
    flushkey();
    flushmouse();
    game::gameStartTime = std::chrono::steady_clock::now().time_since_epoch();

    for (; is_run(); delay_fps(std::min(game::gameSpeed + 0.5, 120.5))) {
        moveRow = game::playerPositions[playerNumber].x;
        moveColumn = game::playerPositions[playerNumber].y;

        while (mousemsg()) {
            mouse_msg msg = getmouse();
            if (msg.is_wheel()) ui::zoomTiles(msg.wheel);
            if (msg.is_move()) {
                if (mouseHeld == 1)
                    ui::dragMap(msg, lastMouseX, lastMouseY, &moved);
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
                    if (!moved && now - pressTime < 300ms) {
                        if (msg.x >= ui::windowData.mapOffsetX &&
                            msg.y >= ui::windowData.mapOffsetY &&
                            msg.x <= ui::windowData.mapOffsetX +
                                         tileWidth * mapW &&
                            msg.y <= ui::windowData.mapOffsetY +
                                         tileHeight * mapH) {
                            moveRow = (msg.y - ui::windowData.mapOffsetY +
                                      tileHeight - 1) /
                                     tileHeight;
                            moveColumn = (msg.x - ui::windowData.mapOffsetX +
                                      tileWidth - 1) /
                                     tileWidth;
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
                    ui::notice::alert(L"EXIT", L"YOU QUIT THE GAME.");
                    web::wire::sendFrame(sock, web::wire::LEAVE, {});
                    web::wire::closeSocket(sock);
                    closegraph();
                    return 0;
                }
                case int('\b'): {
                    if (!game::isAlive[playerNumber]) break;
                    if (!ui::notice::confirm(L"CONFIRM SURRENDER",
                                           L"ARE YOU SURE TO SURRENDER?"))
                        break;
                    web::wire::sendFrame(sock, web::wire::LEAVE, {});
                    web::wire::closeSocket(sock);
                    closegraph();
                    return 0;
                }
            }
        }

        while (!movement.empty()) {
            int code = movement.front();
            movement.pop_front();
            web::wire::Bytes payload;
            web::wire::writeValue<uint8_t>(payload, static_cast<uint8_t>(code));
            web::wire::writeValue<uint16_t>(payload, static_cast<uint16_t>(moveRow));
            web::wire::writeValue<uint16_t>(payload, static_cast<uint16_t>(moveColumn));
            if (!web::wire::sendFrame(sock, web::wire::MOVE, payload)) {
                web::wire::closeSocket(sock);
                ui::notice::alert(L"CONNECTION LOST",
                                L"Could not send the move.");
                return 0;
            }
        }

        if (!pumpClient()) {
            web::wire::closeSocket(sock);
            ui::notice::alert(L"CONNECTION LOST", L"The host disconnected.");
            return 0;
        }

        if (!gameEnd) {
            int aliveMask = 0;
            for (int i = 1; i <= game::playerCount; ++i)
                aliveMask |= (game::isAlive[i] << i);
            if (__builtin_popcount(aliveMask) == 1) {
                ui::notice::alert(
                    L"GAME END",
                    std::format(
                        L"PLAYER {} WON!\nTHE GAME WILL CONTINUE.\n"
                        L"YOU CAN PRESS [ESC] TO EXIT.",
                        playerInfo[std::__lg(aliveMask)].name));
                gameEnd = 1;
                game::cheatCode = 1048575;
            }
        }

        {
            std::chrono::nanoseconds timePassed =
                std::chrono::steady_clock::now().time_since_epoch() -
                game::gameStartTime;
            int needFlushToTurn =
                ceil(timePassed.count() / 1000000000.0L * game::gameSpeed);
            int lackTurn =
                static_cast<int>(game::curTurn) - needFlushToTurn;
            if (lackTurn >= 0) {
                while (lackTurn > 0) {
                    timePassed =
                        std::chrono::steady_clock::now().time_since_epoch() -
                        game::gameStartTime;
                    needFlushToTurn = ceil(timePassed.count() / 1000000000.0L *
                                           game::gameSpeed);
                    lackTurn =
                        static_cast<int>(game::curTurn) - needFlushToTurn;
                }
                cleardevice();
                printMap(0, game::playerPositions[playerNumber]);
                game::ranklist(true);
                ui::view::drawHudBar(
                    {game::curTurn, '.', true, true,
                     game::curTurn * 1.0L /
                         (timePassed.count() / 1'000'000'000.0L),
                     game::curTurn * 1.0L /
                         (timePassed.count() / 1'000'000'000.0L)});
            }
        }
        ui::notice::paint();
    }

    web::wire::closeSocket(sock);
    return 0;
}

}  // namespace web::client

#endif  // LGWEB_HPP_

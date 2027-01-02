/* This is LGdef.hpp file of LocalGen.                                   */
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

#ifndef LGDEF_HPP_
#define LGDEF_HPP_

#ifndef UNICODE
#define UNICODE
#endif

// This file is due to be splited. It's too long and contains too many things.

/**** OVERALL HEADERS ****/

/** C/C++ file operations **/
#include <cstdio>
#include <filesystem>
#include <fstream>
/** C/C++ string operations **/
#include <cstring>
#include <string>
/** C/C++ fixed-width integers & conversions **/
#include <cstdint>
#include <cstdlib>
/** C/C++ time operations **/
#include <ctime>
/** C++ random library **/
#include <random>
/** C++ time library **/
#include <chrono>
/** C++ STL **/
#include <algorithm>
#include <functional>
#include <ranges>
#include <span>
#include <string_view>
/** used containers (other than string) **/
#include <array>
#include <deque>
#include <map>
#include <queue>
#include <unordered_map>
#include <vector>
/** thread operations **/
#include <mutex>
#include <thread>
/** web operations (of Windows) **/
#include <winsock2.h>
/** Win32 library **/
#include <windows.h>

// <deprecated> macros
#ifndef SZXC_DEPRECATED
#define SZXC_DEPRECATED [[deprecated]]
#endif  // SZXC_DEPRECATED
#ifndef SZXC_DEPRECATED_S
#define SZXC_DEPRECATED_S(str) [[deprecated(str)]]
#endif  // SZXC_DEPRECATED_S

#include "glib/GLIB_HEAD.hpp"

/** EGE Graphics library **/
#include <ege/sys_edit.h>  // text boxes of EGE
#include <graphics.h>      // main file of EGE

/** project header **/
#include "core/config.h"
#include "core/game_types.hpp"
#include "version.h"  // version constants and build number

/** using **/
using std::deque;
using std::max;
using std::min;
using std::string;
using std::to_string;
using std::to_wstring;
using std::vector;
using std::wstring;
using namespace std::literals;

/**** structures ****/

/**
 * @brief Struct storing the general information of a map.
 */
struct MapInfoS {
    index_t id;       // map id in storage
    wstring chineseName;  // chinese(or other languages) name of map
    wstring englishName;  // english name of map (generic)
    wstring author;     // author of the map
    pos_t height;     // map height
    pos_t width;      // map width
    int generalCount;   // count of generals of map
    int swampCount;     // count of swamps of map
    int cityCount;      // count of cities of map
    int mountainCount;  // count of mountains of map
    int plainCount;     // count of plains of map
    std::filesystem::path mapFile;  // map file name (stored in 'maps' folder)
};

/**
 * @brief Struct saving a player move (in replay).
 */
struct movementS {
    index_t id;
    int op;          // player move type
    turn_t turn;     // turn number when the move occurs
    void clear() {   // move clearance; construct a void move.
        id = turn = op = 0;
    }
};

/**
 * @brief Struct saving the basic information of a player.
 */
struct playerS {
    wstring name;  /* player name */
    color_t color; /* player color */
};

inline TileView view(int visibilityMask, pos_t x, pos_t y);
inline TileView view(int visibilityMask, Coord position);

//====value====//

SZXC_DEPRECATED string username;  // game user's name
PIMAGE uiImages[55];                  // software used images
MapInfoS mapInfo[5005];           // storing all imported maps
Tile gameMap[MAX_MAP_SIZE + 5][MAX_MAP_SIZE + 5];  /* current game map */
playerS playerInfo[64] = {
    // player information (default written)
    {L"White", 0xffFFFFFF},      {L"Red", 0xffFF0000},
    {L"LightBlue", 0xff2792FF},  {L"Green", 0xff008000},
    {L"Teal", 0xff008080},       {L"Orange", 0xffFF7010},
    {L"Pink", 0xffF032E6},       {L"Purple", 0xff800080},
    {L"Maroon", 0xff9B0101},     {L"Yellow", 0xffB3AC32},
    {L"Brown", 0xff9A5E24},      {L"Blue", 0xff1031FF},
    {L"PurpleBlue", 0xff594CA5}, {L"YellowGreen", 0xff85A91C},
    {L"LightRed", 0xffF87375},   {L"LightPurple", 0xffB47FCA},
    {L"LightBrown", 0xffB49971},
};

pos_t mapH, mapW;             // height and width of map
int tileWidth, tileHeight;  // tile height and width when printing
index_t mapCount;               // count of imported maps

Coord lastTurnPositions[20];  // every player's last turn coordinate (in game)

/**** ALL functions ****/

// quick game map functions
inline index_t& mapPlayerAt(pos_t x, pos_t y) { return gameMap[x][y].player; }
inline int& mapTypeAt(pos_t x, pos_t y) { return gameMap[x][y].type; }
inline army_t& mapArmyAt(pos_t x, pos_t y) { return gameMap[x][y].army; }
inline bool& mapLitAt(pos_t x, pos_t y) { return gameMap[x][y].lit; }
inline index_t& mapPlayerAt(Coord c) { return gameMap[c.x][c.y].player; }
inline int& mapTypeAt(Coord c) { return gameMap[c.x][c.y].type; }
inline army_t& mapArmyAt(Coord c) { return gameMap[c.x][c.y].army; }
inline bool& mapLitAt(Coord c) { return gameMap[c.x][c.y].lit; }

std::wstring decodeUtf8Text(std::wstring_view text);

/**
 * @brief Function for checking whether the username is valid.
 *
 * @param username string
 * @return true
 * @return false
 */
bool checkValidUsername(std::string_view username) {
    if (username.size() < 3 || username.size() > 16) return false;
    return std::ranges::all_of(username, [](unsigned char c) {
        return c >= 32 && c <= 126;
    });
}

/**
 * @brief Function for safely exiting software.
 */
inline void exitExe() {
    WSACleanup();
    exit(0);
}

/**
 * @brief Check whether the tile is visible according to the visibilityMask.
 *
 * @return true
 * @return false
 */
bool isVisible(pos_t x, pos_t y, int visibilityMask);
/**
 * @brief Print a tile's army number.
 *
 * @param visible whether the tile is visible
 * @param army army number
 * @param player player occupying the tile
 * @param cellRow tile coordinate on x-axis
 * @param cellColumn tile coordinate on y-axis
 */
void printTileNum(bool visible, army_t army, pos_t cellRow,
                   pos_t cellColumn, bool halfArmy = false);

void createRandomMap(pos_t height,
                     pos_t width);  // generate random map (special) with H and W
void createStandardMap(
    pos_t height, pos_t width);  // generate standard map (special) with H and W
void createMazeMap(
    pos_t height, pos_t width, int ringTYPE,
    int routeTYPE);  // generate labyrinth map (special) with H and W
void createFullCityMap(pos_t height, pos_t width, army_t armyMN,
                       army_t armyMX, index_t playerCount);
void createFullPlainMap(pos_t height, pos_t width);

void initMaps();
void readMap(int mid);                // read map and copy to gameMap
void printMap(int visibilityMask, Coord focusPosition,
              bool halfArmy = false);  // print the current gameMap
void drawMapTypeOptions(int selectedType, int top);

std::pair<long long, long long> binarySearch(long long curTurn);
std::string encodeMap();
bool decodeMap(std::string_view encoded);

namespace config {
inline const wstring configFileExt = L".lgsts";
inline const wstring configFile = L"_settings" + configFileExt;
inline const string replayFileExt = ".lgr4";

inline bool createIfMissing();
inline void load(app::Config& appConfig, game::Config& gameConfig);
inline void save(const app::Config& appConfig,
                 const game::Config& gameConfig);
}  // namespace config

/*** graphics ***/

bool FullScreen(HWND hwnd, int fullscreenWidth = GetSystemMetrics(SM_CXSCREEN),
                int fullscreenHeight = GetSystemMetrics(SM_CYSCREEN),
                int colourBits = 32, int refreshRate = 60);

/**
 * @brief Namespace for EGE graphics (except image operations)
 */
namespace ui {
constexpr color_t bgColor = theme::bg;         // background color
constexpr color_t mainColor = theme::primary;  // main color
constexpr color_t errorColor = 0xfffbbbbb;    // error color
PIMAGE iconImg;                             // favicon image
string fileName;                            // ???
SZXC_DEPRECATED int optionGameSpeed = 1;  // temporary variable for speed (deprecated)
int optionPlayerCount = 0;                  // temporary variable for count of players
int mapSelected = 0;            // ID of the map selected
int cheatCode = 0;              // binary code of visibility in game
/**
 * @brief Struct for storing printing info of map.
 */
struct WindowData {
    int heightPerTile;    // tile height in printing
    int widthPerTile;     // tile width in printing
    int mapHeight, mapWidth;  // map dimensions
    double zoomX, zoomY;   // window size zoom (relative to 1600x900)
    int mapOffsetX, mapOffsetY;  // location of map in printing
} windowData;              // storing variable
inline double zoomX(double X) {
    return X * windowData.zoomX;
}
inline double zoomY(double Y) {
    return Y * windowData.zoomY;
}
/**
 * @brief Zoom the map by one mouse-wheel notch.
 */
inline void zoomTiles(int wheel) {
    tileWidth += wheel / 120;
    tileHeight += wheel / 120;
    tileWidth = max(tileWidth, 2);
    tileHeight = max(tileHeight, 2);
}
/**
 * @brief Pan the map while a drag is in progress.
 *
 * @param lastMouseX,lastMouseY in/out: last mouse position
 * @param moved      set to true when provided
 */
inline void dragMap(const mouse_msg& msg, int& lastMouseX, int& lastMouseY, bool* moved) {
    windowData.mapOffsetX += msg.x - lastMouseX;
    windowData.mapOffsetY += msg.y - lastMouseY;
    lastMouseX = msg.x, lastMouseY = msg.y;
    if (moved) *moved = true;
}
void WelcomePage();
void configPage();
void localOptions();
void webOptions();
void createMapPage();
void replayPage();
void doMapSelect();
void importGameConfig(bool hasPreview = false,
                        std::function<void()> refreshPreview = nullptr);
void setMapMetrics(int tileHeight, int tileWidth, int mapHeight, int mapWidth);
int selectedWindowSizeIndex = 0;
void initWindowSize();
bool cheatCodeSelected[13];
void init();
void initPages();
}  // namespace ui

page::Page p_config;

/**** others ****/

namespace game {
bool inReplay;
bool inCreate;
bool inServer;
bool inClient;
turn_t curTurn;
int cheatCode;
index_t playerCount;
int isAlive[64];
index_t robotId[64];
int gameSpeed;
string playerNames[64];
std::vector<index_t> team[64];
Coord generalPositions[64];
std::deque<Move> pendingMoves;
Coord playerPositions[64];
Coord playerFocus[64];
std::chrono::nanoseconds gameStartTime;
vector<turnStatS> gameStatistics[64];

void init(int initialCheatCode, index_t playerCountValue, int gameSpeedValue);
bool impassable(int tileType);
unsigned alivePlayerMask();
void capture(index_t capturer, index_t capturedPlayer);
SZXC_DEPRECATED_S("Will be deleted in ver.5.")
int analyzeMove(index_t playerId, int moveCode, Coord& focusPosition);
int checkMove(Move move);
void resolveMoves();
void initGenerals(Coord generalCoordinates[]);
void updateMap();
void statistics();
void applyElimination();
void queueBotMoves(bool recordReplay);
void ranklist(bool print);
void printAnalysis();
}  // namespace game
using game::impassable;

namespace replay {
const string replayFileName = "replay";
char toBase64Char(int x);
int fromBase64Char(char x);
string encodeBase64Number(std::uint64_t x, int len = -1);
int decodeBase64Number(std::span<const char> digits);
string encodeTile(const Tile& B);
struct Movement {
    Move move;
    Movement();
    Movement(Move c);
    string zip();
};
Movement decodeMove(std::span<const char> buf);
struct ReplayRecorder {
    string Filename;
    std::ofstream file;
    bool recording = false;  ///< false when the current game is not recorded
    ReplayRecorder(string Fname = replayFileName);
    void initReplay(string Fname = replayFileName);
    void newTurn();
    void newMove(Movement mov);
} replayRecorder;
int queueReplayMove(Movement mov);
struct ReplayEngine {
    string Filename;
    vector<char> replayData;
    turn_t totalTurns = 0, curTurn = 0;
    index_t replaySize = 0;
    vector<index_t> turnOffsets;  ///< file offset of each turn's leading '_' marker
    Tile startMap[MAX_MAP_SIZE + 5][MAX_MAP_SIZE + 5];
    Coord startGenCoo[64];
    ReplayEngine(string Fname = replayFileName);
    void resetGame();
    bool stepForward();
    bool seekTo(turn_t turnid);
    bool stepBackward();
    bool initReplay(string Fname = replayFileName);
} replayEngine;
}  // namespace replay

namespace game::local {
int runLocalGame();
};

namespace web::server {
int runHostGame();
};  // namespace web::server

namespace web::client {
index_t playerNumber;
int runClientGame();
};  // namespace web::client

namespace ui::notice {
/// Non-blocking toast. tone: 0 info, 1 success, 2 warning, 3 danger.
void toast(const wstring& title, const wstring& message, int tone = 0,
           int durationMs = 3600);
/// Blocking in-window prompts, reserved for game-over and exit flows.
void alert(const wstring& title, const wstring& message);
bool confirm(const wstring& title, const wstring& message);
/// Draw pending toasts over the current frame.
void paint();
}  // namespace ui::notice

/**
 * @brief Main Page Function. This page occurs when entering the program.
 */
void MainPage() {
    ui::iconImg = newimage();
    getimage(ui::iconImg, "PNG", "IMAGE_FAVICON");
    ui::WelcomePage();
    //	ui::localOptions();
    return;
}

#endif  // __LGDEF_HPP__

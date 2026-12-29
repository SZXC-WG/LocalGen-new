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
#include <io.h>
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

/** BASIC TYPE SPECIFICATIONS **/

/* integer types  */
using i8 = int8_t;
using i16 = int16_t;
using i32 = int32_t;
using i64 = int64_t;
using u8 = uint8_t;
using u16 = uint16_t;
using u32 = uint32_t;
using u64 = uint64_t;
/* GCC and Clang only provide __int128 on targets wide enough for it (x86_64,
 * aarch64, ...), never on i686. No code currently uses these two aliases, so
 * they are simply not defined where the type does not exist. */
#if defined(__SIZEOF_INT128__)
using i128 = __int128_t;
using u128 = __uint128_t;
#endif
/* floatint-point types */
#if __cplusplus < 202302L
using f32 = double;  // float is rubbish
using f64 = double;
using f80 = long double;
#else
using f16 = float16_t;
using f32 = float32_t;
using f64 = float64_t;
using f128 = float128_t;
#endif

/**** constants ****/

inline constexpr int dx[5] = {0, -1, 0, 1, 0};
inline constexpr int dy[5] = {0, 0, -1, 0, 1};
constexpr int LEN_ZIP = 100005, CHAR_AD = 48;
constexpr int SKPORT = 14514;
constexpr int MAX_PLAYERS = 16;
/// Maximum map width and height.
constexpr int MAX_MAP_SIZE = 100;
/// Upper bound for the in-game speed control and received speed settings.
constexpr int MAX_GAME_SPEED = 1000;
constexpr int MAX_REPLAY_TURNS = 1000000;

enum tile_type_e {
    TILE_PLAIN = 0,
    TILE_SWAMP = 1,
    TILE_MOUNTAIN = 2,
    TILE_GENERAL = 3,
    TILE_CITY = 4,
    TILE_DESERT = 5,
    TILE_LOOKOUT = 6,
    TILE_OBSERVATORY = 7,

    TILE_OBSTACLE = -1,  // obstacle: unseen mountain or city
};

enum special_map_id_e {
    MAP_RANDOM_ID = 1,
    MAP_STANDARD_ID = 2,
    MAP_SP_MAZE_ID = 3,
    MAP_MR_MAZE_ID = 4,
    MAP_SP_SMAZE_ID = 5,
    MAP_MR_SMAZE_ID = 6,
    MAP_CITY_ID = 7,
    MAP_PLAIN_ID = 8,
};

/**** structures ****/

/**
 * @brief Struct storing the general information of a map.
 */
struct MapInfoS {
    int id;           // map id in storage
    wstring chineseName;  // chinese(or other languages) name of map
    wstring englishName;  // english name of map (generic)
    wstring author;     // author of the map
    int height;       // map height
    int width;        // map width
    int generalCount;   // count of generals of map
    int swampCount;     // count of swamps of map
    int cityCount;      // count of cities of map
    int mountainCount;  // count of mountains of map
    int plainCount;     // count of plains of map
    string mapFile;   // map file name (stored in 'maps' folder)
};

/**
 * @brief Struct saving a player move (in replay).
 */
struct movementS {
    int id, op;      // id: player ID; op: player move type.
    long long turn;  // turn number when the move occurs
    void clear() {   // move clearance; construct a void move.
        id = turn = op = 0;
    }
};

/**
 * @brief Struct saving the coordinate of a player's focused tile.
 */
struct Coord {
    int x, y;
    Coord() = default;
    Coord(int x, int y) : x(x), y(y) {};
};
bool operator==(Coord a, Coord b) { return a.x == b.x && a.y == b.y; }
bool operator!=(Coord a, Coord b) { return a.x != b.x || a.y != b.y; }
Coord operator+(Coord a, Coord b) { return Coord(a.x + b.x, a.y + b.y); }
Coord operator-(Coord a, Coord b) { return Coord(a.x - b.x, a.y - b.y); }
bool operator<(Coord a, Coord b) {
    return a.x < b.x || (a.x == b.x && a.y < b.y);
}
bool operator>(Coord a, Coord b) {
    return a.x > b.x || (a.x == b.x && a.y > b.y);
}
bool operator<=(Coord a, Coord b) {
    return a.x < b.x || (a.x == b.x && a.y <= b.y);
}
bool operator>=(Coord a, Coord b) {
    return a.x > b.x || (a.x == b.x && a.y >= b.y);
}

/**
 * @brief Struct saving the basic information of a player.
 */
struct playerS {
    wstring name;  /* player name */
    color_t color; /* player color */
};

/* tile type: 0->plain, 1->swamp, 2->mountain, 3->general, 4->city, 5->desert,
 * 6->lookout, 7->observatory */
/* only for v5 and before */

/**
 * @brief Struct saving the basic information of a tile.
 */
struct Tile {
    int player;     /* the player who holds this tile */
    int type;       /* the tile's type */
    long long army; /* count of army on this tile */
    bool lit;       /* whether the tile is lighted(lit) */
};

/**
 * @brief Struct giving player correct view of a tile.
 */
struct TileView {
    bool visible;   /* whether the tile is visible */
    int player;     /* the player who holds this tile; -1 for not seen */
    int type;       /* the tile's type; -1 for obstacle */
    long long army; /* count of army on this tile; if not seen, set to 0 */
                    // no lit field 'cause it's useless
};

inline TileView view(int visibilityMask, int x, int y);
inline TileView view(int visibilityMask, Coord position);

/**
 * @brief Struct saving a player move (in game).
 */
struct Move {
    int id;         // player id of move
    Coord from;    // coordinate from
    Coord to;      // coordinate to
    bool takeHalf = false;  // send floor(army / 2) instead of army - 1
};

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

int mapH, mapW;               // height and width of map
int tileWidth, tileHeight;  // tile height and width when printing
int mapCount;                   // count of imported maps

Coord lastTurnPositions[20];  // every player's last turn coordinate (in game)

/**** ALL functions ****/

// quick game map functions
inline int& mapPlayerAt(int x, int y) { return gameMap[x][y].player; }
inline int& mapTypeAt(int x, int y) { return gameMap[x][y].type; }
inline long long& mapArmyAt(int x, int y) { return gameMap[x][y].army; }
inline bool& mapLitAt(int x, int y) { return gameMap[x][y].lit; }
inline int& mapPlayerAt(Coord c) { return gameMap[c.x][c.y].player; }
inline int& mapTypeAt(Coord c) { return gameMap[c.x][c.y].type; }
inline long long& mapArmyAt(Coord c) { return gameMap[c.x][c.y].army; }
inline bool& mapLitAt(Coord c) { return gameMap[c.x][c.y].lit; }

std::wstring decodeUtf8Text(std::wstring_view text);

/**
 * @brief Function for checking whether the username is valid.
 *
 * @param username string
 * @return true
 * @return false
 */
bool checkValidUsername(string username) {
    if (username.size() < 3 || username.size() > 16) return 0;
    for (int i = 0; i < username.size(); ++i) {
        int x = username[i];
        if (x < 32 || x > 126) return 0;
    }
    return 1;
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
bool isVisible(int x, int y, int visibilityMask);
/**
 * @brief Print a tile's army number.
 *
 * @param visible whether the tile is visible
 * @param army army number
 * @param player player occupying the tile
 * @param cellRow tile coordinate on x-axis
 * @param cellColumn tile coordinate on y-axis
 */
void printTileNum(bool visible, long long army, int cellRow,
                   int cellColumn, bool halfArmy = false);

void createRandomMap(int height,
                     int width);  // generate random map (special) with H and W
void createStandardMap(
    int height, int width);  // generate standard map (special) with H and W
void createMazeMap(
    int height, int width, int ringTYPE,
    int routeTYPE);  // generate labyrinth map (special) with H and W
void createFullCityMap(int height, int width, long long armyMN, long long armyMX,
                       int playerCount);
void createFullPlainMap(int height, int width);

void getAllFiles(string path, std::vector<string>& files, string fileExt);
void initMaps();
void readMap(int mid);                // read map and copy to gameMap
void printMap(int visibilityMask, Coord focusPosition,
              bool halfArmy = false);  // print the current gameMap
void drawMapTypeOptions(int selectedType, int top);

std::pair<long long, long long> binarySearch(long long curTurn);
std::string encodeMap();
bool decodeMap(std::string_view encoded);

/*** configuration ***/

namespace game {
enum class Mode : std::uint8_t { NORMAL, CITY, LAND };

struct Modifiers {
    bool Leapfrog = false;   // unavailable in modes other than NORMAL
    bool CityState = false;
    bool MistyVeil = false;
    bool SilentWar = false;
    bool Watchtower = false;
    bool DeepSwamp = false;
    bool SuburbPlain = false;
    bool NeutralResist = false;
};

/// Configuration that affects the rules of one game.
class Config {
   public:
    bool enableGodPower = false;  // god power - originated from v1.0.0 bug

    /**
     * NORMAL: 普通
     * CITY: 城邦，只要 CITY > 0 即可为国
     * LAND: 社稷江山，只要 TOT > 0 即可为国
     */
    Mode mode = Mode::NORMAL;
    std::array<short, 3> plainRate = {25, 25, 2};
    Modifiers modifier;
};

inline Config config;
}  // namespace game

namespace app {
/// Configuration shared by every game in the application.
class Config {
   public:
    wstring userName{(L"Anonymous"s + wstring(16, 0)).c_str(), 16};
    unsigned short defaultPlayerNum = 2;
    unsigned short defaultSpeed = 1;
    unsigned short defaultUserId = 1;  // for player color
    bool enableGongSound = true;
    wstring replayFileName{(L"replay"s + wstring(50, 0)).c_str(), 50};
    bool enableBetaTag = true;          // currently no change allowed
    unsigned short socketPort = 14514;  // no change allowed
    wstring mainFontName{(L"Quicksand"s + wstring(30, 0)).c_str(), 30};
    unsigned short tileMinFontSize = 8;
    unsigned short tileMaxFontSize = 18;
    bool enableAnalysisInGame = true;
};

inline Config config;
}  // namespace app

namespace config {
inline const wstring configFileExt = L".lgsts";
inline const wstring configFile = L"_settings" + configFileExt;
inline const string replayFileExt = ".lgr4";

/// Settings wire format: 125 little-endian 16-bit units, 250 bytes on disk.
inline constexpr std::size_t SETTINGS_SERIALIZED_SIZE = 125;
using SerializedConfig =
    std::array<std::uint16_t, SETTINGS_SERIALIZED_SIZE>;
inline SerializedConfig serialize(const app::Config& appConfig,
                                  const game::Config& gameConfig);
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
inline __attribute__((always_inline)) double zoomX(double X) {
    return X * windowData.zoomX;
}
inline __attribute__((always_inline)) double zoomY(double Y) {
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
int curTurn;
int cheatCode;
int playerCount;
int isAlive[64];
int robotId[64];
int gameSpeed;
string playerNames[64];
std::vector<int> team[64];
Coord generalPositions[64];
std::deque<Move> pendingMoves;
Coord playerPositions[64];
Coord playerFocus[64];
std::chrono::nanoseconds gameStartTime;
struct turnStatS {
    int id;
    int plain, city, mount, swamp, desert;
    long long army;
    Coord focus, position;
    inline int totalLand() const { return plain + city + mount + swamp + desert; }
    inline long long armyInHand() const {
        if (mapPlayerAt(position) != id) return 0;
        return mapArmyAt(position);
    }
};
vector<turnStatS> gameStatistics[64];

void init(int initialCheatCode, int playerCountValue, int gameSpeedValue);
bool impassable(int tileType);
void capture(int capturer, int capturedPlayer);
SZXC_DEPRECATED_S("Will be deleted in ver.5.")
int analyzeMove(int playerId, int moveCode, Coord& focusPosition);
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
string encodeBase64Number(int x, int len = -1);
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
    int totalTurns = 0, replaySize = 0, curTurn = 0;
    vector<int> turnOffsets;  ///< file offset of each turn's leading '_' marker
    Tile startMap[MAX_MAP_SIZE + 5][MAX_MAP_SIZE + 5];
    Coord startGenCoo[64];
    ReplayEngine(string Fname = replayFileName);
    void resetGame();
    bool stepForward();
    bool seekTo(int turnid);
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
int playerNumber;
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
    std::mt19937 mtrd(
        std::chrono::system_clock::now().time_since_epoch().count());
    ui::iconImg = newimage();
    getimage(ui::iconImg, "PNG", "IMAGE_FAVICON");
    ui::WelcomePage();
    //	ui::localOptions();
    return;
}

#endif  // __LGDEF_HPP__

# Bot Development & API Reference

LocalGen v6 bots are **C++20** classes compiled directly into both the desktop application (`LocalGen-new`) and the headless simulator CLI (`localgen-sim`). This document provides a complete technical reference for building, registering, testing, and submitting a bot.

## Quick Start

1. Copy [`src/bots/template.cpp`](../src/bots/template.cpp) (or inspect [`src/bots/DummyBot.cpp`](../src/bots/DummyBot.cpp) for a working example) to a new single file under `src/bots/`, e.g. `src/bots/myBot.cpp`.
2. Include `"core/bot.h"` and `"core/game.hpp"`.
3. Define a class inheriting from `BasicBot`, override `init(...)` and `requestMove(...)`, and register it with `BotRegistrar`.
4. Add `src/bots/myBot.cpp` to `LOCALGEN_BOT_SOURCES` in [`CMakeLists.txt`](../CMakeLists.txt).
5. Build the project and evaluate your bot with `localgen-sim`.

### Minimal Working Bot

```cpp
// Copyright (C) 2026 YourName
// SPDX-License-Identifier: GPL-3.0-or-later

#include <algorithm>
#include <array>
#include <random>

#include "core/bot.h"
#include "core/game.hpp"

class MyBot : public BasicBot {
   private:
    static constexpr std::array<Coord, 4> kDirs = {
        {{-1, 0}, {1, 0}, {0, -1}, {0, 1}}};

    index_t myId = -1;
    std::mt19937 rng{std::random_device{}()};

   public:
    void init(index_t playerId, const GameConstantsPack& constants) override {
        myId = playerId;
        (void)constants;  // Save map dimensions, playerCount, or modifiers here
    }

    void requestMove(const BoardView& boardView,
                     const std::vector<RankItem>& rank) override {
        (void)rank;
        moveQueue.clear();  // Replace any stale moves if planning per half-turn

        Coord bestSrc{-1, -1};
        army_t bestArmy = 1;
        boardView.forEachTile([&](Coord pos, const TileView& tile) {
            if (tile.occupier == myId && tile.army > bestArmy) {
                bestArmy = tile.army;
                bestSrc = pos;
            }
        });
        if (bestSrc.x == -1) return;

        auto dirs = kDirs;
        std::ranges::shuffle(dirs, rng);
        for (Coord d : dirs) {
            Coord dst = bestSrc + d;
            if (boardView.isInvalidPos(dst)) continue;
            if (isImpassableTile(boardView.tileAt(dst).type)) continue;
            moveQueue.emplace_back(MoveType::MOVE_ARMY, bestSrc, dst, false);
            return;
        }
    }
};

static BotRegistrar<MyBot> myBot_reg("MyBot");
```

> [!IMPORTANT]
> - **Do not define custom constructors requiring arguments** — `BotRegistrar<T>` instantiates your bot via `std::make_unique<T>()`.
> - **Use `BotRegistrar` (not the removed `REGISTER_BOT` macro)** — `static BotRegistrar<MyBot> myBot_reg("MyBot");` registers your bot at startup with a unique name (duplicates overwrite earlier registrations).
> - **Keep every bot self-contained in a single `.cpp` file** inside `src/bots/` and avoid exposing symbols that could collide across translation units (wrap helpers in an anonymous `namespace` or class scope).

## Game Loop & Lifecycle

Understanding the exact execution order inside `BasicGame::step()` ([`src/core/game.hpp`](../src/core/game.hpp)) helps avoid off-by-one turn bugs:

1. **Initialization (`BasicGame::init()`):**
   - Places player Generals and computes initial vision using the modifiers selected in the UI or validated by the CLI.
   - Connects all players' `sendMessage(...)` callbacks.
   - Calls `init(playerId, constants)` once per player.
2. **Each Half-Turn (`BasicGame::step()`):**
   1. Calls `step()` on each alive player to pop the next move from `moveQueue` (discarding illegal moves until a legal move is found or `moveQueue` is empty).
   2. On half-turn 0 (`curHalfTurn == 0`), queues system notices for modifiers and special tiles.
   3. Processes surrenders, sorts army moves by priority, and executes them.
   4. Ticks active surrender countdowns (50 half-turns to neutralize).
   5. If only 1 player remains alive, queues `GameMessageWin`.
   6. Advances the clock (`++curHalfTurn`). When `(curHalfTurn & 1) == 0` (full turn completed), applies city/general `+1`, swamp `-1`, and (every 25 full turns / 50 half-turns) map-wide `+1` (excluding deserts).
   7. Updates `Vision` for the new board state.
   8. Computes the sorted `ranklist()`, dispatches queued half-turn events, and calls `requestMove(boardView, rank)` for every alive player.

> [!NOTE]
> - `requestMove(...)` is called **once every half-turn** (at the end of `step()`), **not** once per full turn.
> - The first `requestMove(...)` runs at the end of half-turn 0 before full turn 1 growth, so Generals still have `army == 1` and any `MOVE_ARMY` queued then is discarded on half-turn 1. Generals reach `2` army at the end of half-turn 1, making half-turn 2 the first legal army move.
> - Track half-turns inside your bot if needed (e.g., increment a counter in `requestMove()`).

## Core API Reference

### Base Classes & Events (`src/core/bot.h`, `src/core/player.hpp`, `src/core/message.hpp`)

`BasicBot` inherits publicly from `Player`.

| Member / Method | Description |
| --- | --- |
| `std::deque<Move> moveQueue` | *(protected)* Pending moves popped by the engine one valid move per half-turn. |
| `virtual void init(index_t playerId, const GameConstantsPack& constants) = 0` | Called once before the match starts. |
| `virtual void requestMove(const BoardView& boardView, const std::vector<RankItem>& rank) = 0` | Called every half-turn while your bot is alive. Push moves to `moveQueue` here. |
| `void surrender()` | *(protected)* Clears `moveQueue` and enqueues `MoveType::SURRENDER`. |
| `void sendMessage(const std::string& text)` | Broadcasts a non-blank chat message (shown in UI chat and delivered via `onText`). |
| `virtual void onGameEvent(const GameEvent& event)` | Dispatches to `onWin`, `onCapture`, `onSurrender`, and `onText` (full `turn` only). Override `onGameEvent` directly if you also need `halfTurnPhase`. |
| `onWin(turn_t, const GameMessageWin&)` | *(protected, optional)* Called when a player wins. |
| `onCapture(turn_t, const GameMessageCapture&)` | *(protected, optional)* Called when a General is captured (`capturer`, `captured`). |
| `onSurrender(turn_t, const GameMessageSurrender&)` | *(protected, optional)* Called when a player surrenders (`player`). |
| `onText(turn_t, const GameMessageText&)` | *(protected, optional)* Called on chat or system messages (`sender == -1` for system). |

```cpp
struct GameMessageWin       { index_t winner; };
struct GameMessageCapture   { index_t capturer; index_t captured; };
struct GameMessageSurrender { index_t player; };
struct GameMessageText      { index_t sender; std::string text; };

using GameMessageData = std::variant<GameMessageWin, GameMessageCapture,
                                     GameMessageSurrender, GameMessageText>;

struct GameEvent {
    turn_t halfTurn = 0;       // Half-turn index (turn() = halfTurn >> 1, halfTurnPhase() = halfTurn & 1)
    GameMessageData data;

    constexpr turn_t turn() const noexcept;
    constexpr uint8_t halfTurnPhase() const noexcept;
};
```

### Fundamental Types (`src/core/utils.hpp`)

```cpp
using index_t = int32_t;   // Player IDs: 0 .. playerCount - 1, or -1 for neutral/unoccupied
using army_t  = int64_t;   // Troop counts (can be negative on special neutral tiles such as City State)
using pos_t   = int32_t;   // 1-indexed board coordinates
using turn_t  = uint32_t;  // Turn / half-turn counters
using speed_t = double;

struct Coord {
    pos_t x = 0, y = 0;    // x = row [1..height], y = column [1..width]
    auto operator<=>(const Coord&) const = default;
    constexpr Coord operator+(Coord r) const noexcept;
};
```

> [!WARNING]
> **Coordinate convention:** `Coord.x` is the **row** (`1..mapHeight`), and `Coord.y` is the **column** (`1..mapWidth`). Do not confuse `(x, y)` with screen `(col, row)`.

### Game Constants & Modifiers (`src/core/game.hpp`, `src/core/modifiers.hpp`)

```cpp
struct Modifiers {
    // Vision modifiers
    bool watchtower   = false;
    bool mistyVeil    = false;
    bool crystalClear = false;
    bool fadingSmog   = false;

    // Behavioral modifiers
    bool leapfrog     = false;
    bool cityState    = false;
    bool defenseless  = false;
    bool defection    = false;
    bool slippery     = false;

    // Display modifiers
    bool silentWar    = false;
};

struct GameConstantsPack {
    pos_t mapHeight, mapWidth;
    index_t playerCount;
    Modifiers modifiers;
};
```

### Board & Tile Views (`src/core/board.hpp`, `src/core/tile.hpp`)

`BoardView` is an alias for `BasicBoard<TileView>`, storing a **1-indexed** grid with a 1-tile dummy border around the perimeter (`(height + 2) * (width + 2)`).

| `BoardView` Method | Description |
| --- | --- |
| `getHeight()` / `getWidth()` | Playable board dimensions (`pos_t`). |
| `stride()` | Row stride (`width + 2`), useful for flat-index indexing (`x * stride() + y`). |
| `isValidPos(x, y)` / `isValidPos(Coord)` | Returns `true` iff `1 <= x <= height && 1 <= y <= width`. |
| `isInvalidPos(x, y)` / `isInvalidPos(Coord)` | Negation of `isValidPos`. |
| `tileAt(x, y)` / `tileAt(Coord)` | Returns `const TileView&` at 1-indexed position `(x, y)`. |
| `forEachTile(fn)` | Iterates over all valid tiles in `[1..height] x [1..width]` invoking `fn(tile)` or `fn(coord, tile)`. |
| `tiles()` | Returns `std::span<const TileView>` over the entire padded buffer (including border padding). |

#### `TileView` & `tile_type_e`

```cpp
enum tile_type_e : int8_t {
    TILE_SPAWN = 0,            // Alias: TILE_GENERAL
    TILE_BLANK = 1,            // Aliases: TILE_PLAIN, TILE_NEUTRAL
    TILE_MOUNTAIN = 2,
    TILE_CITY = 3,
    TILE_SWAMP = 4,
    TILE_DESERT = 5,
    TILE_LOOKOUT = 6,
    TILE_OBSERVATORY = 7,
    TILE_OBSTACLE = 8,         // Shown in fog for mountains, cities, lookouts, observatories
    TILE_CAPTURED_GENERAL = 9  // Internal board type; projected to TILE_CITY (visible) or TILE_BLANK (fog)
};

constexpr bool isImpassableTile(tile_type_e type) noexcept; // Mountain, Lookout, Observatory
constexpr bool isCityLikeTile(tile_type_e type) noexcept;   // City, General, Captured General

struct TileView {
    index_t occupier = -1;     // -1 when neutral or not visible
    tile_type_e type = TILE_BLANK;
    bool visible = false;
    army_t army = 0;           // 0 when not visible
};
```

**Visibility projection rules (`TileView::updateFrom`):**

- When `visible == true`: `occupier` and `army` are exact, and `TILE_CAPTURED_GENERAL` is exposed as `TILE_CITY`.
- When `visible == false`: `occupier == -1`, `army == 0`, and `type` is projected as:
  - `TILE_SPAWN` / `TILE_CAPTURED_GENERAL` → `TILE_BLANK`
  - `TILE_MOUNTAIN` / `TILE_CITY` / `TILE_LOOKOUT` / `TILE_OBSERVATORY` → `TILE_OBSTACLE`
  - `TILE_SWAMP` / `TILE_DESERT` / `TILE_BLANK` → preserved as-is

### Moves (`src/core/move.hpp`)

```cpp
enum class MoveType : uint8_t {
    EMPTY = 0,
    SURRENDER = 1,
    MOVE_ARMY = 2,
};

struct Move {
    Coord from, to;
    MoveType type = MoveType::EMPTY;
    bool takeHalf = false;

    constexpr Move() noexcept = default;
    explicit constexpr Move(MoveType type) noexcept;
    constexpr Move(MoveType type, Coord from, Coord to, bool takeHalf) noexcept;
};
```

A `MoveType::MOVE_ARMY` move is legal iff:

1. `from` and `to` are inside `[1..height] x [1..width]`.
2. Manhattan distance `|from.x - to.x| + |from.y - to.y| == 1`.
3. `from` is occupied by your bot and `from.army > 1`.
4. `!isImpassableTile(to.type)` (note: `TILE_OBSTACLE` in fog is *not* marked impassable by `isImpassableTile`, because it might be a City; attempting to move into an unseen Mountain, Lookout, or Observatory simply fails validation and is skipped by the engine).

### Leaderboard (`RankItem`, `src/core/game.hpp`)

```cpp
struct RankItem {
    army_t army = 0;
    index_t player = -1;
    pos_t land = 0;
    int killCount = 0;
    turn_t surrLeft = static_cast<turn_t>(-1);  // Active surrender countdown (half-turns), else max uint32_t
    bool alive = false;
};
```

`rank` is sorted in descending standing order (`killCount > 0`, `army`, later elimination, lower `player` ID) — **do not index `rank[myId]` directly**; match `item.player == myId` instead. `Silent War` is UI-only, so `rank` always carries exact `army` and `land` values.

## Best Practices & Pitfalls

1. **Thread safety is mandatory.** `localgen-sim` executes multiple independent matches concurrently across CPU threads, so multiple instances of your bot class will run simultaneously. **Never** use mutable `static` or global variables (only `constexpr` / `const` lookup tables are safe). Put per-game RNGs and caches as non-static class members.
2. **Manage `moveQueue` explicitly.** If your bot plans fresh each half-turn, call `moveQueue.clear()` before pushing your new move; otherwise leftover moves will accumulate and execute in FIFO order.
3. **Avoid memory leaks and unbounded allocations.** Matches can run `1000+` half-turns on maps up to `100x100`. Pre-allocate `std::vector` buffers in `init()` and use flat indices `x * boardView.stride() + y` (`tiles()` includes the 1-tile dummy border; `forEachTile(...)` skips it).
4. **Respect special terrains and modifiers:**
   - Avoid parking idle troops on `TILE_SWAMP` (drains 1 army/turn).
   - Remember `TILE_DESERT` gets no 25-turn bonus.
   - Check `constants.modifiers` if your bot wants to adapt to *Leapfrog* (your general moves when capturing), *Defenseless* (1-troop general snipes), *Slippery*, *Misty Veil*, *Watchtower*, *Fading Smog*, or *Crystal Clear*.
   - Standard matches support `2` to `16` players (`constants.playerCount <= 16`).
   - Note that neutral cities under *City State* or custom maps can have `0` or negative army (`-1`).
5. **Profile with `localgen-sim`.** Before opening a PR, run matches in `Release` mode with `--shuffle --latency` across both random boards, custom `.lgmp` maps, and relevant `--modifiers` (see [`tools/README.md`](../tools/README.md)):
   ```bash
   ./build/Release/tools/localgen-sim match MyBot XiaruizeBot KutuBot GcBot --games 100 --shuffle --latency
   ```
   Check both your Elo rating and `Avg Latency` (microseconds per `requestMove()` call), and use `--save-replay` to inspect tricky matches in Replay Viewer.

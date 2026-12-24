# LocalGen CLI Tools (`tools/`)

LocalGen v6 ships three lightweight command-line utilities built directly on `src/core/` (requiring only `Qt6::Core`, no GUI dependencies):

| Binary | Responsibility | Subcommands |
| --- | --- | --- |
| `localgen-sim` | Multi-threaded bot-vs-bot evaluation, Elo rating, latency profiling, and `.lgr` replay recording | `match`, `list` |
| `localgen-map` | Map inspection, validation, format conversion, and procedural `.lgmp` generation | `info`, `validate`, `convert`, `gen` |
| `localgen-replay` | Inspect `.lgr` headers, verify deterministic re-simulation, and watch matches in the terminal | `info`, `verify`, `play` |

## Building

All three CLI tools are built automatically alongside `LocalGen-new` when `LOCALGEN_BUILD_CLI=ON` (the default):

```bash
cmake -B build -S . -G "Ninja Multi-Config" -DCMAKE_TOOLCHAIN_FILE=/path/to/qt.toolchain.cmake
cmake --build build --config Release --target localgen_cli
```

You can also build an individual binary (e.g., `--target localgen-sim`), or disable the desktop GUI when building on a headless server (`-DLOCALGEN_BUILD_GUI=OFF`).

Binaries are placed under `build/Release/tools/` (and `build/Debug/tools/` for Debug builds; with `.exe` on Windows — ensure `$QT_ROOT_DIR/bin` is in `PATH` on Windows so `Qt6Core.dll` can be loaded).

All tools support `-h` / `--help` and `-V` / `--version` (exiting with code `0`).

## 1. `localgen-sim` — Bot Simulator

### `localgen-sim list`

Lists all registered built-in bot names and supported game modifiers (CLI short name and display name):

```bash
./build/Release/tools/localgen-sim list
```

### `localgen-sim match [options] <bot1> <bot2> [bot...]`

Runs multi-threaded matches for **2 to 16** registered bots (passed as positional arguments; repeats allowed for mirror matches; quote names containing spaces such as `"ZlyBot v2.1"`) using the exact same `BasicGame`, `Vision`, `generateMap`, and `BotFactory` engine as the desktop application, reporting zero-centered relative Elo ratings (with 95% CI), win rates (with Wilson 95% CI), rank/kill/survival/army/land averages, decisive-win pace (`Avg Win HT` and match decisive/half-turn stats), optional per-call `requestMove()` latency, and optional structured JSON output. Progress logs are written to `stderr` while the final report is written to `stdout`, so redirecting output cleanly captures only the summary or JSON payload.

| Option | Default | Description |
| --- | --- | --- |
| `--games N` | `8` | Total number of matches to simulate (positive integer). |
| `--width N` | `20` | Random map width. Ignored when `--map` is set. |
| `--height N` | `20` | Random map height. Ignored when `--map` is set. |
| `--seed N` | *(random)* | 64-bit unsigned RNG seed (decimal or `0x` hex). Deterministically drives random map generation, seat permutations, and `BasicGame` spawn assignment. |
| `--map PATH` | *(none)* | Load a custom v6 `.lgmp` map for every match instead of generating random maps. |
| `--modifiers M1,M2,...` | *(none)* | Comma-separated modifier names (case-insensitive; e.g., `misty-veil,slippery`). Repeatable. `city-state` applies only to random maps; `defection` is not yet implemented. |
| `--threads N` | `auto` | Number of CPU worker threads (defaults to hardware concurrency, clamped to `[1, games]`). |
| `--steps N` | `1000` | Maximum number of **half-turns** per match. If reached with multiple survivors, the top-ranked player wins. |
| `--silent` | `false` | Suppress startup banner and per-game progress logs. |
| `--shuffle` | `false` | Randomize seat order on every match to eliminate spawn/seat-order bias (deterministic when `--seed` is set). |
| `--paired` | `false` | Reuse each map and spawn set across `k` seat-rotated games (`k` = bot count) so every bot plays every spawn once per block, reducing map/spawn variance (requires `--games` to be a multiple of `k`). |
| `--latency` | `false` | Wrap each bot in a timer and report average `requestMove()` latency in microseconds (`us`). |
| `--save-replay DIR` | *(none)* | Record and save each match as `game_<index>.lgr` in `DIR` (created if needed). |
| `--replay-queues` | `false` | When `--save-replay` is active, also store pre-step move queues in `.lgr` files. |
| `--json` | `false` | Format the final report as structured JSON (`schemaVersion`, `config`, `summary`, `bots`, `games`). |

#### Examples

```bash
# 50 head-to-head matches with deterministic seed, paired map/spawn swapping, and latency profiling
./build/Release/tools/localgen-sim match XiaruizeBot KutuBot --games 50 --seed 42 --paired --latency

# 4-bot FFA with modifiers, saving .lgr replays for review in Replay Viewer
./build/Release/tools/localgen-sim match XiaruizeBot KutuBot GcBot "ZlyBot v2.1" \
  --games 8 --modifiers misty-veil,slippery --shuffle --save-replay ./replays_out

# Evaluate on a custom .lgmp map silently
./build/Release/tools/localgen-sim match XiaruizeBot KutuBot GcBot "ZlyBot v2.1" \
  --games 40 --map res/maps/arena01.lgmp --steps 600 --shuffle --silent

# Save a structured JSON report while still watching live progress
./build/Release/tools/localgen-sim match "GcBot v2" KutuBot XiaruizeBot oimbot \
  --games 20 --seed 42 --paired --latency --json > match_report.json
```

#### Exit Codes

| Code | Meaning |
| :---: | --- |
| `0` | Success (or `--help` / `--version`) |
| `1` | Invalid CLI arguments, modifier combination, or unsupported player count for a selected bot |
| `2` | Failed to load or validate `--map` (must be a valid v6 `.lgmp` file) |
| `3` | Unknown bot name |
| `4` | Runtime simulation error or replay save failure |

> [!NOTE]
> Because independent games run concurrently across worker threads, every bot tested in `localgen-sim` **must be thread-safe** (no mutable `static` or global state).

## 2. `localgen-map` — Map Utility

Supports `.lgmp` (LocalGen v6), `.lg` (legacy v5), and `.json` (official `generals.io`) inputs.

### `localgen-map info <path...> [-r|--recursive]`

Inspects metadata, dimensions, spawn/team breakdown, passable connectivity, and tile statistics for one or more files or directories. Prints a detailed key-value view for a single file, or a compact ASCII summary table for multiple files.

```bash
./build/Release/tools/localgen-map info res/maps/arena01.lgmp
./build/Release/tools/localgen-map info res/maps
```

### `localgen-map validate <path...> [-r|--recursive] [--players N] [--strict]`

Validates map integrity, `.lgmp` packing range (`[-16384, 16383]`), spawn capacity for `--players N` (default `2`), and mutual reachability of explicit spawn points via BFS over passable tiles. Warnings (missing metadata, dimensions `> 100x100`, fewer explicit spawns than `--players`, or extra disconnected passable pockets) fail validation only when `--strict` is set.

```bash
./build/Release/tools/localgen-map validate res/maps
./build/Release/tools/localgen-map validate res/maps/arena01.lgmp --players 8 --strict
```

### `localgen-map convert <input> -o <output> [options]`

Converts between map formats (inputs: `.lgmp`, `.lg`, `.json`; outputs: `.lgmp`, `.lg`). When saving `.lgmp`, metadata can be overridden with `--title`, `--author`, `--desc`, and `--created <ISO-8601>`.

```bash
./build/Release/tools/localgen-map convert legacy.lg -o modern.lgmp --title "My Arena" --author "Alice"
./build/Release/tools/localgen-map convert official.json -o imported.lgmp
```

### `localgen-map gen -o <path> [options]`

Generates procedural `.lgmp` map(s) using `generateMap()`.

| Option | Default | Description |
| --- | --- | --- |
| `-o, --output PATH` | *(required)* | Output `.lgmp` file path, or output directory when `--count > 1`. |
| `--width N` | `20` | Map width. |
| `--height N` | `20` | Map height. |
| `--spawns N` | `2` | Number of explicit spawn tiles. |
| `--seed N` | *(random)* | 64-bit RNG seed (decimal or `0x` hex). |
| `--mountain-density F` | `0.23` | Mountain ratio in `[0.0, 0.5]`. |
| `--city-state` | `false` | Place an adjacent `-1` city next to each spawn. |
| `--swamp` | `false` | Generate swamp tiles. |
| `--lookout` | `false` | Generate lookout tiles. |
| `--observatory` | `false` | Generate observatory tiles. |
| `--title STR` | *(auto)* | Map title metadata. |
| `--author STR` | `localgen-map` | Map author metadata. |
| `--desc STR` | *(empty)* | Map description metadata. |
| `--count N` | `1` | Number of maps to generate (`map_0001.lgmp`, ... when `N > 1`). |

```bash
./build/Release/tools/localgen-map gen -o custom.lgmp --width 24 --height 24 --spawns 4 --seed 12345 --swamp --lookout
./build/Release/tools/localgen-map gen -o ./map_pack --count 10 --width 20 --height 20 --spawns 2 --seed 99
```

#### Exit Codes

| Code | Meaning |
| :---: | --- |
| `0` | Success (or `--help` / `--version`) |
| `1` | Invalid CLI arguments |
| `2` | Validation failure, parse error, or file I/O error |

## 3. `localgen-replay` — Replay Utility

### `localgen-replay info <path...> [-r|--recursive]`

Reads `.lgr` headers via `readReplayHeader()` without decompressing payloads, making directory scans fast. Prints full header details for a single file, or a summary table for multiple files.

```bash
./build/Release/tools/localgen-replay info ./replays_out/game_1.lgr
./build/Release/tools/localgen-replay info ./replays_out
```

### `localgen-replay verify <path...> [-r|--recursive] [--strict]`

Loads each `.lgr` file and deterministically re-simulates the entire match with `ReplayEngine`, checking chunk integrity, `rulesVersion`, and the SHA-256 `finalStateHash` to detect gameplay rule desyncs. Warnings (rules version mismatch or omitted final state hash) fail verification only when `--strict` is set.

```bash
./build/Release/tools/localgen-replay verify ./replays_out --strict
```

### `localgen-replay play [options] <file>`

Watch one `.lgr` match in an interactive ANSI terminal. The team colors, `R A N K L I S T` and optional classic tiles are a nod to LocalGen v1. The viewer uses the same `ReplayEngine` as the desktop app and requires only Qt Core.

```bash
./build/Release/tools/localgen-sim match XiaruizeBot KutuBot --games 1 --seed 42 --save-replay ./replays_out
./build/Release/tools/localgen-replay play ./replays_out/game_1.lgr
./build/Release/tools/localgen-replay play --paused --start 10 --pov 0 --speed 4 ./replays_out/game_1.lgr
```

Playback starts at half-turn 0 with the full map visible. At `1x`, a half-turn takes 500 ms. The timeline shows progress and marks captures, surrenders and victories with `*`. The last frame stays on screen until you replay, seek or quit.

| Option | Effect |
| --- | --- |
| `--paused` | Open on a still frame. |
| `--start N` | Seek to half-turn N, inclusive of the last frame. |
| `--speed X` | Set playback speed from `0.5` to `64`. Defaults to the recorded speed, capped at `64x`. |
| `--pov ID` | Start with the fog of war of a living player. IDs match `info` and start at 0. Elimination restores the full map. |

| Keys | Action |
| --- | --- |
| Space | Pause, resume or restart at the end |
| Left / Right or `,` / `.` | Pause and step one half-turn backward / forward |
| Page Up / Page Down | Pause and jump back / ahead ten half-turns |
| Home / End | Pause on the first / last frame |
| `P` / `N` | Pause on the previous / next marked event |
| Up / Down or `+` / `-` | Double / halve speed |
| `V` or Tab / `F` | Cycle through living players / return to the full map |
| `WASD` / `G` | Pan / center on the selected general |
| `C` | Center the map after panning |
| `L` | Toggle the classic five-character map |
| `?` or `H` | Toggle the controls and terrain key. Playback waits while help is open. |
| `Q` or Esc | Quit and restore the terminal |

The viewer automatically selects the largest layout that fits the entire map whenever you resize the terminal. A 20×20 map fits in an 80×24 terminal with **2-column, 1-row** tiles. At 110×44 or larger, the same map uses **4-column, 2-row** tiles, with terrain above the army count. Shrinking either dimension below that threshold restores compact tiles. Both layouts keep the tiles close to square in typical terminal fonts.

If the map still exceeds the window, use `WASD` to pan. The row and column beside `WASD pan` identify the top-left visible tile. Below 68×12, playback waits for the terminal to grow.

Compact mode highlights generals with reversed colors and underlines cities. Press `L` for the original fixed-width `$  1$`, `[ 40]` and `#####` symbols. Press it again to resume automatic sizing. A `>` in the standings marks the current perspective and `x` marks an eliminated player.

Large troop counts are rounded down to fit. In two columns, `1h` means hundreds and `1k` means thousands. Between `9k` and `1M`, the display uses `k+` for 10,000–99,999 and `<M` for 100,000–999,999. The same pattern repeats for larger units. Classic cities and generals have three columns for counts, so they can show `10k` and `.1M`.

The line below the map shows the latest visible event or chat message. The top bar shows `[RULES]` if the replay uses a different rules version and `[DESYNC]` if the simulated final state differs from the recorded hash. Use `verify` for a full diagnostic.

#### Exit Codes

| Code | Meaning |
| :---: | --- |
| `0` | Success (or `--help` / `--version`) |
| `1` | Invalid CLI arguments |
| `2` | Replay load failure, verification failure, or no interactive terminal for `play` (both stdin and stdout are required) |

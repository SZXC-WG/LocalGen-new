# Bot Simulator (`LocalGen-bot-simulator`)

`LocalGen-bot-simulator` is a lightweight, multi-threaded headless CLI for benchmarking and evaluating built-in LocalGen v6 bots without launching the Qt UI.

## What It Does

- Uses the exact same core game engine (`BasicGame`, `Vision`, `generateMap`, `openMap_v6`) and `BotFactory` registry as the desktop application.
- Runs 2-to-16 player matches in parallel across CPU worker threads.
- Supports both procedurally generated random boards and custom v6 `.lgmp` maps.
- Tracks per-bot **Plackett-Luce FFA OpenSkill** ratings with 95% Gaussian confidence intervals, win rates with **Wilson 95% confidence intervals**, rank/kill/survival/army/land averages, and optional per-call `requestMove()` latency profiling.

## Building

`LocalGen-bot-simulator` is built automatically alongside `LocalGen-new` when compiling the repository (see [Building from Source](../README.md#building-from-source)):

```bash
cmake -B build -S . -G "Ninja Multi-Config" -DCMAKE_TOOLCHAIN_FILE=/path/to/qt.toolchain.cmake
cmake --build build --config Release --target LocalGen-bot-simulator
```

The binary is placed at `build/Release/LocalGen-bot-simulator` (`build/Release/LocalGen-bot-simulator.exe` on Windows; ensure `$QT_ROOT_DIR/bin` is in `PATH` on Windows so `Qt6Core.dll` can be loaded).

## CLI Options

```text
Usage: LocalGen-bot-simulator [options]
```

| Option | Default | Description |
| --- | --- | --- |
| `--games N` | `8` | Total number of matches to simulate (positive integer). |
| `--width N` | `20` | Random map width. Ignored when `--map` is set. |
| `--height N` | `20` | Random map height. Ignored when `--map` is set. |
| `--seed N` | *(random)* | Unsigned 64-bit random seed (decimal or `0x` hex) for random map generation. Ignored when `--map` is set. |
| `--map PATH` | *(none)* | Load a custom v6 `.lgmp` map for every match instead of generating random maps. |
| `--threads N` | `auto` | Number of CPU worker threads (defaults to hardware concurrency, clamped to `[1, games]`). |
| `--steps N` | `1000` | Maximum number of **half-turns** per match. If reached with multiple survivors, the top-ranked player wins. |
| `--silent` | `false` | Suppress startup banner and per-game logs, printing only the final summary table. |
| `--shuffle` | `false` | Randomize player index assignments on every match to eliminate spawn/seat-order bias. |
| `--latency` | `false` | Wrap each bot in a timer and report average `requestMove()` latency in microseconds (`us`). |
| `--bots A B ...` | `XiaruizeBot GcBot` | Space-separated list of **2 to 16** registered bot names (repeats allowed for mirror matches). Quote names that contain spaces (e.g., `"ZlyBot v2.1"`). |
| `--help`, `-h` | — | Print usage information. |

> [!NOTE]
> The simulator currently runs all matches with the default ruleset (`Modifiers{}` — no modifiers enabled).

## Examples

Run 50 head-to-head matches on `20x20` random maps with randomized seating and latency profiling:

```bash
./build/Release/LocalGen-bot-simulator --games 50 --shuffle --latency --bots XiaruizeBot KutuBot
```

Evaluate a 4-bot FFA lineup on a custom `.lgmp` map, printing only the final summary table:

```bash
./build/Release/LocalGen-bot-simulator --games 40 --map res/maps/arena01.lgmp --steps 600 --shuffle --silent --bots XiaruizeBot KutuBot GcBot "ZlyBot v2.1"
```

List all currently registered bot names (by passing an intentionally invalid name, or checking [`src/bots/README.md`](../src/bots/README.md)):

```bash
./build/Release/LocalGen-bot-simulator --bots __list__ GcBot
```

### Sample Output

Example output from an 8-game 4-bot FFA run with `--shuffle --latency` (`--bots XiaruizeBot KutuBot GcBot "ZlyBot v2.1"`):

```text
+-------------+-----------+----------------+------+----------+--------------------+----------+----------+----------+----------+----------+-------------+
| Bot         | OpenSkill | OS 95% CI      | Wins | Win Rate | Win 95% CI         | Avg Rank | Avg Kill | Survived | Avg Army | Avg Land | Avg Latency |
+-------------+-----------+----------------+------+----------+--------------------+----------+----------+----------+----------+----------+-------------+
| XiaruizeBot |     37.45 | [23.02, 51.87] |    4 |   50.00% | [ 21.52%,  78.48%] |     1.50 |     1.25 |        4 |   647.25 |    89.50 |   492.98 us |
| GcBot       |     27.48 | [13.53, 41.43] |    3 |   37.50% | [ 13.68%,  69.43%] |     2.12 |     1.12 |        3 |   254.00 |    74.75 |    40.19 us |
| KutuBot     |     23.99 | [10.38, 37.61] |    1 |   12.50% | [  2.24%,  47.09%] |     2.75 |     0.50 |        2 |   279.62 |    37.62 |   718.19 us |
| ZlyBot v2.1 |     11.65 | [-2.12, 25.43] |    0 |    0.00% | [  0.00%,  32.44%] |     3.62 |     0.00 |        0 |     0.00 |     0.00 |   207.78 us |
+-------------+-----------+----------------+------+----------+--------------------+----------+----------+----------+----------+----------+-------------+
```

## Summary Table Columns

| Column | Meaning |
| --- | --- |
| `Bot` | Registered bot name (rows are sorted by descending `OpenSkill`, then `Wins`). |
| `OpenSkill` | Plackett-Luce FFA mean skill rating $\mu$ (starts at `25.00`, $\sigma = 25/3$). Updates are replayed in game-number order so results remain deterministic across thread completion order. |
| `OS 95% CI` | 95% Gaussian confidence interval $[\mu - 1.96\sigma,\ \mu + 1.96\sigma]$. |
| `Wins` | Number of 1st-place finishes (including leading at `--steps` limit). |
| `Win Rate` | `Wins / games` as a percentage. |
| `Win 95% CI` | 95% Wilson score confidence interval for win rate. |
| `Avg Rank` | Mean finishing position (`1.00` is best). |
| `Avg Kill` | Mean General captures per match. |
| `Survived` | Number of matches in which the bot remained alive at game end. |
| `Avg Army` | Mean army count at match end. |
| `Avg Land` | Mean tile count at match end. |
| `Avg Latency` | *(Only with `--latency`)* Mean `requestMove()` execution time in microseconds (`us`). |

## Exit Codes

| Code | Meaning |
| :---: | --- |
| `0` | Success |
| `1` | Invalid CLI arguments (or `--help` requested) |
| `2` | Failed to load or validate `--map` (must be a valid v6 `.lgmp` file) |
| `3` | Unknown bot name passed to `--bots` (available bot names are printed to `stderr`) |
| `4` | Runtime simulation error (e.g., map lacks enough spawn/blank tiles for the requested player count) |

## Notes

- Per-game results print as soon as each worker finishes a match, so printed game numbers may appear out of order unless `--silent` or `--threads 1` is used.
- When the same bot name is passed multiple times in `--bots` (mirror matches), each seat is tracked and reported on its own row in the summary table.
- Because independent games run concurrently on worker threads, every bot tested in the simulator **must be thread-safe** (no mutable `static` or global state).

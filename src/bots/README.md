# Local Generals.io Built-in Bots

This directory contains the C++20 source files for bots compiled directly into both the `LocalGen-new` desktop application and the `localgen-sim` CLI tool.

We welcome contributions of all kinds:

- Adding a new bot
- Improving strategy, modifier awareness, or performance of existing bots
- Fixing bugs or thread-safety issues

For the complete C++20 API reference, lifecycle details, and best practices, see the **[Bot Development & API Reference](../../docs/bot-development.md)**.

## Built-in Bot Overview

The table below lists every bot currently in `src/bots/`. Enabled bots are compiled via `LOCALGEN_BOT_SOURCES` in [`CMakeLists.txt`](../../CMakeLists.txt).

Time complexities are rough **per-half-turn strict worst-case** estimates, where $n$ is the number of map tiles and $k$ is the number of candidate source stacks considered by a multi-source planner. Most advanced bots run much faster in practice on typical maps.

| Registered Name | Source File | Enabled | Author(s) | Impl Complexity | Time Complexity | Algorithm Summary |
| --- | --- | :---: | --- | --- | --- | --- |
| `SmartRandomBot` | [`smartRandomBot.cpp`](./smartRandomBot.cpp) | ✅ | AppOfficer / GoodCoder666 | Low | $O(n)$ | Largest-stack greedy |
| `KtqBot` | [`ktqBot.cpp`](./ktqBot.cpp) | ✅ | ktq1124298818 / GoodCoder666 | Low | $O(n)$ | Single-focus local greedy |
| `ZlyBot` | [`zlyBot.cpp`](./zlyBot.cpp) | ✅ | AppOfficer | Medium | $O(n)$ | Single-focus BFS heuristic |
| `ZlyBot v2` | [`zlyBot_v2.cpp`](./zlyBot_v2.cpp) | ✅ | AppOfficer | Medium | $O(n \log n)$ | Memory-aware weighted search |
| `ZlyBot v2.1` | [`zlyBot_v2.1.cpp`](./zlyBot_v2.1.cpp) | ✅ | AppOfficer | Medium | $O(n \log n)$ | Dual-focus defensive search |
| `SzlyBot` | [`szlyBot.cpp`](./szlyBot.cpp) | ✅ | GoodCoder666 | Medium | $O(n)$ | Terrain-weighted BFS heuristic |
| `GcBot` | [`gcBot.cpp`](./gcBot.cpp) | ✅ | GoodCoder666 | Medium | $O(n)$ | Adaptive heuristic BFS |
| `GcBot v2` | [`gcBot_v2.cpp`](./gcBot_v2.cpp) | ✅ | GoodCoder666 | Medium | $O(n \log n)$ | Unified cost-aware Dijkstra & ROI planner |
| `XiaruizeBot` | [`xiaruizeBot.cpp`](./xiaruizeBot.cpp) | ✅ | xiaruize0911 | High | $O(kn^2)$ | Multi-source strategic search |
| `KutuBot` | [`KutuBot.cpp`](./KutuBot.cpp) | ✅ | pinkHC | High | $O(n \log n)$ | Unified strategic objective planner |
| `oimbot` | [`oimBot.cpp`](./oimBot.cpp) | ✅ | oimasterkafuu and contributors | High | $O(n^2)$ | Memory-aware threat/objective planner |
| `DummyBot` | [`DummyBot.cpp`](./DummyBot.cpp) | ❌ | AppOfficer | Low | $O(n)$ | Minimal reference implementation |
| `XrzBot` | [`xrzBot.cpp`](./xrzBot.cpp) | ❌ | xiaruize0911 | Low | $O(n)$ | Focused random greedy |
| `LyBot` | [`LyBot.cpp`](./LyBot.cpp) | ✅ | pinkHC | High | $O(n^2)$ | Two-player planner using KutuBot's duel strategy |
| `ZlyBot v3-alpha.1` | [`zlyBot_v3.cpp`](./zlyBot_v3.cpp) | ❌ | AppOfficer | High | $O(n^2)$ | Experimental accessibility & route-DP planner (WIP) |

> [!TIP]
> Registered names with spaces (such as `ZlyBot v2` or `ZlyBot v2.1`) must be quoted when passed to `localgen-sim match` (e.g., `localgen-sim match XiaruizeBot "ZlyBot v2.1"`).

## Template & Reference Files

- [`template.cpp`](./template.cpp) — Minimal skeleton for starting a new bot.
- [`DummyBot.cpp`](./DummyBot.cpp) — Annotated minimal working example (not enabled in `CMakeLists.txt`). For a modern starter that explicitly clears `moveQueue` and uses `forEachTile`, see the [Minimal Working Bot](../../docs/bot-development.md#minimal-working-bot) example.

## Requirements for Adding a New Bot

Before opening a pull request, make sure your bot satisfies **all** of the following requirements:

1. Written in standard **C++20** (must compile cleanly on GCC, Clang, and MSVC across `x86_64` and `ARM64`).
2. Self-contained in a **single source file** (`src/bots/<yourBot>.cpp`), with helper types/functions scoped inside the bot class or an anonymous `namespace`.
3. Includes `"core/bot.h"` and `"core/game.hpp"`.
4. Defines a uniquely named class inheriting from `BasicBot`, with no required constructor arguments, overriding:
   - `init(index_t playerId, const GameConstantsPack& constants)`
   - `requestMove(const BoardView& boardView, const std::vector<RankItem>& rank)`
5. Registers itself with a unique name via **`BotRegistrar`** (duplicate names overwrite earlier registrations):
   ```cpp
   static BotRegistrar<MyBot> myBot_reg("MyBot");
   ```
6. **Thread-safe** — no mutable `static` or global variables (multiple instances run concurrently in `localgen-sim`).
7. Formatted with the repository's [`.clang-format`](../../.clang-format) and includes an `SPDX-License-Identifier: GPL-3.0-or-later` file header.

## Submission Checklist

1. Place your source file in `src/bots/` with a clear, unique filename (e.g., `myBot.cpp`).
2. Add `src/bots/myBot.cpp` to `LOCALGEN_BOT_SOURCES` in [`CMakeLists.txt`](../../CMakeLists.txt).
3. Build both `Debug` and `Release` targets and benchmark your bot using [`localgen-sim`](../../tools/README.md) with `--shuffle --latency`.
4. Add your bot's row to the table above.
5. Open a pull request referencing your algorithm summary and simulator benchmark results. See [CONTRIBUTING.md](../../CONTRIBUTING.md#contributing-a-bot) for full review standards.

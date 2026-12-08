# Contributing to LocalGen

Thank you for your interest in contributing to **Local Generals.io (LocalGen)**! Whether you are fixing a bug, improving the UI or core engine, adding maps, or building a new AI bot, this guide covers everything you need to get started.

## Project History & Branch Policy

LocalGen has evolved across several UI frameworks and build systems:

| Version(s) | UI Framework | Build System | Repository / Branch | Status |
| --- | --- | --- | --- | --- |
| Legacy | Terminal | MinGW Makefiles | `Local-Generals.io` / [main](https://github.com/SZXC-WG/Local-Generals.io/tree/main) | Archived |
| v1 | Terminal | MinGW Makefiles | `LocalGen-new` (historical commits) | Unmaintained |
| v2–v4 | EGE 20.08 | MinGW Makefiles | `LocalGen-new` (historical commits) | Unmaintained |
| v5 | EGE 24.04 | CMake / Makefiles | `LocalGen-new` / [v5.0](https://github.com/SZXC-WG/LocalGen-new/tree/v5.0) | Security & critical bug fixes only |
| **v6** | **Qt 6.7+** | **CMake / Ninja** | `LocalGen-new` / **`master`** | **Active development** |

All new features, bots, refactors, and documentation updates should target the **`master`** branch (v6).

## Repository Layout

```text
LocalGen-new/
├── CMakeLists.txt           # CMake build definition (LocalGen-new + LocalGen-bot-simulator)
├── docs/                    # Gameplay, bot API, file formats, commit & style docs
├── res/                     # Icons, SVGs, bundled maps (.lgmp), Quicksand fonts, sounds
├── scripts/                 # Packaging helpers (e.g., macOS DMG packaging)
├── simulator/               # Headless CLI bot-vs-bot simulator (LocalGen-bot-simulator)
└── src/
    ├── main.cpp             # Application entry point & font initialization
    ├── core/                # Header-only C++20 game engine (board, game, vision, mapgen, modifiers, bot API)
    ├── bots/                # Built-in C++20 bots + template.cpp + DummyBot.cpp
    └── ui/                  # Qt Widgets UI (main window, game setup, map widget, HUD, map creator)
```

## Development Environment & Building

### Requirements

- **C++20** compiler (GCC, Clang, or MSVC)
- **Qt 6.7+** with `Widgets`, `Svg`, `Network`, and `Charts` modules (`Charts` / `qtcharts` is an optional Qt add-on and must be selected explicitly when installing Qt; CI currently builds with Qt 6.8.3)
- **CMake 3.19+**
- **Ninja 1.10+**

### Building Debug & Release

Replace `/path/to/qt.toolchain.cmake` with your Qt 6 toolchain file (typically `$QT_ROOT_DIR/lib/cmake/Qt6/qt.toolchain.cmake`):

```bash
cmake -B build -S . -G "Ninja Multi-Config" -DCMAKE_TOOLCHAIN_FILE=/path/to/qt.toolchain.cmake
cmake --build build --config Debug
cmake --build build --config Release
```

- Use **`Debug`** to catch assertions, bounds errors, and logic bugs during development.
- Use **`Release`** to benchmark bots and measure real frame/turn performance (when iterating on bots, you can rebuild only the CLI simulator with `cmake --build build --config Release --target LocalGen-bot-simulator`).
- Test both configurations before opening a pull request.
- On Windows, ensure `$QT_ROOT_DIR/bin` is in `PATH` when running `build/Debug/` or `build/Release/` binaries directly (before deploying with `windeployqt`).

### VS Code Setup

If you use VS Code (or a compatible derivative), install the [CMake Tools](https://marketplace.visualstudio.com/items?itemName=ms-vscode.cmake-tools) and [C/C++](https://marketplace.visualstudio.com/items?itemName=ms-vscode.cpptools) extensions. The repository ships with `.vscode/settings.json` preconfigured for:

- `Ninja Multi-Config` generator building into `build/`
- `C++20` standard and format-on-save using the repository's `.clang-format`

### Continuous Integration

Pull requests targeting `master` are automatically built across Linux (`x86_64` / `ARM64` GCC), macOS (`x86_64` / `ARM64` Clang), and Windows (`x86_64` / `ARM64` MSVC, `x86_64` MinGW, `x86_64` LLVM-MinGW), plus CodeQL analysis (documentation-only PRs modifying `**.md` or `docs/**` skip CI). Keep changes portable across platforms and avoid compiler-specific extensions or signedness assumptions on `char` (especially for ARM64).

## Code Style & Commit Workflow

1. **Formatting:** Format all modified C++ files with `clang-format` using the repository's [`.clang-format`](./.clang-format) (Google base style, 4-space indentation, 80-column limit, C++20).
2. **Naming & Headers:** Follow the [C++ Naming & Style Conventions](./docs/naming-method.md). New source files should include the `SPDX-License-Identifier: GPL-3.0-or-later` header.
3. **Commits:** Follow the [Commit Guidelines](./docs/commit-regulations.md) (`<type>(<scope>): <subject>`). Keep commits focused and rebase/squash noisy work-in-progress commits before merging into `master`.
4. **Pull Requests:**
   - Describe *what* changed and *why*.
   - Reference related issues (e.g., `Closes #123`).
   - Confirm that both `LocalGen-new` and `LocalGen-bot-simulator` compile cleanly in `Debug` and `Release`.

## Contributing a Bot

LocalGen v6 compiles bots directly into both the desktop app and the headless simulator as single-file C++20 modules under `src/bots/`.

We welcome:

- Brand-new bots with meaningful strategy
- Algorithmic upgrades and modifier awareness for existing bots
- Bug fixes, thread-safety fixes, and performance optimizations

### Steps to Submit a Bot

1. Read the [Bot Development & API Reference](./docs/bot-development.md) and [Built-in Bots Overview](./src/bots/README.md).
2. Start from [`src/bots/template.cpp`](./src/bots/template.cpp) or [`src/bots/DummyBot.cpp`](./src/bots/DummyBot.cpp), register your class with `BotRegistrar`, and add it to `LOCALGEN_BOT_SOURCES` in [`CMakeLists.txt`](./CMakeLists.txt).
3. Benchmark your bot using [`LocalGen-bot-simulator`](./simulator/README.md) across multiple maps, player counts, and with `--shuffle --latency`.
4. Open a pull request that includes:
   - A brief summary of your bot's algorithm and estimated per-half-turn worst-case time complexity
   - Simulator evaluation tables (OpenSkill rating, win rate, and average `requestMove()` latency) against existing built-in bots
   - An updated row in [`src/bots/README.md`](./src/bots/README.md)

### Bot Quality Standards

- **Strategic depth** — Random-walk or trivial placeholder bots will not be enabled by default.
- **Performance & stability** — Keep average `requestMove()` latency comfortably within real-time frame budgets, and ensure zero memory leaks or crashes over long matches (`1000+` half-turns) and varied board sizes.
- **Thread safety** — Never use mutable `static` or global state; `LocalGen-bot-simulator` runs matches concurrently across worker threads.
- **Code cleanliness** — Format with `.clang-format` and keep code readable and self-contained in a single `.cpp` file.

## Community & Licensing

- All participants must adhere to our [Code of Conduct](./CODE_OF_CONDUCT.md).
- By contributing to this repository, you agree that your contributions will be licensed under **GPL-3.0-or-later** (see [LICENSE](./LICENSE)).

Happy hacking — and may your generals rule the battlefield!

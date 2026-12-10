<div align="center">

<img alt="LocalGen Icon" src="https://github.com/SZXC-WG/LocalGen-new/blob/master/res/img/favicon.png?raw=true" height="128" />

<h1>Local Generals.io (LocalGen)</h1>

<p><strong>An unofficial, cross-platform, offline clone of generals.io built with Qt 6 and C++20.</strong></p>

<p>
  <strong>English</strong> | <a href="./README.zh-cn.md">简体中文</a>
</p>

![GitHub Created At](https://img.shields.io/github/created-at/SZXC-WG/LocalGen-new)
![GitHub Total Downloads](https://img.shields.io/github/downloads/SZXC-WG/LocalGen-new/total)
[![GitHub stars](https://img.shields.io/github/stars/SZXC-WG/LocalGen-new.svg?style=social)](https://github.com/SZXC-WG/LocalGen-new/stargazers)<br>
![GitHub last commit](https://img.shields.io/github/last-commit/SZXC-WG/LocalGen-new)
[![GitHub commit activity](https://img.shields.io/github/commit-activity/t/SZXC-WG/LocalGen-new?label=total%20commits)](https://github.com/SZXC-WG/LocalGen-new/commits)
[![GitHub contributors](https://img.shields.io/github/contributors/SZXC-WG/LocalGen-new)](https://github.com/SZXC-WG/LocalGen-new/contributors)

[![GitHub Release](https://img.shields.io/github/v/release/SZXC-WG/LocalGen-new?label=latest%20stable)](https://github.com/SZXC-WG/LocalGen-new/releases/latest)
[![GitHub Release Date](https://img.shields.io/github/release-date/SZXC-WG/LocalGen-new?label=date)](https://github.com/SZXC-WG/LocalGen-new/releases/latest)<br>
[![GitHub Pre-Release](https://img.shields.io/github/v/release/SZXC-WG/LocalGen-new?include_prereleases&label=latest%20preview)](https://github.com/SZXC-WG/LocalGen-new/releases)
[![GitHub Pre-Release Date](https://img.shields.io/github/release-date-pre/SZXC-WG/LocalGen-new?label=date)](https://github.com/SZXC-WG/LocalGen-new/releases)

[![Qt Build](https://github.com/SZXC-WG/LocalGen-new/actions/workflows/qt-build.yml/badge.svg)](https://github.com/SZXC-WG/LocalGen-new/actions/workflows/qt-build.yml)
[![CodeQL](https://github.com/SZXC-WG/LocalGen-new/actions/workflows/codeql.yml/badge.svg)](https://github.com/SZXC-WG/LocalGen-new/actions/workflows/codeql.yml)
[![Ask DeepWiki](https://deepwiki.com/badge.svg)](https://deepwiki.com/SZXC-WG/LocalGen-new)

</div>

## Overview

Welcome to **Local Generals.io (LocalGen)** — an open-source desktop implementation of [generals.io](https://generals.io) designed for offline play, custom map authoring, and AI/bot experimentation.

LocalGen v6 (`master` branch) is a cross-platform rewrite powered by **C++20** and **Qt 6.7+**, targeting Windows, Linux, and macOS (both `x86_64` and `ARM64`).

### Features

- **Offline Local Matches (2–16 Players)** — Play against 10 ready-to-play built-in bots or spectate full bot-vs-bot matches with adjustable game speed (`1x` to `1000x`), live leaderboard, real-time army/land trend charts (linear & log scales), and an in-game event/chat feed.
- **Procedural & Custom Maps** — Generate balanced random maps up to `100x100`, or play on 40+ bundled `.lgmp` custom maps supporting mountains, cities, swamps, deserts, lookouts, observatories, neutral armies, and lit tiles.
- **Game Modifiers** — Customize rulesets with 9 active modifiers: *Watchtower*, *Misty Veil*, *Crystal Clear*, *Fading Smog*, *Leapfrog*, *City State*, *Defenseless*, *Slippery*, and *Silent War*.
- **Match Recording & Replay Viewer** — Record local matches and save them into compact `.lgr` files (with independent toggles to include chat messages and/or per-turn move queues), then review matches with variable speed (`0.5x`–`64x`), timeline event markers, instant scrubbing, per-player fog-of-war POV switching, and click-to-seek analysis charts.
- **Built-in Map Creator** — Design, open, edit, and save maps (`.lgmp` / legacy `.lg`), open official `.json` maps, or import maps directly by title from `generals.io`.
- **Headless CLI Tools** — Multi-threaded bot evaluation and replay recording (`localgen-sim`), map inspection/validation/conversion/generation (`localgen-map`), and `.lgr` replay header inspection and deterministic desync verification (`localgen-replay`).

> [!NOTE]
> LocalGen v6 is under active development (`6.0.0-dev`). **Web Game (LAN/online multiplayer)**, **Audio effects**, and the **Defection** modifier are currently planned and not yet available in v6.

## Quick Start

Download the latest prebuilt package for Windows, Linux, or macOS from the [GitHub Releases](https://github.com/SZXC-WG/LocalGen-new/releases) page.

> [!IMPORTANT]
> **Linux AppImage users:** If the AppImage fails to launch due to a missing OpenGL runtime, install `libopengl0`:
>
> ```bash
> sudo apt install libopengl0
> ```

For full rules, terrain behaviors, modifier details, and keyboard/mouse controls, see the [Gameplay, Terrain, Modifiers & Controls Guide](./docs/gameplay.md).

## Documentation

| Document | Audience | Description |
| --- | --- | --- |
| [Gameplay & Modifiers Guide](./docs/gameplay.md) | Players | Rules, terrain & vision mechanics, modifiers, map creator, and controls |
| [Bot Development & API Reference](./docs/bot-development.md) | Bot Authors | Full C++20 bot lifecycle, `BasicBot` / `BoardView` API, and best practices |
| [Built-in Bots Overview](./src/bots/README.md) | Players & Devs | Directory of all built-in bots, authors, complexity, and submission checklist |
| [CLI Tools Reference](./tools/README.md) | Bot Authors & Devs | Headless CLI reference for `localgen-sim`, `localgen-map`, and `localgen-replay` |
| [Contributing Guide](./CONTRIBUTING.md) | Contributors | Branch policy, development setup, coding style, and PR workflow |
| [Associated Files & Formats](./docs/associated-files.md) | Users & Devs | `.lgmp`/`.lg`/`.json` maps, `.lgr` replays, and runtime file conventions |
| [Commit Guidelines](./docs/commit-regulations.md) | Contributors | Commit message format, types, and history conventions |
| [C++ Naming & Style Conventions](./docs/naming-method.md) | Contributors | Naming conventions and `.clang-format` rules |

## Building from Source

### Prerequisites

Ensure the following tools are installed and available in `PATH`:

- A **C++20**-compliant compiler (GCC, Clang, or MSVC)
- **Qt 6.7+** with the `Widgets`, `Svg`, and `Network` modules
- **CMake 3.19+**
- **Ninja 1.10+**

### Configure & Build

Replace `/path/to/qt.toolchain.cmake` with your actual Qt 6 toolchain file (typically `$QT_ROOT_DIR/lib/cmake/Qt6/qt.toolchain.cmake`):

```bash
cmake -B build -S . -G "Ninja Multi-Config" -DCMAKE_TOOLCHAIN_FILE=/path/to/qt.toolchain.cmake
cmake --build build --config Release
```

The build produces the desktop app and headless CLI tools under `build/Release/` (with `maps/` and `fonts/` copied next to the `LocalGen-new` executable — directly in `build/Release/` on Windows/Linux, or inside `LocalGen-new.app/Contents/MacOS/` on macOS):

- `LocalGen-new` (`LocalGen-new.exe` on Windows, `LocalGen-new.app` on macOS) — the main Qt desktop application
- `tools/localgen-sim`, `tools/localgen-map`, `tools/localgen-replay` (`.exe` on Windows) — headless CLI tools for bot benchmarking, map management, and replay verification (see [CLI Tools Reference](./tools/README.md))

### Platform Packaging Notes

> [!NOTE]
> - **Windows:** When running binaries directly from `build/Release/`, ensure `$QT_ROOT_DIR/bin` is in `PATH`. To create a standalone portable folder, copy `LocalGen-new.exe`, `maps/`, `fonts/`, and `LICENSE` into a staging directory and run `windeployqt` on `LocalGen-new.exe`.
> - **macOS:** Building produces `build/Release/LocalGen-new.app`. To deploy Qt frameworks, sanitize copied bundle metadata, ad-hoc sign, and build a Finder-launchable DMG, run:
>   ```bash
>   bash scripts/package-macos-dmg.sh build/Release/LocalGen-new.app LocalGen-new.dmg
>   ```
>   Avoid `macdeployqt ... -dmg`: recent Qt/macOS combinations can leave disallowed extended metadata on copied frameworks and invalidate the app signature inside the resulting DMG.

## Contributing

Bug reports, feature proposals, map packs, and new bots are all welcome!

- Read the [Contributing Guide](./CONTRIBUTING.md) to set up a development build and learn our workflow.
- Want to write your own AI bot? Start with the [Bot Development Guide](./docs/bot-development.md) and the [Built-in Bots README](./src/bots/README.md).
- Please follow our [Code of Conduct](./CODE_OF_CONDUCT.md) when participating in the community.

## License

LocalGen is licensed under the **GNU General Public License v3.0 or later** (`GPL-3.0-or-later`). See [LICENSE](./LICENSE) for the full text.

Bundled **Quicksand** fonts in `res/fonts/` are licensed separately under the **SIL Open Font License 1.1** (see [res/fonts/OFL.txt](./res/fonts/OFL.txt)) and are not covered by GPL-3.0-or-later.

## Star History

<a href="https://www.star-history.com/?repos=szxc-wg%2Flocalgen-new&type=date&legend=top-left">
 <picture>
   <source media="(prefers-color-scheme: dark)" srcset="https://api.star-history.com/chart?repos=szxc-wg/localgen-new&type=date&theme=dark&legend=top-left" />
   <source media="(prefers-color-scheme: light)" srcset="https://api.star-history.com/chart?repos=szxc-wg/localgen-new&type=date&legend=top-left" />
   <img alt="Star History Chart" src="https://api.star-history.com/chart?repos=szxc-wg/localgen-new&type=date&legend=top-left" />
 </picture>
</a>

## Disclaimer

**Local Generals.io (LocalGen)** is an independent, unofficial open-source project developed by the SZXC-WG community. It is not affiliated with, endorsed by, sponsored by, or officially connected to `generals.io` or its creators.

- **Trademarks & Ownership:** `generals.io`, along with its name, branding, and original assets, are the exclusive property of their respective owners, who reserve all rights to the official online game.
- **Purpose & Offline Scope:** LocalGen is a fan-made desktop project built for offline play, custom map creation, learning, and AI/bot development. It does not connect to official `generals.io` match servers or attempt to replicate its proprietary backend services. Its only optional network interaction is user-initiated map importing in the Map Creator via the public `generals.io` map endpoint.
- **Support & Bug Reports:** Please direct all LocalGen bug reports, questions, and feature requests exclusively to this repository's [Issue Tracker](https://github.com/SZXC-WG/LocalGen-new/issues) — do not contact the official `generals.io` support team.
- **Compliance & Liability:** Using LocalGen confers no rights or privileges on `generals.io`. Users are solely responsible for complying with the `generals.io` Terms of Service when accessing the official platform or importing public maps. Consistent with [GPL-3.0-or-later](./LICENSE), this software is provided **"as is"**, without warranty of any kind, and the maintainers assume no liability for how it is used.

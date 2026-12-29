# Changelog

All notable changes to LocalGen v1–v5 are documented in this file.

Format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

Notes:

- Dates are the GitHub Release publication dates (UTC).
- Changes are ordered newest first. Categories: `Added`, `Changed`, `Removed`, `Fixed`.

## [Unreleased]

### Added

- Half-army moves in local games, toggled with `Z`; the focused tile shows a `50%` preview.

### Changed

- Map setup inputs for dimensions, army limits, and game speed now update live; the separate speed Apply button was removed, and edit-box fonts size to fit.
- Replay recordings now use the `.lgr4` extension and local date/time timestamp suffixes.
- Improved rendering and game-update performance, including cached scaled tile images.
- Updated application icon and favicon assets.
- The project now builds as standard C++20 with GNU language extensions disabled.

### Fixed

- Map dimensions are capped at 100×100 and game speed at 1000 across local, settings, and network paths.
- Fixed saving settings when the settings file is hidden; writes now replace the file atomically.
- Fixed Game Analysis graph redraws after repeated updates or replay seeks.
- Replay recording is now disabled for maps whose initial armies exceed the 24-bit replay range, preventing hangs and corrupt recordings.

## [v4.4.0-beta.1] (2026-12-20)

### Added

- Server-side visibility calculation for network games; each client receives its own view.
- Map previews in game setup: name, author, dimensions, and terrain distribution.
- In-game toast notifications and dialog windows replacing native message boxes.

### Changed

- Non-blocking network server and new versioned message protocol with compatibility checks during connection establishment.
- UI overhaul: consistent visual style, rounded panels, and redesigned menus and controls across the welcome screen, settings, map library, game setup, in-game HUD, replay viewer, and Map Creator.
- New replay format recording game modifiers and focus changes; playback uses the same map-update logic as live games.
- Visual indicator for half-turns in the local-game turn counter.
- Improved validation of replay, map, and settings files.
- Updated EGE Graphics Library to v25.11.

### Fixed

- Network game-state synchronization and turn processing issues.

> Beta release: the networking system has changed substantially and may be unstable. Replays produced by this release may not be compatible with older versions; recording is currently available only in game mode 0. Legacy `.lg` maps can be converted to `.lgmp` with the v6 Map Creator.

## [v4.3.3D] (2026-06-30)

### Added

- Shadows around the current focus for better visibility.
- Odd-even turn procedure.
- Halved displayed turn numbers to match the official half-turn system.
- New Geography series preview maps.
- `zlyBot v2.1` (game mode 0 only).

### Changed

- Updated `zlyBot v2`.
- Rebalanced the LG special Geography 11 map.

### Fixed

- All tiles now increase their armies properly every 25 turns.

## [v4.3.2D] (2025-06-29)

### Added

- `Watchtower` modifier.
- Map Creator hotkeys: `F1`–`F10` and `↑`/`↓` to switch tools.
- In-game speed adjustment controls at the top-left of the game window.
- Timestamp suffixes for replay files.

### Changed

- Improved `zlyBot v2` and `gcBot`.

### Fixed

- Adjusted Lookout vision range from 3 back to 2.
- Smooth replay playback in game mode 0.

> Replay files with timestamp suffixes must still be renamed to `replay.lgr` to be opened in the application.

## [v4.3.1D] (2025-05-13)

### Fixed

- Corrected Lookout vision range from 2 (v4.3.0) to 3.

## [v4.3.0D] (2025-05-11)

### Added

- Gap between blocks for improved layout clarity.
- Support for up to 16 players.
- New bots: `szlyBot`, `gcBot`, and `zlyBot v2`.
- New tiles: Desert, Lookout, and Observatory, available in game and in the Map Creator.

### Fixed

- Replays now support up to 1,000,000 total turns.
- Players no longer spawn on tiles occupied by neutral troops.

> Initial release assets targeted the wrong branch; they were replaced on 2025-05-13 to include the required font files.

## [v4.2.5D] (2024-08-31)

### Added

- New settings page (initially unstable).
- New game map.
- Modifiers.

### Changed

- Migrated the build system to CMake.

### Fixed

- `zlyBot` is now compatible with all game modes.

## [v4.2.4D] (2023-12-23)

### Added

- generals.io-style automatic block number formatting (no number suffixes).
- Mouse-centered map zooming in local games.
- New bot `zlyBot`.

### Changed

- Improved Labyrinth maps: all cities now have 40 neutral armies.
- Improved `smartRandomBot`.
- Log-scaled and refined X/Y axes in Game Analysis for readability and speed.

## [v4.2.3D] (2023-10-15)

### Added

- Game Analysis in local games: land, army, and army-in-hand graphs.

### Fixed

- Selection errors on some special maps.

> Web functions remain buggy due to the v4.2 move storage changes.

## [v4.2.2D] (2023-10-05)

### Added

- Labyrinth special map series: single-path, single-ring, and multi-ring.

> Web functions remain buggy due to the v4.2.0 move storage changes.

## [v4.2.1] (2023-09-30)

### Fixed

- Local game speed error introduced in v4.2.0.
- Transparent background of ranklist titles.

### Removed

- Map importing in local games.

> Web functions are buggy due to the v4.2.0 changes.

## [v4.2.0] (2023-09-02)

### Changed

- Reworked game move storage and replay encoding; old replay files may no longer work.

> Released as a pre-release due to buggy speed control and web functions.

## [v4.1.0] (2023-08-10)

### Changed

- Renamed `Army In Hand` to `AIH` in the ranklist.
- Switched overall encoding to UTF-8, including map config files; legacy non-UTF-8 config files must be converted to UTF-8.

## [v4.0.1] (2023-08-02)

### Fixed

- Issues #23, #27, and #28.

## [v4.0.0] (2023-07-19)

### Added

- Web (LAN) multiplayer support.
- Turn jumping in the replay page.

### Changed

- New UI layout.
- Unlocked local-game rendering flush rate; the display now refreshes as fast as possible even at low game speed.

## [v3.1.0] (2023-05-03)

### Added

- Replay and Create Map support (beta / preview status, PRs #20 and #21).
- Labels for beta and undeveloped buttons.

> Create Map saves maps into `maps/` but does not create the matching `.ini` file; it must be created manually.

## [v3.0.2] (2023-04-05)

### Added

- Completed new UI; buttons for unfinished features remain visible but unavailable.
- New speed settings: enter a value between 1 and 10000 and press `submit` (speeds under 1000 recommended).
- Map dragging and resizing in game: scroll wheel to resize, long-press left mouse button to drag, click under 200 ms without moving to select a single block.

### Fixed

- Timeout when player count exceeds map capacity; player count limits added.
- Issue #15: all information is now displayed.
- Issue #11: resolved with the new UI.

## [v3.0.1] (2023-03-15)

### Fixed

- Bug in speed setting.

## [v3.0.0] (2023-03-15)

### Added

- New UI (partial; the old UI remains in some areas).
- DONATE button.
- Speed control with a stable maximum of 300×.
- New default maps: Arena series, `gjr`, and a new Geography series map.

> Pre-release. Requires the Quicksand font bundled in `font/`. Old maps may not fit; some buttons remain unavailable until the next standard release.

## [v2.1.0] (2023-02-18)

### Added

- `maps/` directory for all maps; custom `.lg` maps require a matching `.ini` description file.

### Removed

- DLL dependency for all maps.

### Fixed

- Edge blocks could not be selected by clicking.

### Changed

- Centered army numbers in blocks.
- Added 0.5 to the FPS setting for accuracy.

## [v2.0.2] (2023-02-18)

### Added

- Icon and version number on the window size selection page.
- Version number and developers in the window caption.

### Changed

- Widened blocks on the map selection page.

### Fixed

- Duplicate player color name `Purple`; renamed one to `Indigo`.

## [v2.0.1] (2023-02-13)

### Added

- Bot column in the ranklist showing each player's bot.

### Changed

- Improved `smartRandomBot`.

## [v2.0.0] (2023-02-04)

### Added

- Brand-new GUI replacing the console UI.
- Window size selection with an `auto fit` (full screen) option.
- Click-to-select blocks.

## [v1.0.2] (2023-01-27)

### Added

- Extended `cheatCode` option to support spectating multiple players.
- Turn numbers.
- In-game tips.

### Changed

- Rewrote the game message display for a cleaner, more standard look.

## [v1.0.1] (2023-01-22)

### Added

- Missing `|` at the bottom of map lines.

### Fixed

- Issue #9: players can now only move their own army.
- `Import Map` option; imported maps must use `.lg` or `.lgmp`.
- Map printing rewritten and known bugs fixed.

> Running without the required DLL files in the same directory prevents selecting default or special maps.

## [v1.0.0] (2023-01-21)

### Added

- Complete self-written rewrite with a new UI.
- Higher refresh rate.
- Improved robots.
- Unbounded game speed (hardware-dependent).

### Removed

- MapCreator prerequisite; map files no longer need to be generated before playing.

### Fixed

- Issue #8.

> Initial release; Windows only.

[Unreleased]: https://github.com/SZXC-WG/LocalGen-new/compare/v4.4.0-beta.1...HEAD
[v4.4.0-beta.1]: https://github.com/SZXC-WG/LocalGen-new/compare/v4.3.3D...v4.4.0-beta.1
[v4.3.3D]: https://github.com/SZXC-WG/LocalGen-new/compare/v4.3.2D...v4.3.3D
[v4.3.2D]: https://github.com/SZXC-WG/LocalGen-new/compare/v4.3.1D...v4.3.2D
[v4.3.1D]: https://github.com/SZXC-WG/LocalGen-new/compare/v4.3.0D...v4.3.1D
[v4.3.0D]: https://github.com/SZXC-WG/LocalGen-new/compare/v4.2.5D...v4.3.0D
[v4.2.5D]: https://github.com/SZXC-WG/LocalGen-new/compare/v4.2.4D...v4.2.5D
[v4.2.4D]: https://github.com/SZXC-WG/LocalGen-new/compare/v4.2.3D...v4.2.4D
[v4.2.3D]: https://github.com/SZXC-WG/LocalGen-new/compare/v4.2.2D...v4.2.3D
[v4.2.2D]: https://github.com/SZXC-WG/LocalGen-new/compare/v4.2.1...v4.2.2D
[v4.2.1]: https://github.com/SZXC-WG/LocalGen-new/compare/v4.2.0...v4.2.1
[v4.2.0]: https://github.com/SZXC-WG/LocalGen-new/compare/v4.1.0...v4.2.0
[v4.1.0]: https://github.com/SZXC-WG/LocalGen-new/compare/v4.0.1...v4.1.0
[v4.0.1]: https://github.com/SZXC-WG/LocalGen-new/compare/v4.0.0...v4.0.1
[v4.0.0]: https://github.com/SZXC-WG/LocalGen-new/compare/v3.1.0...v4.0.0
[v3.1.0]: https://github.com/SZXC-WG/LocalGen-new/compare/v3.0.2...v3.1.0
[v3.0.2]: https://github.com/SZXC-WG/LocalGen-new/compare/v3.0.1...v3.0.2
[v3.0.1]: https://github.com/SZXC-WG/LocalGen-new/compare/v3.0.0...v3.0.1
[v3.0.0]: https://github.com/SZXC-WG/LocalGen-new/compare/v2.1.0...v3.0.0
[v2.1.0]: https://github.com/SZXC-WG/LocalGen-new/compare/v2.0.2...v2.1.0
[v2.0.2]: https://github.com/SZXC-WG/LocalGen-new/compare/v2.0.1...v2.0.2
[v2.0.1]: https://github.com/SZXC-WG/LocalGen-new/compare/v2.0.0...v2.0.1
[v2.0.0]: https://github.com/SZXC-WG/LocalGen-new/compare/v1.0.2...v2.0.0
[v1.0.2]: https://github.com/SZXC-WG/LocalGen-new/compare/v1.0.1...v1.0.2
[v1.0.1]: https://github.com/SZXC-WG/LocalGen-new/compare/v1.0.0...v1.0.1
[v1.0.0]: https://github.com/SZXC-WG/LocalGen-new/releases/tag/v1.0.0

# C++ Naming & Style Conventions

This document summarizes the naming and formatting conventions used in **Local Generals.io (LocalGen v6)**. All C++ code targets **C++20** and is formatted with `clang-format` using the repository's [`.clang-format`](../.clang-format) configuration.

## Formatting (`.clang-format`)

Run `clang-format` on modified C++ files before committing (VS Code formats automatically on save via `.vscode/settings.json`). Key settings:

- **Base style:** Google
- **Standard:** C++20
- **Indentation:** 4 spaces (`UseTab: Never`)
- **Column limit:** 80 characters
- **Short `case` statements:** Aligned consecutively and allowed on a single line

## Naming Rules

| Entity | Convention | Examples |
| --- | --- | --- |
| **Namespaces** | `snake_case` | `namespace detail`, `namespace local_generals` |
| **Classes & Structs** | `PascalCase` | `BasicBoard`, `BasicGame`, `GameConstantsPack`, `TileView` |
| **Primitive / Core Type Aliases** | `snake_case` with `_t` suffix | `index_t`, `army_t`, `pos_t`, `turn_t`, `speed_t`, `mask_t` |
| **Unscoped Enums** | `snake_case` with `_e` suffix | `enum tile_type_e` |
| **Scoped Enums (`enum class`)** | `PascalCase` | `enum class MoveType` |
| **Enum Values** | `UPPER_SNAKE_CASE` | `TILE_CITY`, `TILE_OBSTACLE`, `MoveType::MOVE_ARMY` |
| **Functions & Methods** | `camelCase` | `isMoveAvailable()`, `updateHardVision()`, `forEachTile()` |
| **Variables & Parameters** | `camelCase` (private members may use a trailing `_`) | `playerCount`, `halfTurnPhase`, `width_`, `tiles_` |
| **Constants** | `UPPER_SNAKE_CASE` (public/header) or `kPascalCase` (local/internal `constexpr`) | `TILE_TYPE_COUNT`, `MAGIC_6`, `kDirs`, `kConfidenceZ95` |
| **Global Macros** | `UPPER_SNAKE_CASE` (prefer `constexpr` over macros where possible) | `APP_VERSION_STRING` |

### Additional Guidelines

- **Header guards:** Use `#pragma once` in all headers.
- **License header:** Include the SPDX header at the top of new source and header files:
  ```cpp
  // Copyright (C) 2026 YourName
  // SPDX-License-Identifier: GPL-3.0-or-later
  ```
- **Descriptive locals:** Prefer meaningful variable names over cryptic single letters, except for conventional loop indices or grid coordinates (`r`/`c`, `x`/`y`, `i`/`j` in tight scopes).
- **Header-only core & ODR hygiene:** Mark free functions in `src/core/*.hpp` as `inline` or `constexpr` (and keep internal helpers in `namespace detail`) to avoid One Definition Rule violations across translation units.
- **Bot translation unit isolation:** Keep bot helper classes/functions inside your bot class or an anonymous `namespace` so multiple bots in `src/bots/` never collide at link time.

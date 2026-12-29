# C++ Naming & Style Conventions

This document summarizes the naming and formatting conventions used in
**Local Generals.io (LocalGen v5)**. All C++ code targets **C++20** and is
formatted with `clang-format` using the repository's
[`.clang-format`](../.clang-format) configuration. These conventions are
adapted from the shared conventions on `master`; v5-specific details below
take precedence where the codebases differ.

## Formatting (`.clang-format`)

Run `clang-format` on modified C++ files before committing (VS Code formats
automatically on save via `.vscode/settings.json`). Key settings:

- **Base style:** Google
- **Standard:** C++20
- **Indentation:** 4 spaces (`UseTab: Never`)
- **Column limit:** 80 characters
- **Short `case` statements:** Aligned consecutively and allowed on a single line

Format only the files you change. Do not reformat unrelated code in a behavior
or refactor commit.

## Shared Global Type Aliases

Use the shared aliases instead of repeating their underlying primitive types
for rule state, coordinates, player indices, and turn counters:

| Alias | Underlying type | Use |
| --- | --- | --- |
| `index_t` | `std::int32_t` | Player IDs, indices, and other index-like values |
| `army_t` | `std::int64_t` | Army counts and tile-view army values |
| `pos_t` | `std::int32_t` | Board coordinates and map dimensions |
| `turn_t` | `std::uint32_t` | Turn counters and replay turn positions |

These four aliases are shared globally in `src/LGdef.hpp`. `speed_t` is not
adopted on v5 because its integer speed controls and UI values do not match
v6's floating-point speed representation.

## Naming Rules

| Entity | Convention | Examples |
| --- | --- | --- |
| **Namespaces** | `snake_case` | `game`, `replay`, `web::server`, `ui::view` |
| **Classes & Structs** | `PascalCase` | `Tile`, `TileView`, `Move`, `ReplayEngine` |
| **Primitive / Core Type Aliases** | `snake_case` with `_t` suffix | `army_t`, `index_t`, `pos_t`, `turn_t` |
| **Unscoped Enums** | `snake_case` with `_e` suffix | `tile_type_e`, `special_map_id_e` |
| **Scoped Enums (`enum class`)** | `PascalCase` | `BuildType` |
| **Enum Values** | `UPPER_SNAKE_CASE` | `TILE_CITY`, `TILE_OBSTACLE` |
| **Functions & Methods** | `camelCase` | `checkMove()`, `updateMap()`, `runLocalGame()` |
| **Variables & Parameters** | `camelCase` (private members may use a trailing `_`) | `playerCount`, `halfTurnPhase`, `takingHalfArmy` |
| **Constants** | `UPPER_SNAKE_CASE` (public/header) or `kPascalCase` (local/internal `constexpr`) | `MAX_MAP_SIZE`, `CHAR_AD`, `kDefaultRate` |
| **Global Macros** | `UPPER_SNAKE_CASE` (prefer `constexpr` over macros where possible) | `SZXC_DEPRECATED` |

### Additional Guidelines

- **Header guards:** Use `#pragma once` in new headers. Existing `LG*.hpp`
  files use legacy `#ifndef` include guards; do not mass-rewrite them in an
  unrelated change.
- **License header:** Include the SPDX header at the top of new source and
  header files. LocalGen v5 is MIT-licensed, so use:
  ```cpp
  // Copyright (C) 2026 YourName
  // SPDX-License-Identifier: MIT
  ```
  Do not copy `GPL-3.0-or-later` headers from v6 sources into this branch.
- **Descriptive locals:** Prefer meaningful variable names over cryptic single
  letters, except for conventional loop indices or grid coordinates
  (`x`/`y`, `i`/`j` in tight scopes).
- **Header-only core & ODR hygiene:** For new headers intended for multiple
  translation units, mark free functions `inline` or `constexpr` and keep
  internal helpers in a named or anonymous namespace. The legacy single-TU
  headers are migrated incrementally by the planned MOD/GS slices; do not
  introduce new ODR violations.
- **Bot isolation:** Keep bot helper classes/functions inside the bot namespace
  or an anonymous namespace so names from different bot headers never collide
  at link time.
- **Do not copy v6 code:** These conventions are language and formatting rules
  only. v5 is MIT and v6 is GPL-3.0-or-later; share specifications, not v6
  implementation code.

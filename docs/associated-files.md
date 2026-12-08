# Associated Files & Formats

This document catalogs the file formats and runtime directories used by **Local Generals.io (LocalGen v6)**, along with legacy v5 and planned file conventions.

## Supported Map Formats

Map I/O is implemented in [`src/core/map.hpp`](../src/core/map.hpp).

| Extension | Format | Status in v6 | Metadata | Supported By |
| :---: | --- | --- | :---: | --- |
| `.lgmp` | LocalGen v6 Map | **Current standard** | Yes (`title`, `author`, `created`, `description`) | Local Game, Map Creator (open & save), Bot Simulator (`--map`) |
| `.lg` | LocalGen v5 Map | Legacy compatibility | No | Map Creator (open directly without a v5 `.ini` file, or save; convert to `.lgmp` to play in v6) |
| `.json` | Official `generals.io` Map | Import supported | Yes (`title`, `username`, `created_at`, `description`) | Map Creator (open local file or import by title from `generals.io`, save as `.lgmp`) |

### `.lgmp` Format Summary

`.lgmp` is a compact binary format written with Qt's `QDataStream` (`QDataStream::Qt_6_7`, big-endian):

1. **Magic number:** `0x4C47364D` (`"LG6M"`).
2. **Metadata fields:** `QString title`, `QString author`, `QDateTime creationDateTime` (must be valid or loading fails), `QString description`.
3. **Dimensions:** `quint16 width`, `quint16 height`.
4. **Tile payload:** `QByteArray` compressed with `qCompress` (level 9; 4-byte big-endian size prefix + zlib) over `ceil(width * height * 19 / 8)` raw bytes. Each tile is bit-packed **LSB-first** into **19 bits** (row-major, `1..height` × `1..width`):
   - Bits `18..16` (3 bits): `tile_type_e` (`0..7`)
   - Bit `15` (1 bit): `lit` flag (permanently visible tile)
   - Bits `14..0` (15 bits): unsigned bias-encoded value `val + 16384` (stores `spawnTeam` for `TILE_SPAWN`, or `army` in `[-16384, 16383]` for other tiles)

### `.json` (Official Map) Tile Codes

When importing `.json` maps, the JSON object must include valid `width`, `height`, `map`, non-empty `title`, and ISO-8601 `created_at` fields (`username` and `description` are optional). The comma-separated `map` string supports:

- `L_` prefix on any tile code to mark the tile as **Lit**
- Empty token: blank plain tile
- Integer (e.g., `40`, `-1`): **City** with that starting army
- `g` or `gA`–`gZ`: **Spawn** tile (unlabeled or labeled team group `A`–`Z`)
- `m`: **Mountain**
- `l`: **Lookout**
- `o`: **Observatory**
- `d`: **Desert**
- `s`: **Swamp**
- `n<army>`: **Neutral army** tile

Unrecognized tile codes are marked as red `ERR` tiles with a warning dialog in the Map Creator so they can be fixed before saving.

## Runtime Asset Directories

During build, CMake copies two directories next to the `LocalGen-new` executable (directly in `build/Release/` on Windows/Linux, or inside `LocalGen-new.app/Contents/MacOS/` on macOS):

| Directory | Contents | Usage |
| --- | --- | --- |
| `maps/` | Bundled and custom `.lgmp` files | Scanned each time **Local Game** opens (ignoring symlinks; empty titles fall back to filenames and duplicates append `(<filename>)`). Drop `.lgmp` files here without restarting. |
| `fonts/` | `Quicksand-Regular.ttf`, `Quicksand-Medium.ttf`, `Quicksand-Bold.ttf` | Loaded at startup in [`src/main.cpp`](../src/main.cpp); missing fonts trigger a startup warning. Licensed under SIL OFL 1.1. |

## Planned & Legacy File Types

These file types are reserved in the design or retained for reference from v5, and are **not yet implemented** in LocalGen v6 (`6.0.0-dev`):

| File / Extension | Category | Notes |
| :---: | --- | --- |
| `.lgr` | Replay *(planned)* | Standard replay file storing the data required to re-simulate a match. |
| `.lgra` | Advanced Replay *(planned)* | Extended replay format recording extra per-turn metadata such as player move queues. |
| `settings.json` | Configuration *(planned)* | Persistent v6 user preferences file. |
| `settings.lgsts` | Configuration *(legacy v5)* | Legacy v5 settings file (no longer used in v6). |

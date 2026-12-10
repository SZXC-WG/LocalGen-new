# Associated Files & Formats

This document catalogs the file formats and runtime directories used by **Local Generals.io (LocalGen v6)**, along with legacy v5 and planned file conventions.

## Supported Map Formats

Map I/O is implemented in [`src/core/map.hpp`](../src/core/map.hpp).

| Extension | Format | Status in v6 | Metadata | Supported By |
| :---: | --- | --- | :---: | --- |
| `.lgmp` | LocalGen v6 Map | **Current standard** | Yes (`title`, `author`, `created`, `description`) | Local Game, Map Creator (open & save), `localgen-sim` (`--map`), `localgen-map` |
| `.lg` | LocalGen v5 Map | Legacy compatibility | No | Map Creator (open directly without a v5 `.ini` file, or save; convert to `.lgmp` to play in v6), `localgen-map` |
| `.json` | Official `generals.io` Map | Import supported | Yes (`title`, `username`, `created_at`, `description`) | Map Creator (open local file or import by title from `generals.io`, save as `.lgmp`), `localgen-map` (`info`/`validate`/`convert`) |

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

## Supported Replay Format

Replay recording and deterministic re-simulation are implemented in [`src/core/replay.hpp`](../src/core/replay.hpp), and binary `.lgr` I/O is implemented in [`src/core/replayIO.hpp`](../src/core/replayIO.hpp).

| Extension | Format | Magic | Optional Sections | Supported By |
| :---: | --- | :---: | --- | --- |
| `.lgr` | LocalGen v6 Replay | `0x4C473652` (`"LG6R"`) | Chat messages (`chat`), player move queues (`queu`) | Local Game (Save Replay / `Ctrl+S`), Replay Viewer (open & save), `localgen-sim` (`--save-replay`), `localgen-replay` |

### `.lgr` Format Summary

`.lgr` is a unified, self-contained big-endian binary format with language-agnostic primitives (length-prefixed UTF-8 strings, `int64` UTC epoch-millisecond timestamps, and RFC-1950 zlib compression via `qCompress`). The uncompressed header can be read directly via `readReplayHeader()` without decompressing the payload:

1. **Uncompressed Header & Metadata:**
   - **Magic number:** `0x4C473652` (`"LG6R"`).
   - **Format version:** `quint16 formatVersion` (currently `1`).
   - **Rules version:** `quint16 rulesVersion` (currently `1`; bumped independently when gameplay simulation rules change).
   - **Advisory flags:** `quint32 flags` (fast header hints for optional chunks):
     - Bit `0` (`0x01`): `HAS_CHAT` — payload contains a `chat` chunk.
     - Bit `1` (`0x02`): `HAS_MOVE_QUEUES` — payload contains a `queu` chunk.
   - **Metadata & rules:**
     - UTF-8 `appVersion`, `qint64 recordedAtUtcMs` (UTC epoch ms, `0` if unset), UTF-8 `mapTitle`, UTF-8 `mapAuthor`.
     - `quint32 initialSpeed`, `quint32 totalHalfTurns`, `qint32 winner` (`-1` if unfinished), 32-byte `finalStateHash` (standard SHA-256 of the canonical big-endian final `GameState` — turn/phase, modifiers, rank-ordered `(player, alive, killCount, surrLeft)`, board dimensions, and row-major tiles — or 32 zero bytes if omitted).
     - `quint32 modifiersMask` (bitmask of the 10 `Modifiers` flags).
     - `quint8 playerCount` (`1..16`), followed by `(UTF-8 name, quint8 kind)` per player (`0 = Unknown`, `1 = Human`, `2 = Bot`).
     - `quint16 width`, `quint16 height`.
2. **Compressed Payload (`quint32 compressedSize` + `qCompress` level 9):**
   - Decompresses to a sequence of self-describing TLV chunks: `[4-byte ASCII tag][quint32 bodyLen][body]`.
   - **PNG-style critical/ancillary rule:** tags starting with an **uppercase** ASCII letter (`A`–`Z`) are required (unknown tags fail loading); tags starting with a **lowercase** ASCII letter (`a`–`z`) are optional (unknown tags are skipped cleanly for forward compatibility).
   - **`INIT` *(required)*:** post-spawn board at half-turn `0`, row-major `1..height` × `1..width`, with a compact tile header (`type`, `lit`, `hasArmy`, `hasOccupier`), optional `qint8 occupier`, and optional zigzag-varint `int64_t army` (`TILE_OBSTACLE` and ownerless `TILE_GENERAL` are rejected).
   - **`MOVE` *(required)*:** for each half-turn `0 .. totalHalfTurns - 1`, `quint8 moveCount` followed by compact `(player, move)` records. Every `MOVE_ARMY` stores only `from` (`uint8_t` coords when `width, height <= 255`, else `uint16_t`) plus a 2-bit orthogonal direction (`Up`/`Down`/`Left`/`Right`).
   - **`chat` *(optional)*:** `quint32 chatCount` followed by `(quint32 halfTurn, qint8 sender, UTF-8 text)` entries for player/bot chat messages (system announcements, captures, surrenders, and victory events are deterministically regenerated during simulation).
   - **`queu` *(optional)*:** predicted-baseline sparse delta stream (`quint32 opCount`, followed by sorted `(quint32 halfTurn, quint8 playerOp, ...)` records supporting `Clear`, `Edit(popBack, appendMoves)`, and `Replace(moves)`). Consecutive chained moves (`move[k].from == move[k-1].to`) omit `from` (1 byte per step), and players matching the deterministic queue prediction (such as single-step bots or steady human paths) emit 0 bytes.

## Runtime Asset Directories

During build, CMake copies two asset directories next to the `LocalGen-new` executable (directly in `build/Release/` on Windows/Linux, or inside `LocalGen-new.app/Contents/MacOS/` on macOS), and replay saving creates a `replays/` folder in the same location:

| Directory | Contents | Usage |
| --- | --- | --- |
| `maps/` | Bundled and custom `.lgmp` files | Scanned each time **Local Game** opens (ignoring symlinks; empty titles fall back to filenames and duplicates append `(<filename>)`). Drop `.lgmp` files here without restarting. |
| `fonts/` | `Quicksand-Regular.ttf`, `Quicksand-Medium.ttf`, `Quicksand-Bold.ttf` | Loaded at startup in [`src/main.cpp`](../src/main.cpp); missing fonts trigger a startup warning. Licensed under SIL OFL 1.1. |
| `replays/` | Saved `.lgr` replay files | Default directory for **Save Replay** and **Load Replay** (created automatically on first save). |

## Planned & Legacy File Types

These file types are reserved in the design or retained for reference from v5, and are **not yet implemented** in LocalGen v6 (`6.0.0-dev`):

| File / Extension | Category | Notes |
| :---: | --- | --- |
| `settings.json` | Configuration *(planned)* | Persistent v6 user preferences file. |
| `settings.lgsts` | Configuration *(legacy v5)* | Legacy v5 settings file (no longer used in v6). |

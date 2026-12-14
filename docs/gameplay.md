# Gameplay, Terrain, Modifiers & Controls Guide

This guide documents how **Local Generals.io (LocalGen v6)** plays, including core game rules, terrain and vision mechanics, modifiers, HUD overlays, keyboard/mouse controls, and the built-in Map Creator.

## Main Menu & Modes

Launching `LocalGen-new` opens the main menu:

- **Local Game** — Configure and play offline matches with 2–16 players (1 optional human player plus built-in AI bots, or an all-bot spectator match).
- **Create Map** — Open the interactive Map Creator to author, edit, or import custom maps.
- **Web Game** *(planned)* — Not yet implemented in v6.
- **Load Replay** — Open saved `.lgr` replay files in the interactive Replay Viewer.

Right-click anywhere on the main menu window to open the **About** and **About Qt** dialogs.

## Setting Up a Local Game

In the **Local Game** dialog, you can configure:

| Setting | Range / Options | Details |
| --- | --- | --- |
| **Game Speed** | `1` – `1000` | Half-turn interval is `500 / speed` ms. Speed `1` equals 2 half-turns (1 full turn) per second. |
| **Show analysis** | Checkbox | Displays the live Army/Land trend chart in the bottom-right corner. Automatically disabled when **Silent War** is enabled. |
| **Enable sounds** | *(Disabled)* | Sound effects are not yet wired up in v6. |
| **Game Map** | `Standard` or any `.lgmp` file in `maps/` | `Standard` generates a balanced random map; custom maps lock width/height to the map file. |
| **Map Height / Width** | `1` – `100` (default `20`) | Only editable when **Standard** random map is selected. |
| **Modifiers** | 9 active checkboxes | See [Modifiers](#modifiers) below. |
| **Number of players** | `2` – `16` | **P1** can be set to `Human` or any registered bot. **P2–P16** are bots. Choosing a bot for P1 starts a full-map spectator match. |
| **Shuffle player order** | Checkbox | Randomizes player order once when the match starts. The human player can be assigned any slot, even though you select `Human` in **P1**. |

## Core Rules

### Turns & Army Growth

- The simulation advances in **half-turns** (displayed in the top-left corner as `Turn N` and `Turn N.`). Two half-turns equal one full turn.
- Every player starts with a single **General** tile containing **1** army.
- At the end of every **full turn**:
  - Every owned **General**, **City**, and **Captured General** gains `+1` army.
  - Every owned **Swamp** loses `1` army; if its army drops to `0`, it immediately reverts to neutral.
- Every **25 full turns** (`Turn 25, 50, 75, ...`), all owned tiles **except Deserts** gain an additional `+1` army (swamps that drop to `0` from attrition first become neutral and do not receive this bonus).

### Movement & Combat

- Each half-turn, the engine executes at most one valid move from each alive player's move queue (invalid queued moves are silently skipped until a valid move is found or the queue is empty).
- Moves must step **orthogonally** (up, down, left, or right) from an owned tile with **more than 1 army** onto a passable neighbor.
- **Full move** sends `army - 1` troops (leaving 1 behind). **50% move** (`Z`) sends `floor(army / 2)` troops.
- Moving onto an owned tile merges armies. Moving onto a neutral or enemy tile subtracts the attacking army from the defender; if the remaining value drops below `0`, the attacker captures the tile with the excess troops.

### Capturing Generals

- Capturing an opponent's **General** immediately eliminates that player and increments the capturer's kill count (displayed as a skull icon on the leaderboard).
- All of the eliminated player's remaining tiles transfer to the capturer, with armies on non-general tiles halved (rounded up: `(army + 1) / 2` whenever `army > 1`).
- Under standard rules, the captured General becomes a **Captured General** — it produces `+1` army every full turn just like a City, while remaining disguised as a blank plain tile inside other players' fog of war.

### Move Priority

When multiple players move during the same half-turn, moves execute in **descending priority** order:

1. **Default priority:**
   1. **Chase** — Attacking an enemy tile whose owner is actively moving *out* of that tile on the same half-turn (takes precedence even if the fleeing unit is on a General).
   2. **Defensive** — Moving onto one of your own tiles.
   3. **Normal** — Moving onto a neutral tile or a non-fleeing, non-general enemy tile.
   4. **General Capture** — Attacking a stationary enemy General.
2. **Tie-breakers:**
   - Larger total army on the **source tile** moves first.
   - If still tied, player index breaks ties in alternating directions between even and odd half-turns for fairness.

*(See the [Slippery](#modifiers) modifier for how it alters priority.)*

### Surrender & Leaderboard Ranking

- Pressing `Esc` as a human player opens a surrender confirmation dialog. Surrendering immediately eliminates the player (revealing the full map to watch the rest of the match) and starts a **50 half-turn (25 full-turn)** countdown before all remaining tiles turn neutral (converting the surrendered General into a neutral **Captured General**).
- Leaderboard rows are ordered by:
  1. Has at least one kill (`killCount > 0`)
  2. Total army
  3. Survival / later elimination turn
  4. Lower player index

## Terrain & Vision Mechanics

By default, every tile you own grants hard vision over itself and its **8 surrounding tiles** (`3x3` area).

| Tile Type | Passable | Army Growth / Effect | Appearance in Fog of War |
| --- | :---: | --- | --- |
| **Plain / Blank** | Yes | `+1` every 25 turns (owned) | Plain |
| **Mountain** | No | Impassable barrier | Obstacle |
| **City** | Yes | `+1` every turn and every 25 turns (owned). Random maps spawn neutral cities at `40–49` army. | Obstacle |
| **General (Spawn)** | Yes | Starts at `1` army; `+1` every turn and every 25 turns. Losing it eliminates you. | Plain |
| **Captured General** | Yes | Same army growth as a City while owned. | Plain |
| **Neutral Army** | Yes | Plain tile pre-populated with neutral troops in custom maps. | Plain |
| **Swamp** | Yes | Drains `-1` army every full turn; reverts to neutral at `0`. | Swamp (always visible type) |
| **Desert** | Yes | Does **not** receive the 25-turn army bonus. | Desert (always visible type) |
| **Lookout** | No | Grants orthogonal neighbors a cross (`+`) of vision. A sole adjacent player—or one dominating the runner-up (`runnerUp < largest * 66 / 100 - 1`)—gains a **`5x5` vision square**. | Obstacle |
| **Observatory** | No | Occupying an orthogonal neighbor projects a **7-tile vision ray** straight across and away from the Observatory (8 tiles including the Observatory itself). | Obstacle |
| **Lit Tile** *(flag)* | *(Any)* | Can be toggled onto any tile in custom maps. Permanently visible to **all** players. | Always visible |

## Modifiers

Modifiers can be freely combined in the **Local Game** dialog, subject to the vision exclusivity rule noted below. Enabled modifiers and present special tile types are announced in the chat panel at turn 0.

### Vision Modifiers

> [!NOTE]
> **Crystal Clear** is mutually exclusive with **Watchtower**, **Misty Veil**, and **Fading Smog**. Selecting one automatically clears incompatible checkboxes.

- **Watchtower** — Owned Cities, Generals, and Captured Generals project vision in a **4-step Manhattan diamond**. When combined with *Misty Veil*, owning any tile orthogonally adjacent to a City, General, or Captured General also reveals that tile.
- **Misty Veil** — Owned tiles no longer reveal their 8 neighboring tiles; you only see tiles you directly occupy (plus vision from Watchtowers, Lookouts, Observatories, Lit Tiles, or Fading Smog).
- **Crystal Clear** — Removes fog of war completely; the entire map is visible to every player at all times.
- **Fading Smog** — Retains soft vision over previously seen tiles as long as they stay 4-connected to your owned territory (enemy territory cuts the connection, and another player's hard vision overrides stale soft vision). Every **25 half-turns**, connected soft vision expands outward by 1 orthogonal step from passable tiles.

### Behavioral Modifiers

- **Leapfrog** — Capturing an enemy General relocates your General to the captured tile and converts your previous General into a Captured General (city-like growth, disguised as plain in fog).
- **City State** — Places a free neutral City (`-1` army; sending 1 troop captures it with 2, a `+1` net troop gain) adjacent to each General on **Standard** random maps. Does not apply to custom `.lgmp` maps.
- **Defenseless** — Attacking an enemy General with any army (`>= 1`) captures it immediately (starting at `0` army if the garrison exceeded the attack).
- **Slippery** — Reorders move execution priority to **Defensive > Normal > Chase > General Capture**, making defensive reinforcements and escapes resolve ahead of chasing attacks.
- **Defection** *(coming soon)* — Reserved in the UI and engine configuration; not yet enabled.

### Display Modifiers

- **Silent War** — Hides the **Army** and **Land** columns in the leaderboard and disables the real-time **Analysis** chart.

## In-Game Controls & HUD

### Mouse & Trackpad

| Action | Effect |
| --- | --- |
| **Left-click tile** | Select (focus) a tile; clicking outside the grid clears focus |
| **Left-click & drag** | Pan the map view |
| **Mouse wheel** | Zoom in / out anchored at the cursor |
| **Trackpad scroll / pinch** | Pan / zoom the map |
| **Left-click Leaderboard** | Toggle between full and compact leaderboard layouts |

### Keyboard Shortcuts

| Key(s) | Effect |
| --- | --- |
| `W` / `A` / `S` / `D` or Arrow keys | Queue an army move from the focused tile and advance focus |
| `Shift` + `WASD`/Arrows, or `I` / `J` / `K` / `L` | Move tile focus **without** queuing a move |
| `Z` | Toggle **50% army split** for the next move from the focused tile (displays `50%` on passable tiles) |
| `E` | Undo the last queued move and move focus back to its origin |
| `Q` | Clear the entire move queue |
| `Space` | Deselect (clear) tile focus |
| `H` | Focus your General tile |
| `G` | Center the camera on and focus your General tile |
| `C` | Fit and center the entire map in the window |
| `0` / `9` | Zoom in / zoom out |
| `Enter` | Focus the bottom-left chat box to send a message (human players only) |
| `Ctrl+S` | Save a `.lgr` replay of the current match up to the current turn (with independent toggles for chat messages and move queues) |
| `Esc` | Open the Surrender confirmation dialog (while playing as a living human; closes the game window when spectating or after elimination) |

### HUD Panels

- **Turn Counter (top-left):** Displays `Turn N` (first half-turn) and `Turn N.` (second half-turn).
- **Leaderboard (top-right):** Shows live player rankings, skull icon (`>= 1` kill), army, and land totals; eliminated players are darkened. Click to collapse/expand.
- **Chat & Event Feed (bottom-left):** Announces active modifiers, special tiles, captures, surrenders, victories, and player/bot messages with turn numbers.
- **Analysis Chart (bottom-right, optional):** Plots smoothed per-step **Army** or **Land** trends for every player, with toggle switches for **Army / Land** and **Linear / Log** scales.
- **Post-Game Replay Bar (top-left after match end):** Provides one-click **Watch Replay** (opens the just-finished match immediately with full move-queue overlays) and **Save Replay** (exports to `.lgr` with independent toggles for chat messages and player move queues).

## Replay Viewer

Open any saved `.lgr` file via **Load Replay** on the main menu, or click **Watch Replay** right after a local match finishes:

- **Playback & Timeline Scrubber:** Play/pause (`Space`), step backward/forward by half-turn (`Left`/`Right` or `,`/`.`; hold `Shift` to jump 5 full turns), jump to start/end (`Home`/`End`), drag or click anywhere along the timeline bar, and adjust playback speed from `0.5x` to `64x` (`Up`/`Down`, `[`/`]`, `-`/`+`). Colored ticks along the timeline mark captures, surrenders, and victory with hover tooltips.
- **Perspective (POV) Switching:** Use the **POV** checkbox column on the left side of the leaderboard to toggle any subset of players (showing the exact union of their perspectives, including Watchtower, Misty Veil, Fading Smog, Lookouts, Observatories, and Lit tiles). Leaving all boxes unchecked shows the unobstructed **Full Map**, while checking all players shows the union of every player's vision (tiles unseen by anyone remain in fog of war). Press `F` to clear all checkboxes back to Full Map, `V` / `Tab` to cycle perspectives, or `G` to center on the General when a single player is selected.
- **Move Queue Overlays:** When a `.lgr` replay was saved with player move queues enabled, the viewer renders queued arrows on the map; toggle with the **Queues** button or `Q`.
- **Interactive Analysis Chart & Event Log:** The full-match Army/Land chart displays a live playback cursor — click or drag directly on the chart to seek to that step. Toggle the chart (`A`) or chat/event feed (`M`), inspect match details (**Info**), save/re-export with custom optional sections (`Ctrl+S`), or open another replay (`Ctrl+O`).

## Map Creator

Open **Create Map** from the main menu to design custom maps:

- **Top panel:**
  - **Open** — Load `.lgmp` (v6), `.lg` (legacy v5), or official `generals.io` `.json` maps.
  - **Save** — Export to `.lgmp` (recommended; preserves metadata) or legacy `.lg` (no metadata).
  - **Import** — Fetch a public map from `generals.io` by exact map title (requires internet access).
  - **W / H sliders** — Resize the board between `1` and `100` (starts at `10x10`).
- **Left toolbar (`Up` / `Down` to cycle):** Mountain, Lookout, Observatory, Desert, Swamp, Spawn (optional `A`–`Z` team group), City & Neutral Army (strength `-9999` to `9999`; Neutral Army `0` erases), Light Tile toggle, and Erase. The bottom bar shows the active tool's hint, strength spinner, or team selector.
- **Canvas controls:** Left-click or right-click/right-drag to paint tiles; left-drag to pan; scroll/pinch to zoom; press `C` to fit and center.
- **Right collapsible sidebar:** Edit **Title**, **Author**, **Created** timestamp, and **Description** metadata stored inside `.lgmp` files.

### Spawn Selection Priority on Custom Maps

When starting a match on a custom map, the engine assigns one General per player in the following priority order (shuffling within each tier) and converts any unused spawn tiles to blank plain tiles:

1. One random spawn from each labeled team group (`A`–`Z`)
2. Unlabeled spawn tiles
3. Remaining tiles from labeled team groups (`A`–`Z`)
4. Empty plain tiles (`0` army)

To make a custom map appear in the **Local Game** map selector, save its `.lgmp` file into the `maps/` folder next to the `LocalGen-new` executable (inside `LocalGen-new.app/Contents/MacOS/maps/` on macOS). The **Local Game** dialog rescans `maps/` each time it opens, so no restart is required.

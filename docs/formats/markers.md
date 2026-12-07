# Gameplay markers (null user data in `.ccf`)

A town's gameplay points are **nulls** in its `.ccf` scene whose user-data block
(chunk `0x4210`, [ccf.md](ccf.md#0x4200-null-and-0x4300-light-blueprints)) starts with a
4-byte magic. `Pickup.exe` reads them after loading the scene, in one loader per
game mode (`FUN_0042d500` switches on the game mode at `game+0x2a0`,
[../engine-timing.md](../engine/engine-timing.md)):

| Mode | Loader | Uses |
|---|---|---|
| 1 Delivery Express (and 4) | `FUN_0042fc30` | everything below |
| 2 Formula Express | `FUN_00430980` | `AIP0`, `SPWN`, `PKP*` (as random package props), `ANIMSF` |
| 3 Thunder Race | `FUN_00430fb0` | `AIP0`, `SPWN`, `ANIMSF` |

Tool: `python3 -I tools/ccf.py markers <file-or-dir>`. Viewer: markers on by default
(M), AI points with N ([../viewer.md](../port/viewer.md)).

## Block layout

The magic is read **big-endian** (`b[0]<<24 | … | b[3]`, compared with MSVC
multi-char constants like `'PKP1'` = `0x504B5031`); the block must be longer than 3
bytes. Duplicate names of the same kind are skipped with a debug warning
("Warning: Duplicate Pickup point %s", …).

| Magic | What | Size on the disc | Payload |
|---|---|---|---|
| `PKP1` | pickup point with lists | 518 | lists (below) |
| `PKP0` | pickup point, no lists | – (not on PT-BR) | – |
| `DRP0` | drop point with lists | – (not on PT-BR) | lists |
| `DRP1` | drop point | 518 | lists present in the file but **ignored** by the game |
| `SPWN` | spawn / start point (`start0_1`, …) | 4 | – |
| `FUEL` | fuel point (gas station) | 4 | – |
| `AIP0` | AI navigation point | 4 | – |

**Lists** (518 = 4 + 1 + 256 + 1 + 256 bytes): u8 flag at 4 and `char[256]` at 5 =
list 1; u8 flag at `0x105` and `char[256]` at `0x106` = list 2. Each list is
CRLF-separated package names (the folder names in `Packages\`), NUL-terminated;
stored lower-cased by the game.

Position and room come from the null itself (its SRT); the name is the null's name.

## Pickup points and the package lists

A pickup point (`FUN_00431760`) keeps list 1 at `+0x14` and list 2 at `+0x18`. When
choosing where package *p* can be collected (`FUN_0042aa20`/`FUN_0042ab20`), a point
qualifies if

- **allow** (list 1, `FUN_00431860`): no list → yes; else `strstr(list1, p)`;
- **and not deny** (list 2, `FUN_004318c0`): no list → no; else `strstr(list2, p)`.

Matching is by substring, so `polar` in a list also matches `polar_2`.

**`town.pnt` overrides the lists.** For each `PKP1` point the loader first opens
`Towns\<t>\town.pnt`. If the file opens, the lists come only from it (lines
`pickup <null name>` followed by `allow a::b::c`, with `#EL`-style tags that expand
into package lists hard-coded in the exe, e.g. `140s 3330 box dvd dvd2 kamera …`,
`heinz korv pingu polar polar_2 …`, `mcdonalds`, `marker`); points not listed get
**no lists, i.e. accept every package**. Only if the file is missing are the
lists in the `.ccf` used.

On **PT-BR** every `town.pnt` exists and is **empty**, so every pickup point accepts
every package. The `.ccf` files still carry PUE2's Swedish lists (`puma_A`, `philips`,
`polar`, `heinz`, …: packages that are not on the PT-BR disc): the empty `.pnt` files
look like the deliberate fix.

## Other kinds

- **Drop points** (`FUN_00431920`, list at `game+0x1b4`): with `DRP0` the two lists go
  to `+0x1c`/`+0x20` (same allow/deny checks, `FUN_00431b80`/`FUN_00431be0`). Each
  drop point gets an instance of `General\Arrow.ccf` (blueprint `game+0x5c`) at its
  position.
- **Spawn points** (list at `game+0x1a4`): start positions; e.g. Country has 11
  (`start0_1` at the race start, `null6_1`, `glasso*`).
- **Fuel points** (list at `game+0x1c4`).
- **AI points** (list at `game+0x1bc`).
- With the game flag at `game+0x12c0` set (a debug display, inferred), AI, pickup, drop and
  fuel points also get an instance of `General\pyramid.ccf` (blueprint `game+0x60`).
- **`ANIMSF`**: objects (and nulls) whose name starts with `ANIMSF` become animated
  props (the `FUN_0042b970` physics body of [../engine-timing.md](../engine/engine-timing.md)).
  In Formula Express each `PKP*` point instead spawns a **random package** as such a
  prop (`rand() % package count`): packages to collect on the course.

## AI navigation graph (built at load time)

AI, pickup, drop and fuel points all join one graph (`game+0x11c`, `FUN_0040dfb0`).
The files store **no edges**: after loading (`Town_LoadMarkers_Delivery`, `0x42fc30`),
every pair of points is linked (`AiGraph_Link`, `FUN_0040e060`, which appends an edge
with the distance) when:

- a `PhLine` from A to B, starting in A's room, with portals followed (`line+0x30 = 1`)
  and dynamic objects off (`+0x31 = 0`), hits nothing (`PhLine::GetBspCollision`,
  `0x4307e0`); **and** the same from B to A in B's room (`0x43078c`);
- the slope is gentle: `−0.5 < dy / distance < 0.5` (constants `0x43d6c4`, `0x43d52c`);
  otherwise "warning: angle too high from %s to: %s" (when the two names differ).

The line test hits only the visible side of a surface and continues through portals
([engine-scene.md](../engine/engine-scene.md#bsp)); `src/engine/line_test.cpp` ports
`PhLine::TraceBspNode` literally and `src/engine/ai_graph.cpp` builds the graph. The
graph is then finalized by `FUN_0040e1d0` (shortest paths, presumably).

Links per scene (PT-BR, `pux-engine-check`):

| Scene | Points | Links | Too steep |
|---|---|---|---|
| Country express / bomb | 194 / 71 | 1,181 / 372 | 0 / 0 |
| Downtown express / bomb / stunt | 198 / 115 / 61 | 890 / 628 / 252 | 0 |
| Chinatown express / bomb | 193 / 145 | 1,220 / 699 | 0 |
| Docks express / bomb | 311 / 311 | 1,948 / 1,948 | 0 |
| UpnDownTown express / bomb | 283 / 132 | 1,962 / 590 | 5 / 2 |

## What the PT-BR towns contain

| Scene | Pickup | Drop | Spawn | Fuel | AI | `ANIMSF` |
|---|---|---|---|---|---|---|
| Country express | 24 | 28 | 11 | 4 | 138 | 4 |
| Country bomb | – | 1 | 7 | 1 | 69 | 4 |
| Downtown express | 30 | 28 | 10 | 4 | 136 | 3 |
| Downtown bomb | – | – | 9 | – | 115 | 3 |
| Downtown stunt | 13 | – | 6 | – | 48 | 3 |
| Chinatown express | 16 | 26 | 9 | 4 | 147 | 4 |
| Chinatown bomb | 16 | 26 | 9 | 4 | 99 | 4 |
| Docks express / bomb | 24 | 39 | 9 | 5 | 243 | 4 |
| UpnDownTown express | 26 | 37 | 6 | 4 | 216 | 4 |
| UpnDownTown bomb | – | – | 6 | – | 132 | 4 |

All pickup points on the disc are `PKP1` and all drop points `DRP1`.

## Open

- Tag expansions in `town.pnt` (`#EL` …) in full, and the `pickup` line's second word.
- What `game+0x12c0` is (debug flag?) and where the pyramid markers show.
- `FUN_0040e1d0` (graph finalization) and how the AI drivers use the graph.

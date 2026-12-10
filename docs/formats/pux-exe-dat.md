# `pux-exe.dat` (the exe's data, in the game folder)

Our file, not the original's (ROADMAP 10.6). `pux-install` writes it into the game folder
in place of the disc's exe (PT-BR `Pickup.exe`, PUE1 `PickUp.exe`, PUE2 `Pickup2.exe`),
which the installed game no longer holds; `pux-game` reads the exe's strings, tables and
the starting values of its globals from it. Like the exe, it comes from the player's own
copy and is never in the repository ([distribution.md](../project/distribution.md)).

Code: `src/formats/exe_data.h` / `.cpp` (the release table, the window from an exe, the
file's writer and reader); each game tree's `exe::load` (`src/game/exe.cpp`,
`src/pue1/game/exe.cpp`, `src/pue2/game/exe.cpp`) calls it. Check:
`pux-exe-data-check` (`tests/exe_data_check.cpp`).

## The data window

What the game's code reads from the exe: a range of virtual addresses (the "window")
from the tail of `.text` (dinput.lib's data formats are linked there; read as data, never
run) through `.rdata` and `.data`, with `.data`'s zero-filled tail. Each section's bytes
in the file go to their place in the window; the rest is zero. This is the arena's
starting image: the game copies it into memory and translates the original's addresses
into it (`exe::ptr`; [game-port.md](../port/game-port.md#object-model)).

| Release | Id | Exe SHA-256 (first 16) | Window | Bytes | `.rdata`, `.data` | PE time stamp checked |
|---|---|---|---|---|---|---|
| PT-BR (Gugu Games, 2002) | 1 | `d62ca4f0d9f9c671` | 0x43b000-0x44e000 | 77,824 | 0x43d000, 0x441000 | no |
| PUE1, Swedish (2000) | 2 | `7a92d971ef7cddda` | 0x43a000-0x443000 | 36,864 | 0x43c000, 0x440000 | 0x38ec94f9 |
| PUE2, English/Swedish (2001) | 3 | `5d79f3a4cdf7360d` | 0x439000-0x443000 | 40,960 | 0x43c000, 0x440000 | 0x3bd68527 |

The window is taken from an exe only if it is a 32-bit PE with image base 0x400000,
`.rdata` and `.data` start where the table has them, and every section in the window
lies inside the file. PUE1 and PUE2 have the same sections, so their time stamps tell
them apart. PT-BR's is not checked: PT-BR's game code is the one `pux-game` runs for an
exe it does not know, which it then takes if the sections are in place (as before 10.6).
The full SHA-256s are in `src/formats/exe_data.cpp` and
[archives.md](../original/archives.md).

## Layout

Little-endian; 152 bytes of header, then the window.

| Offset | Size | Field |
|---|---|---|
| 0 | 8 | magic `PUXEXDAT` |
| 8 | 4 | format version, 1 |
| 12 | 4 | release id (table above) |
| 16 | 4 | the window's first address |
| 20 | 4 | the window's end address (exclusive) |
| 24 | 64 | the exe's SHA-256, lower-case hex |
| 88 | 64 | the window's SHA-256, lower-case hex |
| 152 | end - first | the window |

Sizes: PT-BR 77,976 bytes, PUE1 37,016, PUE2 41,112.

The reader refuses the file unless every field agrees with its release in the table: the
magic and version, a known release id, that release's window bounds and exe SHA-256, the
file's size, and the window's SHA-256. The game code of one release refuses another
release's file. A new layout gets a new version number; a build refuses versions it
does not know.

## Where the game finds it

`pux-game <game folder>` (`src/game_main/main.cpp`) reads `<folder>/pux-exe.dat`: its
release id picks the release's game code. Without one (a disc tree, or a folder installed
before 10.6, v0.3.0 and earlier) it reads the folder's exe instead (`Pickup.exe` in any
case, else `Pickup2.exe`), picks the release by the exe's SHA-256 and copies the window
from it, as before. The window's icon comes from `pux-icon.ico`, which `pux-install`
writes beside it, or else from the exe.

`pux-install` also takes a folder it made as the player's copy (no exe, a `pux-exe.dat`):
it checks the file and copies it as it is.

## Checked (2026-12-10)

| What | Result |
|---|---|
| `pux-exe-data-check` on the three disc trees | the window from the exe written and read back the same; refused when a window byte, the magic, version, release id, window start, either SHA-256 changes, when cut short or a byte too long, when another release's game code asks for it; PUE1's and PUE2's exes with another time stamp refused |
| the new reader against v0.3.0's three loaders (built from the tag, on each disc's exe) | the same window, byte for byte |
| `pux-install` from each disc's image and folder, against v0.3.0's `pux-install` | the same game folder minus the exe plus `pux-exe.dat`, every other file byte for byte; `pux-exe-data-check --dat` on each: the file as written from the exe, `pux-icon.ico`'s images the exe's pixel for pixel |

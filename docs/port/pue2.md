# PUE2's port: the English/Swedish release (ROADMAP 10.5)

The port plays a player's own disc. ROADMAP 10.5 adds **PUE2**, the English/Swedish release
(`Pickup2.exe` 2001-10-24), with its own program's behaviour, as 10.4 did for PUE1
([pue1.md](pue1.md)). How PUE2's program differs from PT-BR's and PUE1's:
[pue2-exe.md](../original/pue2-exe.md) (10.5.1). The original PUE2 on the XP VMs and its
reference recordings: [replay.md](../dev/replay.md) and
[game-install-and-first-run.md](../original/game-install-and-first-run.md) (10.5.3).

The plan is PUE1's (user, 2026-12-05 and 2026-12-08): its own tree, a copy of PT-BR's
code, to be deduplicated later; one game binary for every release, picked by the exe's
SHA-256; the substitution build inside the original as the check on XP. 10.5.1 chose the
copy: PUE2 pairs with PT-BR's code far more closely than with PUE1's (423 functions the
same, 145 shifted, 47 changed against PT-BR; 307, 54, 241 against PUE1), so `src/pue2` is a
copy of `src/game`. Its `Cc.dll` is PT-BR's code byte for byte, and 10.5.3 found it
bit-identical to ours, so PUE2 takes the engine as PT-BR's (no `src/cc/release.h` branch:
10.5.5 has nothing to do).

## The tree (10.5.4, 2026-12-09)

| | PT-BR | PUE2 |
|---|---|---|
| Game code | `src/game`, namespace `pux::game` | `src/pue2/game`, `pux::pue2::game` |
| Vehicle code | `src/vehicle`, `pux::vehicle` | `src/pue2/vehicle`, `pux::pue2::vehicle` |
| Native libraries | `pux_game`, `pux_vehicle` | `pux_game_pue2`, `pux_vehicle_pue2` |
| Pending callees | `src/game/pending/*.def` | `src/pue2/game/pending/*.def` |
| Substitutes (`pxgame.dll`) | `src/pxgame/subst/*.inc` and `pxgame.cpp`'s own | `src/pxgame/subst-pue2/*.inc` (none yet) |
| Exe data window (`exe::load`) | 0x43b000-0x44e000, `.rdata` 0x43d000, `.data` 0x441000 | 0x439000-0x443000, `.rdata` 0x43c000, `.data` 0x440000, and PUE2's PE time stamp 0x3bd68527 (PUE1's sections are at the same places) |
| Import slots | 0x43d000-0x43d46c | 0x43c000-0x43c464 |
| Headers check | `pux-game-headers-check` (`tests/`) | `pux-game-headers-check-pue2` (`tests/pue2/`) |
| `pux-game`'s runner | `src/game_main/run_ptbr.cpp` | `src/game_main/run_pue2.cpp` (`PUX_PUE2`) |

`src/pue2/game` and `src/pue2/vehicle` are copies of PT-BR's at `3efbcc6` (after 10.5.3) with
the namespaces renamed (341 sites, `pux::game` and `pux::vehicle`); `tests/pue2` holds PT-BR's
headers check the same way. Their includes are unchanged (`"game/..."`, `"vehicle/..."`): every
PUE2 target puts `src/pue2` before `src` on its include path, privately, so no PT-BR or PUE1
target sees a PUE2 header. Shared, not copied: `src/cc`, `src/render`, `src/formats`,
`src/engine`.

Changed in the copy beyond the names:

- **`exe.h`, `exe.cpp`**: PUE2's window (from the tail of `.text`, where dinput.lib's data
  formats are, 0x439fd0..; through `.data`'s zero-filled tail at 0x442d18) and its sections.
  PUE1's `PickUp.exe` has its `.rdata` and `.data` at the same addresses and the same file
  size, so the check also takes PUE2's PE time stamp.
- **The import slots** (`tools/re/pue1_imports.py --release pue2 --write`): the substitution
  build calls Windows, the C runtime and `Cc.dll` through the exe's own import slots, and the
  copy held PT-BR's (0x43d000..), which in PUE2's image are other data (PUE1's first
  substitutes crashed on them, [pue1.md](pue1.md)). Each was matched by DLL and name to
  PUE2's: 103 sites, every one of them a function PUE2 imports. The pass is safe to run again
  and does not collide with 10.5.6's address remap: no address of PT-BR's maps
  (`analysis/pue2-exe/map.json`, `data-map.json`) lies in PUE2's slot range, so the remap
  leaves the new slots alone.

**Everything else is PT-BR's code until ported.** Function names (`name_0x<address>`), data
addresses (`exe::str(0x442ce8)`, `startup::kGlobalGame`), game-object offsets and comments are
PT-BR's; the 0x43d4xx literals left are data (vtables, constants), not slots. 10.5.6 runs the
rewriting passes once on the copy (`tools/re/pue1_remap.py`, `pue1_game_offsets.py`, ... with
`--release pue2`, each recorded in `src/pue2/rewritten.txt`), then ports each function
against PUE2's assembly, its substitute going into `src/pxgame/subst-pue2/`. So **the
substitution table is the list of functions ported and checked for PUE2**.

## One game for three releases

`pux-game` (`src/game_main/main.cpp`) looks in the game folder for `Pickup.exe` (any case;
PUE1's is `PickUp.exe`), else for `Pickup2.exe`, hashes it and runs that release's runner:
`run.inc` compiled once per tree. With PUE2's exe (SHA-256 `5d79f3a4…`, as in `pux-install`'s
table) it loads the data window and stops with "PUE2, the English/Swedish release. Its game
code is not ported yet (ROADMAP 10.5.6)", in a message box unless `PUX_HIDDEN` is set. Its
local player for the scripts' `win` is the game object's +0x12c4 (PT-BR +0x12dc).

`pxgame.dll` for the EN/SV disc: `src/pxgame/build.sh <disc>` finds `Pickup2.exe`, reads its
stamp 0x3bd68527 and builds `src/pue2/game` with `/DPUX_PUE2 -Isrc/pue2` and the tables in
`src/pxgame/subst-pue2` (empty: `kTable` holds a null entry, `pxgame_install` substitutes
nothing). The link drops every function no table names, so the empty DLL is 15 KB, but each
`src/pue2/game/*.cpp` is compiled for the 32-bit MSVC target. PUE2's exe imports every
function PT-BR's code calls but `fscanf` and `CcLoadedScene::GetNextRoom`, which
`msvcrt.def`/`cc.def` already supply for PUE1.

## Checks (10.5.4)

| Where | What | Result |
|---|---|---|
| macOS (arm64) | every target; `pux-game-headers-check-pue2`; `pux-game` on the EN/SV disc tree | built; the check passes; PUE2 picked, its message, exit 1 |
| Linux in Docker, arm64 and amd64 (`tools/docker/linux.sh build`) | every target, `pux-game-headers-check-pue2` | built, the check passes on both |
| Windows in Docker (`tools/docker/windows.sh build`, Wine) | every target; `pux-game.exe` on the EN/SV disc | built; PUE2 picked, its message |
| `pxgame.dll` (`src/pxgame/build.sh` in the winbuild container) | the PT-BR, Swedish and EN/SV discs | all three link (349,184, 338,944 and 15,360 bytes) |
| VM1, PT-BR's disc in D: (`REPGAME=all ORIGONLY=1 refrep.bat race7`) | the original with all 555 substituted, the new `pxgame.dll` (the earlier one kept as `pxgame-pre1054.dll`) | exact: 16,848 steps, 206,106 forces, 16,848 controls, 5,632 `rand`, 3,550 AI stack values, 0 differ; 95 buffers |
| VM1, PUE1's disc (`REL=sv REPGAME=all refrep.bat race1`) | the original with all 540 substituted, the new `pxgame.dll` | exact: 24,548 steps, 296,655 forces, 35,268 controls, 57,776 `rand`, 42,208 AI stack values, 0 differ; 123 buffers |
| VM1, PUE2's disc (`REL=en REPGAME=all refrep.bat race1`) | the original with the empty `pxgame.dll` loaded (`PXGAME: 0 functions substituted`) | exact: 9,944 steps, 119,669 forces, 13,095 controls, 14,948 `rand`, 10,524 AI stack values, 0 differ; 95 buffers |

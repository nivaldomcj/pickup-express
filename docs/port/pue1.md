# PUE1's port: the Swedish release (ROADMAP 10.4)

The port plays a player's own disc. The PT-BR release (`Pickup.exe` 2002-10-15) is ported
in `src/game`; ROADMAP 10.4 adds **PUE1**, the Swedish release (`PickUp.exe` 2000-04-06),
with its own program's behaviour, not PT-BR's on Swedish data (user, 2026-12-05). How the
two programs differ: [pue1-exe.md](../original/pue1-exe.md). The original PUE1 on the XP
VMs and its reference recordings: [replay.md](../dev/replay.md) (10.4.3).

Decisions (user, 2026-12-07): its own tree, a copy of PT-BR's, to be deduplicated later
("You can copy and paste functions. Later we can refactor and use OOP or templates");
one game binary for both releases; no 32-bit standalone exe for PUE1 (the substitution
build inside the original is its check on XP); an engine exact to PUE1's own `Cc.dll`
(10.4.9).

## The tree (10.4.4, 2026-12-07)

| | PT-BR | PUE1 |
|---|---|---|
| Game code | `src/game`, namespace `pux::game` | `src/pue1/game`, `pux::pue1::game` |
| Vehicle code | `src/vehicle`, `pux::vehicle` | `src/pue1/vehicle`, `pux::pue1::vehicle` |
| Native libraries | `pux_game`, `pux_vehicle` | `pux_game_pue1`, `pux_vehicle_pue1` |
| Pending callees | `src/game/pending/*.def` | `src/pue1/game/pending/*.def` |
| Substitutes (`pxgame.dll`) | `src/pxgame/subst/*.inc` and `pxgame.cpp`'s own | `src/pxgame/subst-pue1/*.inc` (none yet) |
| Exe data window (`exe::load`) | 0x43b000-0x44e000, `.rdata` 0x43d000, `.data` 0x441000 | 0x43a000-0x443000, `.rdata` 0x43c000, `.data` 0x440000 |
| Headers check | `pux-game-headers-check` (`tests/`) | `pux-game-headers-check-pue1` (`tests/pue1/`) |

`src/pue1/game` and `src/pue1/vehicle` are copies of PT-BR's at `7b67880` with only the
namespaces renamed (and `exe.h`/`exe.cpp`'s window and sections). Their includes are
unchanged (`"game/..."`, `"vehicle/..."`): every PUE1 target puts `src/pue1` before `src`
on its include path, **privately**, so a PT-BR target never sees a PUE1 header. Shared, not
copied: `src/cc` (until 10.4.9), `src/render`, `src/formats`, `src/engine`.

**The copy is PT-BR's code until ported.** Function names (`name_0x<address>`), data
addresses (`exe::str(0x442ce8)`), offsets and comments are PT-BR's. 10.4.5 ports each
function against PUE1's assembly (`tools/dis.py <SV disc>/PickUp.exe <address>`, the pairs
in `analysis/pue1-exe/map.json`): it takes PUE1's address in its name, PUE1's data
addresses and offsets, and its substitute goes into `src/pxgame/subst-pue1/`. So **the
substitution table is the list of functions ported and checked for PUE1**; anything else
in the tree is unported PT-BR code.

## The builds

- **Substitution** (`src/pxgame/build.sh <SV disc>`, or `tools/docker/winbuild.sh <SV
  disc> pxgame` with `XPDIR=C:\PickupRecSv`): picked by the exe's PE time stamp (10.4.2),
  it compiles `src/pue1/game` with `/DPUX_PUE1 -Isrc/pue1`; `pxgame.cpp` then takes
  `pux::pue1::game`, none of PT-BR's own substitutes, and the tables in `subst-pue1`. The
  DLL still refuses another program's stamp. Calls into `Cc.dll` and `msvcrt.dll` go
  through the exe's import slots (`tools/re/exe_imports.py`); the three functions PT-BR's
  code calls that PUE1's exe does not import (`fscanf`, `strncmp`,
  `CcLoadedScene::GetNextRoom`) come straight from their DLLs (`src/pxgame/msvcrt.def`,
  `cc.def`; an import library's member is linked only for a name no thunk defines, so
  PT-BR's build is unchanged).
- **Native** (`pux-game`): `src/game_main/main.cpp` finds the folder's `Pickup.exe` in any
  case (PUE1's is `PickUp.exe`), hashes it (`src/formats/sha256.h`, shared with
  `pux-install`) and runs `pux_run_pue1` for PUE1's SHA-256, else `pux_run_ptbr`: one
  runner, `src/game_main/run.inc`, compiled twice (`run_ptbr.cpp`; `run_pue1.cpp` with
  `PUX_PUE1` and `src/pue1` first). Until 10.4.5 is done the PUE1 runner loads the exe's
  data (checking PUE1's sections) and stops: "PUE1, the Swedish release. Its game code is
  not ported yet (ROADMAP 10.4.5)."

## Checked (2026-12-07)

| Check | Result |
|---|---|
| macOS (arm64): every target | builds; both headers checks run |
| `pux-game` on the SV disc tree | PUE1's runner: `PickUp.exe` found, hashed, its data loaded, the stop message, exit 1 |
| `pux-game` on a missing folder, `--version` | PT-BR's runner, as before |
| Linux (Docker, arm64): build, PT-BR `express-end.txt` hidden | builds; the script to its end, exit 0 |
| Windows x64 (Docker, llvm-mingw) | builds (`pux-game.exe`, `pux-game-headers-check-pue1.exe`) |
| `pxgame.dll` for PT-BR and PUE1, our `Pickup.exe` for PT-BR (`winbuild.sh check`) | link |
| VM1: PT-BR `race7`, the original with all 555 substituted by the new `pxgame.dll` (`REPGAME=all`) | exact, as in 10.4.2: 16,848 steps, 206,106 forces, 16,848 controls, 5,632 `rand`, 0 differing |
| VM1: PUE1 `race2`, the original with PUE1's `pxgame.dll` (`REPGAME=all`, `REL=sv`) | "PXGAME: 0 functions substituted" (15 KB: nothing in its table yet); 8,727 steps, 107,045 forces, 9,093 controls, 13,409 `rand`, 0 differing |

The PT-BR `pxgame.dll` that VM1 had before is kept there as `C:\PickupRec\pxgame-pre1044.dll`.

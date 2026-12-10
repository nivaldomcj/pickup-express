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
bit-identical to ours, so PUE2 takes the engine as PT-BR's: 10.5.5 confirmed there is no
`src/cc/release.h` branch to add ([The engine](#the-engine-1055-2026-12-09)).

## The tree (10.5.4, 2026-12-09)

| | PT-BR | PUE2 |
|---|---|---|
| Game code | `src/game`, namespace `pux::game` | `src/pue2/game`, `pux::pue2::game` |
| Vehicle code | `src/vehicle`, `pux::vehicle` | `src/pue2/vehicle`, `pux::pue2::vehicle` |
| Native libraries | `pux_game`, `pux_vehicle` | `pux_game_pue2`, `pux_vehicle_pue2` |
| Pending callees | `src/game/pending/*.def` | `src/pue2/game/pending/*.def` |
| Substitutes (`pxgame.dll`) | `src/pxgame/subst/*.inc` and `pxgame.cpp`'s own | `src/pxgame/subst-pue2/*.inc` (550 since 10.5.6) |
| Exe data window (`exe::load`) | 0x43b000-0x44e000, `.rdata` 0x43d000, `.data` 0x441000 | 0x439000-0x443000, `.rdata` 0x43c000, `.data` 0x440000, and PUE2's PE time stamp 0x3bd68527 (PUE1's sections are at the same places) |
| Import slots | 0x43d000-0x43d46c | 0x43c000-0x43c464 |
| Headers check | `pux-game-headers-check` (`tests/`) | `pux-game-headers-check-pue2` (`tests/pue2/`) |
| Native checks | `pux-game-clock-check`, `pux-vehicle-replay-check`, `pux-vehicle-snapshot-check` | the same names with `-pue2` (`tests/pue2/`, 10.5.7) |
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
table) it runs PUE2's game (until 10.5.6 it stopped with "Its game code is not ported yet").
The scripts' `win` reads PUE2's game object: the local player +0x12c4 (PT-BR +0x12dc), the
state +0x288, the mode +0x294, the clock +0x1108, the laps +0x1170, and walks the players
with PUE2's 0x41be00.

`pxgame.dll` for the EN/SV disc: `src/pxgame/build.sh <disc>` finds `Pickup2.exe`, reads its
stamp 0x3bd68527 and builds `src/pue2/game` with `/DPUX_PUE2 -Isrc/pue2` and the tables in
`src/pxgame/subst-pue2` (empty: `kTable` holds a null entry, `pxgame_install` substitutes
nothing). The link drops every function no table names, so the empty DLL is 15 KB, but each
`src/pue2/game/*.cpp` is compiled for the 32-bit MSVC target. PUE2's exe imports every
function PT-BR's code calls but `fscanf` and `CcLoadedScene::GetNextRoom`, which
`msvcrt.def`/`cc.def` already supply for PUE1.

## The engine (10.5.5, 2026-12-09)

PUE1's engine needed its own branches inside `src/cc` (`release.h`: `pue1()`, `nf::`, `F1()`,
[pue1.md](pue1.md)), because its `Cc.dll` is PT-BR's source built by an older compiler. PUE2's
`Cc.dll` is PT-BR's file but for its PE header ([pue2-exe.md](../original/pue2-exe.md#ccdll)), so
10.5.5 looked for PUE2 branches the way 10.4.9 found PUE1's, found none, and checked the result.

**The sites, per release** (on the Mac; the tools as 10.4.9 ran them, with `--release pue2`):

| Tool | PT-BR against PUE2 | PT-BR against PUE1 (the control) |
|---|---|---|
| `tools/re/pue1_cc_nan.py` (every float compare whose status word is tested) | 1,041 pairs, 0 with compares that differ | 1,041 pairs, 105 differ |
| `tools/re/pue1_cc_x87.py --same --all` (the arithmetic as expressions; without `--same` the pairs graded "same" are skipped, and for PUE2 that is all of them) | 1,041 pairs, 1,041 the same arithmetic, 0 differ | (default) 394 pairs, 87 differ |

So `src/cc` gains no PUE2 branch and no `pue2()`: `PUX_PUE2` builds PT-BR's engine (our
`Cc.dll` from the EN/SV disc, `src/cc/build.sh`), and the native runner leaves `g_pue1` false.
`release.h` now refuses a build with both `PUX_PUE1` and `PUX_PUE2`. Our `Cc.dll` built from the
EN/SV disc differs from the one built from PT-BR's disc, and from 10.5.3's, only in the two
bytes of its link time stamp (`fc /b` on VM1).

**Checks** (VM1, our `Cc.dll` at this commit; the builds they replaced kept as
`Cc-pre1055.dll` and `ccdiff-pre1055.exe`):

| Check | Result |
|---|---|
| `ccdiff 2000` against PUE2's `Cc.dll` (`C:\PickupCcEn`, run in `C:\PickupRecEn`: Suburb's scene) | bit for bit in pc53, pc24 and pc64 |
| `ccdiff` (the full run, 20,000 calls per test and precision), the same | bit for bit, 51,156 lines |
| `ccdiff 2000` against PT-BR's `Cc.dll` with the same build (`C:\PickupCcEnPt`) | bit for bit; its output the same as against PUE2's, line for line |
| The original PUE2 on our `Cc.dll` (`C:\PickupEnOur`, `REL=en DIR=C:\PickupEnOur callers.bat race1 race2 formula1 express-upndown`) | all four exact: steps, forces, controls, `rand` values and callers, AI stack values, clock callers 0 differ (`race1` 9,944 steps; `race2` 11,088; `formula1` 18,715; `express-upndown`, the town only PUE2 has, 12,572), the counts those of the original's own `Cc.dll` (10.5.3) |
| PUE1: `ccdiff 2000` against PUE1's `Cc.dll` (`C:\PickupCcSv`, our `Cc.dll` from the Swedish disc) | bit for bit but for 6 `GtImage` tests after the original's crashes in the room tests (1,563 cases skipped), as 10.4.9 found; `ccdiff 2000 GtImage` alone bit for bit |
| PUE1: the original on our `Cc.dll` (`pxrec.bat replay C:\PickupRecSv\race1.pxr - - C:\PickupRecSvCc`) | exact: 24,548 steps, 296,655 forces, 57,776 `rand` values and callers, 42,208 AI stack values, 22,303 clock callers, 0 differ; the one control the known +0x130 padding, as before |
| PT-BR: `ccdiff 2000` against PT-BR's `Cc.dll` (`C:\PickupCcPt`, run in `C:\PickupRec`: Country) | bit for bit |
| PT-BR: `ccdiff`, the full run, the same | bit for bit, 51,156 lines |
| Native: `pux-cc-native-check` on the EN/SV disc (now taking every release's towns, [cc-replacement.md](cc-replacement.md)) | macOS and Linux arm64 (Docker) the same output, Windows x64 (Docker, Wine) the same PhLine results; `ok` |

The PUE1 build on VM1 before this one dated from 15:37 on 2026-12-08, before the last two
commit times of 10.4.9 (533552d 15:43, fefa4a8 15:54), and differs from this one in 235,258
bytes. Whether it held the code those commits recorded is not known (they may have been
committed after the build); these checks are the first on a build known to be the committed
PUE1 engine, and they give 10.4.9's results.

## The port, function by function (10.5.6, 2026-12-09)

The copy was rewritten once with PUE2's addresses (`tools/re/pue1_remap.py`,
`pue1_game_offsets.py`, `pue1_lang_ids.py`, each with `--release pue2`, recorded in
`src/pue2/rewritten.txt`; the import slots at 10.5.4), then each function read against PUE2's assembly in
batches by tier of the call graph, as 10.4.5 did for PUE1. Each batch's substitutes went into
`src/pxgame/subst-pue2/` (`tools/re/pue1_subst.py <area> analysis/pue2-exe/map.json --release
pue2 --write`; `--within` the batch's list) and the original PUE2 replayed every recording of
10.5.3 with `REPGAME=<batch>`, then `all`. `tools/re/pue1_ready.py --tiers --release pue2` ends
with 527 implemented, 46 pending (native-only stops), 564 reviewed and **0 to review**.

**550 functions substituted** (PT-BR 555, PUE1 540): every area's table complete but the
PT-BR-only code (town 52 of PT-BR's 56, menu 46 of 47: the sponsors and the championship
result for the web site), plus `core.inc`'s nine (the clock, the frame tick 0x419130 with a
naked entry that keeps the caller's EDI as PUE1's, the driver restart 0x42b4d0, ...).
`reviewed.txt` lists the functions the copy mentions that need no substitute.

**What PUE2 does otherwise** (found by the replays and by reading PUE2's code; each noted
at its function in `src/pue2`):

| Where | PUE2 against PT-BR |
|---|---|
| The game object (`tools/re/releases.py`) | no help screen (PT-BR +0x58..+0x65) and no Info-help image (+0x11a4); the state-2 images +0x11a8.. 0xc earlier; one debug flag fewer (no location display, as PUE1) |
| State 2's sub-states (`input.h` 0x41dc50, the render, the enter 0x419730) | PT-BR's minus one from 10 on (no help screen): the menus 0xa..0xe; a championship after its last race goes to sub-state 0xb (PT-BR 0xc). Before this was renumbered, `champ1` parted at step 1,459 and the native championship ended after one race |
| The menus | upper-cased texts (MenuText's constructor calls `toupper`, the substitution build msvcrt's, natively the C locale's); other item ids throughout (difficulty, options, the mode menus): the menu build rebuilt from PUE2's assembly; no sponsor item (PT-BR's id 0x2a) nor the sponsor slide's settle of +0x127c; the +0x54 slide formulas otherwise |
| The computer drivers' route | the nearest node with no fallback, then its next; a node skipped only on a clear line (no slope test) |
| The car's update (0x433d00) | no 5× return to centre in the steering (a 2002 change, as PUE1); no ×1.1 in the fuel term; the rest snap (the car held still when idle, all wheels down and slow) before the step instead of after it |
| The wheels (0x437b10) and the contact (0x437370) | the spring force applied as soon as it is positive; skid marks drawn on kill surfaces too; the wheels return "not killed" and the contact returns at once when false; a kill material in the contact only sets the flag |
| The gear table | 0x4427f4, its count 0x4427fc (PT-BR 0x443a20, 0x44179c; PUE2's 0x44179c is the string "Fonts\font150.fnt") |
| `english.lang` | lacks ids 0x7f (STRING_DECLINE_INTERNET, the Tele2 screen's second item), STRING_ASK_SEND, STRING_SEND_HISCORE, STRING_URL_GLOBALFUN and 90: "<Error>" on screen, as in the original |

**The recordings with all 550 substituted** (VM1; `thunder-downtown` on VM2, where it was
recorded; `english1` with `GAMELANG=english`): every one exact, the counts those of the
original's own replays (10.5.3).

| Recording | Steps | Forces | Controls | `rand` | AI stack values |
|---|---|---|---|---|---|
| `race1` | 9,944 | 119,669 | 13,095 | 14,948 | 10,524 |
| `race2` | 11,088 | 129,074 | 11,313 | 12,927 | 9,250 |
| `english1` | 10,400 | 124,256 | 10,854 | 13,304 | 9,250 |
| `express-suburb` | 13,720 | 165,708 | 14,688 | 18,872 | 13,346 |
| `express-downtown` | 16,675 | 200,551 | 17,730 | 18,443 | 13,306 |
| `express-chinatown` | 19,555 | 247,137 | 20,901 | 19,703 | 13,308 |
| `express-docks` | 21,899 | 250,732 | 23,730 | 18,328 | 13,288 |
| `express-upndown` | 12,572 | 146,913 | 13,281 | 18,303 | 13,294 |
| `thunder-suburb` | 20,274 | 248,626 | 22,104 | 18,230 | 13,346 |
| `thunder-downtown` | 9,398 | 114,911 | 9,423 | 18,768 | 13,310 |
| `thunder-chinatown` | 17,388 | 204,513 | 18,753 | 17,687 | 13,312 |
| `thunder-docks` | 9,108 | 105,635 | 10,002 (1: the +0x130 padding) | 19,103 | 13,288 |
| `thunder-upndown` | 11,589 | 133,686 | 11,994 (3: the +0x130 padding) | 16,441 | 13,306 |
| `formula1` | 18,715 | 232,422 | 20,658 | 19,404 | 12,494 |
| `music1` | 8,990 | 109,863 | 9,267 | 13,519 | 9,250 |
| `volume1` | 9,837 | 124,909 | 10,194 | 13,552 | 9,250 |
| `champ1` | 3,408 | 40,436 | 6,024 | 6,233 | 3,910 |

All 0 differing but the controls noted (the padding byte the original leaves, as in its own
replays).

**The LAN session net2 with all 550 substituted** (10.5.3's reference; each side on the VM
that has its recording: the host on VM2, the client on VM1; `REL=en DRIVER=gtSoftware
PXNETLOG=1 REPGAME=all refrep.bat net2-host` and `net2-client`; the sends compared with
`tools/pxlink.py sends`):

| | Host (VM2) | Client (VM1) |
|---|---|---|
| steps, forces | 18,427, 220,926: 0 differ | 18,900, 226,550: 0 differ |
| control blocks | 36,614: 0 differ | 37,084: 0 differ |
| `rand`, AI stack values | 20,691, 10,982: 0 differ | 21,071, 283: 0 differ |
| link reads, typed characters | 79,428 (7,064 messages), 11: all at their polls | 95,591 (18,111 messages), 12: all |
| CD music | 18,107 MCI and 4 mixer results, 0 differ from the real calls | 19,390 and 4, 0 differ |
| sends | all 187,138 in their frames, links, types and sizes; bytes differ only where PUE1's did with all substituted: messages 4, 5, 6, 0x11, 0x14, 0x12's flag +0x18 and +0x5c..+0x5f, 0x15's +0x14..+0x17, bytes the game never writes | all 14,124 in their frames; bytes differ only in message 5's string tails and 0x12's +0x5c..+0x5e |

(The original's own replays differ in fewer of those bytes, because what they hold is
whatever the stack had: a substituted function leaves other leftovers.)

**The sound and the CD music with all 550 substituted** (10.5.6's last check; VM1,
`PXDSLOG=1`, each recording replayed by the original alone, then with `REPGAME=all`):
`race2`, `express-suburb`, `formula1`, `music1`, `volume1` and `thunder-suburb`, their
DirectSound logs **identical line for line** (69,470 to 109,333 lines each), and every MCI
and mixer result the game asked for the same as the real calls (2,140 to 9,273 MCI and
194 to 704 mixer results per recording, 0 differing). PUE1's run of this check had 4 of
13 logs parting at one `GetStatus` poll, DirectSound playing in real time; none did here.

## The native game (10.5.7, 2026-12-09)

`pux-game` runs PUE2 since the port was complete: the "not ported yet" stop went.

- **The install.** `pux-install` knows `Pickup2.exe` (SHA-256 `5d79f3a4…`) and takes the
  image as the disc has it: `PUE2.cue` with one BIN per track (track 1 data, 2-6 audio), each
  BIN a segment of the disc in order. From it: the 951 files of the game (251.3 MB) and
  `Music/Track02.wav` .. `Track06.wav` (5:06, 4:59, 4:51, 5:12, 4:29), byte for byte
  `tools/cdtracks.py`'s; the icon from `Pickup2.exe`. Left out besides PT-BR's Windows-only
  files: the disc's Internet Explorer 5.5 and NT4 Service Pack 6 installers, the setup's
  `english.lst`/`swedish.lst` and `TELE2.EXE` (the dial-up program the quit screen offers).
- **The music by town** (`.tcfg` +0x17, [tcfg.md](../formats/tcfg.md)): the Delivery Express
  towns play tracks 3 (Suburb), 4 (Downtown, Up'n DownTown), 5 (Chinatown) and 6 (Docks);
  every Thunder Race town and Downtown's Formula Express ask for track 7, which PUE2's disc
  does not have: natively no `Track07.wav`, so no music in those races (what the original
  plays there on a real drive was not checked).
- **The language** as the original picks it: Swedish unless the game is started with
  `-language english` (the option goes after the game folder, or alone when the game finds
  its folder itself). `english.lang` lacks a few ids, shown as "<Error>" as in the original
  (the Tele2 screen's second item among them).
- **Settings and records** in `<settings folder>/pue2/Pickup.cfg`: PUE2's own file name and
  layout ([pickupexpress-cfg.md](../formats/pickupexpress-cfg.md)), apart from PT-BR's
  `PickupExpress.cfg` and PUE1's `Pickup.cfg` beside them. The records are in that file.
- **Quitting** ends, as in the original, on the Tele2 screen ("Nej tack, avsluta spelet" /
  its English "<Error>"): its second item quits; the first opens `TELE2.EXE` through the
  shell, which natively only logs the file's name (as the GlobalFun link), and the install
  leaves the program out.

**Checks on the EN/SV disc** (macOS, 2026-12-09):

| Check | Result |
|---|---|
| `pux-formats-check` | every `.gti` and `.ccf`: 6,652 objects, 460 rooms, 157,357 triangles; exit 0 |
| `pux-engine-check` | every town's AI graph and BSP walk (e.g. Docks 311 points, 1,948 links; Up'n DownTown 283 and 1,962); exit 0 |
| `pux-cc-native-check` | PUE2's 11 scenes; `ok` |
| `pux-game-clock-check-pue2` | 57 of 57 lines agree (57 task runs) |
| `pux-vehicle-replay-check-pue2` on `race2` (Suburb, `Toyota/YarisVerso`) | the forces bit-exact for 6.32 s (PUE1's `race2` 4.94 s, PT-BR's `race6` 27.7 s: the native float build's drift); the position off by 0.08 m after 20 s |
| `pux-vehicle-snapshot-check-pue2` on `snap1` | 5,862 of 6,000 updates bit for bit (PT-BR 5,790, PUE1 5,776); the rest in the car's fields +0x11b4..+0x1220, at most 3.06e-5 relative |
| `tools/native/en/{express,thunder,formula,champ}-end.txt`, hidden, `-language english` | all four to their end (champ: every race of the level, the GlobalFun question answered No), exit 0 |

**The 2002 Corolla mod** (optional; a player-supplied vehicle, `PickUp-Express-2_Mod_Win_EN_2002-
Toyota-Corolla.zip`): installed as its readme says (a folder `Vehicles/Toyota 2` with the
mod's `Corolla 2.*` and `Textures/`, and Toyota's `toyota.gti` copied as `Toyota 2.gti`),
the native game lists a tenth car, "Corolla 2", after the Avensis; the computer drivers
pick it too, and it drives in Suburb. Not compared with the original (its install on the
VM was not done).

## Every platform and the LAN (10.5.8, 2026-12-09)

From `PUE2.cue` (`extracted/...EN-SV_CD`), the code at 10.5.7's commits.

| Where | What | Result |
|---|---|---|
| macOS (arm64), hidden, `GTGL_VSYNC=0 GTGL_FPS=60`, `-language english` | the four `tools/native/en/*-end.txt`, on the disc tree and on `pux-install`'s folder | all to their end, exit 0 |
| macOS, `install.sh` from the `.cue` | the `.app` (951 files, tracks 2-6, 20 s with the build up to date); its own `PickUpExpress` with `en/thunder-end.txt` | exit 0 |
| Linux in Docker, arm64 and amd64 (`tools/docker/linux.sh`, `PUX_GAME_OPTIONS="-language english"`) | `en/express-end.txt` | exit 0 on both; the race in English |
| Windows in Docker (`tools/docker/windows.sh`, Wine) | the same | exit 0 |
| the packages (`build.sh --target=dmg\|appimage\|deb\|rpm`) | from `PUE2.cue` | all four built (138, 121, 105 and 104 MB) |
| the Windows 11 laptop, over SSH | `install.cmd` from `PUE2.cue` (111 s, 951 files, tracks 2-6); then `en/express-end.txt` and `en/thunder-end.txt` hidden (`tools/native/run-race.ps1 -Options "-language english"`) | both to their end (Thunder Race exit 0 in 251 s), 59-60 fps on the laptop's NVIDIA OpenGL 4.6; settings in `settings\pue2\Pickup.cfg` |
| the Windows 11 laptop, visible, the user playing (2026-12-10) | a race in English (`-language english`) from `install.cmd`'s folder | sound and music right |

**Native against native** (macOS, `tools/native/net-session.sh <installed folder> <out>
sv/net-host sv/net-client`: PUE2 starts in Swedish, and its lobby is PUE1's, so PUE1's
scripts fit). Lobby, chat, ready, an Expresstävling race (01:30) with horns, the client
leaving and dropped from the host's lobby, the same Miljöbonus on both screens (Silvio 100,
Diana 0, Player 300, Player 150). Through `pux-relay` on the Mac (`PUX_RELAY=127.0.0.1:19950
PUX_RELAY_CODE=...` on both): the host registered, the client's two flows, the same session.
In one of three relay runs the two computer drivers' bonuses (100 and 0) were swapped on the
client's screen; the humans' and the other two runs' agreed on both. Each game ranks the
bonus by the fuel each car burnt as it sees it, and a remote car's is likely not sent
(PUE1's original net1 showed its two humans swapped the same way between its screens,
[network-protocol.md](../game/network-protocol.md)), so this is taken for the original's
behaviour (*inferred*).

**net3: the native PUE2 game joining the original PUE2.** The original hosted on VM2
(`tools/xp/netrec.bat net3`: pxrec, `PXNETLOG=1`, gtSoftware, driven over VNC): Nätverksspel,
Starta spel, Expresstävling in Suburb, Speltid 01:30. The native game installed on the
laptop by `install.cmd` joined by address (`PUX_CONNECT=<vm2-ip>`, `sv/net-client-remote.txt`,
hidden): found, joined, chat, ready; the race with the host's horn; **the same Miljöbonus on
both screens** (Sarah 0, Player 300, Diana 100, Player 150; Slutresultat 380, 300, 150,
100); back to the lobby, the client leaving and dropped from the host's lobby; the host
quitting through its Tele2 screen. The original's replays (VM2, `refrep.bat net3` with
`REL=en DRIVER=gtSoftware PXNETLOG=1`):

| net3, the original's recording (host) | alone | with all 550 substituted |
|---|---|---|
| steps, forces | 18,385, 221,799: 0 differ | the same: 0 differ |
| control blocks | 36,614: 0 differ | the same |
| `rand`, AI stack values | 20,674, 10,918: 0 differ | the same |
| link reads, typed characters | 109,188 (6,900 messages), 13: all at their polls | all |
| CD music | 25,588 MCI and 4 mixer results, 0 differ | the same |
| sends (184,114) | every one in its frame; 218 differ only in messages 4, 5, 6, 0x11, 0x14 (string tails and stack leftovers) | every one in its frame, link, type and size; bytes differ only where net2's did with all substituted (4, 5, 6, 0x11, 0x14, 0x12's +0x18 and +0x5c..+0x5f, 0x15's +0x14..+0x17) |

**Regressions** (the shared code changed: the installer, the runner, the Docker scripts):

| Check | Result |
|---|---|
| PT-BR `race7` with `REPGAME=all` (VM1, PT-BR's `pxgame.dll` rebuilt at this commit, 349,184 bytes) | 555 substituted; 16,848 steps, 206,106 forces, 16,848 controls, 5,632 `rand`, 3,550 AI values: 0 differ |
| PUE1 `race1` with `REPGAME=all` (VM1, PUE1's rebuilt, 338,944 bytes) | 540 substituted; 24,548 steps, 296,655 forces, 35,268 controls, 57,776 `rand`, 42,208 AI values: 0 differ |
| PT-BR `net17host` (10.4.7's LAN recording) with `REPGAME=all` | 555 substituted; 36,600 steps, 461,690 forces, 8,332 `rand`, 4,208 AI values: 0 differ; one control block, the +0x130 padding, as alone; all 61,142 link reads; all 85,822 sends in their frames, bytes differing only in the unwritten ones (messages 4, 5, 6, 0x11, 0x14, 0x12's +0x18 and +0x5c..+0x5f, 0x15's +0x14..+0x17) |
| both discs' scripted runs, macOS, hidden: PT-BR's four `tools/native/*-end.txt` and PUE1's four `sv/*-end.txt` | all eight to their end, exit 0 |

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

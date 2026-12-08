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

## Porting (10.4.5, started 2026-12-07)

Two mechanical passes first, each a tool run once on the copy (both now refuse a second run,
their rewrites not being idempotent):

- **Addresses** (`tools/re/pue1_remap.py analysis/pue1-exe/map.json analysis/pue1-exe/data-map.json`):
  every literal 0x4xxxxx and every name suffix `_0x4xxxxx`, in code and comments, that
  10.4.1's maps pair becomes PUE1's: 3,717 function addresses (names, calls, the pending
  list's addresses), 1,093 image addresses (the data-map's unambiguous pairs). 351 distinct
  literals were left (17 PT-BR-only functions, 158 addresses inside functions, 176 data
  addresses no instruction pairs: strings and tables reached otherwise), listed in
  `analysis/pue1-exe/remap-left.txt` (local); `exe.h`/`exe.cpp` were left alone.
- **The game object's fields** (`tools/re/pue1_game_offsets.py`): its layout below, applied to
  the 691 `(g, offset)` sites of the port's convention (`g` is the game object), then the
  156 other lines in its range read one by one: named constants (`kGamePlayers`, `kTowns`,
  `gm::kBeep`, ...), chains reaching the game another way (a player's +0x14, an entity's
  game, `game()`), the constructor's and destructor's offset lists, and left alone where
  the offset is another object's (a car's +0x1190, +0x11c4, +0x123c are not the game's).
  The 20 uses of fields PUE1 lacks are all sponsor and help code PUE1 does not have; the two
  sponsor constants point past the object until 10.4.5 removes that code.

### The game object

PUE1's is 0x1688 bytes, PT-BR's 0x1698. Derived from 10.4.1's layouts (each moved offset's
most frequent counterpart) and checked against PUE1's own loaders: `0x426a00` loads the
menu images and textures by name, `0x4270e0` the general sounds, into exactly these fields.

| PT-BR | PUE1 | |
|---|---|---|
| below +0x11a4 | the same | |
| +0x11a4 | none | "Menu\Info-help.gti" (PUE1 has no help screen) |
| +0x11a8..+0x11b8 | -4 | DarkInfo, Info-miljo, Border, matare, quit |
| +0x11bc | none | "Menu\Info-gfun.gti" |
| +0x11c0..+0x1244 | -8 | the textures (bock .. Right_b), the lists (+0x1228 PUE1's players, ...) |
| +0x1248 | none | the sponsors list |
| +0x124c..+0x1278 | -0xc | vehicle types, package types, servers, slides |
| +0x127c | none | the sponsor panel's slide |
| +0x1280..+0x12c3 | -0x10 | the intro video, camera, flags |
| (none) | +0x12b4 | a field of PUE1's own (not identified yet) |
| +0x12c4..+0x12e0 | -0xc | language, town, records screen, the local player (+0x12d0), the followed car |
| +0x12e4 | none | the sponsor |
| +0x12e8..+0x1697 | -0x10 | device, camera, sound, fonts, the general sounds |

The five fields gone (20 bytes) and the one added (4) make the 0x10 bytes of difference.
A car's +0x123c (its room) is not the game's +0x123c: 10.4.1's layouts, pairing offsets
across all objects, called both "unmoved".

### Substitutes per area

`tools/re/pue1_subst.py <area> analysis/pue1-exe/map.json [--also 0x...] --write` writes
`src/pxgame/subst-pue1/<area>.inc` from PT-BR's: PUE1's addresses, and only functions graded
"same", "shifted" by game-object fields the layout moved, or listed with `--also` after
reading PUE1's assembly against PT-BR's. Each area is then checked with every PUE1 recording
replayed by the original with them substituted (`REPGAME=all`, `REL=sv`), against the
original's own replay under the same environment (`refrep.bat` passes the list in a file
since 10.4.5: the environment's length moved the heap and the leftovers the original reads,
which first showed as an extra skid sound; [replay.md](../dev/replay.md)).

| Area | In | Read against PUE1's assembly | Left out | Check |
|---|---|---|---|---|
| leaf (game object, town, markers, players, language, messages) | 74 of 85 | 18 "changed": 13 the compiler's only (registers, order, `strcpy` inlined); 5 ported: `0x41bda0` takes a NaN money (`je` for `jp`), `0x411b70` PUE1's 0x7c language keys at 0x440558, `0x411e10` no `\t` escape, `0x40fe60` and `0x40ff20` PUE1's NaN clamps | the settings lock `0x40ef50` (a settings field moved, +0x40 to +0x30) and PT-BR's ten settings getters PUE1 lacks: with the settings area | all 13 recordings (2026-12-07): steps, forces, `rand`, AI stack values, sound buffers and AI controls as the original's own replay (controls 0 differ, but formula1 1 and champ1 2, the same +0x130 leftovers in both) |
| tier 1, first batch (2026-12-07): ai 9, entity 23, input 17, menu 20, modes 1, network 8, package 11, present 8, sound 10, startup 15, town 18, vehicle 19, the clock reset | 160 | 122 the same; 8 the same operations; 24 the compiler's only; 30 compares ported (the vehicle's eight control setters, four sound setters, the spawn distance, a menu item's height, the path finder's relax and nearest, the delivery AI's nearest package), 0x409800 without PT-BR's SetVolume(-9999), 0x42eab0 reading the game's +0x54 | | all 13 recordings with the 234 (leaf, core, tier 1): steps, forces, `rand`, AI stack values, sound buffers and controls as the original's own replay |
| tier 1, second batch: the 43 newly the same, 15 the same operations, the shifted ones the layouts explain, small residues read (clock helpers into core) | 88 | the residues the compiler's (register choice, loop shapes, inlined strcpy, redundant null tests); compares ported in the joystick force, the package marker's delivered test (`after_or_at`), the AI's bump and horn | | all 13 with the 322 after two fixes (the PhOBB destructor's slot, 71 strings at PT-BR addresses): every count as the original's own replay |
| tier 1, third batch: what the second batch made ready | 49 | the sound voice update (two NaN compares), the car's position, box and sphere (z rounded first, found by `pue1_x87.py`), the renderer dialog (no gtDirect3D2; software 4), the town order (no UpnDown), the settings constructor (0x34 bytes) | the collisions taken out (their callees through vtables, above), and 0x41fea0 (the loading bar: it runs our frame tick and render, tier 10; a shell range for "tier 1" had also matched "tier 10"); 125 left | all 13 with the 371: steps, forces, `rand`, AI stack values, sound buffers and controls as the original's own replay, after the start-up crash and two divergences above were fixed |

### The game object's low fields, the settings and the import slots (10.4.5)

10.4.1's layouts pair offsets of every object at once, so the game object's low region
looked unmoved. `tools/re/variant_object.py` pairs one class's fields only: in each of its
methods (the PT-BR substitutes whose `this` is that type) it follows the register holding
`this` on both sides. For the game, with PUE1's constructor (0x411ec0) and key handler:

| PT-BR | PUE1 | |
|---|---|---|
| +0x00..+0x22 | the same | |
| +0x23, +0x24 | none | the championship page reset, championship on |
| +0x25..+0x27 | −2 | window active, device ready, skip the next `Present` |
| +0x28..+0x53 | the same | instance, window, options, full screen, screen size and scale |
| (none) | +0x54, +0x58, +0x5c | PUE1's screen mode, which PT-BR keeps in the settings' +0x24: +0x54 the index (0 to 2; 1 at start, 0x411f7b), +0x58/+0x5c its width and height from 0x43c888, set with it by the menu (0x42073f) and passed to the mode change (0x40533d); below 1 also means the small HUD layout (0x42eab0, 0x4058c0) |
| +0x54, +0x58 | +0xc | header y, the credits' scroll |
| +0x5c..+0x65 | none | the help screen's scroll, line count, up/down held |
| (none) | +0x74 | the input type: the menu toggles it between mouse and joystick (strings 0x75/0x76, `STRING_INPUT_MOUSE`/`_JOYSTICK`); with it set the race steers and accelerates with the mouse. PT-BR keeps that choice in the settings' +0x30 (0x40f390) |
| +0x74..+0xcc | +4 | settings, mouse steering, modifier keys (Ctrl +0x89), the active menu, the menus Main .. Quit |
| +0xd0 | none | the Global Fun menu |
| +0xd4..+0x11a3 | the same | |
| +0x12f4..+0x12f9 | +0x12e4, +0x12e5, none, +0x12e6..+0x12e8 | debug displays: boxes, players, (location: PUE1 has none), sounds, bodies, FPS graph; +0x12fc the FPS history → +0x12ec |

Applied by `tools/re/pue1_game_offsets.py --low` (141 `(g, offset)` sites; not the helpers
whose second argument is a string id: `lang`, `text`, `blink_text`, `item_named`), the named
constants by hand. PUE1's debug keys (its jump tables at 0x41f294, 0x41f3f0, 0x41f4c4): Ctrl
with § (VK 0xdc, DIK_GRAVE) the console, F, B, P, S, I; no Ctrl+D, no Ctrl+L.

**The settings object** is 0x34 bytes: PT-BR's first 0x24 bytes, none of +0x24..+0x33
(a word, the two volumes, two flags: the ten getters and setters PUE1 lacks), the path,
game, records and locks 0x10 lower (`src/pue1/game/settings.h`).

**Import slots.** The substitution build calls Windows, the C runtime and Cc.dll through
the exe's import slots; the copy held PT-BR's (0x43d000..), other data in PUE1's image. The
first batch with DirectInput's open functions jumped to 0x0003d5d4 and crashed at start-up
(found by halving the list on `race2`'s start-up: five runs). `tools/re/pue1_imports.py`
maps each slot by DLL and name to PUE1's (62 sites); PUE1 does not import LoadLibraryA,
GetProcAddress, FreeLibrary and ShellExecuteExA (code it lacks). The game's camera also got
PT-BR's GameCamera vtable; PUE1's is 0x43c8ac. One slot 10.4.1's data map had already turned
into a wrong PUE1 address: PhOBB's destructor became 0x43c280 (`CcCamera::RenderLine` in
PUE1; its own code calls 0x43c1b0), and the second batch crashed mid-race when the first
delivered package was freed (found in five runs: by area, then entity's six new
functions). Every slot the copy uses has since been checked by name against the first
copy's PT-BR slot; the other data literals the map moved were checked to hold the same
values (floats, vtables, strings) at both addresses.

**Data the map left at PT-BR addresses.** 10.4.1's data map pairs an address only where
aligned instructions use it; the others kept PT-BR's address, which in PUE1's image holds
other bytes. Batch 2 replayed with one control block different from step 29 of every race:
the vehicle type's third texture search path, "General\Textures" (PT-BR 0x4436ac), read a
palette table in PUE1, and Cc.dll's copy of that path moved the heap the original's
uninitialised reads see (found in seven runs on `race2`'s first 500 steps, by halves of
batch 2's 86 additions). `tools/re/pue1_strings.py` finds, for every literal in `src/pue1`
that starts a string in PT-BR's data and not in PUE1's, the same string in PUE1's data
(71 rewritten). What it could not place: strings PUE1 lacks (help, sponsors, the
Portuguese unlock messages, the settings path, Global Fun, UpnDown, the town's
`.pnt` debug texts; their code goes in its area), and five other data items, found by
bytes or by PUE1's own code:

| Data | PT-BR | PUE1 |
|---|---|---|
| gear ratios (vehicle update) | 0x443a20 | 0x442560 |
| screen modes, width and height pairs | 0x43d8a8 / 0x43d8ac | 0x43c888 / 0x43c88c |
| MenuText vtable | 0x43d9fc | 0x43c9d4 |
| end of the difficulty table (3 x 0x2c) | 0x4426f4 | 0x4415fc |
| help scroll speed (state 2, case 10) | 0x443b18 | none: PUE1's switch (0x41b7c0) has cases 1-9 |

The data map made a second kind of mistake, which the first pass cannot see: some strings
were paired by position, and where PT-BR has one PUE1 lacks (UpnDown in the town names)
the rest of the run moved by one, onto other valid strings. The third batch crashed at
start-up on it (the town constructor's "Towns\%s\%s-%s.tcfg" had become "rb"; found by
area in five runs). `pue1_strings.py --check ae670fc` compares each string's text at the
PT-BR address in the copy as committed (still PT-BR's addresses) and at today's: fixed so
the town constructor (its paths and image names; PUE1 also adds "Posters" before the
town's textures, PT-BR after) and the difficulty names (0x41a760); PUE1's own data it
also shows, ported from PUE1's code: the general sounds' list (0x4270e0) and the default
records' characters and cars (0x40f550: Biker, Kitty, Benny, Penny, Cecil, Dakha; Avensis,
Yaris, Helux, Prius, YarisVerso, Hiace). PT-BR's championship unlock lists (0x41a760) and
Portuguese cheat words (0x413fa0) are marked in the code for those functions' review.

**The settings' +0x24.** PT-BR keeps the screen mode in the settings' +0x24 (0x40f330,
0x40f340); PUE1 keeps it in the game (+0x54..+0x5c above), so the copy's HUD, mini-map and
car comparisons read the game's +0x54 (13 sites), the menu's mode item sets +0x54 with
+0x58/+0x5c, and `mode_w`/`mode_h` read +0x58/+0x5c. PUE1's settings file has no mode,
volumes or the two bytes after them: its header is 0x84 bytes (PT-BR 0x94; 0x40e570,
0x40e9e0), the rest the same.

**String ids.** The .lang keys are {id, name} pairs in each exe (PT-BR 0x83 at 0x441558,
PUE1 0x7c at 0x440558); from 0x28 on the ids differ (PUE1 has no `STRING_HELP`,
`STRING_SPONSORS`, nor the high-score upload, the Global Fun link and "press Enter for
info"), 91 of PT-BR's 131. `tools/re/pue1_lang_ids.py` pairs them by name; `--write` (run
once) rewrote the literal ids passed to the language helpers (56), the menus' builders
and `item_is` took 21 more by their third argument, the expressions and tables 12 by
hand. The ids PUE1 lacks stay where code PUE1 lacks uses them (the help and sponsor items,
0x82, 0x7f, 0x80, 0x81), for their areas.

### The order: by the call graph

The copy is whole (10.4.4), so a substitute calls our copies of its callees, reviewed or
not; only pending functions, `orig<>` calls and virtual calls reach the original. A
function goes in once every function it calls directly, transitively, that the copy
implements is reviewed. `tools/re/pue1_ready.py` sorts the 436 left into tiers by PUE1's
own call graph (11 tiers, no cycles; the frame tick is in tier 10), and
`tools/re/pue1_review.py` compares each pair as a multiset of instructions (registers and
image addresses masked; an offset counts as the same when the layouts move it so), leaving
only what differs to read. `pue1_subst.py --within` limits an area to the functions ready. One gap in that order: where PUE1's code calls through a vtable, our copy sometimes calls
our function directly (the vehicle library: the collisions call our on-collide 0x437b40 and
contact response 0x437670, which calls the wheels 0x437e20; the original reaches the
original's). The third batch had the collisions in and every recording drifted from step
~103 (a car-against-car impulse 1 ulp off; found in four runs, with pxrec's first differing
force); the collisions themselves are PT-BR's but for one NaN compare. Such edges are listed
in `src/pxgame/subst-pue1/calls.txt`, which `pue1_ready.py` adds to the call graph: the
collisions moved to tier 8, behind the three.

**State 2's sub-states.** PUE1 has no help screen, PT-BR's sub-state 10 of the screens
between races, so from 10 on PUE1's numbers are PT-BR's less one: its leave function
(0x41a760, jump table 0x41a8f8) drops the menu for 10-12 and the image +0x11b4 too for 13,
and its frame (0x41b610) has cases 1-9. Every place the copy sets or tests these numbers
(the menus' actions, the enter and draw functions) is to be read with that in mind.
PUE1's championship unlocks are its own: Easy unlocks the next championship and the two
game modes; Medium the next, Chinatown (express, bomb) and the modes; Hard Chinatown and
Docks and the modes (0x41a7e9..).

**PUE1's compare idioms.** Its older compiler (Visual C++ 6.0 build 8447) tests C0 or C3
alone where PT-BR's (9044) tests the parity flag too, so a NaN takes the other branch:
`test ah, 1; je` (below or NaN) for PT-BR's `test ah, 5; jp` (below), `test ah, 0x40; jne`
(equal or NaN) for `test ah, 0x44; jnp` (equal). Ported per site (`fpu::eq_or_unordered`,
`!(a >= b)`); the same holds for the engine (10.4.9).

**Rounding the compiler chose.** The two compilers also keep different intermediate
values in the FPU's 80-bit registers: where PT-BR adds a dot product straight to a
coordinate, PUE1 sometimes stores the sum to a float slot first, and the other way round.
A multiset of instructions does not show that, and a reorder that changes nothing looks
the same as one that rounds. `tools/re/pue1_x87.py` runs both functions of a pair over a
symbolic FPU stack and stack-slot memory (in address order, jumps ignored) and compares
what each stores, passes to calls, compares and returns, as expressions with the
roundings marked (F() to float); swapped operands of + and * count as the same, constants
and import slots compare by content. Run over the 202 changed pairs reviewed so far or
ready, it found:

| Function | PT-BR | PUE1 |
|---|---|---|
| 0x432a50, 0x432b60, 0x432e90: the car's position, box and sphere | z = F(R^T c . row 3 + pos.z) | z = F(F(R^T c . row 3) + pos.z) |
| 0x430f30, 0x4309c0: a skid segment's projector centre | x = F(F(dx/2) + a.x), y = F(dy80/2 + a.y), z = F(F(dz)/2 + a.z) | x = F(dx80/2 + a.x), y = F(F(F(dy)/2) + a.y), z = F(F(F(dz)/2) + a.z) |

The rest it flagged are layout moves, stack slot names, or the same value read through
another pointer (each read). The compares' jumps are not in its scope: `pue1_review.py`
shows those.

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

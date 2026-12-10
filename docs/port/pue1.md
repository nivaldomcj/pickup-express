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
copied: `src/cc` (PUE1's engine is branches inside it: "The engine" below), `src/render`,
`src/formats`, `src/engine`.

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
| (none) | +0x12b4 | the Delivery Express tutorial switch (menu action 0x28 toggles it; state 2's town load starts the tutorial with it and clears it), which PT-BR keeps in its settings' +0x31 |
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
| 0x40cae0: the Delivery AI's turn toward its node | dist = F(sqrt((dy^2 + dx^2) + dz^2)), the cosine and the side from dz | dz stored as a float first, dx^2 and dz F(dz) each stored: dist = F(sqrt((dy^2 + F(dx^2)) + F(dz F(dz)))), the cosine and the side from F(dz) |
| 0x437e20: the wheels (read in full against the assembly) | B.y from the unrounded A.y; Q.x = (m0 Bx + m6 Bz) + m3 By; C = (F(Dx t) + Rx, Dy t + Ry, Dz t + Rz); the slide's b and nx dn unrounded; the axes' projections with n.x d unrounded | B.y from F(A.y); Q.x = (m6 Bz + m3 By) + m0 Bx; C = (Dx t + Rx, F(Dy t) + Ry, F(Dz t) + Rz); b and nx dn stored; n.x d and n.y d stored, n.z d not; the forces' products G first |
| 0x433f20: the vehicle update | the speed kept unrounded for the gearbox | the stored speed |
| 0x437670: the contact response (found by net1, below) | the box's way out: y = F(-((F(off.y) + pos.y) - centre.y)); the contact point's y offset unrounded: F((contact.y - centre.y) + off.y) | y = F(-F(F(F(off.y) + pos.y) - centre.y)); F(F(contact.y - centre.y) + off.y) |

The rest it flagged are layout moves, stack slot names, or the same value read through
another pointer (each read). The contact response's two were missed at first: both vectors
are built in stack locals and passed by address, and the tool compared only stores outside
the stack. It now shows a call's `&local` argument (and a `this` that is one, but a
destructor's) by the three dwords stored there, and compares without the slots' offsets and
the calls' numbering, which differ between the builds for no reason. Run again over the 390
substituted pairs, it flags 30: the ones above, real logic changes already ported (the AI,
the HUD and the vehicle frame), and a returned struct read in place by PUE1 where PT-BR
copies it to a local first (the same value). Such a rounding is invisible under
gtDirect3D, which sets the x87 to 24-bit precision (every result is already a float), and
shows under gtSoftware, which leaves it higher (*inferred* from these results, not read
from its control word). The compares' jumps are not in its scope:
`tools/re/pue1_compares.py` lists each pair's floating-point compares in order, with the
outcomes (greater, less, equal, unordered) for which the branch after `fnstsw` jumps, and
marks those that differ. On the 30 tier-1 functions left after the fourth batch it found 70
to port, all of them the idiom above, in the AI's helpers (the target speed, the steering,
a leg's speed), the four kinds' think methods, the skid mark, the town overlay, the vehicle
frame, the joystick and the camera's pick.

**Decompiles.** The 10.4.1 decompile (`rea decompile_all`) misses the functions reached
only through a vtable (122 of PUE1's, the AI's think methods among them).
`tools/re/ghidra/DecompileVtables.java`, run headless on each exe with every vtable of its
`inventory.json` as a seed, decompiles all of them into `analysis/<exe>/vtables/` (549
PUE1, 564 PT-BR; git-ignored). `tools/re/pue1_decomp_diff.py <map.json> <PUE1 address>`
diffs a pair's pseudocode with Ghidra's variable names and the addresses masked
(`--shape`: every number too); it is a reading aid, noisy on long functions.

**Logic PUE1 lacks** (found reading those decompiles):

| Function | PT-BR | PUE1 |
|---|---|---|
| The AI's sense (ThunderRace 0x40af80, Demo 0x40be50, Formula 0x40d4b0) | the car's lowered y + 0.5 | no 0.5 |
| ThunderRace, Demo: the node nearest the sense point | asked again when -1 | asked once |
| ThunderRace (three places), Demo: skip to the next node when in sight | and its slope within +-0.5 | in sight only |
| 0x430eb0: a skid mark's end | nothing when the last point is the start | always the last segment |
| 0x42ebd0, 0x42fca0: the Delivery and Thunder graphs' links | both lines clear and the slope within +-0.5, else "angle too high" to the debug output | both lines clear |
| 0x413fa0: WM_ACTIVATE | active for WA_ACTIVE or WA_CLICKACTIVE | any non-zero `wparam` |
| 0x413fa0: the typed words | PT-BR's Portuguese ones | PUE1's own (`norrkoping` ... `atlantis`, docs/original/cheats.md), re-derived |
| 0x416cc0: the screens' frame | sub-state 1: the sponsor panel | none; the intro video's time ("%02d:%02d", font +0x1640) over its corner box; Menu\DarkInfo (+0x11a4) bottom right on the root menu |
| 0x4134f0: the shutdown | the CD volume read back from the mixer and saved, the effects volume saved, the help lines and sponsors freed | none of those |
| 0x424850: the menus | PT-BR's tree | its own action numbers (options 0x26-0x28, in-race 0x26/0x27, Continue 0x29), one main item 0x28, no sponsors' value item, Quit's items 6 (1) and 0x78 (2), no Globalfun menu; 14 menus +0x9c..+0xd0 |
| 0x42c5d0: a town's load | General\direction.ccf twice; the BSP tree to the debug output | direction.ccf, then General\green_pil.ccf (+0x6c); no listing |
| 0x417960: the screens between races | sub-state 10 the help text; 14 and 15 leave room for a sponsor column (x - 180, width - 360/375) | no help: 10-12 the menu, 13 PUE1's backdrop (0x4273c0, a dark-blue fill and the image +0x11b4) under text 0x77 and the menu, the full width |
| 0x419c40: state 2's enter | the loading texts 0x3b/0x3c, 0x4c, 0x3d; sub-state 7 logs "running yes" and the modes and resets +0x12c0..+0x12cc first; 10 the help, 14 and 15 Globalfun's | the texts 0x39/0x3a, 0x4a, 0x3b; 7 without the log or the reset; 10-12 open the menus +0xc4/+0xc8/+0xcc, 13 the quit menu and Menu\quit.gti (+0x11b4); the tutorial from the game's +0x12b4 |
| 0x41a920: state 1's frame | the menu's slide: x - (x + 85) dt 5 above -80, x - (x - 5) dt 5 below 0; sponsors' slide; value items' arrows | above -80: x + 2 (x - 78) dt; below -1: x - 5 dt x; no sponsors, no value items |
| 0x420010: the menu actions | PT-BR's numbers; 7 gives up a championship (+0x1613, the record screen); 44-46 Globalfun and the web result; 39 the sponsors; the input and tutorial in the settings (+0x30, +0x31) | the quit screen at 0xd; 7 deletes the players and goes to the main menu; credits 0x25, sound 0x26, music 0x27, tutorial 0x28 (the game's +0x12b4), next level 0x29; the input in the game's +0x74 (as the joystick axes in 0x41f590 and the force feedback in 0x4146a0) |
| 0x437e20: the wheels | the spring force after the materials, only without a kill surface; skid marks only without one | the spring force at once (before the materials), whatever the surface; skid marks on a kill surface too |
| 0x433f20: the vehicle update | step and collide, then snap back at rest; the steering 5 times faster back to the centre; fuel use x 1.1 | at rest (no input, every wheel down, slow) the step, gravity and collision skipped; no 5x; no 1.1 |

**The tick's stray log value (batch 4).** With the clock tick (0x41c790) substituted, two
Delivery recordings' computer cars braked differently from step ~7,800 on (2,448 and 2,312
controls, fewer `rand` calls) and three recordings differed in the first car's +0x130
leftover. A bisection on `express-chinatown` (2.5 min a run) found the tick; its code is
PUE1's instruction for instruction. The cause is the line "DeltaTime = 0, DeltaCounter =
%I64d": the original pushes no value, so the log formats the 8 bytes above its two
arguments, the tick's saved EDI and ESI (its caller's registers); ours passed 0. The line is
`strdup`ed into the console's ring, so its length is a heap block's size, and the cars'
blocks moved (0x300b8 apart) with their leftovers. The substitute's entry is now a naked
thunk keeping EDI and ESI (`src/pxgame/subst-pue1/core.inc`), which the tick formats
(`clock::stray_edi`, natively 0): the same run then replays exactly, car blocks where the
original's replay has them. A control run with a list of the same length and the tick not
substituted was exact too, so the list's size was not the cause.

Copy errors found on the way (the layout moved by hand in 10.4.4): the keys PUE1 clears
on activation and in the game's init are at +0x88..+0x94 (the copy had PT-BR's
+0x84..+0x90), and the shutdown freed +0x98, PUE1's active menu pointer, as one of the
menus (PUE1's are +0x9c..+0xd0); the menu builder counted sponsors through the
placeholder +0x10000 (past the game object: the fifth batch's first run crashed at start-up).

**Batches 5 to 7 (2026-12-08).** Batch 5 (476 substituted) replayed all 13 recordings as
the original's own replay. Batch 6 added the last tiers (the frame tick, state 1's frame,
state 2's enter, the menu actions, the render, the vehicle update, the wheels, the
contact response) and the sound layer (its setters keep a value when the new one is a
NaN: PUE1's equal-or-unordered idiom; PT-BR counts a NaN as a change), 525 in all. Two
failures, both found and fixed:

- *The tick's stray log value again.* With the frame tick (0x419630) ours, it called our
  clock tick directly and the thunk that kept the caller's EDI and ESI no longer ran:
  express-chinatown and express-docks came back with batch 4's very numbers (2,448 and
  2,312 controls). At that call PUE1 has ESI = the game and EDI = the tick's caller's
  (the main loop's, or the loading callback's `this`, game + 4): our tick now passes those
  (`frame::caller_edi`, set by the substitute's entry and by 0x41fea0).
- *champ1 stalled on Nytt mästerskap.* The copy's championship level item (menu action 12)
  still wrote PT-BR's +0x23 (its championship page reset) and +0x24 ("championship on"),
  fields PUE1 does not have: in PUE1's object +0x23 is the window-active flag, so choosing a
  level made the game "inactive" and its frame tick only slept. PUE1's item shows every race
  of the level (no pages of four, no Left/Right paging); action 9 does nothing on Enter.
  The second switch of 0x420010 was then read case by case against PUE1 (the rest agrees).

Batch 7 adds the input events (0x41e040: PUE1's state 2 sub-states, PT-BR's minus one from
10 on; a championship after its last race ends on "hard", else asks for the next level,
sub-state 0xc), the network (the links, 0x41d9e0), the CD audio and the two PUE1-only
functions (0x40f400, the settings' lock, which the map had paired with nothing; 0x4273c0,
the quit screen's backdrop), 540 in all. With it every PUE1 function our copy implements is
substituted; `src/pxgame/subst-pue1/reviewed.txt` lists the rest (the CRT, import thunks,
WinMain, two jump tables the inventory took for code). The PT-BR-only code left in the
copy went: the sponsors, the championship result for the web site, the settings'
accessors of PT-BR's +0x24..+0x31 (PUE1 keeps the screen mode, the joystick flag +0x74 and
the tutorial flag +0x12b4 in the game object).

**The LAN session (net1, 2026-12-08).** net1 was recorded under gtSoftware, and a recording
replays only with the renderer it was made with (`refrep.bat` takes `DRIVER=gtSoftware`).
Each side replayed with all 540 substituted on its own VM. The host first diverged at step
150 by an ulp in one car's position y, every force before it identical. Bisected (the
network areas out, then the vehicle's 36, then the physics' 7, then the update alone,
which runs our collision code inline) to the contact response 0x437670: where the body
follows the box, PUE1 stores off.y + pos.y to a float before subtracting the box centre,
and it stores the contact point's y offset too (the table above); our copy kept PT-BR's
unrounded forms. Fixed, the host's first difference moved to step 2,025 (the contact
point, an angular one), then went. The client then had 25 control blocks differing, in its
last stretch: the main menu's demo race, where DemoAI (0x40be50) drives. Its turn toward the
node has DeliveryAI's roundings (dz, dz F(dz) and dx^2 stored), which our copy had for
DeliveryAI only; FormulaAI (0x40d4b0) has them too. A scan of every substituted function
for `fst [slot]` followed by `fmul [slot]` (x F(x)) finds those three and the sound's
voice update, which had it already. None of this shows under gtDirect3D (24-bit precision),
so the 13 single-player recordings could not find it. With the fixes, champ1, formula1,
express-chinatown and thunder-docks (gtDirect3D) replay again as the original's own replay.

| net1, all 540 substituted, gtSoftware | Host (VM2) | Client (VM1) |
|---|---|---|
| steps, forces | 19,159, 235,363: 0 differ | 21,349, 262,045: 0 differ |
| control blocks | 36,592: 0 differ | 38,780: 0 differ |
| `rand` values, AI stack values | 21,226, 10,958: 0 differ | 22,585, 1,305: 0 differ |
| link reads replayed | 112,178 (6,138 messages) | 112,518 (17,186 messages) |
| sends in the same frames, link, type and size | 174,024: all | 12,268: all |
| sends differing (`tools/pxlink.py sends`) | in unwritten bytes only: messages 4, 5, 6, 0x11, 0x14 (as the original's own replay), 0x12's flag bits 3-7 and +0x5c..+0x5f (82,210 car states, every written byte identical), 0x15's +0x14 | in unwritten bytes only: message 5's string tails, 0x12's +0x5c..+0x5e (5,478 car states) |

The unwritten bytes are the stack leftovers [network-protocol.md](../game/network-protocol.md)
lists: our functions' frames hold other leftovers than PUE1's, so they differ wherever the
original leaves a field unwritten (the original's own client replay matched in all 12,268
because its frames are its own). `refrep.bat` also needed `if defined REPGAME`: a list of
481 addresses expanded twice on one line passed cmd's 8,191 characters, and the batch
stopped before starting the game.

## The engine (10.4.9, 2026-12-07 to 2026-12-08)

PUE1's `Cc.dll` is PT-BR's source built by an older Visual C++ 6.0 compiler (build 8447
against 9044; [pue1-exe.md](../original/pue1-exe.md)). Its results differ from PT-BR's in
last bits and in NaN compares, enough for a race to go its own way within seconds (the
original PUE1 on PT-BR's engine left `race1` after 757 steps). The user chose a
PUE1-exact engine (2026-12-07). It is not a copied tree: `src/cc` keeps PT-BR's code and
gains PUE1's beside it where the two builds compute differently.

**Which release.** `src/cc/release.h`: `pue1()` is a constant in our `Cc.dll`
(`src/cc/build.sh` defines `PUX_PUE1` from the disc's exe) and a switch in the native engine
(`g_pue1`, set by the PUE1 runner before the engine runs). A function PUE1 computes
differently keeps PT-BR's code and gets an `if (pue1())` branch copied from it and changed
after PUE1's assembly, its PUE1 address noted.

**What 8447 does otherwise**, as found pair by pair:

| Difference | Example | In our code |
|---|---|---|
| NaN compares: after `fcom` 8447 tests C0/C3 without the parity jump 9044 adds (`test ah, 0x41; je` against `test ah, 0x41; jp`) | an unordered compare reads as "below and equal": `<`, `<=`, `==` true | `nf::lt(a, b)` and the rest: PT-BR's operator, PUE1's NaN outcome |
| Sums grouped in another order | a row times a vector summed x, z, y instead of z, y, x (the "zyx pattern") | the PUE1 branch spells its order |
| Other intermediates stored to 32 bits, or kept on the x87 stack | `CcObject::AddToBspList` rounds a sum before its translation; the light's shadow test keeps x's step | `F1()` (rounds in PUE1 only), or the branch |
| Constant folding | the sprite's `rhw * 0` stored as a constant 0 (a NaN `rhw` gives 0, not NaN) | the branch |
| Operands in another order | `(k / len) * v` against `v * (k / len)` | nothing (the same value), unless a compare's operands swap |

`nf::` changes the outcome of the unordered case only. Listing both builds' compare sites in
order (`tools/re/pue1_cc_nan.py`), every site that differs keeps `<`, `==` and `>` and
flips the unordered outcome (FLIP), except where 8447 swapped the operands or the branch
(OTHER, 29 sites: read both listings). Of the 1,041 pairs, 105 have compares that differ (551
FLIP sites). Every one of the 105 was then looked up in `src/cc` (2026-12-08): 101 had
their `nf::` or PUE1 branch (some through a shared inline helper: `oow()`, `depth_on()`,
`portal_inside()`); ccdiff had missed the other three, because its random inputs rarely put a
NaN there: `CcMaterial::operator==` (in PUE1 a NaN field equals anything),
`GtFont::GetStringWidth` (a NaN width is taken as the widest) and
`CcRoom::InitializeForRendering` (a light's NaN cone still gets its falloff factor).

**Tools** (all read PT-BR's and PUE1's `Cc.dll`, their REA decompiles in `analysis/cc-dll`
and `analysis/pue1-cc-dll`, and `analysis/pue1-cc-dll/map.json` from
`tools/re/variant_dll.py`):

- `tools/re/pue1_cc_x87.py`: the floating-point effects of each pair (stores, compares,
  calls with float arguments) as expressions, printing those only one build has.
- `tools/re/pue1_cc_nan.py`: the compare sites of each pair and the outcomes their
  branches take, FLIP or OTHER where they differ.
- `ccdiff.exe` ([cc-replacement.md](cc-replacement.md)) built for PUE1 (`winbuild.sh <SV
  disc> ccdiff`, run in `C:\PickupRecSv`: its scene tests load Suburb) is the check: every
  export against PUE1's own `Cc.dll` in the three x87 precisions, special inputs (NaNs,
  infinities) included unless `-n`.

**A crash in the original.** PUE1's `CcBspPoly::Split` counts each piece's vertices with
one grouping of the plane distance and fills them with another, so on some inputs a sign
differs between the two passes and the fill writes past a piece's vertex array, over the
next allocation; then deleting the other piece calls through a vftable the overrun wrote
over (`0x10020605`, also `0x10020585`, `0x1001f1a1`). Our copy does the same writes. The
game's own scenes never trigger it (inferred: no PUE1 recording crashed), but ccdiff's
random polygons do: under the 24-bit precision about 1,500 of its cases. ccdiff runs each
case of the original under a vectored exception handler that jumps back out, skips the
case and counts it ("N cases skipped: the original crashed in them"). The overrun can also
write past the arena's used end, where it reached a later case's allocations in the
original's run only. So `arena_reset()` now clears a 64 KB margin past the used end too.
A crash can still leave the original's own state damaged (inferred: its heap, which our
harness cannot reset): in a full run, after the room and world tests where the original
crashes, a few `GtImage` tests (`CreateMipmapLevels`, `Resize`, `ConvertTo`, under the 24-
and 64-bit precisions) find one word in the original's result that differs from ours
(`000c0000` against `00000000`). Run without those room tests, all these GtImage tests are
bit-identical. They are the only differences in a full run.

**Results (2026-12-08).** The native float instance follows the same branches (one source).
ccdiff for PUE1, every test run on its own or in groups: the maths, rigid bodies, simulations, constraints, BSPs, collisions
(PhSphere, PhOBB, PhLine, PhMesh, PhWorld, the collided-polygon lists), the camera, clips,
shapes, lens effects, lights, projectors, sprites, render lists, vertex painting and the
node relations bit-identical in the three precisions. PT-BR's control (our PT-BR `Cc.dll`
against PT-BR's, the full run) is still bit for bit. The
original PUE1 on our `Cc.dll` (VM1, a copy of the game in `C:\PickupRecSvCc`, `pxrec.bat
replay C:\PickupRecSv\race1.pxr - - C:\PickupRecSvCc`) replays `race1` exactly: 24,548
steps, 296,655 forces, 57,776 `rand` values and their callers, 42,208 AI stack values, 0
differing. It has one control, the known +0x130 padding, as with its own `Cc.dll`. Native
`pux-vehicle-snapshot-check-pue1` on `snap1`: 5,776 of 6,000 updates bit for bit (PT-BR's
check on its own `snap1`: 5,790). The rest are in the car's update itself (fields
+0x11ac..+0x1220), not the engine. `pux-vehicle-replay-check-pue1` on `race2`
(`Toyota/YarisVerso`): the forces bit-exact for 4.94 s, as before the engine work: the
vehicle port's float drift (PT-BR's, on `race6`: 27.7 s).

**The sound, with all 540 substituted** (10.4.5's last check, 2026-12-08). Each recording
replayed by the original with `PXDSLOG=1`, alone and with `REPGAME=all`: 9 of the 13 logs
identical line for line (`express-suburb`, `formula1`, `music1`, `race2`, `volume1` and the
four Thunder Race towns). The other 4 (`champ1`, `express-chinatown`, `-docks`,
`-downtown`) part at one poll, where a one-shot buffer's `GetStatus` reads playing (`11`) in
one run and stopped (`0`) in the other. Two replays of `express-downtown` by the original
alone part there in the same way (poll 6,772 to 6,777), so this is DirectSound playing in
real time, not our code. `PXFRAMES` is not logged when `PXGAME` is set
([replay.md](../dev/replay.md)), so the frame check applies to the original's own replays
only.

## Every platform and the LAN (10.4.7, 2026-12-08)

The checks with 10.4.9's engine, from the Swedish `.cue`/`.bin` (`extracted/...SV_CD`) and
the PT-BR one beside it (the PT-BR regression: shared layers changed).

| Where | What | Result |
|---|---|---|
| macOS (arm64), hidden, `GTGL_VSYNC=0 GTGL_FPS=60` | the four `tools/native/sv/*-end.txt` and PT-BR's four `tools/native/*-end.txt` | all eight to their end, exit 0 |
| Linux in Docker, arm64 and amd64 (`tools/docker/linux.sh`) | `sv/express-end.txt` and PT-BR's `express-end.txt` | exit 0 on both architectures |
| Windows in Docker (`tools/docker/windows.sh`, Wine) | the same two | exit 0 |
| the packages (`build.sh --target=appimage\|deb\|rpm\|dmg`) | from the Swedish `.cue` | all four built |
| the Windows 11 laptop, over SSH | `install.cmd` from the Swedish `.cue`: 827 files, 227.1 MB, tracks 2-7; then `sv/express-end.txt` hidden (`tools/native/run-race.ps1`) | the whole race in 194 s, 60 fps on the laptop's NVIDIA OpenGL 4.6; the Miljöbonus screen as on macOS |
| the original PT-BR, `race7` with `REPGAME=all` (VM1) | the regression of the substitution build | 16,848 steps, 206,106 forces, 5,632 `rand`, 3,550 AI values: 0 differ |

**Native against native** (macOS, `tools/native/net-session.sh <SV disc> <out> sv/net-host
sv/net-client`, both `GTGL_VSYNC=0 GTGL_FPS=60`). The Swedish lobby has PT-BR's layout, so
the scripts are PT-BR's keys (the ready item is "Färdig för spel"). The race, the same
Miljöbonus on both screens, and the client leaving (Tillbaka, Ja) and dropped from the
host's lobby. The same through `pux-relay` on the Mac (`PUX_RELAY=127.0.0.1:19950
PUX_RELAY_CODE=...` on both): the host registered, the client's two flows (the server
list's, then the game's), the same race and bonus.

**net2: the native PUE1 game joining the original PUE1.** The original hosted on VM1
(`refrec.bat` with `REL=sv`, `PXNETLOG=1`, live input over VNC, no script), and the native
game installed on the Windows 11 laptop joined by address (`PUX_CONNECT=<vm1-ip>`,
`sv/net-client-remote.txt`). The laptop is on the VMs' NAT network, so VM1's firewall
exception for PUE1 (its local subnet only) lets it in. Found, joined, chat, ready, a
Expresstävling race (01:30) with the host's horn, the same Miljöbonus on both screens
(Preac 0, Dakha 100, Player 300, Player 150), back to the lobby, the client leaving. The
native client sent 5,677 datagrams and received 9,681, none dropped. The original's
replays:

| net2, the original's recording (host, VM1) | alone | with all 540 substituted |
|---|---|---|
| steps, forces | 20,023, 244,753: 0 differ | the same: 0 differ |
| control blocks | 37,517: 2 differ, both the +0x130 padding of a new car | the same 2 |
| `rand`, AI stack values | 36,788, 20,394: 0 differ | the same: 0 differ |
| link reads, typed characters | 528,993 (5,561 messages), 13: all | all |
| sends (262,016) | 260 differ: string tails and leftovers the game never writes | every send in its frame, link, type and size (`tools/pxlink.py sends`); bytes differ only where net1's did: messages 4, 5, 6, 0x11, 0x14, 0x12's flag byte +0x18 and +0x5c..+0x5f, 0x15's +0x14 |

**net17host: the PT-BR regression.** The same with PT-BR: the original PT-BR hosting on
VM1, the native PT-BR game (installed on the laptop from the same source) joining by
address (`tools/native/net-client-remote.txt`). The race, the same Bonus on both screens
(Sarah 100, Benny 0, Player 300, Nivald 150), the client leaving. The original's replay:
36,600 steps, 461,690 forces, 8,332 `rand` and 4,208 AI values with 0 differing, one
control block (the +0x130 padding), all 61,142 link reads, all 85,822 sends in their frames,
290 differing only in unwritten bytes (string tails; 8 car states' +0x18 at spawn), as
net13's.

**The user's race (2026-12-08).** On the Windows 11 laptop, the game `install.cmd` made
from the Swedish `.cue`, played by the user: a race with the sound effects and the CD music
right.

**Left out: the original PUE1 joining a native host.** The original finds a host by
broadcast only, so the host must be on its network, the laptop. The laptop's firewall has a
rule for that (the user's OK, 2026-12-08; [vm-ground-truth.md](../dev/vm-ground-truth.md)),
but VMware's NAT service holds the laptop's UDP 19900 for net13's forward to VM1, so the
native game cannot bind the port and does not host (`bind ... :19900 = -1`). Left out (the user,
2026-12-08): the PUE1 network code hosted exactly in net1, substituted inside the original,
so what goes untested is only the native 64-bit build hosting for the original, which
PT-BR's checks did not cover either (net10's host was our 32-bit exe on a VM).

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
- **Native** (`pux-game`; since 10.6 the release comes from the folder's `pux-exe.dat`
  first, [pux-exe-dat.md](../formats/pux-exe-dat.md)): `src/game_main/main.cpp` finds the folder's `Pickup.exe` in any
  case (PUE1's is `PickUp.exe`), hashes it (`src/formats/sha256.h`, shared with
  `pux-install`) and runs `pux_run_pue1` for PUE1's SHA-256, else `pux_run_ptbr`: one
  runner, `src/game_main/run.inc`, compiled twice (`run_ptbr.cpp`; `run_pue1.cpp` with
  `PUX_PUE1` and `src/pue1` first). Until 10.4.5's last batch the PUE1 runner loaded the
  exe's data (checking PUE1's sections) and stopped ("Its game code is not ported yet");
  since 2026-12-08 it plays (10.4.6). PUE1 keeps its settings in the absolute
  `C:\Pickup.cfg` (0x4417e4); `src/pue1/game/crt.cpp` maps a path with a drive letter to
  the user folder, so the file is the user folder's `Pickup.cfg`, apart from PT-BR's
  `PickupExpress.cfg`.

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

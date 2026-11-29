# `Pickup.exe` inventory, for porting

Every function of the PT-BR `Pickup.exe` (sha256 `d62ca4f0…ae6ae61`, built 2002-10-15),
grouped into areas, with the classes, the few global variables, the startup path and a
suggested porting order. Static analysis only (Ghidra 12.2 through REA, plus our own
disassembly pass), 2026-11-29; nothing here was observed running unless a linked doc says
so. A purpose that ends in `?` is a guess from the calls, strings and fields a function
touches; everything else is read from the code, at the level of one line.

Machine-readable inventory: `analysis/pickup-exe/inventory.json` (git-ignored: derived from
the game). One record per function: `address`, `size` (bytes), `area`, `ghidra_name`
(null when Ghidra has no function there), `purpose`, `callers` (distinct functions calling
it directly; for import thunks, the functions calling the thunk), `class`, `source`
(`ghidra` or `vtable-only`), `found_by` (for the non-Ghidra ones) and `vtable_slots`. It
also lists the 47 vtables and the data that sits inside `.text`.

## How the inventory was built

1. **Ghidra's functions:** 499 in `.text` (`analysis/pickup-exe/decompile-journal.jsonl`,
   the same 765 procedures as the live session, 266 of them imports).
2. **What Ghidra missed.** The binary has no RTTI (no `.?AV` names), so Ghidra did not
   follow the vtables: 121 more functions, found by
   - the vtable slots: runs of pointers into `.text` in `.rdata`, cut where code stores or
     references an address in the run (`mov [reg+off], 0x43dxxx`) — 109 functions;
   - function pointers pushed or stored by code (the three network receive threads
     `0x401f30` / `0x403090` / `0x404320`, the thread helper `0x4030b0`, the joystick
     enumeration callback `0x410db0`, the renderer dialog proc `0x42c870`, the CRT's
     `_except_handler3` thunk and `_matherr` stub) — 8;
   - the CRT entry's SEH filter and handler, through its scope table at `0x43ddc4` — 2;
   - one tail-jump target (`0x431b00`) and one call-only thunk (`0x43cd30`).
   Their extents come from following their branches (jump tables included) within the gap
   between Ghidra's functions; they agree with the sizes of the earlier AI and vehicle
   dumps (`analysis/pickup-exe/ai/`, `vehicle/`) to within a `ret n`.
3. **Disassembly:** `objdump` (LLVM) restarted at every function start and after every
   switch table, so the code after MSVC's inline jump tables decodes correctly
   (`analysis/pickup-exe/inventory/objdump3.txt`; a linear pass misdecodes, for example,
   the state-1 entry `0x419c30` behind the tick's table).
4. **Coverage:** the 620 functions hold 233,129 of the 245,088 bytes of code
   (`0x401000`–`0x43cd60`); the rest is 3,021 bytes of switch tables (36 jump tables and
   16 byte index tables, listed in `inventory.json`), the DirectInput data formats and
   padding. **Not code:** `0x43b5b0`–`0x43c8f0` is `c_dfDIKeyboard` (256 entries),
   `c_dfDIMouse` and `c_dfDIJoystick`, static data linked in from `dinput.lib`, with their
   `DIDATAFORMAT` headers at `0x43dd84`, `0x43dd9c`, `0x43ddb4`. Neither is a vtable,
   although both look like one.

The scripts that did this are one-off and not in the repo (Python, standard library);
the intermediate facts are in `analysis/pickup-exe/inventory/` (`build3.json`,
`dump.txt` one line per function, `small.txt` the short functions' assembly).

## Two corrections to earlier notes

- **`0x401000`–`0x405280` is the network code**, not "small UI/animation classes" as
  [engine-timing.md](engine-timing.md#other-timer-uses) has it: four link classes (UDP and
  IPX, host and client) over Winsock, with receive threads, critical sections and
  acknowledged packets; the QPC calls there time packets for resends and timeouts.
- **State 3's per-mode functions:** `0x405ac0`, `0x407550`, `0x406910`, `0x4052f0` run when
  the game *leaves* state 3 (already corrected in engine-timing.md); the modes' *enter*
  functions are `0x4059a0`, `0x407440`, `0x406830`, `0x405280`, called from the state-3
  entry `0x41aa20`. Mode 4 is the **attract demo**: the main-menu frame `0x41adc0`, after a
  while idle, picks a random town, creates a `DemoAI` driver (`0x40bde0`) and requests
  mode 4 and state 2.

## Areas

Each area's functions, their count and total size (all 620 functions, by where their code
is and what it does; the boundaries between neighbouring areas are a judgement call for
a few helpers):

| Area | Functions | Bytes | Not in Ghidra |
|---|---:|---:|---:|
| startup & window | 4 | 1,376 | 1 |
| main game object & state machine | 44 | 20,891 | 1 |
| entities, tasks & physics bodies | 31 | 4,577 | 16 |
| game modes | 17 | 12,903 | 0 |
| players & spawning | 21 | 5,141 | 1 |
| packages & delivery | 18 | 4,471 | 4 |
| AI drivers & path finding | 43 | 16,016 | 11 |
| vehicle (ported) | 37 | 29,943 | 14 |
| camera | 12 | 3,868 | 0 |
| town, scene & markers | 56 | 14,101 | 4 |
| frame rendering, HUD & frontend screens | 17 | 33,387 | 0 |
| menus | 35 | 31,190 | 3 |
| input | 34 | 10,486 | 12 |
| sound (DirectSound) | 55 | 8,445 | 9 |
| CD audio & mixer (MCI) | 3 | 845 | 0 |
| AVI video | 5 | 968 | 0 |
| settings, records, unlocks & cheats | 39 | 6,594 | 0 |
| language file & strings | 5 | 990 | 0 |
| content lists (towns, vehicles, sponsors, packages, portraits) | 16 | 3,839 | 1 |
| game messages | 10 | 1,686 | 0 |
| multiplayer / network | 60 | 18,150 | 21 |
| skid marks (visual) | 7 | 2,170 | 0 |
| CRT helpers & import thunks | 51 | 1,092 | 23 |
| **total** | **620** | **233,129** | **121** |

"Not in Ghidra" counts the functions found only through vtables, pointers or jumps
(`source: vtable-only`). The vehicle is the class already ported
([vehicle.md](vehicle.md)); its 37 functions are listed for completeness.

### Layout of `.text`

MSVC links object files in order, so the areas are mostly contiguous:

| Range | Area |
|---|---|
| `0x401000`–`0x405280` | multiplayer / network (four link classes) |
| `0x405280`–`0x408590` | game modes: enter, leave, per frame, render, for modes 4, 1, 3, 2 in that order |
| `0x408590`–`0x40a610` | sound (DirectSound devices, buffers, WAV loader) |
| `0x40a610`–`0x40e3e0` | AI drivers (base + four kinds), AI graph and path finder |
| `0x40e3e0`–`0x40f7e0` | portraits; `PickupExpress.cfg` (records, locks) |
| `0x40f7e0`–`0x40fec0` | game messages |
| `0x40fec0`–`0x4111c0` | input devices (window keyboard, DirectInput keyboard, mouse, joystick) |
| `0x4111c0`–`0x411840` | physics-body base |
| `0x411840`–`0x411c40` | language file |
| `0x411c40`–`0x414960` | the game object: constructor, init, shutdown, window messages and cheats, log, pump |
| `0x414960`–`0x419980` | render frame, frontend screens |
| `0x419980`–`0x41cbc0` | the state machine and its states; game-object list helpers |
| `0x41cbc0`–`0x41e030` | AI creation, clock and scheduler, car creation and spawn |
| `0x41e030`–`0x420340` | network input; input events, driving controls |
| `0x420340`–`0x4204b0` | loading progress callback |
| `0x4204b0`–`0x4247c0` | menu action handler (17 KB) |
| `0x4247c0`–`0x425330` | small helpers; content scans; CD audio |
| `0x425330`–`0x42a750` | menus (build, graphics, frontend drawing, `Menu` / `MenuItem` classes) |
| `0x42a750`–`0x42bd20` | packages (types, pickup/drop choice, package body); animated props |
| `0x42bd20`–`0x42c870` | players; sponsors |
| `0x42c870`–`0x42cd90` | renderer dialog, window procedure, `WinMain` |
| `0x42cd90`–`0x42fc30` | task base; town (load, unload, lists); in-race overlay |
| `0x42fc30`–`0x431ce0` | marker loaders and marker classes |
| `0x431ce0`–`0x432660` | skid marks; entity base |
| `0x432660`–`0x432d10` | vehicle types (`.vcfg`) |
| `0x432d10`–`0x43a2b0` | the vehicle (ported) |
| `0x43a2b0`–`0x43b110` | chase camera |
| `0x43b110`–`0x43b5b0` | wheel node; AVI video |
| `0x43b5b0`–`0x43c8f0` | **data**: DirectInput data formats |
| `0x43c8f0`–`0x43cd60` | import thunks, 64-bit helpers, `_chkstk`, CRT entry |

## Functions by area

For areas with more than 40 functions the table keeps the significant ones (150 bytes or
more, six callers or more, or a large virtual method) and gives the rest as ranges;
`inventory.json` has all of them. "vtable-only" marks a function Ghidra does not have.

### Startup & window

| Address | Size | Purpose |
|---|---:|---|
| `0x4148f0` | 100 | message pump: PeekMessage/Translate/Dispatch, false on WM_QUIT |
| `0x42c870` | 99 | renderer selection dialog proc (PostQuitMessage(choice)) (not in Ghidra) |
| `0x42c8f0` | 78 | window procedure: forwards to the game's message handler 0x414090, DefWindowProcA |
| `0x42c940` | 1099 | WinMain: renderer dialog unless -driver, FX_GLIDE_NO_SPLASH, srand(time), window class PickupExpressClass, new Game(0x1698), init, main loop (pump 0x4148f0, tick 0x419980, render 0x414960), shutdown |

### Main game object & state machine

| Address | Size | Purpose |
|---|---:|---|
| `0x411c40` | 2049 | Game constructor (0x1698): command-line options (windowed, cdrun, disablemusic, stdkeyboard, ...) |
| `0x412490` | 4067 | Game init (4 KB): renderer plugin LoadLibrary/GtOpenDevice, fonts, language, PickupExpress.cfg and locks, sound device, input devices, content scans, menus, camera, help text |
| `0x4134a0` | 3044 | Game shutdown (3 KB): free everything, mixer/CD volume restore, save config |
| `0x4147e0` | 260 | debug log (vsprintf with time stamp "%02d:%02d:%02d:%02d"; 14 callers) |
| `0x419980` | 654 | per-frame tick: input, scheduler, input events, state machine (leave/enter/frame per state and mode) |
| `0x419c30` | 843 | state 1 (main menus) enter: menus, "Polling Servers" |
| `0x419f80` | 2608 | state 2 (screens between races) enter: by sub-state +0x29c: loading (town load, info image), results, ... |
| `0x41aa20` | 240 | state 3 (race) enter: reset players, zoom 35, then the mode's enter (0x4059a0, 0x407440, 0x406830, 0x405280) |
| `0x41ab80` | 533 | state 2 leave: by sub-state (5 results: add points; 8 championship won: unlock items by difficulty; 0xe free image) |
| `0x41adc0` | 3663 | state 1 per frame (3.6 KB): menus, server polling, attract demo after idle (DemoAI, mode 4) |
| `0x41bc10` | 619 | state 2 per frame: wait/timers, CD track, go to state 3 |
| `0x41c5d0` | 453 | Formula Express: race position of a car (laps, checkpoints)? |
| `0x41c830` | 23 | game: next car after a given one (list iteration, 14 callers) |
| `0x41c880` | 23 | game: next player (list iteration) |
| `0x41c8a0` | 22 | game: next character (portrait list +0x1244) |
| `0x41c8c0` | 23 | game: next vehicle type (list +0x124c) |
| `0x420340` | 360 | Game +4 slot 0: loading progress callback (percent and text on +0x12d8), pumps messages, ticks and renders a frame (vtable-only) |

Also 27 small functions (accessors, destructors, helpers; see `inventory.json`): `0x412450`, `0x41a9f0`, `0x41ab20`-`0x41ab7f` (3), `0x41c460`-`0x41c5ca` (5), `0x41c7a0`, `0x41c850`, `0x41c8e0`-`0x41cbb6` (14), `0x4247e0`.

### Entities, tasks & physics bodies

| Address | Size | Purpose |
|---|---:|---|
| `0x4111c0` | 318 | PhysicsBody constructor: Task base, PhOBB, period 1000 ticks, body list |
| `0x411300` | 1 | shared virtual: no-op (vtable-only) |
| `0x411310` | 39 | PhysicsBody slot 6: get position (CcPosition at +0xc0) (vtable-only) |
| `0x411340` | 26 | PhysicsBody slot 8: get rotation (+0x88, 11 dwords) (vtable-only) |
| `0x411360` | 159 | PhysicsBody slot 9: get the OBB (vtable-only) |
| `0x411400` | 33 | PhysicsBody slot 11: get velocity (+0xd4) (vtable-only) |
| `0x411430` | 7 | PhysicsBody slot 12: get mass (+0xe0) (vtable-only) |
| `0x411440` | 87 | PhysicsBody scalar deleting destructor |
| `0x4114a0` | 81 | PhysicsBody destructor body (unlink, ~PhOBB, Task dtor) |
| `0x411500` | 87 | PhysicsBody slot 5: place at a spawn position? (vtable-only) |
| `0x411560` | 215 | PhysicsBody slot 10: bounding sphere (PhSphere) (vtable-only) |
| `0x411640` | 84 | PhysicsBody slot 18: move by a vector (SetPosAndTracePortals) (vtable-only) |
| `0x4116a0` | 3 | shared virtual: no-op (ret 8) (vtable-only) |
| `0x4116b0` | 3 | shared virtual: no-op (ret 4) (vtable-only) |
| `0x4116c0` | 378 | PhysicsBody slot 16: world contact response (CcConstraint loop) (vtable-only) |
| `0x41cdd0` | 224 | game clock reset (QPF/QPC), engine-timing.md |
| `0x41ceb0` | 1472 | scheduler tick: 10 us clock, fixed-step and variable tasks, overrun clamp (engine-timing.md) |
| `0x42b970` | 200 | AnimatedProp constructor (MakeInstance of the blueprint, PhysicsBody base) |
| `0x42ba40` | 7 | shared virtual: PhysicsBody slot 7 (vtable-only) |
| `0x42ba50` | 111 | AnimatedProp scalar deleting destructor (DeleteHierarchy) |
| `0x42bac0` | 321 | AnimatedProp slot 2: 100 Hz update (animation, ground trace) (vtable-only) |
| `0x42bc10` | 107 | AnimatedProp slot 3: per-frame visual update (NotifyChange) (vtable-only) |
| `0x42bc80` | 83 | AnimatedProp slot 1: handle a game message? (vtable-only) |
| `0x42bce0` | 29 | package/prop hit helper (from 0x438e10) |
| `0x42bd00` | 29 | Formula Express: checkpoint helper (from 0x407610)? |
| `0x42cd90` | 141 | Task constructor (Entity base, task list +0x122c, period 100000) |
| `0x42ce20` | 78 | Task scalar deleting destructor |
| `0x42ce70` | 51 | Task destructor body (unlink) |
| `0x432580` | 86 | Entity constructor: game list +0x123c, id (or next negative id from +0x1268) |
| `0x4325e0` | 71 | Entity scalar deleting destructor |
| `0x432630` | 46 | Entity destructor body (unlink) |

### Game modes

| Address | Size | Purpose |
|---|---:|---|
| `0x405280` | 111 | mode 4 (attract demo) enter: 640x480, restart drivers |
| `0x4052f0` | 120 | mode 4 leave: unload town, camera reset |
| `0x405370` | 1139 | mode 4 per frame: demo camera flight (PhLine traces, rand) |
| `0x4057f0` | 419 | mode 4 render: scene through the camera, overlay text |
| `0x4059a0` | 281 | mode 1 (Delivery Express) enter: set video mode, place drivers, first package ("Aftonbladet") |
| `0x405ac0` | 261 | mode 1 leave: championship points (300/150/100 by rank), unload town, camera reset, 640x480 |
| `0x405bd0` | 566 | mode 1 per frame: race clock, AI think calls, packages, end of race |
| `0x405e10` | 2023 | mode 1 render: scene, HUD (clock "%02d:%02d", packages, money) |
| `0x406600` | 546 | Delivery: give a car its next package and destination (pickup/drop choice 0x42aa20..0x42ad30) |
| `0x406830` | 211 | mode 3 (Thunder Race) enter |
| `0x406910` | 67 | mode 3 leave: unload town, camera reset |
| `0x406960` | 887 | mode 3 per frame: bomb timer, AI think calls, end of race |
| `0x406ce0` | 1880 | mode 3 render: scene and HUD ("%s (%02d:%02d)") |
| `0x407440` | 263 | mode 2 (Formula Express) enter |
| `0x407550` | 183 | mode 2 leave: unload town, camera reset |
| `0x407610` | 1135 | mode 2 per frame: laps/checkpoints, AI think calls, end of race |
| `0x407a90` | 2811 | mode 2 render: scene and HUD (laps "%s %d/%d", lap times) |

### Players & spawning

| Address | Size | Purpose |
|---|---:|---|
| `0x41d470` | 2885 | create a player's car and spawn it ("Creating Vehicle %s, %s"; spawn point choice, "Error, no spawn points") |
| `0x42bd20` | 435 | Player constructor (0x7c, "Player 0") |
| `0x42bee0` | 3 | shared virtual: return 0 / false (vtable-only) |
| `0x42bef0` | 30 | Player scalar deleting destructor |
| `0x42bf10` | 180 | Player destructor body (free names) |
| `0x42bfd0` | 430 | Player: set car and portrait by name |
| `0x42c180` | 20 | Player: is the local player (game+0x12dc) |
| `0x42c1a0` | 59 | Player: is controlled on this machine (local, or host for AI)? |
| `0x42c1e0` | 11 | Player: +0x48 > 0 (has packages / laps?) |
| `0x42c1f0` | 70 | Player: set and broadcast a field |
| `0x42c240` | 13 | Player: name or "[N/A]" (17 callers) |
| `0x42c250` | 17 | Player: car name or "[N/A]" |
| `0x42c270` | 17 | Player: portrait name or "[N/A]" |
| `0x42c290` | 148 | Player: change car and broadcast |
| `0x42c330` | 148 | Player: change portrait and broadcast |
| `0x42c3d0` | 149 | Player: change name and broadcast |
| `0x42c470` | 124 | Player: restart the car (0.0 now / 1.0 arm countdown), vehicle.md |
| `0x42c4f0` | 122 | Player: broadcast player info |
| `0x42c570` | 111 | Player: money message (0x1c), vehicle.md |
| `0x42c5e0` | 82 | HumanPlayer constructor |
| `0x42c640` | 87 | HumanPlayer scalar deleting destructor |

### Packages & delivery

| Address | Size | Purpose |
|---|---:|---|
| `0x42a750` | 219 | PackageType constructor: CcWorld, Packages\%s\Textures |
| `0x42a830` | 30 | PackageType scalar deleting destructor |
| `0x42a850` | 182 | PackageType destructor body |
| `0x42a910` | 178 | PackageType slot 1: load Packages\%s\%s.ccf and textures (vtable-only) |
| `0x42a9d0` | 71 | PackageType slot 2: spawn a PackageBody (new 0x120) |
| `0x42aa20` | 252 | Delivery: choose a pickup point for a package (allow/deny lists, markers.md) |
| `0x42ab20` | 257 | Delivery: choose a pickup point (variant) |
| `0x42ac30` | 252 | Delivery: choose a drop point for a package |
| `0x42ad30` | 257 | Delivery: choose a drop point (variant) |
| `0x42ae40` | 412 | PackageBody constructor (MakeInstance, PhysicsBody base, at a pickup point) |
| `0x42afe0` | 127 | PackageBody scalar deleting destructor |
| `0x42b060` | 35 | PackageBody: time left (+0x48 - +0x100, or 0) |
| `0x42b090` | 35 | PackageBody: time left (+0x48 - +0x104, or 0) |
| `0x42b0c0` | 1170 | PackageBody slot 2: 100 Hz update (follow the carrier, drop, deliver, messages) (vtable-only) |
| `0x42b560` | 338 | PackageBody slot 3: per-frame visual (bobbing, NotifyChange) (vtable-only) |
| `0x42b6c0` | 389 | PackageBody slot 1: handle a game message (pickup/drop by car id)? (vtable-only) |
| `0x42b850` | 115 | PackageBody: picked up by a car (from the car's on-collide 0x438e10) |
| `0x42b8d0` | 152 | PackageBody: detach from its carrier |

### AI drivers & path finding

| Address | Size | Purpose |
|---|---:|---|
| `0x40a8c0` | 593 | AI driver setup: random character and vehicle type, name (rand, strdup) |
| `0x40ab20` | 367 | Driver slot 5: steer toward a target point (OBB, inverse rotation)? (vtable-only) |
| `0x40ac90` | 285 | Driver slot 6: random reaction / horn? (vtable-only) |
| `0x40ae60` | 3963 | ThunderRaceAI think (slot 4, 4 KB): path following, PhLine look-ahead, sets the car controls 0x433b00..0x433bf0 (vtable-only) |
| `0x40be80` | 182 | DemoAI setup: random car and name |
| `0x40bf40` | 2232 | DemoAI think (slot 4, 2.2 KB): path following for the attract demo (vtable-only) |
| `0x40c910` | 209 | DeliveryAI: distance to its current target? |
| `0x40c9f0` | 617 | DeliveryAI: choose next target (pickup, drop or fuel point; rand) |
| `0x40cc80` | 2371 | DeliveryAI think (slot 4, 2.4 KB): route on the AI graph, look-ahead traces, controls (vtable-only) |
| `0x40d660` | 2140 | FormulaAI think (slot 4, 2.1 KB): follow the AI points, controls (vtable-only) |
| `0x40e060` | 175 | AI graph: link two nodes (edge 0xc, "AiGraph_Link" in markers.md) |
| `0x40e110` | 184 | PathFinder: relax one node (shortest path step)? |
| `0x40e1d0` | 322 | PathFinder: build all-pairs next-hop table ("PathFinder: m_nPositions", "Sok fran") |
| `0x41cbc0` | 523 | create the AI drivers for the game mode (mode 1 DeliveryAI 0xb8, 2 FormulaAI 0xb0, 3 ThunderRaceAI 0xc8) up to 6 cars; send player messages |

Also 29 small functions (accessors, destructors, helpers; see `inventory.json`): `0x40a610`-`0x40a8bd` (8), `0x40adb0`-`0x40ae5d` (3), `0x40bde0`-`0x40be73` (3), `0x40c800`-`0x40c910` (3), `0x40cc60`, `0x40d5d0`-`0x40d659` (3), `0x40dec0`-`0x40e05c` (6), `0x40e320`-`0x40e3d9` (2).

### Vehicle (ported)

| Address | Size | Purpose |
|---|---:|---|
| `0x432d10` | 2430 | Vehicle constructor (vehicle.md "Construction") |
| `0x433690` | 47 | Vehicle slot 8: orthonormalised rotation |
| `0x4336c0` | 33 | Vehicle slot 11 (vtable-only) |
| `0x4336f0` | 30 | Vehicle scalar deleting destructor |
| `0x433710` | 369 | Vehicle destructor body |
| `0x433890` | 621 | Vehicle: apply a network state (room by id, rigid body, CalcAuxiliary)? |
| `0x433b00` | 75 | Vehicle: set throttle +0x104 (from AI and input) |
| `0x433b50` | 75 | Vehicle: set brake +0x108 |
| `0x433ba0` | 75 | Vehicle: set digital steering left +0x10c |
| `0x433bf0` | 75 | Vehicle: set digital steering right +0x110 |
| `0x433c40` | 75 | Vehicle: set analog steering +0x114 (clock tick, input) |
| `0x433c90` | 75 | Vehicle: set throttle/brake axis +0x118 (input) |
| `0x433ce0` | 39 | Vehicle: clear the controls +0x104..+0x118 |
| `0x433d10` | 75 | Vehicle: set camera zoom in +0x11c |
| `0x433d60` | 75 | Vehicle: set camera zoom out +0x120 |
| `0x433db0` | 112 | Vehicle: horn / control helper? (AI and input) |
| `0x433e20` | 21 | Vehicle: is the player car (game+0x12e0 == this) |
| `0x433e40` | 252 | Vehicle slot 6: position (CcPosition) (vtable-only) |
| `0x433f40` | 477 | Vehicle slot 9: OBB (vtable-only) |
| `0x434120` | 267 | Vehicle slot 20: OBB (variant) (vtable-only) |
| `0x434230` | 389 | Vehicle slot 10: bounding sphere (vtable-only) |
| `0x4343c0` | 421 | Vehicle slot 5: spawn (vehicle.md) (vtable-only) |
| `0x434570` | 3065 | Vehicle slot 3: per-frame visual update (wheels, shadow, skid marks) (vtable-only) |
| `0x435170` | 60 | Vehicle helper |
| `0x435250` | 3216 | Vehicle slot 2: 100 Hz update (vehicle.md) (vtable-only) |
| `0x435ee0` | 9176 | Vehicle slot 4 (9 KB): per-frame pass from the render frame: engine sounds, name tags/arrows, debug lines (RenderLine, PrintDepth)? (vtable-only) |
| `0x4382c0` | 126 | Vehicle slot 1: handle a game message (state from the network: room, position via 0x433890)? (vtable-only) |
| `0x438340` | 30 | Vehicle: count carried packages (list +0xfc) |
| `0x438360` | 26 | Vehicle: next carried package (list +0xfc, next +0xf0) |
| `0x438380` | 155 | Vehicle slot 18: move by a vector (vtable-only) |
| `0x438420` | 93 | Vehicle slot 19: ApplyImpulse (keeps the peak) (vtable-only) |
| `0x438480` | 1212 | Vehicle: collisions (vehicle.md) |
| `0x438940` | 1224 | Vehicle slot 16: world contact response (vtable-only) |
| `0x438e10` | 727 | Vehicle slot 17: on collide (packages, boost, sounds) (vtable-only) |
| `0x4390f0` | 4539 | Vehicle: wheel forces (vehicle.md) |
| `0x43b0f0` | 22 | Vehicle: next wheel node (list +0x100), from the render frame |
| `0x43b110` | 164 | wheel node constructor (0x4c) |

### Camera

| Address | Size | Purpose |
|---|---:|---|
| `0x413480` | 31 | GameCamera scalar deleting destructor (~CcCamera) |
| `0x4247c0` | 32 | set the camera to a car (0x43a2b0) |
| `0x42e590` | 96 | rotate a node by an axis (SetAxisRotation) for the view |
| `0x4351b0` | 74 | camera view matrix from the car (front camera)? |
| `0x435200` | 74 | camera view matrix from the car (back camera / mirror)? |
| `0x43a2b0` | 3189 | chase camera of the player car (3.1 KB): modes, collision trace, FOV, room |
| `0x43af50` | 79 | camera mode helper |
| `0x43afa0` | 31 | camera mode helper |
| `0x43afc0` | 67 | camera mode helper |
| `0x43b010` | 67 | camera mode helper |
| `0x43b060` | 61 | camera mode helper |
| `0x43b0a0` | 67 | camera mode helper |

### Town, scene & markers

| Address | Size | Purpose |
|---|---:|---|
| `0x424a00` | 152 | load the selected town: clock reset, scene load 0x42d500, unload previous |
| `0x42ceb0` | 1386 | Town constructor: Towns\%s\%s-%s.tcfg, preview and icon textures, CcWorld |
| `0x42d440` | 185 | Town destructor body |
| `0x42d500` | 1740 | Town: load the scene (.ccf, backdrop, arrow/direction/pyramid, BSP) and the markers for the game mode |
| `0x42dbe0` | 744 | Town: unload the scene, markers and textures |
| `0x42e250` | 26 | town: next package body (list +0x18c) |
| `0x42e270` | 769 | Town slot 2: per-frame update (texture layer animation) (vtable-only) |
| `0x42fc30` | 3392 | load the Delivery Express markers (ANIMSF, SPWN, AIP0, FUEL, PKP0/1, DRP0) and build the AI graph (markers.md) |
| `0x430980` | 1582 | load the Formula Express markers (AIP0, SPWN, ANIMSF props, packages as props) |
| `0x430fb0` | 1385 | load the Thunder Race markers (AIP0 graph, SPWN, ANIMSF) |
| `0x4315d0` | 14 | marker: position (node +0x84), 10 callers |
| `0x431680` | 220 | spawn: distance from a spawn point to the other cars |
| `0x4317f0` | 112 | PickupPoint scalar deleting destructor |
| `0x431920` | 236 | DropPoint constructor (MakeInstance of the marker model, lists) |

Also 42 small functions (accessors, destructors, helpers; see `inventory.json`): `0x429860`-`0x4298a9` (2), `0x42d420`, `0x42ded0`-`0x42e247` (19), `0x430970`, `0x431520`-`0x4315cd` (4), `0x4315e0`-`0x43167e` (2), `0x431760`, `0x431860`-`0x431916` (2), `0x431a10`-`0x431cde` (10).

### Frame rendering, HUD & frontend screens

| Address | Size | Purpose |
|---|---:|---|
| `0x414960` | 9862 | render a frame (9.8 KB): per state, scene + HUD, menus, console ("Console Active", "FPS: %.3f"), debug overlays, CD status 0x425270? |
| `0x417000` | 79 | render helper: blink/fade value? |
| `0x417050` | 11 | store one dword into a small struct (colour/rect init), 8 callers |
| `0x417060` | 2944 | render state 1 (main menus): background, AVI preview frames, menu, info panels |
| `0x417be0` | 7512 | render state 2 screens (7.5 KB): results, championship tables, loading %, connecting, help text scroll (0x443b20), credits (0x44d760) |
| `0x41beb0` | 1452 | set the screen mode (device SetMode, CcCamera::SetWindow/SetCentre, image conversion), renderer-plugin.md |
| `0x427fa0` | 222 | frontend: draw a car preview image |
| `0x428080` | 890 | frontend: draw the player list with names and portraits |
| `0x428400` | 313 | frontend: draw a time line "%s: %02d:%02d" |
| `0x428540` | 337 | frontend: draw a text-entry field with cursor "%s_" |
| `0x4286a0` | 304 | frontend: draw an image panel |
| `0x4287d0` | 492 | frontend: draw a labelled panel |
| `0x4289c0` | 2056 | frontend: draw the vehicle selection panel (capacity icons, "Vehicle: %s") |
| `0x4291d0` | 908 | frontend: draw the town selection panel ("Town: %s") |
| `0x429560` | 349 | frontend: draw times "%02d:%02d" |
| `0x42e5f0` | 5377 | in-race overlay (5.3 KB): direction arrow, target markers, mini-map / rear view? (inferred) |
| `0x42fb10` | 279 | overlay: draw an icon texture |

### Menus

| Address | Size | Purpose |
|---|---:|---|
| `0x4204b0` | 16882 | Game slot 0: menu action handler (17 KB): every menu choice (game mode, town, car, network TCP/IP or IPX, resolution, difficulty, sponsor link via ShellExecute, quit) (vtable-only) |
| `0x425330` | 8968 | build all menus (9 KB): Main, Express, Bomb, Stunt, Championship, Client, Server, in-game, Save, Retry, Continue, Quit, Globalfun |
| `0x427640` | 1883 | load the menu graphics (arrows Up/Down/Left/Right and pressed variants) |
| `0x4296c0` | 141 | frontend: free the menu background resources |
| `0x4297f0` | 101 | menu: free items |
| `0x4298b0` | 288 | Menu constructor: font150, menu sounds |
| `0x4299d0` | 101 | Menu scalar deleting destructor |
| `0x429a40` | 436 | Menu: draw items |
| `0x429c00` | 8 | Menu: deactivate |
| `0x429c10` | 13 | Menu: activate / reset selection |
| `0x429c20` | 582 | Menu: handle a key (up/down/left/right/enter/esc) |
| `0x429fb0` | 118 | Menu: select previous item (sound) |
| `0x42a030` | 118 | Menu: select next item (sound) |
| `0x42a0b0` | 48 | Menu: activate the item (sound) |
| `0x42a0e0` | 77 | Menu: find an item? |
| `0x42a130` | 59 | Menu: item by index? |
| `0x42a170` | 170 | MenuItem constructor |
| `0x42a220` | 30 | MenuItem scalar deleting destructor |
| `0x42a240` | 139 | MenuItem destructor body |
| `0x42a2d0` | 18 | MenuItem: set enabled? |
| `0x42a2f0` | 54 | MenuItem: set text (strdup) |
| `0x42a330` | 21 | MenuItem: text width |
| `0x42a350` | 41 | MenuItem: text height |
| `0x42a380` | 24 | MenuItem: set id/value |
| `0x42a3a0` | 98 | Menu: find item by name, recursive into submenus (stricmp) |
| `0x42a410` | 92 | MenuItem slot 5: draw text |
| `0x42a470` | 106 | MenuItem kind 2 constructor |
| `0x42a4e0` | 69 | MenuItem kind 2 slot 5: draw |
| `0x42a530` | 32 | MenuItem kind 3 constructor |
| `0x42a550` | 10 | MenuItem kind 3 slot 1 (vtable-only) |
| `0x42a560` | 32 | MenuItem kind 4 constructor |
| `0x42a580` | 4 | shared virtual: MenuItem slot 2 (returns 1?) (vtable-only) |
| `0x42a590` | 64 | MenuValueItem constructor |
| `0x42a5d0` | 55 | MenuValueItem scalar deleting destructor |
| `0x42a610` | 308 | MenuValueItem slot 5: draw "%s = %s" |

### Input

| Address | Size | Purpose |
|---|---:|---|
| `0x40feb0` | 3 | shared virtual: no-op (ret 0x10) (vtable-only) |
| `0x40fec0` | 32 | InputDevice scalar deleting destructor (vtable-only) |
| `0x40fee0` | 13 | input event list: clear |
| `0x40fef0` | 38 | input event list: unlink an event |
| `0x40ff20` | 29 | WinKeyboard constructor |
| `0x40ff40` | 3 | WinKeyboard slot 1: present, true (vtable-only) |
| `0x40ff50` | 98 | WinKeyboard scalar deleting destructor |
| `0x40ffc0` | 6 | WinKeyboard slot 2: enable (vtable-only) |
| `0x40ffd0` | 7 | WinKeyboard slot 3: disable (vtable-only) |
| `0x40ffe0` | 375 | WinKeyboard slot 5: WM_KEYDOWN/WM_KEYUP to input events (new 0x18; "KEYDOWN: wParam") (vtable-only) |
| `0x410160` | 88 | WinKeyboard slot 4: poll / free events (vtable-only) |
| `0x4101c0` | 123 | DIKeyboard constructor (SetActiveWindow, then open 0x4102c0) |
| `0x410240` | 11 | DI device: present (device pointer set) (vtable-only) |
| `0x410250` | 104 | DIKeyboard scalar deleting destructor (release the shared IDirectInput) |
| `0x4102c0` | 311 | DIKeyboard: DirectInputCreateA, CreateDevice, data format, cooperative level, buffer size |
| `0x410400` | 35 | DI device: Acquire |
| `0x410430` | 36 | DI device: Unacquire |
| `0x410460` | 192 | DIKeyboard: read buffered data (GetDeviceData) into events (vtable-only) |
| `0x410520` | 123 | DIMouse constructor |
| `0x4105a0` | 104 | DIMouse scalar deleting destructor |
| `0x410610` | 311 | DIMouse: DirectInputCreateA, CreateDevice, data format, cooperative level |
| `0x410750` | 126 | DIMouse: read buffered data |
| `0x4107d0` | 355 | DIMouse: buffered records to input events (new 0x18) |
| `0x410940` | 146 | DIJoystick constructor |
| `0x4109e0` | 11 | DIJoystick: present (vtable-only) |
| `0x4109f0` | 132 | DIJoystick scalar deleting destructor |
| `0x410a80` | 812 | DIJoystick: enumerate and open a joystick, axis ranges |
| `0x410db0` | 41 | DIJoystick: enum callback (copy the instance GUID) (not in Ghidra) |
| `0x410de0` | 53 | DIJoystick: Acquire |
| `0x410e20` | 36 | DIJoystick: Unacquire |
| `0x410e50` | 602 | DIJoystick: poll and turn state changes into events stamped with GetTickCount (engine-timing.md) (vtable-only) |
| `0x4110d0` | 227 | input: per-frame axis smoothing? (called from the render frame) |
| `0x41e680` | 4472 | process input events for the current state: menus, pause, camera keys, screenshots (ScreenShots\image%03d.tga), "WMKEY" |
| `0x41fa70` | 1431 | driving controls: keys/mouse to the player car (throttle, brake, steer, horn, mirror, camera), drive.md |

### Sound (DirectSound)

| Address | Size | Purpose |
|---|---:|---|
| `0x408620` | 197 | SoundDevice destructor body: free samples and buffers |
| `0x408700` | 190 | SoundDevice slot 2 (base): shutdown |
| `0x4087c0` | 133 | SoundDevice slot 9: register a sample name (new 0x14 -> 0x408be0) |
| `0x4088e0` | 133 | SoundDevice slot 3: per-frame update of all buffers (3D positions) |
| `0x408ae0` | 256 | sample list: release buffers of one owner |
| `0x408be0` | 170 | sample name entry constructor (vsprintf name, strdup) |
| `0x408c90` | 226 | load a sound by name (vsprintf path) into a sample (new 0x28), parse with 0x408e60 |
| `0x408e60` | 1131 | WAV loader: fopen, RIFF/fmt/data chunks into a DirectSound buffer |
| `0x409350` | 54 | play a sound (one-shot; 12 callers: menus, modes, collisions) |
| `0x409390` | 171 | play a sound looped / by id? |
| `0x4094c0` | 205 | vehicle sound: start engine loop? |
| `0x409590` | 376 | vehicle sound: update engine pitch/volume? |
| `0x409740` | 313 | sound buffer constructor (0x60 bytes, CcPosition) |
| `0x409880` | 143 | sound buffer destructor: Release DirectSound buffers |
| `0x409910` | 1138 | sound buffer: per-frame 3D update (IDirectSound3DBuffer SetPosition/SetVelocity, distances) |
| `0x40a020` | 408 | SoundDevice2D slot 1: DirectSoundCreate, cooperative level, primary buffer format (vtable-only) |
| `0x40a240` | 666 | SoundDevice3D slot 1: DirectSoundCreate, primary buffer, 3D listener factors (vtable-only) |
| `0x40a540` | 205 | SoundDevice3D slot 3: per-frame update and listener (SetPosition/Orientation/Velocity, CommitDeferredSettings) |
| `0x427da0` | 509 | load the general sounds (General\vcrash*, wcrash*, boom.wav, ...) |

Also 36 small functions (accessors, destructors, helpers; see `inventory.json`): `0x408590`, `0x4086f0`, `0x408850`-`0x4088d5` (4), `0x408970`-`0x408adb` (7), `0x408d80`-`0x408e54` (4), `0x4092d0`-`0x409347` (2), `0x409440`, `0x409710`, `0x409d90`-`0x40a01d` (11), `0x40a1c0`-`0x40a23d` (3), `0x40a4e0`.

### CD audio & mixer (MCI)

| Address | Size | Purpose |
|---|---:|---|
| `0x424fc0` | 391 | open the CD audio device (MCI "cdaudio") and the mixer CD line volume (cd-music.md) |
| `0x425150` | 275 | play a CD track (MCI_PLAY from/to; 11 callers) |
| `0x425270` | 179 | replay / resume the CD track (cd-music.md) |

### AVI video

| Address | Size | Purpose |
|---|---:|---|
| `0x43b1c0` | 39 | AVIFileInit |
| `0x43b1f0` | 76 | close the AVI (frame, stream, file, AVIFileExit) |
| `0x43b240` | 245 | open an AVI (Vehicles\%s\%s.avi preview) |
| `0x43b340` | 310 | AVI: frame for a time into a GtImage |
| `0x43b480` | 298 | AVI: open the frame decoder for the image format |

### Settings, records, unlocks & cheats

| Address | Size | Purpose |
|---|---:|---|
| `0x40e5b0` | 112 | Config constructor (0x44): path, load ("Pickup.cfg" / PickupExpress.cfg, pickupexpress-cfg.md) |
| `0x40e620` | 27 | Config destructor |
| `0x40e640` | 205 | Config: free records and locks |
| `0x40e710` | 970 | Config: load PickupExpress.cfg (header, records 0x1a0, locks 0x4c) |
| `0x40eae0` | 1045 | Config: save PickupExpress.cfg (records with driver kinds None/Pop/Spike/Player) |
| `0x40ef00` | 99 | Config: is an item locked? (vsprintf name, stricmp over the lock list) |
| `0x40ef70` | 116 | Config: find or add the record of a town/mode (new 0x1a0) |
| `0x40eff0` | 12 | record: name or "Player" |
| `0x40f000` | 56 | record: vehicle name, default "Pop" |
| `0x40f040` | 56 | record: character name, default "Spike" |
| `0x40f080` | 13 | record: field +0xc or "None" |
| `0x40f090` | 21 | record: player name or "Player" |
| `0x40f0b0` | 76 | record: set the vehicle (default "Pop") |
| `0x40f100` | 76 | record: set the character (default "Spike") |
| `0x40f150` | 61 | string field setter (strdup) |
| `0x40f190` | 50 | string field setter (strdup) |
| `0x40f1d0` | 50 | string field setter (strdup) |
| `0x40f210` | 63 | string field setter (strdup) |
| `0x40f250` | 10 | setter: byte field +0x10 |
| `0x40f260` | 10 | setter: field +0x18 |
| `0x40f270` | 63 | string field setter (strdup) |
| `0x40f2b0` | 50 | string field setter (strdup) |
| `0x40f2f0` | 50 | string field setter (strdup) |
| `0x40f330` | 4 | getter: field +0x24 |
| `0x40f340` | 10 | setter: field +0x24 |
| `0x40f350` | 4 | getter: float field +0x28 |
| `0x40f360` | 10 | setter: field +0x28 |
| `0x40f370` | 4 | getter: float field +0x2c |
| `0x40f380` | 10 | setter: field +0x2c |
| `0x40f390` | 4 | getter: byte field +0x30 |
| `0x40f3a0` | 10 | setter: byte field +0x30 |
| `0x40f3b0` | 4 | getter: byte field +0x31 |
| `0x40f3c0` | 10 | setter: byte field +0x31 |
| `0x40f3d0` | 165 | Config: add a locked item (vsprintf, new 0x4c) |
| `0x40f480` | 159 | Config: unlock an item (remove from the lock list) |
| `0x40f520` | 691 | record constructor (0x1a0): default best times and names (Spike, Company, Family, Sedan, Truck...) |
| `0x414090` | 1868 | game window-message handler: WM_ACTIVATE, keys, typed cheat codes (gugugames, cinema, viagem, ...; showpoints, showlines) |
| `0x424840` | 207 | cheat helper: unlock towns/modes and show the message |
| `0x424940` | 143 | cheat helper: on-screen message (centred text width) |

### Language file & strings

| Address | Size | Purpose |
|---|---:|---|
| `0x411840` | 49 | string list entry constructor (strdup) |
| `0x411880` | 94 | string list: free |
| `0x4118e0` | 620 | load the .lang file (fgets, KEY = text lines, new 0x14 per entry) |
| `0x411b50` | 47 | get a UI string by id, "*Error*" if missing (18 callers) |
| `0x411b80` | 180 | language entry constructor (id, strdup text) |

### Content lists (towns, vehicles, sponsors, packages, portraits)

| Address | Size | Purpose |
|---|---:|---|
| `0x40e3e0` | 135 | portrait texture group "Characters" constructor |
| `0x40e470` | 148 | portrait texture group: free |
| `0x40e510` | 157 | load a portrait at 32/64/128 sizes ("%s32", "%s64", "%s128") |
| `0x424aa0` | 452 | scan Towns\* and each *.tcfg: new Town (0x1f0) per variant ("Added Town") |
| `0x424c70` | 378 | scan Vehicles\* and *.vcfg: new VehicleType (0xe8) and load it ("Added Vehicle") |
| `0x424df0` | 299 | scan Sponsors\*.gti: sponsor entries ("Added Sponsor") |
| `0x424f20` | 154 | scan Packages\*: new PackageType (0x2c) ("Added Package") |
| `0x42c6a0` | 133 | sponsor constructor: "Sponsors" texture group |
| `0x42c730` | 139 | sponsor: free |
| `0x42c7c0` | 165 | sponsor: load image and Sponsors\%s.spn link (fscanf) |
| `0x432660` | 487 | VehicleType constructor (CcWorld, texture groups General\Textures, Vehicles\%s\Textures) |
| `0x432850` | 30 | VehicleType scalar deleting destructor |
| `0x432870` | 169 | VehicleType destructor body |
| `0x432920` | 4 | VehicleType: flag byte +0x10 (bus/not a player car? vcfg.md flag_11) |
| `0x432930` | 928 | VehicleType slot 1: load .vcfg fields, .ccf model, .wav engine, .avi preview, shadow texture (vtable-only) |
| `0x432cd0` | 61 | VehicleType slot 2: create the car (new 0x1250 -> 0x432d10) |

### Game messages

| Address | Size | Purpose |
|---|---:|---|
| `0x40f7e0` | 201 | player message: describe/format a player event? |
| `0x40f8b0` | 192 | player message: describe/format a player event? |
| `0x40f970` | 32 | game message constructor {type, 0, data, size 0x10} (24 callers) |
| `0x40f990` | 45 | game message: deliver to a player or spawn (0x41d470) |
| `0x40f9c0` | 169 | game message: deliver (restart / money) to the driver or the network |
| `0x40fa70` | 167 | game message: broadcast to all players and the network (23 callers) |
| `0x40fb20` | 135 | game message: send to one player over the network |
| `0x40fbb0` | 136 | game message: send (12 callers) |
| `0x40fc40` | 121 | game message: append player info (names) |
| `0x40fcc0` | 488 | game message: pack a body state (position, room id) for the network |

### Multiplayer / network

| Address | Size | Purpose |
|---|---:|---|
| `0x4010f0` | 203 | outgoing packet constructor (0x38 bytes, QPC send time) |
| `0x4011c0` | 119 | packet: free (17 callers) |
| `0x401330` | 454 | IpxHost?: close (TerminateThread, closesocket, free queues) |
| `0x401500` | 255 | IpxHost? slot 0: per-frame service (resend, timeouts) under the critical section (vtable-only) |
| `0x401600` | 597 | IpxHost? slot 1: send a message (queue packet 0x38) (vtable-only) |
| `0x401860` | 553 | IpxHost?: resend unacknowledged packets after a timeout |
| `0x401a90` | 171 | IpxHost? slot 2: send raw datagram (htons, sendto) (vtable-only) |
| `0x401b40` | 341 | IpxHost?: drop timed-out peers ("Timeout") |
| `0x401ca0` | 150 | IpxClient constructor (critical section, QPC base) |
| `0x401da0` | 136 | IpxClient slot 6: send to the server (htons, sendto) |
| `0x401e30` | 251 | IpxClient: open socket (WSAStartup, socket(AF_IPX), setsockopt, bind, CreateThread) |
| `0x401f80` | 492 | IpxClient: connect to a server given by address text (strtol) |
| `0x402170` | 167 | client: drop a packet from the queue |
| `0x402220` | 286 | IpxClient: close (TerminateThread, closesocket) |
| `0x402340` | 922 | IpxClient receive thread: recvfrom loop, acks, server address "%02x..:..", "Server shutdown." |
| `0x402720` | 411 | IpxClient slot 0: per-frame service (timeouts, "Timeout") (vtable-only) |
| `0x4028c0` | 632 | IpxClient slot 1: send a message (vtable-only) |
| `0x402b40` | 460 | client: resend unacknowledged packets |
| `0x402d10` | 137 | IpxClient slot 2: send raw datagram (vtable-only) |
| `0x402da0` | 197 | client packet constructor (0x38 bytes, QPC time) |
| `0x402f50` | 306 | UdpHost: open socket (WSAStartup, UDP socket, bind, CreateThread) |
| `0x4030b0` | 166 | network thread helper: send under the critical section, Sleep (thread proc?) (not in Ghidra) |
| `0x403160` | 435 | UdpHost: close |
| `0x403320` | 1562 | UdpHost receive thread: recvfrom loop, new peers, acks, "Shutdown" |
| `0x403970` | 255 | UdpHost slot 0: per-frame service (vtable-only) |
| `0x403a70` | 578 | UdpHost slot 1: send a message (vtable-only) |
| `0x403cc0` | 534 | UdpHost: resend unacknowledged packets |
| `0x403ee0` | 148 | UdpHost slot 2: send raw datagram (vtable-only) |
| `0x403f80` | 341 | UdpHost: drop timed-out peers ("Timeout") |
| `0x4041b0` | 128 | UdpClient slot 6: send to the server (htons, sendto) (vtable-only) |
| `0x404230` | 239 | UdpClient: open socket (WSAStartup, UDP socket, bind, CreateThread) |
| `0x404340` | 192 | UdpClient slot 4: connect (vtable-only) |
| `0x404400` | 492 | UdpClient: connect to host name or address (gethostbyname, inet_addr) |
| `0x4045f0` | 267 | UdpClient: close |
| `0x404700` | 956 | UdpClient receive thread: recvfrom loop, acks, "Server shutdown." |
| `0x404b00` | 562 | UdpClient slot 0: per-frame service ("Timeout") (vtable-only) |
| `0x404d40` | 753 | UdpClient slot 1: send a message (vtable-only) |
| `0x405040` | 441 | UdpClient: resend unacknowledged packets |
| `0x405200` | 118 | UdpClient slot 2: send raw datagram (vtable-only) |
| `0x41e030` | 1537 | network input: read the link's messages (NETMSG_SERVERINFO, CONNECT, DISCONNECT, "Server FULL"), create remote players |
| `0x429750` | 158 | server list: add an entry (menu item 0x44) for a found server? |

Also 19 small functions (accessors, destructors, helpers; see `inventory.json`): `0x401000`-`0x4010f0` (6), `0x401240`-`0x40132d` (3), `0x401d40`-`0x401da0` (2), `0x401f30`-`0x401f80` (2), `0x402e70`-`0x402f4e` (2), `0x403090`, `0x4040e0`-`0x4041af` (2), `0x404320`.

### Skid marks (visual)

| Address | Size | Purpose |
|---|---:|---|
| `0x431ce0` | 161 | skid-mark object constructor (0x54) |
| `0x431d90` | 30 | skid marks: add a point (from the vehicle update) |
| `0x431db0` | 1220 | skid marks: paint a segment (CcProjector) |
| `0x432280` | 31 | skid marks: free one |
| `0x4322a0` | 175 | skid marks: new segment |
| `0x432350` | 494 | skid marks: project a segment onto the ground |
| `0x432540` | 59 | texture-layer helper (from Town slot 2) |

### CRT helpers & import thunks

| Address | Size | Purpose |
|---|---:|---|
| `0x43c9d0` | 178 | _allrem (64-bit signed remainder, compiler helper) |
| `0x43ca90` | 170 | _alldiv (64-bit signed division, compiler helper) |
| `0x43cbd1` | 318 | WinMainCRTStartup: CRT init (_initterm, __getmainargs, _setdefaultprecision), then WinMain 0x42c940, exit |

Also 48 small functions (accessors, destructors, helpers; see `inventory.json`): `0x43c5b0`-`0x43c9c6` (36), `0x43cb40`-`0x43cbd1` (3), `0x43cd0f`-`0x43cd5e` (9).


## Classes

47 vtables in `.rdata` (`0x43d478`–`0x43dbb0`). The constructor is the function that
stores the vtable and is called right after `operator new` (the size is that call's
argument); a scalar deleting destructor (slot 0, `test al, 1` then `operator delete`) and a
destructor body store it too. Sizes marked `?` are allocated nowhere visible (abstract
bases, or allocated with a size we did not trace). Names are ours.

| vtable | Class | Ctor | Size | Slots | Base (vtable) | What |
|---|---|---|---:|---:|---|---|
| `0x43d478` | NetHost | `0x401040` | ? | 6 | - | abstract base of the two host (server) links; slots 0, 1, 4, 5 pure |
| `0x43d4a0` | IpxHost? | `0x401240` | 0xfc | 6 | NetHost `0x43d478` | IPX host link? (inferred from its neighbours; owns a thread and a critical section) |
| `0x43d4b8` | IpxClient | `0x401ca0` | 0x90 | 7 | NetClient `0x43d4d4` | IPX client link: socket(AF_IPX, SOCK_DGRAM, NSPROTO_IPX) in 0x401e30, receive thread 0x402340 |
| `0x43d4d4` | NetClient | inlined | ? | 6 | - | abstract base of the two client links (slots 0,1,4,5 pure) |
| `0x43d4ec` | UdpHost | `0x402e70` | 0xfc | 6 | NetHost `0x43d478` | UDP/IP host link: socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP) in 0x402f50, thread 0x403320 ("Shutdown") |
| `0x43d504` | UdpClient | `0x4040e0` | 0x88 | 7 | NetClient `0x43d4d4` | UDP/IP client link: gethostbyname/inet_addr in 0x404400, thread 0x404700 ("Server shutdown.") |
| `0x43d59c` | SoundDevice | `0x408590` | ? | 10 | - | sound device base (also the "Sound - Off" device?); sample list at +0x78, listener at +0x14.. |
| `0x43d5d4` | SoundDevice2D | `0x40a000` | 0x88 | 10 | SoundDevice `0x43d59c` | DirectSound device, 2D buffers ("SoundDevice2D::..." errors) |
| `0x43d5fc` | SoundDevice3D | `0x40a220` | 0x8c | 10 | SoundDevice `0x43d59c` | DirectSound device with 3D buffers and listener ("SoundDevice3D::...", "Listener::...") |
| `0x43d624` | Driver | `0x40a610` | ? | 7 | Player `0x43db18` | computer driver base (a Player); slots 3 reset and 4 think are pure |
| `0x43d650` | ThunderRaceAI | `0x40adb0` | 0xc8 | 7 | Driver `0x43d624` | AI driver of game mode 3 (Thunder Race); think 0x40ae60 |
| `0x43d6cc` | DemoAI | `0x40bde0` | 0xc0 | 7 | Driver `0x43d624` | AI that drives the attract-mode demo (game mode 4), created by 0x41adc0; think 0x40bf40 |
| `0x43d6f8` | DeliveryAI | `0x40c800` | 0xb8 | 7 | Driver `0x43d624` | AI driver of game mode 1 (Delivery Express); think 0x40cc80 |
| `0x43d76c` | FormulaAI | `0x40d5d0` | 0xb0 | 7 | Driver `0x43d624` | AI driver of game mode 2 (Formula Express); think 0x40d660 |
| `0x43d7a4` | InputDevice | inlined | ? | 6 | - | input device base; slots 1-4 pure |
| `0x43d7bc` | WinKeyboard | `0x40ff20` | 0x10 | 6 | InputDevice `0x43d7a4` | keyboard from window messages (option "stdkeyboard"; logs "KEYDOWN: wParam") |
| `0x43d7d4` | DIKeyboard | `0x4101c0` | 0x10 | 6 | InputDevice `0x43d7a4` | DirectInput keyboard; shares the IDirectInput at 0x443b08 (refcount 0x443b0c) |
| `0x43d7ec` | DIMouse | `0x410520` | 0x10 | 6 | InputDevice `0x43d7a4` | DirectInput mouse |
| `0x43d804` | DIJoystick | `0x410940` | 0xa0 | 6 | InputDevice `0x43d7a4` | DirectInput joystick |
| `0x43d830` | PhysicsBody | `0x4111c0` | ? | 20 | Task `0x43db30` | 100 Hz fixed-step task with a PhOBB; base of the vehicle, package and prop bodies |
| `0x43d8c0` | Game (+4 interface) | `0x411c40` | 0x1698 | 1 | - | second base at +4: slot 0 = loading progress callback 0x420340 |
| `0x43d8c4` | Game | `0x411c40` | 0x1698 | 1 | - | main game object (global 0x44db60), vtable at +0: slot 0 = menu action handler 0x4204b0 |
| `0x43d8c8` | Game (+0 base) | `0x411c40` | ? | 1 | - | vtable of the +0 base during construction (pure slot) |
| `0x43d8d8` | GameCamera | `0x412490` | 0x9e4 | 18 | - | CcCamera subclass (new 0x9e4 in 0x412490); slot 0 = 0x413480, slots 1-17 CcSrtNode thunks |
| `0x43d9cc` | Menu | `0x4298b0` | 0x88 | 6 | - | a menu: font150, Enter/Exit/Error/Select sounds, item list |
| `0x43d9e4` | MenuItem | `0x42a170` | 0x44 | 6 | - | menu item base (text from the language file) |
| `0x43d9fc` | MenuItem kind 2 | `0x42a470` | ? | 6 | MenuItem `0x43d9e4` | menu item with its own draw (slot 5 0x42a4e0) |
| `0x43da14` | MenuItem kind 3 | `0x42a530` | ? | 6 | MenuItem `0x43d9e4` | menu item (slot 1 0x42a550) |
| `0x43da2c` | MenuItem kind 4 | `0x42a560` | ? | 6 | MenuItem `0x43d9e4` | menu item |
| `0x43da44` | MenuValueItem | `0x42a590` | ? | 6 | MenuItem `0x43d9e4` | menu item with a value ("%s = %s", "%s   %s") |
| `0x43da5c` | PackageType | `0x42a750` | 0x2c | 3 | - | a package kind from Packages\*: own CcWorld and textures; slot 1 load .ccf, slot 2 spawn a PackageBody |
| `0x43da68` | PackageBody | `0x42ae40` | 0x120 | 20 | PhysicsBody `0x43d830` | a package (and boost?) as a physics body: the "third body class" of vehicle.md |
| `0x43dac8` | AnimatedProp | `0x42b970` | 0x100 | 20 | PhysicsBody `0x43d830` | animated scene prop body (objects tagged ANIMSF) |
| `0x43db18` | Player | `0x42bd20` | 0x7c | 3 | - | a participant (name, portrait, money, points, car); list at game+0x1230 |
| `0x43db24` | HumanPlayer | `0x42c5e0` | 0x84 | 3 | Player `0x43db18` | local or network human participant |
| `0x43db30` | Task | `0x42cd90` | ? | 3 | Entity `0x43db9c` | scheduler task (engine-timing.md); slots 1, 2 pure |
| `0x43db3c` | Town | `0x42ceb0` | 0x1f0 | 3 | Task `0x43db30` | a town (Towns\<t>, .tcfg, CcWorld, textures, marker lists) as a variable-step task |
| `0x43db60` | SpawnPoint | inlined | 0x14 | 2 | Marker `0x43db7c` | SPWN marker (list town+0x1a4), built inline by the three marker loaders |
| `0x43db68` | FuelPoint | inlined | 0x14 | 2 | Marker `0x43db7c` | FUEL marker (fuel pump, list +0x1c4), Delivery Express only |
| `0x43db70` | AiPoint | inlined | 0x20 | 2 | Marker `0x43db7c` | AIP0 marker (list +0x1bc), modes 1 and 2 |
| `0x43db78` | AnimRef | inlined | 0x14 | 1 | - | ANIMSF object reference (list +0x19c) |
| `0x43db7c` | Marker | inlined | ? | 2 | - | marker base (list node: next +8) |
| `0x43db84` | PickupPoint | `0x431760` | 0x1c | 2 | Marker `0x43db7c` | PKP0/PKP1 marker with allow/deny lists |
| `0x43db8c` | DropPoint | `0x431920` | 0x24 | 2 | Marker `0x43db7c` | DRP0 marker with allow/deny lists |
| `0x43db9c` | Entity | `0x432580` | ? | 2 | - | object with an id in the game list +0x123c (negative ids allocated from game+0x1268); base of Task |
| `0x43dba4` | VehicleType | `0x432660` | 0xe8 | 3 | - | vehicle record from Vehicles\<v>\<v>.vcfg; slot 1 load (0x432930), slot 2 create the car (0x432cd0) |
| `0x43dbb0` | Vehicle | `0x432d10` | 0x1250 | 21 | PhysicsBody `0x43d830` | the car (vehicle.md), ported |

### Hierarchies

```
Entity 0x43db9c (game list +0x123c, id)
└─ Task 0x43db30 (scheduler; engine-timing.md)
   ├─ Town 0x43db3c (variable step)
   └─ PhysicsBody 0x43d830 (fixed 100 Hz, PhOBB)
      ├─ Vehicle 0x43dbb0 (0x1250)
      ├─ PackageBody 0x43da68 (0x120)
      └─ AnimatedProp 0x43dac8 (0x100)
Player 0x43db18 (0x7c)
├─ HumanPlayer 0x43db24 (0x84)
└─ Driver 0x43d624 ─ DeliveryAI 0x43d6f8 (mode 1), FormulaAI 0x43d76c (mode 2),
                     ThunderRaceAI 0x43d650 (mode 3), DemoAI 0x43d6cc (mode 4)
NetHost 0x43d478 ─ IpxHost? 0x43d4a0, UdpHost 0x43d4ec
NetClient 0x43d4d4 ─ IpxClient 0x43d4b8, UdpClient 0x43d504
InputDevice 0x43d7a4 ─ WinKeyboard, DIKeyboard, DIMouse, DIJoystick
SoundDevice 0x43d59c ─ SoundDevice2D 0x43d5d4, SoundDevice3D 0x43d5fc
Menu 0x43d9cc;  MenuItem 0x43d9e4 ─ kinds 2, 3, 4, MenuValueItem
Marker 0x43db7c ─ SpawnPoint, FuelPoint, AiPoint, PickupPoint, DropPoint (+ AnimRef)
PackageType 0x43da5c, VehicleType 0x43dba4, GameCamera 0x43d8d8 (CcCamera subclass)
Game 0x43d8c4 at +0, 0x43d8c0 at +4 (two one-slot interfaces)
```

### Slot layout of the task family

From the slots the scheduler, the collision code ([vehicle.md](vehicle.md)) and the render
frame call:

| Slot (offset) | Task / PhysicsBody meaning | Vehicle | PackageBody | AnimatedProp |
|---|---|---|---|---|
| 0 (+0x00) | scalar deleting destructor | `0x4336f0` | `0x42afe0` | `0x42ba50` |
| 1 (+0x04) | handle a game message? (pure in Task) | `0x4382c0` | `0x42b6c0` | `0x42bc80` |
| 2 (+0x08) | update (scheduler; pure in Task) | `0x435250` | `0x42b0c0` | `0x42bac0` |
| 3 (+0x0c) | per-frame visual update | `0x434570` | `0x42b560` | `0x42bc10` |
| 4 (+0x10) | per-frame pass from the render frame | `0x435ee0` | no-op | no-op |
| 5 (+0x14) | place / spawn | `0x4343c0` | base `0x411500` | base |
| 6–12 (+0x18–+0x30) | position, ?, rotation, OBB, sphere, velocity, mass | own 6, 8–11 | base | base |
| 13–15 (+0x34–+0x3c) | type tests: returns `this` for its own kind (`0x40a680`), 0 otherwise (`0x42bee0`) | 13 | 14 | 15 |
| 16 (+0x40) | world contact response | `0x438940` | base `0x4116c0` | base |
| 17 (+0x44) | on collide with a body | `0x438e10` | no-op | no-op |
| 18 (+0x48) | move by a vector | `0x438380` | base `0x411640` | base |
| 19 (+0x4c) | apply an impulse | `0x438420` | no-op | no-op |
| 20 (+0x50) | (vehicle only) OBB variant | `0x434120` | | |

The `Driver` vtable (7 slots): 0 destructor, 1 `0x40a680` (returns this), 2 `0x42bee0`
(returns 0), 3 reset, **4 think** (the AI methods of [replay.md](replay.md), called once
per frame by the mode's frame function with the frame time), 5 `0x40ab20`, 6 `0x40ac90`.

## Global variables

The game keeps almost all its state in the `Game` object (0x1698 bytes) and the objects it
owns; `.data` holds strings, constants and these:

| Address | Size | Users | Meaning |
|---|---:|---|---|
| `0x44db60` | 4 | `WinMain` `0x42c940`, window procedure `0x42c8f0` | the `Game` object |
| `0x443b08` | 4 | the DirectInput devices, 9 functions `0x4101c0`–`0x410a80` | the shared `IDirectInput` |
| `0x443b0c` | 4 | the same | its reference count (released at zero) |
| `0x443b20` | 40,000 (`char*[10000]`) | init `0x412490` (fills), shutdown `0x4134a0`, screens `0x417be0` (case 10) | the lines of `Menu\Help.txt`, scrolled on the help screen |
| `0x44d760` | 1,024 (`char*[256]`) | the same three | the lines of UI string `0x75`, drawn with a sine wobble (credits?) |
| `0x443a20`, `0x443a28` | 8, 4 | vehicle `0x435250`, `0x432d10` | gear ratios {0.5, 1.0} and their count, 2 ([vehicle.md](vehicle.md)) |
| `0x443b18` | 4 | state 2 frame `0x41bc10` | a static local (timer or counter?) |
| `0x441000`–`0x44100c`, `0x443b00`, `0x44db64`–`0x44db7c` | | CRT entry `0x43cbd1` | CRT start-up (`_initterm` tables, `__getmainargs` results, `_newmode`?) |

Read-only tables worth knowing: `0x43d880` (pairs of 64-bit race time limits in 10 µs
ticks, 9,000,000 = 90 s, 18,000,000 = 180 s, …; indexed by the option at game `+0x116c`,
read by `0x4247e0`), the `.rdata` float constants of [vehicle.md](vehicle.md), and the
cheat and lock strings near file offset `0x42a18` ([cheats.md](cheats.md)). Shared strings:
`0x443b10` is `""` (11 users), `0x441104` `"rb"`, `0x442480` `"rt"`, `0x441468`–`0x44147c`
the record defaults `None`, `Pop` (a vehicle), `Spike` (a character), `Player`.

## Startup path

1. **`0x43cbd1`** `WinMainCRTStartup` (the PE entry point): SEH frame, `__set_app_type`,
   `_setdefaultprecision` (`0x43cd3c`: `_controlfp(_PC_53, _MCW_PC)`, x87 at 53 bits until
   a renderer changes it; [cc-replacement.md](cc-replacement.md) has the precision per
   renderer), `_initterm`, `__getmainargs`, `GetStartupInfoA`, then `WinMain(GetModuleHandleA(0),
   0, command line, nShowCmd)` and `exit`.
2. **`0x42c940` `WinMain`:** copies and lower-cases the command line; `GetVersionExA`
   picks dialog 0x65, or 0x66 on Windows NT 4 and older; unless the line has `-driver`, shows the renderer dialog
   (proc `0x42c870`, its own `GetMessage` loop) and appends `-driver gtSoftware|gtDirect3D|
   gtDirect3D2|gtOpenGL|gt3DFX` and the dialog's ` -stdkeyboard`, ` -disablemusic`,
   ` -cdrun`; sets `FX_GLIDE_NO_SPLASH`; `srand(time(0))`; registers `PickupExpressClass`
   (window procedure `0x42c8f0`) and creates a 512 × 384 client window "Pickup Express".
3. **`new Game` (0x1698)** → **`0x411c40`**, the constructor: parses `windowed`,
   `fullscreen`, `language`, `driver`, `disablemusic`, `cdrun`, `stdkeyboard`; the pointer
   goes to `0x44db60`.
4. **`0x412490` init** (in call order): the settings folder (`LoadLibraryA("shfolder.dll")`,
   `SHGetFolderPathA`, else `C:\`); `PickupExpress.cfg` (`0x40e5b0`, load `0x40e710`, the
   default locks `0x40f3d0`); `GtOpenDevice` with the `-driver` name + `.dll` (falls back to
   `gtSoftware`) and the screen mode (`0x41beb0`); texture groups;
   the language file (`0x4118e0`, `<language>.lang`) and the window title; fonts and the
   intro image; the `GameCamera` (`new 0x9e4`, `SetFov(70)`, clipping); the sound device
   (3D, 2D or off); the input devices (mouse `+0x6c`, keyboard `+0x68` — `WinKeyboard` with
   `stdkeyboard`, else `DIKeyboard` —, joystick `+0x70`); the four network links
   (`+0x10b0` UdpHost, `+0x10b4` UdpClient, `+0x10b8` IpxHost?, `+0x10bc` IpxClient); portraits; the content scans (vehicles `0x424c70`, sponsors,
   packages, towns `0x424aa0`); the menus (`0x425330`, graphics `0x427640`, sounds
   `0x427da0`); `Menu\Help.txt`; CD audio (`0x424fc0`) and the first track; the clock
   (`0x41cdd0`). It returns false on failure, and `WinMain` then skips the loop.
5. **Main loop** in `WinMain`: `while (0x4148f0())` (pump all messages, false on
   `WM_QUIT`) `{ 0x419980(game); 0x414960(game); }` — tick, then render. During loading the
   `Game`'s +4 interface (`0x420340`) runs the same pump, tick and render to draw progress.
6. **Exit:** `0x412450` (destructor → `0x4134a0` shutdown: saves the configuration,
   restores the CD mixer volume, frees everything), `operator delete`, `DestroyWindow`,
   `UnregisterClassA`.

Window messages: `0x42c8f0` → `0x414090` (activation, which also resets the keys, see
[gtmodern.md](gtmodern.md); the typed cheat codes; the debug words `showpoints`,
`showlines`) → `DefWindowProcA`.

## The state machine, completed

`0x419980` ([engine-timing.md](engine-timing.md)), after input and the scheduler:

| State | Leave (on a request) | Enter | Per frame | Render | Meaning (inferred from strings) |
|---|---|---|---|---|---|
| 1 | inline: deactivate the menu (`+0x94`); sub-state 3 frees the menu backdrop (`0x4296c0`) | `0x419c30` | `0x41adc0` | `0x417060` | main menus; server polling; the attract demo after a timeout |
| 2 | `0x41ab80` by sub-state `+0x29c` (5 results: add points; 8 championship finished: unlock by difficulty; 0xe free an image) | `0x419f80` (loads the town through `0x424a00`) | `0x41bc10` | `0x417be0` | screens between races: loading, results, championship tables, connecting, help, credits |
| 3 | per mode: 1 `0x405ac0`, 2 `0x407550`, 3 `0x406910`, 4 `0x4052f0`; then `0x4088a0` | `0x41aa20` → 1 `0x4059a0`, 2 `0x407440`, 3 `0x406830`, 4 `0x405280` | 1 `0x405bd0`, 2 `0x407610`, 3 `0x406960`, 4 `0x405370` | 1 `0x405e10`, 2 `0x407a90`, 3 `0x406ce0`, 4 `0x4057f0` | the race |

Requests: state `+0x284` (`0x41c460`), sub-states `+0x288` / `+0x28c` (`0x41c470`,
`0x41c490`), mode `+0x290` (5 means 0); applied at the next frame. In state 3 the tick also
counts down each player's restart timer (`+0x30`, `0x42c470`). Who calls the AI: each
mode's frame function, once per frame, for the drivers of game `+0x1238`; the AI drivers
are created per mode by `0x41cbc0`.


## Suggested porting order

Leaves first, so each ported function calls only ported code, `Cc.dll` (ours, `src/cc`)
or the platform layer. 380 of the 620 functions call no other function of the executable
(imports aside). Cross-area calls, counted from the direct calls: the menus call the
language file 173 times and the messages 40; the modes call the game object's helpers 61
times, the town 33, the players 30; the vehicle calls sound 54 times and the messages 20;
the AI calls the vehicle's control setters 54 times.

| Step | What | Functions | Why here |
|---|---|---|---|
| 1 | Leaf helpers: game-object list helpers `0x41c460`–`0x41cb60`; town list helpers `0x42ded0`–`0x42e250`; marker accessors `0x431540`–`0x4315d0`, allow/deny `0x431860`, `0x4318c0`, `0x431b80`, `0x431be0`; player getters `0x42c180`–`0x42c270`; config getters and lock test `0x40f330`–`0x40f3c0`, `0x40ef00`; the 64-bit helpers (`ntdll`'s natively) | ~70, all small | called from everywhere, depend on nothing |
| 2 | Language file `0x4118e0`, `0x411b50`; game message constructor and senders `0x40f970`–`0x40fcc0` with the network links stubbed (single player: local delivery only) | 15 | the menus, modes, players and vehicle all send messages and look up strings |
| 3 | Entity, task, physics-body bases `0x432580`, `0x42cd90`, `0x4111c0` and their slots; the clock and scheduler are done (`0x41cdd0`, `0x41ceb0`, [game-port.md](game-port.md)) | ~30 | the base of every body, incl. the ported vehicle |
| 4 | Players and spawning: `Player` `0x42bd20`–`0x42c640`, restart `0x42c470`, money `0x42c570`, car creation and spawn `0x41d470`, spawn distance `0x431680` | 23 | the vehicle calls restart and money; the modes call everything here |
| 5 | Town and markers: `Town` `0x42ceb0`, scene load/unload `0x42d500`/`0x42dbe0`, the three marker loaders `0x42fc30`, `0x430980`, `0x430fb0`, AI graph and path finder `0x40dec0`–`0x40e360`; content scans `0x424aa0`–`0x424f20`, `VehicleType` `0x432660`–`0x432cd0`, `PackageType` `0x42a750`–`0x42a9d0` | ~60 | needs only `Cc.dll` loading and step 1; part of it exists in `src/engine` (AI graph) |
| 6 | Packages: `PackageBody` `0x42ae40`–`0x42b8d0`, pickup/drop choice `0x42aa20`–`0x42ad30`, `0x406600`; animated props `0x42b970`–`0x42bc80` | 25 | the vehicle's on-collide (`0x438e10`) already calls into them; the snapshots of [vehicle.md](vehicle.md) differ only there |
| 7 | AI drivers: `Driver` `0x40a610`–`0x40ac90`, the four kinds and their think methods, creation `0x41cbc0` | ~40 | needs 1–6; settle the AI nondeterminism of [replay.md](replay.md) first |
| 8 | Game modes: per-frame, enter and leave of modes 1–4 (`0x405280`–`0x407610`, render functions later) | 13 | needs 4–7; compare a whole race with `pxrec` |
| 9 | State machine glue: `0x419980`, `0x41aa20`, `0x41ab80`, state 2 `0x419f80`/`0x41bc10`, state 1 `0x419c30`/`0x41adc0` (needs the menus) | 8 | the frame of everything above |
| 10 | Presentation: camera `0x43a2b0`; the mode render functions; render frame `0x414960`; overlay `0x42e5f0`; skid marks `0x431ce0`–`0x432350`; menus `0x425330`, `0x4204b0`, `Menu`/`MenuItem` `0x4297f0`–`0x42a610`; frontend screens `0x417060`, `0x417be0`, `0x427fa0`–`0x429560` | ~90 | large and visual: checked by screenshots rather than replays |
| 11 | Replace, do not port, the platform layer behind the same call shapes: input devices `0x40fec0`–`0x4110d0` → SDL events (keep the event format that `0x41e680` and `0x41fa70` read); DirectSound `0x408590`–`0x40a540` → SDL audio behind `0x409350` & co.; CD audio `0x424fc0`–`0x425270` → the ripped tracks; AVI `0x43b1c0`–`0x43b480` → a decoder; Winsock links `0x401000`–`0x405280` → a UDP layer (IPX dropped) | ~150 | Windows APIs; only their observable behaviour matters |
| 12 | Settings and cheats `0x40e5b0`–`0x40f520` ([formats/pickupexpress-cfg.md](formats/pickupexpress-cfg.md)), `0x414090`; init `0x412490`, shutdown `0x4134a0`, constructor `0x411c40`; `WinMain` | ~45 | the outermost layer; written last, as the native program's own start-up |

The substitution build ([game-port.md](game-port.md)) lets any step run inside the original
game before its callers are ported, so the order is about what can be *checked*, not what
can run.

## Open questions

- **AI nondeterminism** ([replay.md](replay.md)): the think methods' outputs differ between
  recording and replay after identical physics. Until it is found, step 7 can only be
  checked with the AI's controls written back.
- **Purposes marked `?`** (57 of 620): mostly accessors whose field is not named yet, the
  2D/3D sound helpers around `0x409390`–`0x409590`, the camera mode helpers
  `0x43af50`–`0x43b0a0`, the in-race overlay `0x42e5f0`, the vehicle's slot 4 `0x435ee0`
  (9 KB, draws and drives engine sounds?), and slot 1 of the bodies (message handler?).
- **Network roles:** which of the two `NetHost` classes is IPX is inferred from its
  neighbours (`0x401240` has no socket-opening function of its own that we found); the
  message formats (`NETMSG_*`, `0x41e030`) are not decoded.
- **Extents of the 121 non-Ghidra functions** come from our flow pass; a function reached
  only through a table we did not see (a pointer computed at run time) would be inside a
  neighbour's range. The coverage check (code + tables + padding = `.text`) leaves no
  unexplained gap, but the split of one gap into two functions rests on the references.
- **Object sizes** not seen at a `new`: `SoundDevice` (base), `Driver` (abstract),
  `PhysicsBody` (abstract), the marker classes created inline (sizes from the inline
  `new`s: 0x14 / 0x20).
- The state-2 sub-states (`+0x29c`: 4 loading, 5 results, 8 championship end, 10 help,
  0xb–0xd …) are only partly named; the main-menu sub-states (`+0x298`) not at all.
- The `Game` object's 0x1698 bytes: the offsets used in this doc are known; most are not.

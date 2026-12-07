# `Pickup.exe` inventory, for porting

Every function of the PT-BR `Pickup.exe` (sha256 `d62ca4f0…ae6ae61`, built 2002-10-15),
grouped into areas, with the classes, the few global variables, the startup path and a
suggested porting order. Static analysis only (Ghidra 12.2 through REA, plus our own
disassembly pass), 2026-11-29; nothing here was observed running unless a linked doc says
so. A purpose that ends in `?` is a guess from the calls, strings and fields a function
touches; everything else is read from the code, at the level of one line.

**Updated 2026-12-02 with what the port found.** Every function has since been ported
from its assembly (`src/game`, [game-port.md](../port/game-port.md)), and the port's reading
corrects or completes many rows below. Rows the port changed name the source file that
has the detail; the sections [Game-mode rules](#game-mode-rules),
[Packages](#packages), [The AI drivers' behaviour](#the-ai-drivers-behaviour),
[Menus: the engine](#menus-the-engine), [Input events and keys](#input-events-and-keys),
[The `Game` object](#the-game-object) and the sub-state tables of
[the state machine](#the-state-machine-completed) are new.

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

The scripts that did this were one-off and are not in the repo (Python, standard library);
`tools/re/exe_inventory.py` (2026-12-07, for PUE1: [pue1-exe.md](../original/pue1-exe.md)) redoes
steps 1-2 for any release and finds the same 620 functions here;
the intermediate facts are in `analysis/pickup-exe/inventory/` (`build3.json`,
`dump.txt` one line per function, `small.txt` the short functions' assembly).

## Corrections to earlier notes

- **`0x401000`–`0x405280` is the network code**, not "small UI/animation classes" as
  [engine-timing.md](../engine/engine-timing.md#other-timer-uses) has it: four link classes (UDP and
  IPX, host and client) over Winsock, with receive threads, critical sections and
  acknowledged packets; the QPC calls there time packets for resends and timeouts.
- **State 3's per-mode functions:** `0x405ac0`, `0x407550`, `0x406910`, `0x4052f0` run when
  the game *leaves* state 3 (already corrected in engine-timing.md); the modes' *enter*
  functions are `0x4059a0`, `0x407440`, `0x406830`, `0x405280`, called from the state-3
  entry `0x41aa20`. Mode 4 is the **attract demo**: the main-menu frame `0x41adc0`, after a
  while idle, picks a random town, creates a `DemoAI` driver (`0x40bde0`) and requests
  mode 4 and state 2.
- **`AnimatedProp` is Formula Express's boost item**, not a scenery prop: the
  Formula Express marker loader `0x430980` turns each PKP0/PKP1 null into one (with a
  random package type's model), and the car's on-collide takes it (`src/game/package.h`).
  ANIMSF objects become `AnimRef`s, which only spin (`0x42e590`).
- **`0x4351b0` / `0x435200` are the car's forward and side speeds** (its velocity
  through the transposed rotation), not camera matrices (`src/game/camera.h`).
- **`0x42e5f0` draws the mini-map** with the packages, drop and fuel points and the cars'
  arrows, and the message box; there is no rear-view render. The gauges are the car's
  slot 4 `0x435ee0`.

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
| vehicle (ported) | 39 | 30,091 | 14 |
| camera | 9 | 3,624 | 0 |
| town, scene & markers | 57 | 14,197 | 4 |
| frame rendering, HUD & frontend screens | 17 | 33,387 | 0 |
| menus | 35 | 31,190 | 3 |
| input | 34 | 10,486 | 12 |
| sound (DirectSound) | 55 | 8,445 | 9 |
| CD audio & mixer (MCI) | 3 | 845 | 0 |
| AVI video | 5 | 968 | 0 |
| settings, records, unlocks & cheats | 41 | 6,987 | 0 |
| language file & strings | 5 | 990 | 0 |
| content lists (towns, vehicles, sponsors, packages, portraits) | 16 | 3,839 | 1 |
| game messages | 8 | 1,293 | 0 |
| multiplayer / network | 60 | 18,150 | 21 |
| skid marks (visual) | 7 | 2,170 | 0 |
| CRT helpers & import thunks | 51 | 1,092 | 23 |
| **total** | **620** | **233,129** | **121** |

"Not in Ghidra" counts the functions found only through vtables, pointers or jumps
(`source: vtable-only`). The vehicle is the class already ported
([vehicle.md](vehicle.md)); its functions are listed for completeness. Five functions
moved area with the port's reading (2026-12-02): the car's speeds `0x4351b0`,
`0x435200` from the camera to the vehicle, `0x42e590` from the camera to the town,
`0x40f7e0`, `0x40f8b0` from the game messages to the records; `inventory.json` keeps
the first assignment.

### Layout of `.text`

MSVC links object files in order, so the areas are mostly contiguous:

| Range | Area |
|---|---|
| `0x401000`–`0x405280` | multiplayer / network (four link classes) |
| `0x405280`–`0x408590` | game modes: enter, leave, per frame, render, for modes 4, 1, 3, 2 in that order |
| `0x408590`–`0x40a610` | sound (DirectSound devices, buffers, WAV loader) |
| `0x40a610`–`0x40e3e0` | AI drivers (base + four kinds), AI graph and path finder |
| `0x40e3e0`–`0x40f970` | portraits; `PickupExpress.cfg` (records, locks, entering a result into the records) |
| `0x40f970`–`0x40fec0` | game messages |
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
| `0x42a750`–`0x42bd20` | packages (types, pickup/drop choice, package body); Formula Express boost items |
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
| `0x42c870` | 99 | renderer selection dialog proc: each button posts WM_QUIT with its code, Cancel 0, gtSoftware 6, gtDirect3D 2, gtDirect3D2 3, gt3DFX 1 (`WinMain` also maps 5 to gtOpenGL, which this dialog never posts) (not in Ghidra) |
| `0x42c8f0` | 78 | window procedure: forwards to the game's message handler 0x414090, DefWindowProcA; WM_CLOSE posts WM_QUIT and returns 1 |
| `0x42c940` | 1099 | WinMain: renderer dialog unless -driver, FX_GLIDE_NO_SPLASH, srand(time), window class PickupExpressClass, new Game(0x1698), init, main loop (pump 0x4148f0, tick 0x419980, render 0x414960), shutdown |

### Main game object & state machine

| Address | Size | Purpose |
|---|---:|---|
| `0x411c40` | 2049 | Game constructor (0x1698): command-line options (windowed, cdrun, disablemusic, stdkeyboard, ...) |
| `0x412490` | 4067 | Game init (4 KB): renderer plugin LoadLibrary/GtOpenDevice, fonts, language, PickupExpress.cfg and locks, sound device, input devices, content scans, menus, camera, help text |
| `0x4134a0` | 3044 | Game shutdown (3 KB): free everything, mixer/CD volume restore, save config |
| `0x4147e0` | 260 | the log, which is the console's text (Ctrl+D): vsprintf into 0x100 bytes, the oldest of 256 lines (+0x708) freed and the rest moved down, the new line at +0x30c as "%02d%:%02d:%02d:%02d %s" with the game time (hours, minutes **% 24**, seconds, hundredths; msvcrt prints the stray `%:` as `:`); 14 callers. No debugger output ([cheats.md](../original/cheats.md#debug-words-keys-and-the-console)) |
| `0x419980` | 654 | per-frame tick: input, scheduler, input events, state machine (leave/enter/frame per state and mode) |
| `0x419c30` | 843 | state 1 (main menus) enter: menus, "Polling Servers" |
| `0x419f80` | 2608 | state 2 (screens between races) enter: by sub-state +0x29c: loading (town load, info image), results, ... |
| `0x41aa20` | 240 | state 3 (race) enter: reset players, zoom 35, camera shot 2, each driver's slot 3 (reset), the race menu (+0xb8 when connecting or a network client, +0xbc in a championship, else +0xb4), then the mode's enter (0x4059a0, 0x407440, 0x406830, 0x405280) (`src/game/states.h`) |
| `0x41ab80` | 533 | state 2 leave: by sub-state +0x29c (5 results: add points; 8 championship won: unlock items by difficulty, [below](#the-state-machine-completed); 11–13 drop the menu; 14 / 15 free the picture +0x11b8 / +0x11bc and drop the menu) |
| `0x41adc0` | 3663 | state 1 per frame (3.6 KB): menus, server polling, attract demo after idle (DemoAI, mode 4) |
| `0x41bc10` | 619 | state 2 per frame: wait/timers, CD track, go to state 3 |
| `0x41c5d0` | 453 | race order of the players with a car: finished ones (+0x48 > 0) by +0x48 ascending, then the rest by checkpoints passed +0x6c descending, ties by the distance to their next ring point +0x70 (`src/game/leaf.h`) |
| `0x41c830` | 23 | game: next player (list +0x1230, next +0x4; 14 callers) |
| `0x41c880` | 23 | game: next computer driver (list +0x1238, next +0x7c) |
| `0x41c8a0` | 22 | game: next character (portrait list +0x1244) |
| `0x41c8c0` | 23 | game: next vehicle type (list +0x124c) |
| `0x420340` | 360 | Game +4 slot 0: loading progress callback (percent and text on +0x12d8), pumps messages, ticks and renders a frame (vtable-only) |

Also 27 small functions (accessors, destructors, helpers; see `inventory.json`): `0x412450`, `0x41a9f0`, `0x41ab20`-`0x41ab7f` (3), `0x41c460`-`0x41c5ca` (5), `0x41c7a0`, `0x41c850`, `0x41c8e0`-`0x41cbb6` (14), `0x4247e0`. From the port: `0x41c460` / `0x41c470` / `0x41c490` request a state, sub-state 1 and sub-state 2 (the two sub-state requests also re-request the current state, so it is entered again); `0x41c4b0`, `0x41c540`, `0x41c7a0` rank the players by money +0x4c, by +0x48 and by championship points +0x54 (`0x41c7a0` then overwrites +0x54 with 300 / 150 / 100 / 0 by rank); `0x41c850` next human; `0x41c8e0`–`0x41cb60` iterate, count and find (by index or name) the towns, characters, vehicle types and package types, and count the package types not in use (+0x1274); `0x41a9f0` inits a 0x50-byte message with a town name at +0x10; `0x412450` is the destructor (shutdown, then frees the -language and -driver strings); `0x4247e0` the race time, from the table `0x43d880`.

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
| `0x411500` | 87 | PhysicsBody slot 5: place the body from a 0x48-byte spawn record (position and room, rotation, velocity); nothing for null (vtable-only) |
| `0x411560` | 215 | PhysicsBody slot 10: bounding sphere (PhSphere) (vtable-only) |
| `0x411640` | 84 | PhysicsBody slot 18: move by a vector (SetPosAndTracePortals) (vtable-only) |
| `0x4116a0` | 3 | shared virtual: no-op (ret 8) (vtable-only) |
| `0x4116b0` | 3 | shared virtual: no-op (ret 4) (vtable-only) |
| `0x4116c0` | 378 | PhysicsBody slot 16: world contact response (CcConstraint loop) (vtable-only) |
| `0x41cdd0` | 224 | game clock reset (QPF/QPC), engine-timing.md |
| `0x41ceb0` | 1472 | scheduler tick: 10 us clock, fixed-step and variable tasks, overrun clamp (engine-timing.md) |
| `0x42b970` | 200 | AnimatedProp (Formula Express boost) constructor (MakeInstance of the blueprint, PhysicsBody base; model hidden, not available) |
| `0x42ba40` | 7 | shared virtual: PhysicsBody slot 7, a pointer to the position at +0xc0 (vtable-only) |
| `0x42ba50` | 111 | AnimatedProp scalar deleting destructor (DeleteHierarchy) |
| `0x42bac0` | 321 | AnimatedProp slot 2: 100 Hz update: falls (v.y −= 0.1·dt) until a ray finds the ground, spins 2·dt about y; the same code as a lying package's (vtable-only) |
| `0x42bc10` | 107 | AnimatedProp slot 3: per-frame visual update (NotifyChange) (vtable-only) |
| `0x42bc80` | 83 | AnimatedProp slot 1: game message 0x15 (taken) plays a sound (vtable-only) |
| `0x42bce0` | 29 | boost taken (from the car's on-collide 0x438e10): model hidden, +0xf4 available = 0 |
| `0x42bd00` | 29 | boost shown and available again; Formula Express's frame calls it for a random unused one every 6 s |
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
| `0x405ac0` | 261 | mode 1 leave: championship points by **fuel efficiency** (300/150/100 by rank, [rules](#game-mode-rules)), unload town, camera reset, 640x480 |
| `0x405bd0` | 566 | mode 1 per frame: race clock, AI think calls, packages, end of race ([rules](#game-mode-rules)) |
| `0x405e10` | 2023 | mode 1 render: scene, HUD (3D direction marker, clock "%02d:%02d", money ranking) |
| `0x406600` | 546 | Delivery: create a package (by name, or the next of a shuffled bag of types) at a random free pickup point, with a random drop point and its reward ([Packages](#packages)) |
| `0x406830` | 211 | mode 3 (Thunder Race) enter |
| `0x406910` | 67 | mode 3 leave: unload town, camera reset |
| `0x406960` | 887 | mode 3 per frame: bomb timer, AI think calls, end of race |
| `0x406ce0` | 1880 | mode 3 render: scene and HUD ("%s (%02d:%02d)") |
| `0x407440` | 263 | mode 2 (Formula Express) enter |
| `0x407550` | 183 | mode 2 leave: unload town, camera reset |
| `0x407610` | 1135 | mode 2 per frame: laps/checkpoints, AI think calls, end of race |
| `0x407a90` | 2811 | mode 2 render: scene and HUD (laps "%s %d/%d", lap times) |

#### Game-mode rules

From the port (`src/game/gamemodes.h`, `modes.h`; times in the game's 10 µs ticks):

- **Race time** (`0x4247e0`): the option +0x116c picks 90, 180, 300, 450 or 600 s
  (`0x43d880`); Thunder Race uses a quarter of it plus 30 s, rounded down to whole 30 s.
- **Delivery Express (mode 1):** the clock runs down; below 0 s the cars stop; half a
  second past zero a one-second end timer starts, then the results (state 2 sub-state 5).
  The last 10 s beep. Packages: [Packages](#packages). **Points** (`0x405ac0`, on leaving):
  each player with a car scores 10,000 − 10,000 / *rate* × (fuel burnt / distance
  driven), the car's +0x112c over its odometer +0x1130 (0 when it has not moved), *rate*
  being the vehicle type's fuel-burn factor (+0x68, the same one the vehicle's update
  burns fuel with, [vehicle.md](vehicle.md)); the players are ranked by that score and get
  300 / 150 / 100 / 0. So the championship points of a Delivery Express race reward fuel
  efficiency, not money (the "Bonus" seen on XP, [pickup-standalone.md](../port/pickup-standalone.md)).
  A player without a car keeps whatever +0x54 held, which the constructor never sets.
- **Formula Express (mode 2):** phases (+0x1130) 1 the start, cars held for 5 s; 2 racing
  until every human has finished; 3 for 4 s; 4 a 3 s end timer, then the results (state 2
  sub-state 6). A checkpoint counts when the car passes its next ring point (the dot
  product with the point's direction turns negative); a lap at the town's first ring
  point +0x1dc; finished after +0x1178 laps with the clock as its time (+0x48). A player
  who has not finished gets an extrapolated time, or 0x24004b18 with no checkpoint. Boost
  items: the first after 2 s, then a random unused one every 6 s; taking one sets the
  car's +0x12c to 500,000 ticks (5 s).
- **Thunder Race (mode 3):** the first bomb after 5 s goes to a random car (`rand() %`
  the town's cars) with the race time on it (message 0x1d); its holder's +0x48 runs down
  and +0x58 up. It passes to a car the holder hits once held for more than 5 s. At zero
  the holder's car is deleted (message 0x13) and the next bomb comes 6 s after. The race
  ends 4 s after at most one player still has a car (cars stop below 2 s), back to the
  menus (state 1 sub-state 3): Thunder Race has no results screen.
- **The attract demo (mode 4):** 80 s (endless with +0x1168), then the title; camera shots
  2 → 5 → 3 → 6 (15 s, a point that sees the car) → 2, 5 s each; only the first driver
  thinks. Leaving deletes every player (list +0x1230).

### Players & spawning

| Address | Size | Purpose |
|---|---:|---|
| `0x41d470` | 2885 | the handler of game messages with no target object (types 1–29: players joining and leaving, chat, options, race start, a car's creation and spawn, ...); type 7 (re)spawns a car: Formula Express at the previous ring point, else the spawn point farthest from all cars, else a random one ("Creating Vehicle %s, %s", "Error, no spawn points") (`src/game/player.h`) |
| `0x42bd20` | 435 | Player constructor (0x7c, "Player 0") |
| `0x42bee0` | 3 | shared virtual: return 0 / false (vtable-only) |
| `0x42bef0` | 30 | Player scalar deleting destructor |
| `0x42bf10` | 180 | Player destructor body (free names) |
| `0x42bfd0` | 430 | Player: apply a player-info message (types 4/5: flags, name, character, vehicle type) |
| `0x42c180` | 20 | Player: is the local player (game+0x12dc) |
| `0x42c1a0` | 59 | Player: is run on this machine: the local player, or a computer driver unless this machine is a network client |
| `0x42c1e0` | 11 | Player: +0x48 > 0 (Formula Express: finished; Thunder Race: holds the bomb) |
| `0x42c1f0` | 70 | Player: set +0x48 and send message 8 |
| `0x42c240` | 13 | Player: name or "[N/A]" (17 callers) |
| `0x42c250` | 17 | Player: character name (+0x3c, its +0xc) or "[N/A]" |
| `0x42c270` | 17 | Player: vehicle type name (+0x40, its +0x14) or "[N/A]" |
| `0x42c290` | 148 | Player: change the character by name and broadcast |
| `0x42c330` | 148 | Player: change the vehicle type by name and broadcast |
| `0x42c3d0` | 149 | Player: change name and broadcast |
| `0x42c470` | 124 | Player: restart the car (0.0 now / 1.0 arm countdown), vehicle.md |
| `0x42c4f0` | 122 | Player: broadcast player info |
| `0x42c570` | 111 | Player: money message (0x1c), vehicle.md |
| `0x42c5e0` | 82 | HumanPlayer constructor |
| `0x42c640` | 87 | HumanPlayer scalar deleting destructor |

Player fields (from the port, `src/game/player.h`, `gamemodes.h`, `ai.h`):

| Offset | Meaning |
|---|---|
| +0x04 / +0x08 | links in the game's list +0x1230 (sorted by id) |
| +0x0c | link in a ranking (`0x41c4b0` & co.) |
| +0x14 | the game |
| +0x18 / +0x19 / +0x1a / +0x1b | computer driver / human / ready / left out of rankings (bytes) |
| +0x1d | the local player: name, character and vehicle come from the settings and are saved back by the destructor |
| +0x28 | name |
| +0x2c / +0x2d / +0x30 | restart pending / done / countdown (ticks) |
| +0x34 | id (1–255) |
| +0x3c / +0x40 / +0x44 | character / vehicle type / the car |
| +0x48 | Formula Express: finish time; Thunder Race: the bomb's time left |
| +0x4c | money (float) |
| +0x50 | the local player's money added up over the races (state 2 sub-state 6 adds +0x4c; float; saved with a championship as the settings' +0x18) |
| +0x54 | championship points of the race (not set by the constructor) |
| +0x58 | Thunder Race: how long the bomb has been held |
| +0x5c / +0x60 / +0x64 / +0x68 | Formula Express: laps / current lap time / last lap / best lap (+0x64 not set by the constructor) |
| +0x6c / +0x70 | checkpoints passed / the next ring point |
| +0x74 / +0x78 | the car's room, now and before |
| HumanPlayer +0x7c / +0x80 | links in the game's list +0x1234 |
| Driver +0x7c / +0x80 | links in the game's list +0x1238 |

Slots 1 and 2 of the `Player` vtable are type tests: slot 1 returns `this` for a computer
driver, slot 2 for a `HumanPlayer`.

### Packages & delivery

| Address | Size | Purpose |
|---|---:|---|
| `0x42a750` | 219 | PackageType constructor: CcWorld, Packages\%s\Textures |
| `0x42a830` | 30 | PackageType scalar deleting destructor |
| `0x42a850` | 182 | PackageType destructor body |
| `0x42a910` | 178 | PackageType slot 1: load Packages\%s\%s.ccf and textures (vtable-only) |
| `0x42a9d0` | 71 | PackageType slot 2: spawn a PackageBody (new 0x120) |
| `0x42aa20` | 252 | Delivery: count the free pickup points that take a package type (allow/deny lists, markers.md) |
| `0x42ab20` | 257 | Delivery: the n-th of those pickup points |
| `0x42ac30` | 252 | Delivery: count the drop points that take a package type |
| `0x42ad30` | 257 | Delivery: the n-th of those drop points |
| `0x42ae40` | 412 | PackageBody constructor (MakeInstance, PhysicsBody base, at a pickup point) |
| `0x42afe0` | 127 | PackageBody scalar deleting destructor |
| `0x42b060` | 35 | PackageBody: seconds since pickup (game time − +0x100, or 0 before) |
| `0x42b090` | 35 | PackageBody: seconds since delivery (game time − +0x104, or 0 before) |
| `0x42b0c0` | 1170 | PackageBody slot 2: 100 Hz update (follow the carrier, drop, deliver, messages) (vtable-only) |
| `0x42b560` | 338 | PackageBody slot 3: per-frame visual (bobbing, NotifyChange) (vtable-only) |
| `0x42b6c0` | 389 | PackageBody slot 1: game messages 0x15 picked up by the car whose id is at +0x10; 0x16 delivered, the reward at +0x14 added to the carrier's money (vtable-only) |
| `0x42b850` | 115 | PackageBody: picked up by a car (from the car's on-collide 0x438e10) |
| `0x42b8d0` | 152 | PackageBody: detach from its carrier |

#### Packages

From the port (`src/game/package.h`, `package.cpp`, `gamemodes.h`):

- **Type:** a package is created by name, or else is the next type from a shuffled bag
  of the non-special types (game +0x1274 array, +0x1270 count, +0x126c cursor), refilled
  with `rand()` when empty. The pickup and drop points are then picked with
  `rand() % count` among the points that qualify.
- **Qualifying points:** a pickup point is free when no lying package is within 1 m of
  it; a point takes a type when its allow list has it and its deny list does not. PKP1
  lists come from `Towns\<t>\town.pnt` when that file exists.
- **Timing (Delivery Express, `0x4059a0`, `0x405bd0`):** at the start one "Aftonbladet"
  package per player, and the first random package after rand/32767 × 30 s; then, each
  time the timer runs out, a new package if the town holds fewer than the game's +0x1174,
  and the next timer 1–5 s at random (`rand()` is called whether or not a package was
  created).
- **Reward:** the straight-line distance from the pickup point to the drop point,
  truncated, rounded down to tens, at least 10. Delivery happens within 5 m of the drop
  point (marker slot 1 `0x430970` returns 5.0); the reward is added to the carrier's money
  (+0x4c, message 0x16) and the package is removed 2 s later.
- **Capacity:** the vehicle type's +0x48; special packages ignore it.
- **Special types** (PackageType +0x11, the "aftonbladet" folder): touching one sets the
  car's +0x160, and the package delivers itself 2.5 s after pickup with reward 0. Init
  fails when there are no package types besides this one. The car's +0x160 bit 0 decides
  whether the mini-map is shown in Delivery Express and which packages the AI goes for.

### AI drivers & path finding

| Address | Size | Purpose |
|---|---:|---|
| `0x40a8c0` | 593 | AI driver setup: random character and vehicle type, name (rand, strdup) |
| `0x40ab20` | 367 | Driver slot 5: the car hit a wall polygon (point at +0x74..+0x7c): when nearly stopped (\|v·forward\| < 5.6) and the hit is more ahead or behind than to the side, bumped (+0x8c) and manoeuvre 1 (vtable-only) |
| `0x40ac90` | 285 | Driver slot 6: the car hit another car: closing under 1.389 m/s, bumped; over 4.167 m/s with the horn timer at 0, the horn and a timer of `rand()/1000000·1e-5 + 5` s (the integer division makes it 5 s, but `rand()` is still called) (vtable-only) |
| `0x40ae60` | 3963 | ThunderRaceAI think (slot 4, 4 KB): path following, PhLine look-ahead, sets the car controls 0x433b00..0x433bf0 (vtable-only) |
| `0x40be80` | 182 | DemoAI setup: random car and name |
| `0x40bf40` | 2232 | DemoAI think (slot 4, 2.2 KB): path following for the attract demo (vtable-only) |
| `0x40c910` | 209 | DeliveryAI: the nearest lying package of a kind the car takes (type +0x11 against the car's +0x160) |
| `0x40c9f0` | 617 | DeliveryAI: choose next target (pickup, drop or fuel point; rand) |
| `0x40cc80` | 2371 | DeliveryAI think (slot 4, 2.4 KB): route on the AI graph, look-ahead traces, controls (vtable-only) |
| `0x40d660` | 2140 | FormulaAI think (slot 4, 2.1 KB): follow the AI points, controls (vtable-only) |
| `0x40e060` | 175 | AI graph: link two nodes (edge 0xc, "AiGraph_Link" in markers.md) |
| `0x40e110` | 184 | PathFinder: shortest paths (Dijkstra) from one node over the whole graph |
| `0x40e1d0` | 322 | PathFinder: build all-pairs next-hop table ("PathFinder: m_nPositions", "Sok fran") |
| `0x41cbc0` | 523 | create the AI drivers for the game mode (mode 1 DeliveryAI 0xb8, 2 FormulaAI 0xb0, 3 ThunderRaceAI 0xc8): at most the game's +0x1170 drivers and 6 players; send player messages |

Also 29 small functions (accessors, destructors, helpers; see `inventory.json`): `0x40a610`-`0x40a8bd` (8), `0x40adb0`-`0x40ae5d` (3), `0x40bde0`-`0x40be73` (3), `0x40c800`-`0x40c910` (3), `0x40cc60` (DeliveryAI: a new goal unless refuelling), `0x40d5d0`-`0x40d659` (3), `0x40dec0`-`0x40e05c` (6), `0x40e320`-`0x40e3d9` (2).

#### The AI drivers' behaviour

From the port (`src/game/ai.h`):

- **Manoeuvres** (+0x88): 1 decide, 2 drive, 3 full-lock turn, 4 back away for 1 s,
  5 brake for 0.8 s.
- **DeliveryAI** goals, in order: fuel if fuel ≤ 20, money ≥ 100 and more than 40 s
  left; the drop points of the packages it carries; the nearest package (`0x40c910`) if
  not full and more than 30 s left; else a random pickup point. Routes on the AI graph
  with look-ahead line tests.
- **FormulaAI:** steers at the AI points inside a cone towards the current or next
  checkpoint; target speed 36.1 m/s, 1.2× with a boost.
- **ThunderRaceAI:** with the bomb, chases the nearest car (a human's counts as 1.5×
  nearer); without it, flees for 15 s after last seeing the bomb's car, then wanders to
  random nodes.
- **DemoAI:** drives to random pickup points; picks a new one after 6 s within 7 m of
  the same spot.
- **Memory the original never sets:** ThunderRaceAI +0xa0..+0xb8 (its first think
  compares +0xb8 before writing it, `0x40b0c6`) and DemoAI +0xac..+0xb4 (compared with
  the car on the first think). Their values are whatever the heap held, so the
  behaviour can depend on earlier allocations; the port allocates the drivers the same
  way (`operator new`, not zeroed). See [replay.md](../dev/replay.md).

### Vehicle (ported)

| Address | Size | Purpose |
|---|---:|---|
| `0x432d10` | 2430 | Vehicle constructor (vehicle.md "Construction") |
| `0x433690` | 47 | Vehicle slot 8: orthonormalised rotation |
| `0x4336c0` | 33 | Vehicle slot 11: velocity (+0x120c) (vtable-only) |
| `0x4336f0` | 30 | Vehicle scalar deleting destructor |
| `0x433710` | 369 | Vehicle destructor body |
| `0x433890` | 621 | Vehicle: apply a network state: time, flags, fuel (byte × 0.5), +0x112c / +0x1130, steering, room by id, a smoothing correction (+0x113c / +0x1140), rigid body, controls |
| `0x433b00` | 75 | Vehicle: set throttle +0x104 (from AI and input) |
| `0x433b50` | 75 | Vehicle: set brake +0x108 |
| `0x433ba0` | 75 | Vehicle: set digital steering left +0x10c |
| `0x433bf0` | 75 | Vehicle: set digital steering right +0x110 |
| `0x433c40` | 75 | Vehicle: set analog steering +0x114 (clock tick, input) |
| `0x433c90` | 75 | Vehicle: set throttle/brake axis +0x118 (input) |
| `0x433ce0` | 39 | Vehicle: clear the controls +0x104..+0x118 |
| `0x433d10` | 75 | Vehicle: set camera zoom in +0x11c |
| `0x433d60` | 75 | Vehicle: set camera zoom out +0x120 |
| `0x433db0` | 112 | Vehicle: horn on (message 3 unless already playing, +0x15b = 1) or off |
| `0x433e20` | 21 | Vehicle: is the player car (game+0x12e0 == this) |
| `0x433e40` | 252 | Vehicle slot 6: position (CcPosition) (vtable-only) |
| `0x433f40` | 477 | Vehicle slot 9: OBB (vtable-only) |
| `0x434120` | 267 | Vehicle slot 20: the box of the mass block (record +0x90 half extents, position +0x1190) (vtable-only) |
| `0x434230` | 389 | Vehicle slot 10: bounding sphere (vtable-only) |
| `0x4343c0` | 421 | Vehicle slot 5: spawn (vehicle.md) (vtable-only) |
| `0x434570` | 3065 | Vehicle slot 3: per-frame visual update (wheels, shadow, skid marks) (vtable-only) |
| `0x435170` | 60 | float colour to 0x00RRGGBB (the model's ambient light from the ground colour under the car) |
| `0x4351b0` | 74 | Vehicle: forward speed (slot 11's velocity through the transposed rotation) |
| `0x435200` | 74 | Vehicle: side speed (the same) |
| `0x435250` | 3216 | Vehicle slot 2: 100 Hz update (vehicle.md) (vtable-only) |
| `0x435ee0` | 9176 | Vehicle slot 4 (9 KB), the per-frame pass from the render frame: debug AI-path lines (game +0x12c1); engine, horn, skid, scrape and crash sounds; name tags; Thunder Race's bomb icon; Delivery Express's package icons; the speedometer and odometer, and in Delivery Express the average and fuel gauges with the low-fuel blink and beep. Calls `rand()` once per frame whenever the car's crash sound is not playing (`src/game/vehicle.h`) (vtable-only) |
| `0x4382c0` | 126 | Vehicle slot 1: game messages 3 (horn) and 0x12 (network state, applied through 0x433890 only if newer by the time at +0x1120) (vtable-only) |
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
| `0x42e590` | 96 | spin the town's ANIMSF objects about y by the game time (SetAxisRotation); town code called from the render frame |
| `0x43a2b0` | 3189 | chase camera of the player car (3.1 KB): modes, collision trace, FOV, room |
| `0x43af50` | 79 | vector: rotate |
| `0x43afa0` | 31 | vector: += |
| `0x43afc0` | 67 | vector: plus |
| `0x43b010` | 67 | vector: minus |
| `0x43b060` | 61 | vector: negate |
| `0x43b0a0` | 67 | vector: scale |

(`0x4351b0` / `0x435200`, listed here before, are the car's speeds: see the vehicle.)

The camera shots (game +0x12a8; `src/game/camera.h`): 0, 1, 2 chase cameras at different
heights and distances, eased towards their target; 3 stays where it is; 4 five units
towards −x; 5 circles the car; 6 a fixed eye at +0x12b4 (the C key cycles 0–5, so only
the code reaches 6). The overhead view (+0x12ae, the FILME password) puts the eye above
the car at the zoom height +0x12b0, looking down. Looking back (+0x12ad against +0x12ac)
mirrors the eye through the target; there is no rear-view render. A BSP line test pulls
the eye to 0.98 of the hit; the field of view is 70°. `GameCamera` adds no fields to
`CcCamera`.

### Town, scene & markers

| Address | Size | Purpose |
|---|---:|---|
| `0x424a00` | 152 | load the selected town: clock reset, scene load 0x42d500, unload previous |
| `0x42ceb0` | 1386 | Town constructor: Towns\%s\%s-%s.tcfg, preview and icon textures, CcWorld |
| `0x42d440` | 185 | Town destructor body |
| `0x42d500` | 1740 | Town: load the scene (.ccf, backdrop, arrow/direction/pyramid, BSP) and the markers for the game mode |
| `0x42dbe0` | 744 | Town: unload the scene, markers and textures |
| `0x42e250` | 26 | town: next package body (list +0x18c) |
| `0x42e270` | 769 | Town slot 2: per-frame update: ages the skid marks and frees the oldest past 100 segments; the Delivery Express tutorial's steps (+0x78 step, +0x7c timer) (vtable-only) |
| `0x42fc30` | 3392 | load the Delivery Express markers (ANIMSF, SPWN, AIP0, FUEL, PKP0/1, DRP0/1) and build the AI graph (markers.md) |
| `0x430980` | 1582 | load the Formula Express markers (AIP0, SPWN, ANIMSF); each PKP0/PKP1 null becomes a boost item (`AnimatedProp`) with a random package type's model |
| `0x430fb0` | 1385 | load the Thunder Race markers (AIP0 graph, SPWN, ANIMSF) |
| `0x4315d0` | 14 | marker: position (node +0x84), 10 callers |
| `0x431680` | 220 | spawn: distance from a spawn point to the other cars |
| `0x4317f0` | 112 | PickupPoint scalar deleting destructor |
| `0x431920` | 236 | DropPoint constructor (MakeInstance of the marker model, lists) |

Also 42 small functions (accessors, destructors, helpers; see `inventory.json`): `0x429860`-`0x4298a9` (2), `0x42d420`, `0x42ded0`-`0x42e247` (19), `0x430970`, `0x431520`-`0x4315cd` (4), `0x4315e0`-`0x43167e` (2), `0x431760`, `0x431860`-`0x431916` (2), `0x431a10`-`0x431cde` (10). From the port: `0x430970` is marker slot 1, the drop radius 5.0; the marker destructors are `0x431520` (base), `0x431630` SpawnPoint, `0x431c90` FuelPoint, `0x431c40` AiPoint, `0x4317f0` PickupPoint, `0x431a10` DropPoint, `0x4315e0` AnimRef; `0x431b00` / `0x431b10` / `0x431b20` show, hide and animate a drop point's arrow.

The town's lists and fields (`src/game/town.h`): +0x184 cars, +0x188 bodies, +0x18c
packages, +0x194 boost items, +0x19c AnimRefs, +0x1a4 spawn points, +0x1ac pickup points,
+0x1b4 drop points, +0x1bc AI points, +0x1c4 fuel points, +0x1dc the Formula Express ring's
head, +0x1e0 / +0x1e4 the skid segments' count and list, +0x1e8 the skid projector; +0x11c
the AI graph, +0x120 the town's number (Country 1 … UpnDown 5), +0x124..+0x13a the
mini-map's offset, scale and flags, +0x134 its CD track, +0x13c the far clip, +0x140 the
fuel price, +0x78 / +0x7c the message box's kind (1–6) and time left. AiPoint: +0x10 /
+0x14 links in the ring, +0x18 its boost items. DropPoint: +0x14 the bob phase, +0x18 the
arrow.

### Frame rendering, HUD & frontend screens

| Address | Size | Purpose |
|---|---:|---|
| `0x414960` | 9862 | render a frame (9.8 KB): per state, scene + HUD, menus, console ("Console Active", "FPS: %.3f"), debug overlays; restarts the CD track when MCI reports it stopped ([below](#the-frame)) |
| `0x417000` | 79 | CcColorFltA to ARGB |
| `0x417050` | 11 | store a CcColorInt word, 8 callers |
| `0x417060` | 2944 | render state 1 (main menus): background, AVI preview frames, menu, info panels |
| `0x417be0` | 7512 | render state 2 screens (7.5 KB): results, championship tables, loading %, connecting, help text scroll (0x443b20), credits (0x44d760) |
| `0x41beb0` | 1452 | set the screen mode (device SetMode, CcCamera::SetWindow/SetCentre, image conversion), renderer-plugin.md |
| `0x427fa0` | 222 | frontend: the header strip (textures top1–3, 256 + 256 + 128 × 215, at y = game +0x54) |
| `0x428080` | 890 | frontend: draw the player list with names and portraits |
| `0x428400` | 313 | frontend: the time-limit line "%s: %02d:%02d" (string 0x46; Thunder Race 0x47) |
| `0x428540` | 337 | frontend: the player's name being typed, with the cursor "%s_" |
| `0x4286a0` | 304 | frontend: the character's portrait panel |
| `0x4287d0` | 492 | frontend: the sponsor panel (image and blinking link text 0x82) |
| `0x4289c0` | 2056 | frontend: draw the vehicle selection panel (capacity icons, "Vehicle: %s") |
| `0x4291d0` | 908 | frontend: draw the town selection panel ("Town: %s") |
| `0x429560` | 349 | frontend: the time limit with a blinking colon "%02d:%02d" |
| `0x42e5f0` | 5377 | the town's overlay (5.3 KB), only for the current town and with the HUD shown (+0x161d): the mini-map in the bottom-right corner (in Delivery Express only while the car's +0x160 bit 0 is set) with the lying packages (younger than 1.5 s: the package's icon in a column at the right edge, flying to its map point in the last 0.5 s; older: a dot), the carried packages' drop points (pulsing for 5 s after pickup), the fuel points (blinking when fuel +0x1128 is below 10), each car's arrow turned to its heading with the player's name (Thunder Race: the others only while the local player has the bomb); the message box (town +0x78 kind 1–6, +0x7c time left) with lines to its targets, strings 0x5d–0x6d (`src/game/hud.h`) |
| `0x42fb10` | 279 | overlay: a world point to mini-map screen coordinates (the town's +0x124..+0x13a offset, scale, negate and swap flags; halved in the small layout; anchored at the map's bottom-right corner) |

#### The frame

`0x414960` in order (`src/game/render.cpp`), nothing unless the window is active (+0x25)
and the device ready (+0x26):

1. The town's ANIMSF objects spin (`0x42e590`); each body's slot 3; slot 2 of the four
   network links (+0x10b8, +0x10bc, +0x10b0, +0x10b4).
2. Unless a state change is pending (+0x284), the state's screen: 1 `0x417060`,
   2 `0x417be0`, 3 the mode's render.
3. The debug boxes (+0x12f4); each body's slot 4, then the town's overlay `0x42e5f0`.
4. In state 3: when paused, the pause text (string 0x6f, scale 4); the pause menu
   (260 × 120, centred).
5. The debug texts ("Current Location - Pos: %.3f %.3f %.3f, Room: %s", "Player %d - Id:
   %08x, Name: %s - VehicleType: %s", one "%s (%d/%d) %s" line per sound, "Item %08x -
   Pos …"), the console, the FPS graph (200 samples at +0x12fc).
6. The countdown text (+0x2c9); the black fade (+0x1124..+0x112c).
7. With a joystick (+0x70) and the setting "the joystick steers", the wheel's force
   feedback `0x4110d0` from the car's side and forward speeds.
8. The sound listener at the camera, the sound update, `Present` (unless +0x27), and the
   CD track restarted (`0x425150`) when MCI reports it stopped (0x20d).

### Menus

| Address | Size | Purpose |
|---|---:|---|
| `0x4204b0` | 16882 | Game slot 0: menu action handler (17 KB): every menu choice (game mode, town, car, network TCP/IP or IPX, resolution, difficulty, sponsor link via ShellExecute, quit) (vtable-only) |
| `0x425330` | 8968 | build all menus (9 KB): Main, Express, Bomb, Stunt, Championship, Client, Server, in-game, Save, Retry, Continue, Quit, Globalfun |
| `0x427640` | 1883 | load the menu graphics: the arrows Up/Down/Left/Right and their pressed variants, the images Back, Info, Info-help, Info-gfun, DarkInfo, Info-miljo, Border, matare, about 30 textures |
| `0x4296c0` | 141 | frontend: free the intro AVI and its texture, image and sound |
| `0x4297f0` | 101 | server-list entry destructor body |
| `0x4298b0` | 288 | Menu constructor: font150, menu sounds |
| `0x4299d0` | 101 | Menu scalar deleting destructor |
| `0x429a40` | 436 | Menu: draw items |
| `0x429c00` | 8 | Menu: deactivate |
| `0x429c10` | 13 | Menu: activate / reset selection |
| `0x429c20` | 582 | Menu: handle a key (up/down/left/right/enter/esc) |
| `0x429fb0` | 118 | Menu: select previous item (sound) |
| `0x42a030` | 118 | Menu: select next item (sound) |
| `0x42a0b0` | 48 | Menu: right: action 4 to the item's target, Select.wav if its +0x22 is set (left is inline in `0x429c20`) |
| `0x42a0e0` | 77 | Menu: the previous item (from the last for null; with `any` = 0 the first one the cursor can stop on) |
| `0x42a130` | 59 | Menu: the next item (likewise) |
| `0x42a170` | 170 | MenuItem constructor |
| `0x42a220` | 30 | MenuItem scalar deleting destructor |
| `0x42a240` | 139 | MenuItem destructor body |
| `0x42a2d0` | 18 | MenuItem: is selected (the root menu's +0x50 is this item) |
| `0x42a2f0` | 54 | MenuItem: set text (strdup) |
| `0x42a330` | 21 | MenuItem: text width |
| `0x42a350` | 41 | MenuItem: text height |
| `0x42a380` | 24 | MenuItem: set the target: object +0x28, action id +0x2c, data +0x30 |
| `0x42a3a0` | 98 | Menu: find item by name (stricmp) among the children, then one level deeper only |
| `0x42a410` | 92 | MenuItem slot 5: draw text |
| `0x42a470` | 106 | MenuItem kind 2 constructor |
| `0x42a4e0` | 69 | MenuItem kind 2 slot 5: draw |
| `0x42a530` | 32 | MenuItem kind 3 (submenu) constructor |
| `0x42a550` | 10 | MenuItem kind 3 slot 1: Enter goes to the first child (vtable-only) |
| `0x42a560` | 32 | MenuItem kind 4 (back) constructor |
| `0x42a580` | 4 | shared virtual: MenuItem slot 2, returns the parent: Esc for every kind, and kind 4's Enter (vtable-only) |
| `0x42a590` | 64 | MenuValueItem constructor |
| `0x42a5d0` | 55 | MenuValueItem scalar deleting destructor |
| `0x42a610` | 308 | MenuValueItem slot 5: draw "%s = %s" |

#### Menus: the engine

From the port (`src/game/menu.h`, `menu.cpp`):

- **Item kinds:** `MenuItem` (0x44) a selectable line; kind 2 (0x48) a title: not
  selectable, its own colour at +0x44, a tab is a line break, height = lines × line
  height; kind 3 (0x44) a submenu (Enter goes to the first child); kind 4 (0x44) back
  (Enter goes to the parent); `MenuValueItem` (0x48) a value at +0x44, drawn "%s = %s"
  when selected and "%s   %s" otherwise.
- **MenuItem fields:** +0x04..+0x14 links (parent, children, siblings); +0x18 selectable,
  +0x19 disabled, +0x1a hidden; +0x1c text; +0x20 / +0x21 / +0x22 play the sound on
  Enter / Esc / left-right; +0x24 fixed height; +0x28 / +0x2c / +0x30 target object, action
  id, data; +0x34..+0x40 x, y, w, h + 1 from the last layout.
- **Menu fields (0x88):** +0x44 shown, +0x45 centred, +0x48 / +0x4c the mouse position,
  +0x50 the cursor (the selected item), +0x60 the font (font150), +0x64 line height (the
  tallest of characters 1–255); colours selected 0xfff78727, normal white, disabled
  0x3fffffff, titles 0xff69aaa2 (the Server menu's 0xffff0000); sounds +0x78..+0x84
  (Select, Enter, Exit, Error).
- **Actions** sent to the target's slot 0 (the game's menu action handler `0x4204b0`):
  1 Enter, 2 Esc, 3 left, 4 right, 5 up, 6 down, 7 focus, 8 about to draw (the handler
  draws the item's panel then).
- **Layout** (`0x429a40` x, y, width): only the cursor's siblings are drawn; each item at
  x, or centred in the width (the Quit and Globalfun menus); y steps by the item's height
  + 1; text at (x + 3, y + 1).
- **Placement:** state 1 at the rectangle +0xd4..+0xe0; the pause menu (w/2 − 130, h/2 −
  60, 260 × 120); state-2 sub-states 11–13 (w/2 − 200, h/2 − 100, width w/2 + 200), 14 (0,
  h/2 + 10, w − 375), 15 (0, below text 0x7f, w − 360).
- **Keys** (`0x429c20`): DIK Esc, Return, keypad Enter and the arrows, or the same VK
  codes; mouse moves only update the stored position. Esc and Enter go where the item's
  slots say; a null result, or the menu itself, keeps the item and hides the menu.
  Select.wav when the cursor moves, Enter.wav, Exit.wav, and Error.wav when the target
  moved the cursor itself.
- The 15 menus (game +0x98..+0xd0) and their trees are built by `0x425330`
  (`src/game/menu.cpp`); `0x429750` adds a found server as a server-list entry and a
  text-less item (action 0x14) in the Server menu +0x9c.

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
| `0x4110d0` | 227 | DIJoystick: the wheel's force-feedback constant force, force + sin(50 t)·\|force\|·0.25 clamped to −1..1 (called from the render frame) |
| `0x41e680` | 4472 | input events of one device (called for the mouse +0x6c, keyboard +0x68 and joystick +0x70 from the tick): logs window keys ("WMKEY: %02x"), updates the modifier flags, then the state's handler (1 `0x41f342`, 2 `0x41e9d7`, 3 `0x41fa70`) and the global keys (`0x41f536`: screenshots `ScreenShots\image%03d.tga`, the debug keys) |
| `0x41fa70` | 1431 | state 3's input: the pause menu, pause, the HUD toggle, zoom, the camera keys, the joystick, leaving the attract demo, and the player car's controls (throttle, brake, steer, horn, look back), drive.md |

#### Input events and keys

From the port (`src/game/input.h`). An input event is 0x18 bytes: +0x00 next, +0x04
previous, +0x08 the device, +0x0c time in ms, +0x10 type, +0x14 value.

| Type | Meaning | Device |
|---|---|---|
| 1 / 2 | key down / up (DIK code) | DIKeyboard |
| 3 / 4 | key down (no repeats) / up (VK code) | WinKeyboard |
| 5 / 6 | mouse button 0–3 down / up | DIMouse |
| 7 / 8 / 9 | mouse x / y / wheel (relative) | DIMouse |
| 0xa / 0xb | joystick button down / up | DIJoystick |
| 0xc–0x11 | axes x, rx, y, ry, z, rz, −255..255 (y inverted) | DIJoystick |

The devices: WinKeyboard +0x08 window, +0x0c enabled; DIKeyboard / DIMouse +0x08
acquired, +0x0c the device (buffers of 0x8000 records, non-exclusive, and 0x1000,
exclusive); DIJoystick +0x0c the GUID, +0x1c / +0x20 devices, +0x24 the force effect,
+0x2c axes, +0x30 the DIJOYSTATE, +0x80 the buttons last reported.

Keys in a race (`0x41fa70`; DIK or VK):

| Key | Action |
|---|---|
| Up or A / Down or Z | throttle / brake |
| Left / Right | steer |
| Space | horn |
| Shift | look back (+0x12ad) |
| C | next camera shot (0–5) |
| keypad + / − | zoom out / in |
| P | pause (no modifier held; not in network games) |
| Esc | pause menu |
| Ctrl+Tab | HUD on / off (+0x161d) |
| mouse | button 0 throttle, button 1 brake, x steers (through +0x78, which decays 5/s) |
| joystick | button 0 look back, button 1 camera; by the original's fall-through they also give full throttle / brake |

Global keys (`0x41f536`): Print Screen saves `ScreenShots\image%03d.tga` (not with
`-cdrun`); Ctrl+D the console (+0x309), Ctrl+F the FPS graph (+0x12f9), Ctrl+B the boxes
(+0x12f4), Ctrl+P players (+0x12f5), Ctrl+L location (+0x12f6), Ctrl+S sounds (+0x12f7),
Ctrl+I bodies (+0x12f8). On the title screen (state 1, sub-state 1) Ctrl+D also sets the
attract-demo timer +0x1288 to 300, which starts the demo at once, and sets +0x1168 (the
demo never ends) when Shift is held, clears it otherwise. Modifier flags: +0x84 any, +0x85 Ctrl, +0x88 Shift, +0x8b Alt, +0x8e
the Windows keys, with the left and right keys of each beside them (+0x86..+0x90).
All of them were tried on the original on XP (2026-12-02): [cheats.md](../original/cheats.md#debug-words-keys-and-the-console).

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
| `0x40e5b0` | 112 | Config constructor (0x44): path (default "Pickup.cfg"), the game, defaults (+0x24 = 1, both volumes 1.0, +0x31 = 1), then `0x40e640`; it does not load (formats/pickupexpress-cfg.md) |
| `0x40e620` | 27 | Config destructor |
| `0x40e640` | 205 | Config: free the records and the seven name strings (the locked items are never freed) |
| `0x40e710` | 970 | Config: load PickupExpress.cfg (header, records 0x1a0, locks 0x4c); both lists are built by inserting at the head |
| `0x40eae0` | 1045 | Config: save PickupExpress.cfg, the lists from the head: so each load-then-save reverses the records' and the locked items' order on disc. "None", "Pop", "Spike", "Player" are the header's fallbacks (championship level, vehicle, character, name) |
| `0x40ef00` | 99 | Config: is an item locked? (vsprintf name, stricmp over the lock list) |
| `0x40ef70` | 116 | Config: find or add the record of a town/mode (new 0x1a0) |
| `0x40eff0` | 12 | settings: the name +0x0, or "Player" |
| `0x40f000` | 56 | settings: the vehicle type named by +0x8, else "Pop", else the first |
| `0x40f040` | 56 | settings: the character named by +0x4, else "Spike", else the first |
| `0x40f080` | 13 | settings: the saved championship's level +0xc, or "None" |
| `0x40f090` | 21 | settings: the championship player's name +0x14, else +0x0, else "Player" |
| `0x40f0b0` | 76 | settings: the vehicle type named by +0x20, else `0x40f000`'s (a getter) |
| `0x40f100` | 76 | settings: the character named by +0x1c, else `0x40f040`'s (a getter) |
| `0x40f150` | 61 | settings: set the name +0x0 (non-empty only; strdup) |
| `0x40f190` | 50 | settings: set +0x8 from a vehicle type's name (+0x14) |
| `0x40f1d0` | 50 | settings: set +0x4 from a character's name (+0xc) |
| `0x40f210` | 63 | settings: set the championship's level +0xc |
| `0x40f250` | 10 | settings: set the championship's next race, byte +0x10 |
| `0x40f260` | 10 | settings: set the championship player's money +0x18 |
| `0x40f270` | 63 | settings: set the championship player's name +0x14 |
| `0x40f2b0` | 50 | settings: set its vehicle +0x20 from a vehicle type |
| `0x40f2f0` | 50 | settings: set its character +0x1c from a character |
| `0x40f330` | 4 | settings: the resolution index +0x24 (0 = 320×240, 1 = 640×480, 2 = 800×600) |
| `0x40f340` | 10 | settings: set it |
| `0x40f350` | 4 | settings: the effects volume +0x28 |
| `0x40f360` | 10 | settings: set it |
| `0x40f370` | 4 | settings: the CD volume +0x2c |
| `0x40f380` | 10 | settings: set it |
| `0x40f390` | 4 | settings: input +0x30 (0 mouse and keyboard, 1 the joystick steers) |
| `0x40f3a0` | 10 | settings: set it |
| `0x40f3b0` | 4 | settings: the Delivery Express tutorial +0x31 (default 1; cleared at the first Delivery town load) |
| `0x40f3c0` | 10 | settings: set it |
| `0x40f3d0` | 165 | Config: add a locked item (vsprintf, new 0x4c) |
| `0x40f480` | 159 | Config: unlock an item (remove its string from the lock list) |
| `0x40f520` | 691 | record constructor (0x1a0), inserted at the head: default best times and names (Spike, Company, Family, Sedan, Truck...) |
| `0x40f7e0` | 201 | record: enter the player's points (money +0x4c, `_ftol`) into its six-entry table; the new entry or null |
| `0x40f8b0` | 192 | record: enter the player's finish time (+0x48) likewise |
| `0x414090` | 1868 | game window-message handler: WM_ACTIVATE (de)activates the device and input devices and clears the keys; WM_CHAR feeds the two text entries, then keeps the last 32 characters and compares their end (`_strnicmp`) with viagem, futebol, turismo, cinema, gaivota, internet, gugugames, copa, filme, showpoints, showlines (a match shows its message for 3 s with a sound); Alt+Enter toggles full screen; the rest goes to the three input devices' slot 5 |
| `0x424840` | 207 | the local player's name entry (6 characters at most; the item with string 0x11) |
| `0x424940` | 143 | the chat line's entry (+0x108c, at most 150 px of font +0x164c; the item with string 0x32 STRING_CHAT) |

### Language file & strings

| Address | Size | Purpose |
|---|---:|---|
| `0x411840` | 49 | string table constructor (8 bytes: the first entry, a copy of the name) |
| `0x411880` | 94 | string list: free |
| `0x4118e0` | 620 | load the .lang file (fgets, KEY = text lines, new 0x14 per entry); the keys come from the exe's table at `0x441558` (0x83 {id, name} pairs); a key read again replaces the earlier entry |
| `0x411b50` | 47 | get a UI string by id, "*Error*" if missing (18 callers) |
| `0x411b80` | 180 | language entry constructor (id, text with the escapes `\n`, `\t`, `\0`–`\7`), inserted at the head |

### Content lists (towns, vehicles, sponsors, packages, portraits)

| Address | Size | Purpose |
|---|---:|---|
| `0x40e3e0` | 135 | portrait texture group "Characters" constructor |
| `0x40e470` | 148 | portrait: free (the 128 and 32 images; the 64 one is left) |
| `0x40e510` | 157 | load a portrait at 128, then 64, then 32 ("%s128", "%s64", "%s32"), stopping at the first failure; init loads a fixed list of eight (Benny, Biker, Johnny, Dakha, Diana, Penny, Spike, Sarah), not a folder scan |
| `0x424aa0` | 452 | scan Towns\* and each *.tcfg: new Town (0x1f0) per variant ("Added Town") |
| `0x424c70` | 378 | scan Vehicles\* and *.vcfg: new VehicleType (0xe8) and load it ("Added Vehicle") |
| `0x424df0` | 299 | scan Sponsors\*.gti: sponsor entries ("Added Sponsor"); then the game's sponsor +0x12e4 = `rand() % count` (a division by zero with no sponsors) |
| `0x424f20` | 154 | scan Packages\*: new PackageType (0x2c) ("Added Package"); a type that fails to load is deleted; +0x11 marks the special "aftonbladet" one |
| `0x42c6a0` | 133 | sponsor constructor: "Sponsors" texture group |
| `0x42c730` | 139 | sponsor: free |
| `0x42c7c0` | 165 | sponsor: load image and Sponsors\%s.spn link (fscanf) |
| `0x432660` | 487 | VehicleType constructor (CcWorld, texture groups General\Textures, Vehicles\%s\Textures) |
| `0x432850` | 30 | VehicleType scalar deleting destructor |
| `0x432870` | 169 | VehicleType destructor body |
| `0x432920` | 4 | VehicleType: loaded (+0x10); the .vcfg flag is +0x11 |
| `0x432930` | 928 | VehicleType slot 1: load .vcfg fields, .ccf model, .wav engine, .avi preview, shadow texture (vtable-only) |
| `0x432cd0` | 61 | VehicleType slot 2: create the car (new 0x1250 -> 0x432d10) |

### Game messages

| Address | Size | Purpose |
|---|---:|---|
| `0x40f970` | 32 | game message constructor {type, 0, data, size 0x10} (24 callers) |
| `0x40f990` | 45 | game message: deliver to a player or spawn (0x41d470) |
| `0x40f9c0` | 169 | game message: a network client sends it to the host; otherwise it is delivered here (id 0 to `0x41d470`) |
| `0x40fa70` | 167 | game message: on a network host only, send to every player but the sender; nothing is delivered locally, so in single player it does nothing (23 callers) |
| `0x40fb20` | 135 | game message: send to one player over the network |
| `0x40fbb0` | 136 | game message: send to the host through the client links, only while connecting (state 2 sub-state 4) or on a network client (12 callers) |
| `0x40fc40` | 121 | game message: player info (name, character, vehicle type at +0x1c, +0x3c, +0x5c) |
| `0x40fcc0` | 488 | game message: pack a car's state for the network (words +0x38 / +0x3c, flags from +0x158 / +0x159, scaled floats, the room id, the words at +0x1190.., the controls as signed bytes) |

Message types seen in the port (`src/game/messages.h`, `player.h`, `package.h`, `vehicle.h`):
3 horn, 4 / 5 player info, 6 player removed, 7 (re)spawn a car, 8 a player's +0x48,
0xb ready (to the host while syncing), 0xd laps, 0xe start (from the host), 0x10 race over,
0x11 car created, 0x12 car state, 0x13 car deleted (the bomb went off), 0x14 new package,
0x15 picked up (a package; in Formula Express a boost prop), 0x16 delivered, 0x1c money,
0x1d the bomb given to a car (its id, the time left). Seen on the wire:
[network-protocol.md](network-protocol.md#thunder-race-and-formula-express-net5-net5b-net6-724-2026-12-03). The bytes after the
strings of message 0x14 are stack contents, sent as they are.

### Multiplayer / network

The protocol and every class's fields and slots: [network-protocol.md](network-protocol.md). All ported
(milestone 7.3, `src/game/net*.h`); the purposes below were corrected from the port's reading.

| Address | Size | Purpose |
|---|---:|---|
| `0x4010f0` | 203 | outgoing packet constructor (0x38 bytes, QPC send time) |
| `0x4011c0` | 119 | packet: free (17 callers) |
| `0x401330` | 454 | IpxHost: close (TerminateThread, closesocket, free queues) |
| `0x401500` | 255 | IpxHost slot 0: hand the game one message (resend, timeouts first) (vtable-only) |
| `0x401600` | 597 | IpxHost slot 1: take one message from the game (batched, or a reliable packet 0x38 queued) (vtable-only) |
| `0x401860` | 553 | IpxHost: resend unacknowledged packets after a timeout |
| `0x401a90` | 171 | IpxHost slot 2: flush each peer's batch (sendto) (vtable-only) |
| `0x401b40` | 341 | IpxHost: drop timed-out peers ("Timeout") |
| `0x401ca0` | 150 | IpxClient constructor (critical section, QPC base) |
| `0x401da0` | 136 | IpxClient slot 6: the server query (0x21 to every node, MSG_DONTROUTE) |
| `0x401e30` | 251 | IpxClient: open socket (WSAStartup, socket(AF_IPX), setsockopt, bind, CreateThread) |
| `0x401f80` | 492 | IpxClient: connect to a server given by address text (strtol) |
| `0x402170` | 167 | IpxClient: disconnect (0x11 to the server, the unacknowledged queue dropped) |
| `0x402220` | 286 | IpxClient: close (TerminateThread, closesocket) |
| `0x402340` | 922 | IpxClient receive thread: recvfrom loop, acks, server address "%02x..:..", "Server shutdown." |
| `0x402720` | 411 | IpxClient slot 0: hand the game one message (resend, "Timeout") (vtable-only) |
| `0x4028c0` | 632 | IpxClient slot 1: take one message from the game (vtable-only) |
| `0x402b40` | 460 | IpxClient: resend unacknowledged packets |
| `0x402d10` | 137 | IpxClient slot 2: flush the batch (vtable-only) |
| `0x402da0` | 197 | client packet constructor (0x38 bytes, QPC time) |
| `0x402f50` | 306 | UdpHost: open socket (WSAStartup, UDP socket, bind, CreateThread) |
| `0x4030b0` | 166 | UdpHost ping thread: 0x13 to every peer, Sleep(5000), forever |
| `0x403160` | 435 | UdpHost: close |
| `0x403320` | 1562 | UdpHost receive thread: recvfrom loop, new peers, acks, "Shutdown" |
| `0x403970` | 255 | UdpHost slot 0: hand the game one message (resend, timeouts first) (vtable-only) |
| `0x403a70` | 578 | UdpHost slot 1: take one message from the game (vtable-only) |
| `0x403cc0` | 534 | UdpHost: resend unacknowledged packets |
| `0x403ee0` | 148 | UdpHost slot 2: flush each peer's batch (vtable-only) |
| `0x403f80` | 341 | UdpHost: drop timed-out peers ("Timeout") |
| `0x4041b0` | 128 | UdpClient slot 6: the server query (0x21 broadcast to the port) (vtable-only) |
| `0x404230` | 239 | UdpClient: open socket (WSAStartup, UDP socket, bind, CreateThread) |
| `0x404340` | 192 | UdpClient slot 4: disconnect (opens the socket first if needed) (vtable-only) |
| `0x404400` | 492 | UdpClient: connect to host name or address (gethostbyname, inet_addr) |
| `0x4045f0` | 267 | UdpClient: close |
| `0x404700` | 956 | UdpClient receive thread: recvfrom loop, acks, "Server shutdown." |
| `0x404b00` | 562 | UdpClient slot 0: hand the game one message (resend, "Timeout") (vtable-only) |
| `0x404d40` | 753 | UdpClient slot 1: take one message from the game (vtable-only) |
| `0x405040` | 441 | UdpClient: resend unacknowledged packets |
| `0x405200` | 118 | UdpClient slot 2: flush the batch (vtable-only) |
| `0x41e030` | 1537 | network input: read the link's messages (NETMSG_SERVERINFO, CONNECT, DISCONNECT, "Server FULL"), create remote players |
| `0x429750` | 158 | server list: add a found server, as a server-list entry and a text-less item (0x44) in the Server menu +0x9c with action 0x14 and the entry as data (`src/game/menu.h`) |

Also 19 small functions (accessors, destructors, helpers; see `inventory.json`): `0x401000`-`0x4010f0` (6), `0x401240`-`0x40132d` (3), `0x401d40`-`0x401da0` (2), `0x401f30`-`0x401f80` (2), `0x402e70`-`0x402f4e` (2), `0x403090`, `0x4040e0`-`0x4041af` (2), `0x404320`.

### Skid marks (visual)

| Address | Size | Purpose |
|---|---:|---|
| `0x431ce0` | 161 | skid-mark object constructor (0x54) |
| `0x431d90` | 30 | skid marks: continue an open mark at its average intensity |
| `0x431db0` | 1220 | skid marks: add a point with an intensity (opens or splits segments; CcProjector) |
| `0x432280` | 31 | `CcTexLayerReference` scalar deleting destructor |
| `0x4322a0` | 175 | skid marks: end (close) the mark |
| `0x432350` | 494 | finished-segment (0x14) constructor, appended to the town's list +0x1e4 |
| `0x432540` | 59 | unlink a skid segment from the town's list +0x1e4 (from Town slot 2) |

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
| `0x43d4a0` | IpxHost | `0x401240` | 0xfc | 6 | NetHost `0x43d478` | IPX host link? (inferred from its neighbours; owns a thread and a critical section) |
| `0x43d4b8` | IpxClient | `0x401ca0` | 0x90 | 7 | NetClient `0x43d4d4` | IPX client link: socket(AF_IPX, SOCK_DGRAM, NSPROTO_IPX) in 0x401e30, receive thread 0x402340 |
| `0x43d4d4` | NetClient | inlined | ? | 6 | - | abstract base of the two client links (slots 0,1,4,5 pure) |
| `0x43d4ec` | UdpHost | `0x402e70` | 0xfc | 6 | NetHost `0x43d478` | UDP/IP host link: socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP) in 0x402f50, thread 0x403320 ("Shutdown") |
| `0x43d504` | UdpClient | `0x4040e0` | 0x88 | 7 | NetClient `0x43d4d4` | UDP/IP client link: gethostbyname/inet_addr in 0x404400, thread 0x404700 ("Server shutdown.") |
| `0x43d59c` | SoundDevice | `0x408590` | ? | 10 | - | sound device base (also the "Sound - Off" device?); sample list at +0x78, listener at +0x14.. |
| `0x43d5d4` | SoundDevice2D | `0x40a000` | 0x88 | 10 | SoundDevice `0x43d59c` | DirectSound device, 2D buffers ("SoundDevice2D::..." errors) |
| `0x43d5fc` | SoundDevice3D | `0x40a220` | 0x8c | 10 | SoundDevice `0x43d59c` | DirectSound device with 3D buffers and listener ("SoundDevice3D::...", "Listener::...") |
| `0x43d624` | Driver | `0x40a610` | ? | 7 | Player `0x43db18` | computer driver base (a Player); slots 3 reset and 4 think are pure; slots 5 / 6 hitting a wall / a car |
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
| `0x43d9fc` | MenuItem kind 2 | `0x42a470` | 0x48 | 6 | MenuItem `0x43d9e4` | title: not selectable, its own colour (slot 5 0x42a4e0) |
| `0x43da14` | MenuItem kind 3 | `0x42a530` | 0x44 | 6 | MenuItem `0x43d9e4` | submenu: Enter goes to the first child (slot 1 0x42a550) |
| `0x43da2c` | MenuItem kind 4 | `0x42a560` | 0x44 | 6 | MenuItem `0x43d9e4` | back: Enter goes to the parent |
| `0x43da44` | MenuValueItem | `0x42a590` | 0x48 | 6 | MenuItem `0x43d9e4` | menu item with a value ("%s = %s", "%s   %s") |
| `0x43da5c` | PackageType | `0x42a750` | 0x2c | 3 | - | a package kind from Packages\*: own CcWorld and textures; slot 1 load .ccf, slot 2 spawn a PackageBody |
| `0x43da68` | PackageBody | `0x42ae40` | 0x120 | 20 | PhysicsBody `0x43d830` | a package as a physics body: the "third body class" of vehicle.md |
| `0x43dac8` | AnimatedProp | `0x42b970` | 0x100 | 20 | PhysicsBody `0x43d830` | Formula Express's boost item, at the PKP0/PKP1 nulls (the name is from before the port; town +0x194) |
| `0x43db18` | Player | `0x42bd20` | 0x7c | 3 | - | a participant (name, portrait, money, points, car); list at game+0x1230 |
| `0x43db24` | HumanPlayer | `0x42c5e0` | 0x84 | 3 | Player `0x43db18` | local or network human participant |
| `0x43db30` | Task | `0x42cd90` | ? | 3 | Entity `0x43db9c` | scheduler task (engine-timing.md); slots 1, 2 pure |
| `0x43db3c` | Town | `0x42ceb0` | 0x1f0 | 3 | Task `0x43db30` | a town (Towns\<t>, .tcfg, CcWorld, textures, marker lists) as a variable-step task; vtable {`0x42d420`, `0x4116b0`, `0x42e270`} |
| `0x43db60` | SpawnPoint | inlined | 0x14 | 2 | Marker `0x43db7c` | SPWN marker (list town+0x1a4), built inline by the three marker loaders |
| `0x43db68` | FuelPoint | inlined | 0x14 | 2 | Marker `0x43db7c` | FUEL marker (fuel pump, list +0x1c4), Delivery Express only |
| `0x43db70` | AiPoint | inlined | 0x20 | 2 | Marker `0x43db7c` | AIP0 marker (list +0x1bc), modes 1 and 2 |
| `0x43db78` | AnimRef | inlined | 0x14 | 1 | - | ANIMSF object reference (list +0x19c) |
| `0x43db7c` | Marker | inlined | ? | 2 | - | marker base (list node: next +8); slot 1 `0x430970` the drop radius, 5.0 |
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
      └─ AnimatedProp 0x43dac8 (0x100, the Formula Express boost)
Player 0x43db18 (0x7c)
├─ HumanPlayer 0x43db24 (0x84)
└─ Driver 0x43d624 ─ DeliveryAI 0x43d6f8 (mode 1), FormulaAI 0x43d76c (mode 2),
                     ThunderRaceAI 0x43d650 (mode 3), DemoAI 0x43d6cc (mode 4)
NetHost 0x43d478 ─ IpxHost 0x43d4a0, UdpHost 0x43d4ec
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
| 1 (+0x04) | handle a game message (pure in Task) | `0x4382c0` | `0x42b6c0` | `0x42bc80` |
| 2 (+0x08) | update (scheduler; pure in Task) | `0x435250` | `0x42b0c0` | `0x42bac0` |
| 3 (+0x0c) | per-frame visual update | `0x434570` | `0x42b560` | `0x42bc10` |
| 4 (+0x10) | per-frame pass from the render frame | `0x435ee0` | no-op | no-op |
| 5 (+0x14) | place / spawn | `0x4343c0` | base `0x411500` | base |
| 6–12 (+0x18–+0x30) | position, a pointer to the position, rotation, OBB, sphere, velocity, mass | own 6, 8–11 | base | base |
| 13–15 (+0x34–+0x3c) | type tests: returns `this` for its own kind (`0x40a680`), 0 otherwise (`0x42bee0`) | 13 | 14 | 15 |
| 16 (+0x40) | world contact response | `0x438940` | base `0x4116c0` | base |
| 17 (+0x44) | on collide with a body | `0x438e10` | no-op | no-op |
| 18 (+0x48) | move by a vector | `0x438380` | base `0x411640` | base |
| 19 (+0x4c) | apply an impulse | `0x438420` | no-op | no-op |
| 20 (+0x50) | (vehicle only) the mass block's box | `0x434120` | | |

The `Driver` vtable (7 slots): 0 destructor (`0x40a690`), 1 `0x40a680` (returns this),
2 `0x42bee0` (returns 0), 3 reset, **4 think** (the AI methods of [replay.md](../dev/replay.md),
called once per frame by the mode's frame function with the frame time), 5 `0x40ab20`
hitting a wall, 6 `0x40ac90` hitting a car.

## Global variables

The game keeps almost all its state in the `Game` object (0x1698 bytes) and the objects it
owns; `.data` holds strings, constants and these:

| Address | Size | Users | Meaning |
|---|---:|---|---|
| `0x44db60` | 4 | `WinMain` `0x42c940`, window procedure `0x42c8f0` | the `Game` object |
| `0x443b08` | 4 | the DirectInput devices, 9 functions `0x4101c0`–`0x410a80` | the shared `IDirectInput` |
| `0x443b0c` | 4 | the same | its reference count (released at zero) |
| `0x443b20` | 40,000 (`char*[10000]`) | init `0x412490` (fills), shutdown `0x4134a0`, screens `0x417be0` (case 10) | the lines of `Menu\Help.txt`, 0-terminated, scrolled on the help screen |
| `0x44d760` | 1,024 (`char*[256]`) | the same three | the credits: the lines of UI string `0x75` (STRING_CREDITS_LIST, up to 255 and a 0), drawn on a wobbling 11 × 11 grid in state 2 sub-state 9 |
| `0x443a20`, `0x443a28` | 8, 4 | vehicle `0x435250`, `0x432d10` | gear ratios {0.5, 1.0} and their count, 2 ([vehicle.md](vehicle.md)) |
| `0x443b18` | 4 | state 2 frame `0x41bc10` | the help text's scroll speed: ±20 per frame while up / down is held (game +0x64 / +0x65), easing back by 10 |
| `0x441000`–`0x44100c`, `0x443b00`, `0x44db64`–`0x44db7c` | | CRT entry `0x43cbd1` | CRT start-up (`_initterm` tables, `__getmainargs` results, `_newmode`?) |

Read-only tables worth knowing: `0x43d880` (five 64-bit race time limits in 10 µs
ticks: 90, 180, 300, 450, 600 s; indexed by the option at game `+0x116c`, read by
`0x4247e0`; Thunder Race uses a quarter plus 30 s, rounded down to 30 s), `0x43d8a8` (the
three resolutions, 320 × 240, 640 × 480, 800 × 600), `0x441558` (the language keys),
`0x442670` (the three championships, 0x2c bytes each: name, +0x20 the next race, +0x24
the number of races, +0x28 the races, 0x30 bytes each: town, time index, points), the `.rdata` float constants of [vehicle.md](vehicle.md), and the
cheat and lock strings near file offset `0x42a18` ([cheats.md](../original/cheats.md)). Shared strings:
`0x443b10` is `""` (11 users), `0x441104` `"rb"`, `0x442480` `"rt"`, `0x441468`–`0x44147c`
the record defaults `None`, `Pop` (a vehicle), `Spike` (a character), `Player`.

## Startup path

1. **`0x43cbd1`** `WinMainCRTStartup` (the PE entry point): SEH frame, `__set_app_type`,
   `_setdefaultprecision` (`0x43cd3c`: `_controlfp(_PC_53, _MCW_PC)`, x87 at 53 bits until
   a renderer changes it; [cc-replacement.md](../port/cc-replacement.md) has the precision per
   renderer), `_initterm`, `__getmainargs`, `GetStartupInfoA`, then `WinMain(GetModuleHandleA(0),
   0, command line, nShowCmd)` and `exit`.
2. **`0x42c940` `WinMain`:** copies and lower-cases the command line; `GetVersionExA`
   picks dialog 0x65, or 0x66 on Windows NT 4 and older; unless the line has `-driver`, shows the renderer dialog
   (proc `0x42c870`, its own `GetMessage` loop; Cancel quits at once) and appends
   `-driver gtSoftware|gtDirect3D|gtDirect3D2|gtOpenGL|gt3DFX`. `WinMain` itself (not the
   dialog) appends ` -cdrun` when the current drive is a CD-ROM, with ` -disablemusic` on
   Windows NT, and ` -stdkeyboard` on NT older than 5. It sets `FX_GLIDE_NO_SPLASH`;
   `srand(time(0))`; registers `PickupExpressClass` (window procedure `0x42c8f0`) and
   creates a 512 × 384 client window "Pickup Express" (style 0x06c00000).
3. **`new Game` (0x1698)** → **`0x411c40`**, the constructor: parses `windowed`,
   `fullscreen`, `language`, `driver`, `disablemusic`, `cdrun`, `stdkeyboard`; the pointer
   goes to `0x44db60`.
4. **`0x412490` init** (in call order; it first runs shutdown `0x4134a0`, then sets
   +0x25): the settings folder (`LoadLibraryA("shfolder.dll")`,
   `SHGetFolderPathA(CSIDL_LOCAL_APPDATA)`, else `C:\`); `PickupExpress.cfg` (`0x40e5b0`,
   load `0x40e710`, and the 12 default locks `0x40f3d0` only when the load fails); `GtOpenDevice` with the `-driver` name + `.dll` (falls back to
   `gtSoftware`) and the screen mode (`0x41beb0`); texture groups;
   the language file (`0x4118e0`, `<language>.lang`, default "portuguese" with its first
   letter upper-cased) and the window title (strings 0x39 and 0); fonts and the
   intro image; the `GameCamera` (`new 0x9e4`, `SetFov(70)`, clipping); the sound device
   (3D, 2D or off); the input devices (mouse `+0x6c`, keyboard `+0x68` — `WinKeyboard` with
   `stdkeyboard`, else `DIKeyboard` —, joystick `+0x70`); the four network links
   (`+0x10b0` UdpHost, `+0x10b4` UdpClient, `+0x10b8` IpxHost, `+0x10bc` IpxClient); portraits; the content scans (vehicles `0x424c70`, sponsors,
   packages, towns `0x424aa0`); the menus (`0x425330`, graphics `0x427640`, sounds
   `0x427da0`); `Menu\Help.txt` and the credits; CD audio (`0x424fc0`), its mixer volume
   from the settings, and track 2; the clock (`0x41cdd0`); +0x161e = 1 (init done). It
   returns false on failure (also with no characters, vehicle types, towns, or package
   types besides "aftonbladet"), and `WinMain` then skips the loop.
5. **Main loop** in `WinMain`: `while (0x4148f0())` (pump all messages, false on
   `WM_QUIT`) `{ 0x419980(game); 0x414960(game); }` — tick, then render. During loading the
   `Game`'s +4 interface (`0x420340`) runs the same pump, tick and render to draw progress.
6. **Exit:** `0x412450` (destructor → `0x4134a0` shutdown: reads the CD volume back
   into the settings (0 with `-disablemusic` or a mixer failure) and the effects volume
   from the sound device, saves the configuration when init finished (+0x161e) and more
   than one character loaded, frees everything), `operator delete`, `DestroyWindow`,
   `UnregisterClassA`.

Window messages: `0x42c8f0` → `0x414090` (activation, which also resets the keys, see
[gtmodern.md](../port/gtmodern.md); the typed cheat codes; the debug words `showpoints`,
`showlines`) → `DefWindowProcA`.

## The state machine, completed

`0x419980` ([engine-timing.md](../engine/engine-timing.md)), after input and the scheduler:

| State | Leave (on a request) | Enter | Per frame | Render | Meaning (inferred from strings) |
|---|---|---|---|---|---|
| 1 | inline: deactivate the menu (`+0x94`); sub-state 3 frees the menu backdrop (`0x4296c0`) | `0x419c30` | `0x41adc0` | `0x417060` | main menus; server polling; the attract demo after a timeout |
| 2 | `0x41ab80` by sub-state `+0x29c` (5 results: add points; 8 championship finished: unlock by difficulty; 0xe free an image) | `0x419f80` (loads the town through `0x424a00`) | `0x41bc10` | `0x417be0` | screens between races: loading, results, championship tables, connecting, help, credits |
| 3 | per mode: 1 `0x405ac0`, 2 `0x407550`, 3 `0x406910`, 4 `0x4052f0`; then `0x4088a0` | `0x41aa20` → 1 `0x4059a0`, 2 `0x407440`, 3 `0x406830`, 4 `0x405280` | 1 `0x405bd0`, 2 `0x407610`, 3 `0x406960`, 4 `0x405370` | 1 `0x405e10`, 2 `0x407a90`, 3 `0x406ce0`, 4 `0x4057f0` | the race |

State 1's sub-states (+0x298; `src/game/states.cpp`, `states.h`, `frontend.h`):

| # | Screen |
|---|---|
| 1 | title (menu +0x98); after 40 s idle (+0x1288) the attract demo: a random Delivery Express town, a `DemoAI`, mode 4, state 2. The sponsor panel when the sponsor item is selected |
| 2 | server list (menu +0x9c): polls every 1 s, drops servers silent for 10 s; "searching" (string 0x23) while none |
| 3 | game setup / lobby: the menu by mode (+0xa0 mode 1, +0xa8 mode 2, +0xa4 otherwise; +0xac when joining; +0xb0 in a championship); "Iniciar" / "Pronto" enabled by the lock tests; leaving it frees the intro AVI (`0x4296c0`) |

State 2's sub-states (+0x29c):

| # | Screen |
|---|---|
| 1 | loading a race (the championship's next race set up; the town loaded through `0x424a00`) |
| 2 | "100%" and "Tecle [Enter]"; Enter starts the town's CD track and state 3 |
| 3 | syncing ("Aguardando por outros jogadores"): message 0xb to the host, which waits for everyone and sends 0xe |
| 4 | "Connecting (%d)...": back to the menus after 5 s or on Esc |
| 5 | Delivery Express results (timer +0x1148) |
| 6 | race results: the result into the records (Delivery Express points, Formula Express time); the championship's rank check; the local player's money added to +0x50 |
| 7 | records |
| 8 | championship won; leaving unlocks by level: Easy → Championship: Medium, Gamemode: Stuntrace, Gamemode: Hotgoods; Medium → Championship: Hard, Chinatown (both), Stuntrace, Hotgoods, Vehicle: Utility; Hard → Chinatown, Docks, UpnDownTown (both each), Stuntrace, Hotgoods, Vehicle: Sport |
| 9 | credits (`0x44d760`) |
| 10 | help (`Menu\Help.txt`, 33 lines shown, scroll +0x5c / 15) |
| 11–13 | a menu over the background (+0xc0, +0xc4, +0xc8; inferred: 11 championship lost, 12 next race; 13 clears every player's +0x48 / +0x4c / +0x50) |
| 14 | the quit menu +0xcc over `Menu\quit.gti` |
| 15 | the Globalfun menu +0xd0 over `Menu\info-gfun.gti` |

Requests: state `+0x284` (`0x41c460`), sub-states `+0x288` / `+0x28c` (`0x41c470`,
`0x41c490`, both also re-request the current state), mode `+0x290` (5 means 0); applied
at the next frame. In state 3 the tick also
counts down each player's restart timer (`+0x30`, `0x42c470`). Who calls the AI: each
mode's frame function, once per frame, for the drivers of game `+0x1238`; the AI drivers
are created per mode by `0x41cbc0`.


## The `Game` object

The 0x1698-byte `Game` (global `0x44db60`), the fields the port uses
(`src/game/startup.h`, `startup.cpp`, `states.h`, `clock.h`, `input.h`, `menu.cpp`,
`frontend.h`, `gamemodes.h`; bytes unless a type is given):

| Offset | Meaning |
|---|---|
| +0x00 / +0x04 | vtable `0x43d8c4` (`0x43d8c8` during construction) / the loading-callback base `0x43d8c0` |
| +0x08 / +0x0c / +0x14 / +0x18 / +0x1c | MCI CD device / CD track / its saved position / CD paused / the mixer's CD volume control |
| +0x20 / +0x21 / +0x22 | `-cdrun` (no screenshots, no saving the championship) / `-disablemusic` / `-stdkeyboard` |
| +0x23 / +0x24 | the championship page reset / a championship is on |
| +0x25 / +0x26 / +0x27 | window active (the tick sleeps 50 ms when not) / device ready / skip the next `Present` |
| +0x28 / +0x2c / +0x30 / +0x34 | instance / window / `-driver` / `-language` |
| +0x38 | full screen (default 1; Alt+Enter toggles) |
| +0x3c..+0x50 | screen size (ints, then floats) and the scale to 640 × 480 |
| +0x54 / +0x58 / +0x5c / +0x60 | header y / credits scroll / help scroll / help line count |
| +0x64 / +0x65 | up / down held |
| +0x68 / +0x6c / +0x70 / +0x74 | keyboard / mouse / joystick / settings |
| +0x78 | mouse steering (float, −1..1, decays 5/s) |
| +0x84..+0x90 | modifier keys ([Input events and keys](#input-events-and-keys)) |
| +0x94 | the active menu; +0x98..+0xd0 the 15 menus |
| +0xd4..+0x280 | frontend and HUD rectangles (set by `0x41beb0`) |
| +0x284 / +0x288 / +0x28c / +0x290 | requested state / state-1 sub-state / state-2 sub-state / mode |
| +0x294 / +0x298 / +0x29c / +0x2a0 | state / state-1 sub-state / state-2 sub-state / game mode |
| +0x2a4 | player mode: 0 single, 2 network, 3 championship |
| +0x2a8 / +0x2a9..+0x2c8 | the next character starts a new name / the last 32 characters typed (passwords) |
| +0x2c9 | the password message (64) |
| +0x309 / +0x30c..+0x708 | console shown / its 256 lines, newest first (`0x4147e0`) |
| +0x30a / +0x70c / +0x108c | chat cursor blink / 32 chat lines of 0x4c / the chat line being typed |
| +0x10ac | network host (default 1) |
| +0x10b0 / +0x10b4 / +0x10b8 / +0x10bc | UdpHost / UdpClient / IpxHost / IpxClient |
| +0x10c0..+0x10f4 | the clock ([engine-timing.md](../engine/engine-timing.md); +0x10e0 the game time, +0x10f0 frame seconds) |
| +0x10f8 | poll / connect time |
| +0x1108 | the message countdown (3 s) |
| +0x1110 | the race clock; +0x1118 the mouse steering's time; +0x1120..+0x1160 the modes' timers ([Game-mode rules](#game-mode-rules)) |
| +0x1148 | results timer |
| +0x1168 | the demo never ends |
| +0x116c / +0x1170 / +0x1174 / +0x1178 | time-limit index (default 1) / computer opponents (2) / most packages at once (1) / laps (3) |
| +0x117c / +0x1180 | texture group "Menu" / the AVI's sound |
| +0x1184..+0x1224 | menu textures and images (+0x11b0 loading picture, +0x1208..+0x1224 the arrows) |
| +0x1228 | the championship: a record in `.data` at `0x442670` + 0x2c × level |
| +0x122c..+0x1254 | lists: tasks, players, humans, computer drivers, entities, towns, characters, sponsors, vehicle types, package types, servers |
| +0x1258 | 16-byte game info |
| +0x1268 | next negative id (−1) |
| +0x126c / +0x1270 / +0x1274 | the package bag: cursor / count / array |
| +0x1278..+0x1284 | panel slides |
| +0x1288 | idle / attract-demo timer (float), the demo's shot timer in mode 4 |
| +0x128c..+0x12a0 | the intro AVI |
| +0x12a8 / +0x12ac / +0x12ad / +0x12ae / +0x12b0 | camera shot (2) / look back before, now / overhead view (FILME) / zoom (35.0) |
| +0x12c0 / +0x12c1 / +0x12c2 / +0x12c3 | show points / show AI lines / the bus (TURISMO) / every town unlocked |
| +0x12c4 / +0x12c8 | the language table / the current town |
| +0x12cc..+0x12d8 | the records screen's town, level, time limit, laps (the menus' choices) |
| +0x12dc / +0x12e0 / +0x12e4 | local player / the car the camera follows / the sponsor |
| +0x12e8 / +0x12ec / +0x12f0 | the GtDevice / camera / sound device |
| +0x12f4..+0x12f9 | debug displays (boxes, players, location, sounds, bodies, FPS graph); +0x12fc the FPS samples |
| +0x161c / +0x161d / +0x161e | paused / HUD shown (default 1; Ctrl+Tab) / init done |
| +0x161f..+0x1622, +0x1628..+0x1640 | the arrow hints and their timers |
| +0x1648 / +0x164c / +0x1650 / +0x1654 / +0x1658 | fonts system8, fontdel, minifont, font150, siffror |
| +0x165c..+0x1690 | 14 sounds (+0x166c the password sound, +0x167c / +0x1684 / +0x1688 car sounds) |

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
| 3 | Entity, task, physics-body bases `0x432580`, `0x42cd90`, `0x4111c0` and their slots; the clock and scheduler are done (`0x41cdd0`, `0x41ceb0`, [game-port.md](../port/game-port.md)) | ~30 | the base of every body, incl. the ported vehicle |
| 4 | Players and spawning: `Player` `0x42bd20`–`0x42c640`, restart `0x42c470`, money `0x42c570`, car creation and spawn `0x41d470`, spawn distance `0x431680` | 23 | the vehicle calls restart and money; the modes call everything here |
| 5 | Town and markers: `Town` `0x42ceb0`, scene load/unload `0x42d500`/`0x42dbe0`, the three marker loaders `0x42fc30`, `0x430980`, `0x430fb0`, AI graph and path finder `0x40dec0`–`0x40e360`; content scans `0x424aa0`–`0x424f20`, `VehicleType` `0x432660`–`0x432cd0`, `PackageType` `0x42a750`–`0x42a9d0` | ~60 | needs only `Cc.dll` loading and step 1; part of it exists in `src/engine` (AI graph) |
| 6 | Packages: `PackageBody` `0x42ae40`–`0x42b8d0`, pickup/drop choice `0x42aa20`–`0x42ad30`, `0x406600`; the boost items `0x42b970`–`0x42bc80` | 25 | the vehicle's on-collide (`0x438e10`) already calls into them; the snapshots of [vehicle.md](vehicle.md) differ only there |
| 7 | AI drivers: `Driver` `0x40a610`–`0x40ac90`, the four kinds and their think methods, creation `0x41cbc0` | ~40 | needs 1–6; settle the AI nondeterminism of [replay.md](../dev/replay.md) first |
| 8 | Game modes: per-frame, enter and leave of modes 1–4 (`0x405280`–`0x407610`, render functions later) | 13 | needs 4–7; compare a whole race with `pxrec` |
| 9 | State machine glue: `0x419980`, `0x41aa20`, `0x41ab80`, state 2 `0x419f80`/`0x41bc10`, state 1 `0x419c30`/`0x41adc0` (needs the menus) | 8 | the frame of everything above |
| 10 | Presentation: camera `0x43a2b0`; the mode render functions; render frame `0x414960`; overlay `0x42e5f0`; skid marks `0x431ce0`–`0x432350`; menus `0x425330`, `0x4204b0`, `Menu`/`MenuItem` `0x4297f0`–`0x42a610`; frontend screens `0x417060`, `0x417be0`, `0x427fa0`–`0x429560` | ~90 | large and visual: checked by screenshots rather than replays |
| 11 | Replace, do not port, the platform layer behind the same call shapes: input devices `0x40fec0`–`0x4110d0` → SDL events (keep the event format that `0x41e680` and `0x41fa70` read); DirectSound `0x408590`–`0x40a540` → SDL audio behind `0x409350` & co.; CD audio `0x424fc0`–`0x425270` → the ripped tracks (as done in milestones 5 and 6: the sound engine and the CD functions ported, and DirectSound, MCI and the mixer emulated beneath them: [sound.md](sound.md), [cd-music.md](cd-music.md)); AVI `0x43b1c0`–`0x43b480` → a decoder; Winsock links `0x401000`–`0x405280` → a UDP layer (IPX dropped) | ~150 | Windows APIs; only their observable behaviour matters |
| 12 | Settings and cheats `0x40e5b0`–`0x40f520` ([formats/pickupexpress-cfg.md](../formats/pickupexpress-cfg.md)), `0x414090`; init `0x412490`, shutdown `0x4134a0`, constructor `0x411c40`; `WinMain` | ~45 | the outermost layer; written last, as the native program's own start-up |

The substitution build ([game-port.md](../port/game-port.md)) lets any step run inside the original
game before its callers are ported, so the order is about what can be *checked*, not what
can run.

## Open questions

- **AI and package nondeterminism** ([replay.md](../dev/replay.md), ROADMAP 4.12 / 4.13): the
  think methods' outputs, and the original's package spawning, differ between recording
  and replay after identical physics. Leads from the port: the car's slot 4 `0x435ee0`
  calls `rand()` once per frame whenever its crash sound is not playing, which ties the
  random sequence to real audio playback; ThunderRaceAI and DemoAI read fields they never
  set ([above](#the-ai-drivers-behaviour)); message 0x14 carries stack bytes. (The think
  methods read only their frame-time argument; the substitution build passes the main
  loop's EDI to the mode frame functions only to keep `pxrec`'s "AI stack value"
  measurement steady, [replay.md](../dev/replay.md).)
- **Purposes still marked `?`:** the 2D/3D sound helpers around `0x409390`–`0x409590`
  (sound is milestone 5) and the IPX host class (below). The port resolved the rest.
- **Network roles:** which of the two `NetHost` classes is IPX is inferred from its
  neighbours (`0x401240` has no socket-opening function of its own that we found); the
  message formats (`NETMSG_*`, `0x41e030`) are not decoded (milestone 7).
- **Extents of the 121 non-Ghidra functions** come from our flow pass; a function reached
  only through a table we did not see (a pointer computed at run time) would be inside a
  neighbour's range. The coverage check (code + tables + padding = `.text`) leaves no
  unexplained gap, and the port found none.
- **Object sizes** not seen at a `new`: `SoundDevice` (base), `Driver` (abstract),
  `PhysicsBody` (abstract), the marker classes created inline (sizes from the inline
  `new`s: 0x14 / 0x20).
- **Memory the original reads without setting**, kept by the port: besides the AI fields,
  the speedometer needle's vertex alpha comes from a stack word (`0x435ee0`); the vehicle's
  raw block is a heap block the original does not clear (the native port zeroes it);
  slots 9, 10 and 20 fill storage nobody constructed; the credits buffer overlaps the
  path and has no terminator (`src/game/town.cpp`). Crashes the original has and the
  port keeps: a town with no spawn point or no AI point, a missing wheel node, no
  sponsors (`rand() % 0`). Leaks kept: wheel nodes, skid marks, a town's texture group
  and world.
- **Two bugs in the original's settings:** continuing a saved championship takes the
  player's name, character and vehicle from the main header fields, because load reads
  +0x4 / +0x14 / +0x24 where save wrote +0x45 / +0x5c / +0x6c
  ([formats/pickupexpress-cfg.md](../formats/pickupexpress-cfg.md)); and the locked items
  are never freed.

# Porting the game logic (`Pickup.exe`)

How milestone 4 ports `Pickup.exe`'s game logic, following the decisions in
[stack-research.md](../project/stack-research.md#decisions-for-milestone-4-2026-11-29): faithfully
from the assembly, drawn through the game's own path, and also built as a drop-in that is
checked inside the original game. The inventory of the executable is
[pickup-exe.md](../game/pickup-exe.md).

## One source, three builds

| Build | Where it runs | Objects | Functions not ported yet |
|---|---|---|---|
| **substitution** (`PUX_SUBST`, `src/pxgame/build.sh` → `build-pxgame/pxgame.dll`) | inside the original `Pickup.exe` on the XP VM, 32-bit, x87 with 80-bit `long double` (as our `Cc.dll`) | the original's, at their own addresses | the original's, called at their fixed addresses (`orig<Fn>(addr)`) |
| **native** (`pux_game`, CMake) | the game itself: macOS, Linux, Windows, 64-bit, `float` arithmetic (decision B) | ours, in the `src/cc` arena | none: a function is used natively only once ported |
| **standalone** (`PUX_STANDALONE`, `src/pickup/build.sh` → `build-pickup/Pickup.exe`) | our own `Pickup.exe` on Windows XP with the original `Cc.dll`, plugins and data, x87 with 80-bit `long double`; the original's data from `PickupOriginal.exe` beside it ([pickup-standalone.md](pickup-standalone.md)) | ours, as natively | none |

The code is in `src/game/` (PT-BR's; PUE1, the Swedish release, has its own copy in
`src/pue1/`, [pue1.md](pue1.md), and PUE2, the English/Swedish release, in `src/pue2/`,
[pue2.md](pue2.md)). Arithmetic is templated on the value type `X` where the
original computes in floating point, as in `src/cc` and the vehicle (`long double` for the
substitution build, `float` natively; `src/game/fpu.h`).

## Object model

Game objects keep the original's **32-bit layout as raw bytes** on every platform:

- fields by offset: `at<T>(obj, 0x10e0)`;
- pointers as 32-bit words: `ptr<T>(obj, off)`, `set_ptr` (the pointer itself on 32-bit,
  an arena offset natively; `src/cc/ptr32.h`);
- the vtable pointer as the word at +0, pointing to a table of slots: `vcall(obj, slot,
  ...)`. In the substitution build the tables are the original's MSVC vtables; natively
  they are our arrays of function pointers, which live in the image and so inside the
  arena window. Methods are `thiscall` in the 32-bit builds (`PUX_THISCALL`); slot 0 is
  MSVC's scalar deleting destructor (`vcall(obj, 0, 1)` deletes).

So an object has the same size and offsets in both builds, and the same code runs on the
original's objects in the game and on ours natively.

## Substitution

`PXGAME=all` (or a comma-separated list of hexadecimal addresses) in the environment of a
`pxrec` run (`c:\tools\pxrec.bat`, [replay.md](../dev/replay.md)) makes the dinput proxy load
`pxgame.dll` from the game folder and call `pxgame_install`, which writes a `jmp` to our
function at the entry of each chosen original function and logs it in `pxrec.log`
(`PXGAME: 0x41ceb0 clock tick -> ours`). Each substitute has the original's calling
convention. The list in `src/pxgame/pxgame.cpp` (`kTable`) grows with the port.

Details learnt setting it up:

- On the Mac, the antivirus blocks every access to the built `pxgame.dll` (a DLL that
  rewrites another program's code looks like malware): the file can be written but not
  read, so it cannot be copied to the VM. So the Windows programs
  are built in Docker and reach the VM as hex text
  ([dev-environment.md](../dev/dev-environment.md#windows-builds-through-docker-and-the-hex-transfer)).

- The proxy cannot load `pxgame.dll` from its `DllMain`. It puts a jump on the exe's
  entry point instead, and the stub restores the entry, installs the game code and goes
  on, so the substitution is in place before the game's first instruction.
- The compiler's 64-bit integer helpers (`_alldiv`, `_allmul`, …) come from `ntdll.dll`:
  XP's `msvcrt.dll` does not export them (`Pickup.exe` links its own copies, `0x43ca90`,
  `0x43cb40`). A missing import shows a system "Entry Point Not Found" box that blocks the
  game until it is dismissed (Enter, over VNC).
- Calls into `Cc.dll` and `msvcrt.dll` are plain C++ (`cam->Reset()`, `::operator
  delete`): in the substitution build they resolve to thunks generated from the player's
  `Pickup.exe` (`tools/re/exe_imports.py`), each a `jmp` through the exe's own import slot.
- System calls go through the original's import slots (`QueryPerformanceCounter` at
  `0x43d2c0`, `QueryPerformanceFrequency` at `0x43d2ac`; `src/game/sys.h`), so `pxrec`'s
  record and replay patches of those slots still apply to our code.

**The acceptance test** is a `pxrec` replay of `race6.pxr` with the substitution: with the
AI's controls written back, the original repeats all 19,032 body steps and 235,811 forces
of that race bit for bit; with our functions in place it must still. The number of AI
control blocks written back is *not* a measure: it varies between plain replays (1,503,
1,870) because of the AI's own nondeterminism; the first differing blocks (step, values)
are the same with and without our code.

The replay also compares every `rand` value and a stack word `pxrec` logs beside the AI's
calls (the "AI stack values"; the AI does not read it, see
[replay.md](../dev/replay.md#the-ais-stray-stack-read-corrected-2026-11-30-there-is-none)); both
must show no differences. The first substitution of the frame tick `0x419980` kept every step and force identical
but changed 1,775 of 3,550 of those stack words: our compiled tick reaches the mode's frame
function with another EDI than the original's tail jump. The AI turned out not to read
that word (corrected 2026-11-30), so this changed nothing the game uses; the substitution
build still keeps the main loop's EDI for the mode frame functions (`PENDING_LOOP_EDI`)
so the measurement stays clean.

## The whole port inside the original game (2026-12-01)

`pxgame.dll` with **442 functions substituted** (`PXGAME=all`: the clock and scheduler,
entities, players, town and markers, packages, the AI, the four modes and the state
machine, camera, render and HUD, menus and frontend, settings and start-up, input, the
vehicle with its x87 arithmetic) replays `race6.pxr` identically: **19,032 of 19,032 body
steps, 235,811 of 235,811 forces, all 5,866 `rand` values**, through the menus, the race
and the way out (`captures/pxgame/race6-subst-all.log`, local). Since 2026-12-02 the
sound engine is ported too (51 more, **493**: [sound.md](../game/sound.md#4-the-port-52-2026-12-02)),
and `race7.pxr` replays with all of them and the same DirectSound calls as the original.
Since 2026-12-03 the network links are too (62 more, **555**, over a sockets-and-threads part of
`src/game/sys.h`: [network-protocol.md](../game/network-protocol.md#the-port-against-the-original-net8-net9-73-2026-12-03)),
and the network sessions replay with all of them. Natively the same links run over BSD sockets and pthreads
(`src/game/sys_net.cpp`, 7.5): [network-protocol.md](../game/network-protocol.md#the-native-game-75-2026-12-04).
For the Internet, the port adds options under the same links: joining by address
(`PUX_CONNECT`, 7.6), a simulated Internet for tests (7.7) and `pux-relay` for players behind
NAT (7.8, [relay.md](relay.md)); the protocol on the wire stays the original's, so the port
and the original still play together on a LAN.

The AI's control blocks still differ from the recording now and then (the replay writes
the recorded ones back), as they do with the original code; but later and elsewhere: the
original's own replay first differs at step 6,268 (one car), ours at 9,864 (another car).
The port zeroes some of the original's uninitialised reads (reported by the AI, menu and
mode ports), a lead for the AI nondeterminism ([replay.md](../dev/replay.md)). **Answered 2026-12-02 (4.12, 4.13)**:
not those reads but the crash sounds' real playback time, which decided how many `rand`
calls each frame made; with the sound buffers' status recorded, `race7.pxr` (race6's
script) replays with all 442 functions substituted and **no AI control block differing**
([replay.md](../dev/replay.md#the-ais-decisions-413-2026-12-02)).

The other two modes (2026-12-01): `thunder1.pxr` and `formula1.pxr` replayed with all 442
functions substituted first showed the AI's throttle and brake one ulp off in Formula
Express and Thunder Race: two constants of the AI's speed controller (`0x43d6a0`,
`0x43d698`) had been written as the decimals 0.18 and 0.216, whose nearest floats are one
ulp above the exe's (found with `PXGAME=all,-0x40d660`). Fixed, both replays match the
recordings until the AI's own nondeterminism (first difference at step 7,546 in Formula
Express, 10,629 in Thunder Race, decisions, not roundings). Left open: the car's +0x130 on
its very first update (ours `0xfaddf800`, the original's `0xfffffe00`; written back).

Since 10.4.2 (2026-12-07) `src/pxgame/build.sh <disc>` reads the disc's exe (any case,
`PickUp.exe` too; PUE2's `Pickup2.exe` since 10.5.2) and builds the game code of its release
(PT-BR `src/game`, PUE1 `src/pue1`, ROADMAP 10.4.4; PUE2 `src/pue2` with `/DPUX_PUE2` and
`src/pxgame/subst-pue2`, 10.5.4). The exe's PE time stamp goes into the DLL as `PUX_EXE_STAMP`,
and `pxgame_install` substitutes nothing in a program with another stamp, logging why. The
same `src/cc/ptr32.h` fix let it build again: from 2026-12-04, its `#include <type_traits>`
(for GCC) had stopped every freestanding 32-bit build (`pxgame.dll`, our `Pickup.exe`). It
now carries two small traits of its own.

The DLL is built in a container (`tools/docker/winbuild.sh <disc> pxgame pxrec`; `XPDIR=`
sends it to another folder on the VM, `C:\PickupRecSv` for PUE1, `C:\PickupRecEn` for PUE2;
without it the DLL goes to PT-BR's `C:\PickupRec`, whatever disc it was built for): the
antivirus on the Mac blocks reading the built Windows programs, and the
container cannot reach the VM, so the files leave it as hex text and
`c:\tools\b64dec.vbs` decodes them on the VM
([dev-environment.md](../dev/dev-environment.md#windows-builds-through-docker-and-the-hex-transfer)).

## Ported so far

| Original | What | Ours | Checked |
|---|---|---|---|
| `0x41cdd0` | the game clock's reset | `clock_reset` (`src/game/clock.h`) | race6 replay: 19,032 / 19,032 steps, 235,811 / 235,811 forces |
| `0x41ceb0` | the clock's tick and the task scheduler | `clock_tick<X>` | race6 replay (same run); natively against the engine's earlier port (`pux-game-clock-check <game folder>`: it reads that folder's `pux-exe.dat` or `Pickup.exe` for the strings the clock logs, without which it crashed until 2026-12-06) |
| `0x419980` | the per-frame tick and the state machine | `frame_tick<X>` (`src/game/frame.h`) | race6 replay with the three substituted: 19,032 / 19,032 steps, 235,811 forces, every `rand` and AI stack value |
| `0x429c00`, `0x4088a0`, `0x4296c0` | frontend object helpers (`src/game/modes.h`) | race6 replay, 9 functions substituted: identical |
| `0x406910`, `0x4052f0` | leaving Thunder Race and the attract demo | builds; not reached by race6 |
| `0x42c470` | a driver's restart | race6 replay (no restart in it; covered by the vehicle snapshots' forced restart only through the original) |

The tick also does what the earlier port in `src/engine/scheduler.cpp` left out: a value
at game `+0x78` decays at 5 per second and, during the first 5 s of frame time
(`+0x1118`), is set as the player's car's analog steering (`0x433c40`); a countdown at
`+0x1108` is lowered by every frame and kept at or above zero.

## How to port a function

The goal is our own `Pickup.exe` built from source (32-bit drop-in, and the native
program); the player brings only the CD's asset files. So every function the game needs ends up in
`src/game`; the original's initialized data (strings, tables) is read from the player's
`Pickup.exe`, never copied into our sources (decision of 2026-11-29): natively from the
`pux-exe.dat` `pux-install` writes from it (10.6, [pux-exe-dat.md](../formats/pux-exe-dat.md)),
or from the exe itself in a disc tree.

1. **Read the assembly**, not only Ghidra's pseudo-code: `python3 -I tools/dis.py
   <disc>/Pickup.exe 0x41cdd0 [...]` (import slots are named; pass `start:end` for
   functions Ghidra missed, with the extents from `analysis/pickup-exe/inventory.json`).
   Purposes and classes: [pickup-exe.md](../game/pickup-exe.md).
2. **Write it in the area's header** `src/game/<area>.h` (a `.cpp` beside it if needed),
   one C++ function per original function, with a comment giving its address and what it
   does. Follow the assembly operation by operation:
   - fields with `at<T>(obj, off)`, pointers with `ptr<T>` / `set_ptr`, virtual calls with
     `vcall<R>(obj, slot, args...)`; objects are raw bytes in the original's 32-bit layout;
   - floating point templated on `X` (`template <class X>`): compute in `X`, store to
     floats with `F()`, keep the original's grouping and order, compare as the `fcom`/`fnstsw`
     sequence does (mind NaN and equality); conversions to int truncate (`_ftol`);
   - integer arithmetic with the original's widths and signedness (`u32` wrap, `jns`,
     unsigned compares);
   - calls into `Cc.dll` as plain C++ on the `src/cc` classes; C runtime through
     `crt::` (`src/game/crt.h`; add what you need); `::operator new/delete` for the
     exe's `0x43c9b6` / `0x43c9aa`; Windows calls through `sys::` (`src/game/sys.h`;
     inside the game they go through the exe's import slot);
   - strings, tables and globals of `.rdata`/`.data` **read from the exe by address**
     (`src/game/exe.h`: `exe::str(0x442de0)`, `exe::ref<T>(addr)`, `exe::ptr<T>(addr)`,
     `exe::deref<T>(addr)` for a pointer stored in the data): never copied into our
     sources. A single numeric constant an instruction loads (`fmul [0x43d548]`, 1e-5)
     may be written in the code with its address in a comment; check its bits, not its
     rounded decimal: the AI's throttle and brake factors 0x43d6a0 and 0x43d698 are
     0x3e3851eb and 0x3e5d2f1a, one ulp below `0.18f` and `0.216f`, and writing those
     made every FormulaAI and ThunderRaceAI throttle/brake one ulp high (fixed
     2026-12-01: `0.17999999f`, `0.21599999f`);
   - a callee in another area that is not ported yet goes in
     `src/game/pending/<area>.def` (`PENDING(name, addr, ret, (params), (args))`,
     `PENDING_BOOL` for a `bool` (AL) return); use the same name the other area will use:
     a descriptive name plus the address, e.g. `town_load_0x42d500`.
   - deliberate oddities of the original (stray stack reads, uninitialised values) are
     reproduced, and commented.
3. **Substitute it**: in `src/pxgame/subst/<area>.inc`, a `PUX_THISCALL` (or the
   original's convention) wrapper per function and a table `const Entry
   kTable_<area>[] = {{addr, fn, "name"}, ...};` (`SUBST_TABLE(kTable_<area>)` is added
   to `subst/tables.inc` at integration).
4. **Build both**: `OUT=build-pxgame-<area> src/pxgame/build.sh <disc>` and the native
   `pux-game-headers-check` (add your header to `tests/game_headers_check.cpp` and
   instantiate its `float` templates there) in a build directory of your own. A
   self-contained piece of logic gets a native check in `tests/`.
5. **Check in the game**: the race6 replay with `PXGAME=all` (above); done one batch at a
   time by whoever has the VM.

### Lessons from integrating the first areas (2026-11-30)

- Name every ported function `<what>_0x<address>` (e.g. `town_next_pickup_0x42e1d0`); a
  pending callee of another area is `fn_0x<address>` until integration renames it.
- Never include another area's header from a header that the other area includes back:
  declare the one function you need instead (a template is declared as a template).
- A non-template caller of a templated function names the value type:
  `f<pux::cc::Real>(...)` (`long double` in the game build, `float` natively).
- List iterators take `void*`; casts at the call site are not needed then.
- `.inc` files close and reopen `pxgame.cpp`'s unnamed namespace around their `#include`s.
- Use an absolute `OUT=` for `src/pxgame/build.sh`; the antivirus on the Mac may remove
  `pxgame.dll` after linking, so check `pxgame.map` for your substitutes instead.

## The native game runs (2026-11-30)

With the last pending functions ported (below), `build/pux-game <disc>` runs the ported
`WinMain` from start-up through the menus into a Delivery Express race and back out to
the end screen and `Sair`, natively (macOS arm64, SDL3, `src/render/gtgl`). Checked with
a scripted run (`PUX_SCRIPT`, below) and screenshots (not committed): the main menu, Um
Jogador, Delivery Express, the race setup, the loading screen, the race (car, town,
HUD, the arrow, skid marks), the pause menu, the abort confirmation, the setup again,
the main menu, the Gugu Games end screen.

**Ported to finish the list** (each with its substitute in `src/pxgame/subst`):

| Original | What | Ours |
|---|---|---|
| `0x40e3e0`, `0x40e470`, `0x40e510` | Character (0x20, game list `+0x1244`): constructor (texture group "Characters"), destructor body (the 64 portrait is not freed, as the original), portraits `%s128`/`%s64`/`%s32` | `character_*` (`settings.cpp`) |
| `0x40f7e0`, `0x40f8b0` | a player's points / time entered in a record's six entries (whole 0x40-byte entries move down) | `record_add_points_0x40f7e0`, `record_add_time_0x40f8b0` (`settings.cpp`) |
| `0x42c6a0`, `0x42c730`, `0x42c7c0` | Sponsor (0x1c, game list `+0x1248`): constructor, destructor body, load (picture, then `Open: %s` of `Sponsors\<name>.spn` with `fscanf`) | `sponsor_*` (`content.h`) |
| `0x427640`, `0x427da0` | the menus' pictures and textures; the general sounds | `menu_graphics_0x427640`, `general_sounds_0x427da0` (`menu.cpp`) |
| `0x42bd00` | an AnimatedProp shown again (Unhide) and available | `prop_show_0x42bd00` (`package.cpp`) |
| `0x432540` | a skid segment out of its level's list | `skidseg_unlink_0x432540` (`skid.h`) |
| `0x4094c0`, `0x409590`, `0x409df0`, `0x408850` | sound: a sample played at a position, a buffer's volume, a buffer by id | platform stubs (`platform_stubs.cpp`): 0 / nothing / the list search, the original's results with no sound device |

**64-bit problems found by running it** (all in code that had never run natively):

| Where | Problem | Fix |
|---|---|---|
| `src/cc/clip.h` `cam::f` | raw camera offsets (`+0x908`, `+0x928`, `+0x934`...) without the native vptr shift: every projection and near/far clip read the wrong fields (the race view was a smear) | add `kVptrExtra` |
| `src/cc/clip.cpp` `CcClippingRect::CopyPlaneClippingTo` | wrote the flag at raw `+0x40` (natively `nverts`) | `s->no_plane = 1` |
| `src/cc/objpoly.cpp` `CcObjPolygon::PostSort` | the camera from its `+0xf8` by a raw `- 0xf8` | also subtract `kVptrExtra` |
| `src/cc/objpoly.cpp` `Render` | the affecting-projector list read as native pointers | `CcAffectingProjector` (Ptr32 words) |
| `src/cc/renderlist.cpp` | the texture list head set from a 32-bit word cast to a pointer (arena abort) | the texture pointer |
| `src/cc/shape.cpp` `CcClippingShape::ProcessPoly` | the next point, passed as the stage int, cast straight to a pointer | `ptr_from_bits` |
| `src/cc/ph.cpp` `PhCollidedPoly` copy | the byte at `+0x80` copied at the raw offset | `+ kVptrExtra` |
| `src/cc/renderlist.cpp` custom objects | slot 18 by raw vtable index (the Itanium destructor takes two slots; unused by the game) | the member through a using-declaration |
| `src/cc/gttexture.cpp` `LoadTexture` | a `Ptr32<char>` passed through `...` to `sprintf` | `static_cast<char*>` |
| `src/cc/native/platform.cpp` `cc_fopen` | opened the original's relative Windows paths as given | `set_open_file`: the native game opens them as `crt::fopen` does (game folder, `\`, names matched as Windows) |
| `src/game/crt.cpp` `find_first` | `*.*` did not match names without a dot (`Vehicles\*.*` found no folder) | a pattern ending in `.*` also matches names without an extension, as Windows |
| `src/game/content.h` `sound_load_0x408c90` | natively the inline wrapper called itself (infinite recursion) | wrapper only in the substitution build; `platform_stubs.cpp` defines the native one (null) |
| `src/game/vehicle.h` constructor | read the raw record word `+0xf0` (and the chase camera `+0x1190`, `+0x123c`) before the native Car synced them: an intermittent crash in `0x409710` on garbage | set the word after `car_fields`, `car_sync_to_raw` before the chase camera |

**Options** (environment variables; `build/pux-game <game folder> [Pickup.exe options]`).
The menus are the original's, so what the original could not do is an option, not a new
screen.

| Variable | Effect | More |
|---|---|---|
| `PUX_SETTINGS_DIR=<folder>` | the settings file's folder, and the screenshots' (default: the user's, SDL's preference path `pux/PickupExpress`); give it absolute: a relative one is read from the game's folder, after the game changes into it (found 2026-12-10) | [Single-player features](#single-player-features-run-natively-2026-11-30) |
| `PUX_SOUND=0\|1` | the game's sound (on by default, off with `PUX_HIDDEN`) | [sound.md](../game/sound.md#5-the-native-backend-54-2026-12-02) |
| `PUX_SOUND_WAV=<path>` | the sound mix also written as a WAV | [sound.md](../game/sound.md#5-the-native-backend-54-2026-12-02) |
| `PUX_MUSIC=<folder>` | the CD music's track files, `TrackNN.wav`, `.flac` or `.ogg` (default `<game folder>/Music`). Not `install.sh`'s `PUX_MUSIC=flac\|wav\|none`, which only the install reads ([install.md](install.md#the-cd-music-flac-108-v060)) | [cd-music.md](../game/cd-music.md#the-native-game-66-2026-12-03) |
| `PUX_CDLOG=1` | each MCI call of the CD music on stderr, with its result and its time in ms; the end notifications too (10.8.2) | [cd-music.md](../game/cd-music.md#flac-and-the-tracks-decoded-as-they-play-108-2026-12-10) |
| `PUX_LOG=1` | the game's debug log and debug strings on stderr | |
| `PUX_CONNECT=<host>[:port]` | the server list also asks that address, for a game the broadcast cannot reach (our exe too) | [network-protocol.md](../game/network-protocol.md#join-by-address-76-2026-12-04) |
| `PUX_RELAY=<relay>[:port]`, `PUX_RELAY_CODE=<code>` | play over the Internet through `pux-relay`: a host registers (the code it asks for), a client joins by the code (our exe too) | [relay.md](relay.md) |
| `PUX_NETLOG=1` | every network call into `pux-net.log` (pxrec's `pxnet.log` format) | [network-protocol.md](../game/network-protocol.md#the-native-game-75-2026-12-04) |
| `PUX_NET_DELAY=<ms>\|<min>-<max>`, `PUX_NET_LOSS=<percent>`, `PUX_NET_SEED=<n>`, `PUX_NET_REORDER=1` | a simulated Internet on the game's datagrams, both ways | [network-protocol.md](../game/network-protocol.md#the-simulated-internet-77-2026-12-04) |
| `PUX_SCRIPT=<file>` | timed key events: `<frame> tap\|down\|up <DIK hex>`, `<frame> type <text>`, `<frame> quit`, `<frame> blur <ms>` (the focus lost as the window's own event loses it, back after `<ms>` milliseconds of wall clock: the game presents no frames without it; 10.9), `<frame> crash [fail]` (a write through a null pointer on the game's stack, or with `fail` a fatal error, for the crash log's checks; 10.10, [crash-log.md](crash-log.md)) (frames are presented frames; a tap is down, then up two frames later). The window's real focus events are ignored while a script runs | `tools/native/*.txt` |
| `PUX_SCRIPT_LOG=1` | each scripted key logged | |
| `PUX_SHOT=<frame>:<path.ppm>[,...]` | the presented frame read back (`GtDevice::ReadScreen`) as a PPM | |
| `PUX_WINDOWED=1` | the original's `-windowed` (a window, 2x the game's mode where it fits; `GTGL_SCALE`), for a launch that passes no options: `install.sh` writes it into the macOS app's `LSEnvironment` when run with `PUX_WINDOWED=1` (2026-12-05) | |
| `PUX_HIDDEN=1` | a window that is never shown, raised, moved or made fullscreen, in a background app (`SDL_HINT_MAC_BACKGROUND_APP`: no Dock icon, never activated, so the desktop keeps its focus) that ignores the real keyboard, mouse and gamepads. Use it for every unattended run: a fullscreen window opens a macOS Space | |

Our exe also takes `PUX_CD=files|real` and `PUX_MUSIC_WAV=<path>` for its CD music
([cd-music.md](../game/cd-music.md)), and `PUX_LOG=1` writes its debug log to `pickup.log`
([pickup-standalone.md](pickup-standalone.md)).

`src/render/gtgl` got `set_present_hook` and `set_hidden` for the shots and the hidden
window. In the native run the main menu shows from about frame 100 (no intro video natively); the
path Um Jogador (150) → Delivery Express (300) → Corrida Express (450 down, 550 enter)
→ six downs → Iniciar (850) starts the race at about frame 950; the whole path is
`tools/native/race2.txt`.

### The mouse pointer, the window's name and icon (2026-12-05, 8.3.4)

**The pointer.** The original opens its mouse with `DISCL_EXCLUSIVE | DISCL_FOREGROUND`
(`input.h` `dimouse_open_0x410610`), so Windows hides the pointer while the game holds the
acquired mouse with the focus, and the game gets the mouse's motion with no screen edge
(the menus add it up into their own pointer, `menu.h` `kMouseX`, and clamp it; moving the
mouse leaves the attract demo). Natively the pointer stayed visible over the game (found
on the Debian VM, 8.3.4): the emulated mouse ignored the cooperative level and nothing
asked SDL for the mouse. Now the emulated mouse keeps the level (`sys.cpp`
`dev_set_cooperative`, `sys::mouse_exclusive`), and `pux-game` hides the pointer while the
mouse is acquired exclusively and the window has the focus (decided by the user
2026-12-05). In fullscreen it takes the pointer, as the original does:

| Display system | Fullscreen |
|---|---|
| Windows, macOS, Wayland | SDL's relative mode: the pointer hidden, motion with no edge |
| X11 | the pointer hidden and warped back to the window's centre when it strays, **no grab**: SDL's relative mode grabs the pointer on X11, and GNOME's overview and Alt+Tab need a grab of their own (a test program's `XGrabPointer` on the root window got `AlreadyGrabbed` with relative mode, `GrabSuccess` without) |

In a window (`-windowed`, `PUX_WINDOWED=1`) the pointer is only hidden while it is over
the window, and moves in and out of it freely: no relative mode, grab or warp. The user
asked for this after playing the windowed macOS app (2026-12-05: the held pointer got in
the way); it differs from the original, whose exclusive mouse holds the pointer in a
window too. SDL hides the pointer over its own window alone on every system (macOS: the
invisible cursor in a cursor rectangle on the window's view, `SDL_cocoawindow.m`
`resetCursorRects`; Windows: `WM_SETCURSOR` in the client area; X11 and Wayland: the
window's cursor). The game gets the mouse's motion while the pointer is over the window,
so with the pause menu's "Mouse / Teclado" controls (the mouse's x axis steers) a window
steers only while the pointer is inside it; fullscreen has no such limit.

Losing the focus gives the pointer back (Alt+Tab, another window), as Windows does.

**The name and icon.** `SDL_SetAppMetadata("PickUp Express", -, "pux.pickupexpress")`:
the sound stream's name (SDL 3.2 called it "SDL Application"), Wayland's app id and X11's
`WM_CLASS` (the macOS bundle's id too). The window's icon is `Pickup.exe`'s own, read at
start from the player's copy (`src/formats/exe_icon`: group 104, 48 x 48 and 32 x 32 in
256 colours, 16 x 16 in 16; Windows DIB icons decoded with their AND mask), so nothing of
the game is in the repository. GNOME on Wayland takes icons only from desktop entries:
`pux-install` writes the same icon as `pux-icon.png` into the game folder, and
`install.sh`'s entry names it (`Icon=`) and the window (`StartupWMClass=pux.pickupexpress`);
on macOS `install.sh` makes it the app's `AppIcon.icns` (`sips`). On Windows the window's icon showed in Alt+Tab and the taskbar's thumbnail, but the taskbar button and Explorer take the `.exe`'s own (found on the Windows 11 laptop 2026-12-05): `pux-install` also writes `pux-icon.ico`, Pickup.exe's icon group byte for byte (`exe_icon_file`), and `install.ps1` links it into `pux-game.exe` (CMake `PUX_GAME_ICON`, a generated `.rc`), on the player's machine; the shortcut follows the `.exe`. Checked on the Debian VM:
X11's `_NET_WM_ICON` 48 x 48 and the class; GNOME's overview and dash on Wayland show the
parcel.

## Single-player features run natively (2026-11-30)

Each single-player feature was run in `build/pux-game` with a script under
`tools/native/` (hidden window, `PUX_SHOT` frames looked at; the frames are not kept).
Start each from the default settings file unless noted (natively
`~/Library/Application Support/pux/PickupExpress/PickupExpress.cfg` on macOS,
`SDL_GetPrefPath("pux", "PickupExpress")`; `tools/pucfg.py` decodes it).
`PUX_SETTINGS_DIR=<folder>` gives a run its own settings folder instead, so a run that
saves records or unlocks leaves the user's file alone.

**Screenshots** (Print Screen, `input.h` `screenshot`, 0x41f565) go to `ScreenShots/` in
the same folder since 2026-12-05 (8.4.1), not into the game folder as the original's: the
game folder may be read-only (inside an AppImage or another package). `ScreenShots` was the
only thing the game wrote into its own folder (its settings were already elsewhere): `crt::base_dir` sends game paths under it to
`crt::user_dir` (the settings folder), for opening files and for making the folder.
Checked: a hidden run on a read-only game folder, two Print Screens, `image000.tga` and
`image001.tga` in the settings folder's `ScreenShots/`, nothing written in the game folder.

**`<frame> win`** (2026-12-01) is a script command of the runner (`src/game_main/main.cpp`
`script_win`), not of the game: in a race it hands the game a won position and the game's
own code ends the race, for the end screens a blind script cannot drive to. In Delivery
Express the local player's points (+0x48) go above everyone's and the clock (+0x1110) to
1 s (0x405bd0 ends the race), and the player's car's fuel burnt (+0x112c) is held at 0
until the race ends: the race's places rank fuel efficiency (0x405ac0: +0x54 = 10,000 −
10,000 / rate × fuel burnt / distance, or 10,000 for a car that never moved; ranked by
0x41c7a0), so the player scores 10,000, the best. (Corrected 2026-12-02: the points alone
do not decide the places; a standing car won only while its odometer stayed 0, which a
nudge from another car spoils; one championship recorded on the original lost that
way.) In Formula Express the
player's laps (+0x5c) become the race's (+0x1178; 0x407610 marks the player finished).
Outside a race, in Thunder Race, or with 1 s or less left it does nothing, so scripts
repeat it. The original has no such shortcut: its Ctrl keys only toggle debug displays
(boxes, players, location, sounds, bodies, the FPS graph, the log console; `input.h`
0x41f536) and its passwords unlock content or toggle displays (`startup.cpp` 0x414090).

| Script | What it runs | Result |
|---|---|---|
| `race2.txt` | Delivery Express, pause, abort, exit | as before |
| `thunder1.txt` | `GUGUGAMES` on the main menu (message shown), Thunder Race, abort, exit | ok |
| `formula1.txt` | Formula Express (modes unlocked with `pucfg.py --unlock`), countdown, laps HUD, abort | ok |
| `setup1.txt` | the setup: name typed (Backspace, max 6), Personagem, Carro, Cenário, Duração (the five times wrap: 1:30 3:00 5:00 7:30 10:00), No. Jogadores; in the race all the passwords and `showpoints` / `showlines` with their messages; the unlocked cars and towns in the setup; the unlocks saved | ok |
| `express-end.txt` | a 1:30 Delivery Express to its end: Bonus, Resultados, back to the setup | ok |
| `thunder-end.txt` | a Thunder Race to its end: the player's bomb runs out, the camera follows another car, "<name> Venceu!", straight back to the setup (the original's 0x406960 requests state 1, no results screen) | ok |
| `formula-end.txt` | Formula Express to its finish with `win`: "Player Venceu!", Resultados (the AI drivers' estimated times), Novo recorde (the time entered), back to the setup | ok (2026-12-01) |
| `champ-end.txt` | a championship (Iniciante) to its trophy with `win` in each race: Bonus, Resultados, Novo recorde, Salvar/Continuar/Abortar, the next race's loading screen; after the last race "Você é o campeão!", the championship's records, "Quer registrar seus pontos?", "Seguir para o próximo nível?", and Continuar into Intermediário's first races | ok (2026-12-01) |
| `champ1.txt` | Campeonato → Novo → Iniciante: the loading screen (portraits, town, "Tecle [Enter]"), Bonus, Resultados, Novo recorde, "Tentar novamente?", the championship menu (Salvar / Continuar / Abortar), the next race, the trophy, "Quer registrar seus pontos?", "Seguir para o próximo nível?" | ok (see below) |
| `menus1.txt` | Recordes (Campeonato's three levels, Delivery Express and Formula Express towns), Configurações (Resolução 800X600 and back, Controles, both volumes, Tutorial Sim / Não), Ajuda (scrolled), Créditos (rolling), Patrocinadores, Finalizar Game, Sair | ok |

**Fixed** (all native-only; the substitution build is unchanged):

| Where | Problem | Fix |
|---|---|---|
| `src/game_main/main.cpp` | no `WM_CHAR` was ever posted natively, so the passwords and the name entry (0x414090, 0x424840) never saw a character | SDL text input → `WM_CHAR` (Latin-1), plus Backspace / Tab / Enter / Esc as `TranslateMessage` gives them; scripts get `<frame> type <word>` (each key's tap and its character), and a scripted Backspace / Tab / Enter / Esc also posts its character |
| `src/game/crt.cpp` `fopen` | text mode (`"rt"`, `"r"`) read CR LF as is: `Menu\Help.txt` showed a glyph at every line end | msvcrt's text mode for reads: CR LF read as LF, Ctrl-Z ends the file |
| `src/game/menu.cpp` (actions 12, 30), `states.h` (0x419f80), `ai.h` (0x40c800, 0x40c8b0) | the championship record's race list `+0x28` is an address in `.data`, read as an arena word: garbage race times and opponents on the level screen, wrong race data | `exe::ptr<u8>(at<u32>(c, 0x28))` (also right for the standalone exe, where `.data` is a copy) |
| `src/game/states.cpp` `st::unlock` | natively still the pending stop for `0x40f480`: starting a championship race aborted ("not ported yet") | `config_unlockf` (`settings.cpp`) |

**Notes** (behaviour seen natively; matches the ported code, not checked against the VM):

- The Delivery Express bonus (0x405ac0) is fuel economy: `10000 - 10000 / type +0x68 x
  fuel used / distance` (at most 1.1 x the type's rate), then 300 / 150 / 100 by rank
  from -1 (0x41c7a0). A car driven at full throttle scores below -1, is left out of the
  ranking, keeps its negative score and, its money then below -1, is left out of
  Resultados (0x41c4b0 ranks from -1.0) too. A car that never moved scores 10000 and gets
  the 300; `champ1.txt` relies on that to win a race now and then.
- Typing a password in a race also presses its keys: the P of `copa` / `showpoints`
  pauses or unpauses, the C changes the camera (0x41fa70), as on Windows.
- The music volume bar: natively the CD device and its volume control are emulated over
  the track files since milestone 6 ([cd-music.md](../game/cd-music.md)); without them (or with
  `PUX_HIDDEN`) the game takes its no-CD path, the bar keeping the saved value.
- The trophy and the Formula Express end (results with the AI drivers' estimated times,
  "Novo recorde") were reached with a temporary test change (a human counted as finished
  after 15 s; the player's money +1000 at a race's end), removed afterwards: a scripted
  lap or a delivery win needs a person driving.

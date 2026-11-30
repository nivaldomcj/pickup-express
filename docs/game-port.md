# Porting the game logic (`Pickup.exe`)

How milestone 4 ports `Pickup.exe`'s game logic, following the decisions in
[stack-research.md](stack-research.md#decisions-for-milestone-4-2026-11-29): faithfully
from the assembly, drawn through the game's own path, and also built as a drop-in that is
checked inside the original game. The inventory of the executable is
[pickup-exe.md](pickup-exe.md).

## One source, two builds

| Build | Where it runs | Objects | Functions not ported yet |
|---|---|---|---|
| **substitution** (`PUX_SUBST`, `src/pxgame/build.sh` → `build-pxgame/pxgame.dll`) | inside the original `Pickup.exe` on the XP VM, 32-bit, x87 with 80-bit `long double` (as our `Cc.dll`) | the original's, at their own addresses | the original's, called at their fixed addresses (`orig<Fn>(addr)`) |
| **native** (`pux_game`, CMake) | the game itself: macOS, Linux, Windows, 64-bit, `float` arithmetic (decision B) | ours, in the `src/cc` arena | none: a function is used natively only once ported |

The code is in `src/game/`. Arithmetic is templated on the value type `X` where the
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
`pxrec` run (`c:\tools\pxrec.bat`, [replay.md](replay.md)) makes the dinput proxy load
`pxgame.dll` from the game folder and call `pxgame_install`, which writes a `jmp` to our
function at the entry of each chosen original function and logs it in `pxrec.log`
(`PXGAME: 0x41ceb0 clock tick -> ours`). Each substitute has the original's calling
convention. The list in `src/pxgame/pxgame.cpp` (`kTable`) grows with the port.

Details learnt setting it up:

- On the Mac, the antivirus blocks every access to the built `pxgame.dll` (a DLL that
  rewrites another program's code looks like malware): the file can be written but not
  read, so it cannot be copied to the VM. The project folder needs an exclusion
  (2026-11-30).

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
[replay.md](replay.md#the-ais-stray-stack-read-corrected-2026-11-30-there-is-none)); both
must show no differences. The first substitution of the frame tick `0x419980` kept every step and force identical
but changed 1,775 of 3,550 of those stack words: our compiled tick reaches the mode's frame
function with another EDI than the original's tail jump. The AI turned out not to read
that word (corrected 2026-11-30), so this changed nothing the game uses; the substitution
build still keeps the main loop's EDI for the mode frame functions (`PENDING_LOOP_EDI`)
so the measurement stays clean.

## Ported so far

| Original | What | Ours | Checked |
|---|---|---|---|
| `0x41cdd0` | the game clock's reset | `clock_reset` (`src/game/clock.h`) | race6 replay: 19,032 / 19,032 steps, 235,811 / 235,811 forces |
| `0x41ceb0` | the clock's tick and the task scheduler | `clock_tick<X>` | race6 replay (same run); natively against the engine's earlier port (`pux-game-clock-check`) |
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
`Pickup.exe` as a data file, never copied into our sources (decision of 2026-11-29).

1. **Read the assembly**, not only Ghidra's pseudo-code: `python3 -I tools/dis.py
   <disc>/Pickup.exe 0x41cdd0 [...]` (import slots are named; pass `start:end` for
   functions Ghidra missed, with the extents from `analysis/pickup-exe/inventory.json`).
   Purposes and classes: [pickup-exe.md](pickup-exe.md).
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
     may be written in the code with its address in a comment;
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

**Debugging aids** (`src/game_main/main.cpp`, environment): `PUX_SCRIPT=<file>` timed key
events (`<frame> tap|down|up <DIK hex>`, `<frame> quit`; frames are presented frames,
a tap is down then up two frames later), `PUX_SHOT=<frame>:<path.ppm>[,...]` the
presented frame read back (`GtDevice::ReadScreen`) as a PPM, `PUX_HIDDEN=1` a hidden
window that is never shown, raised, moved or made fullscreen (use it for every
unattended run: a fullscreen window opens a macOS Space). `PUX_SCRIPT_LOG=1` logs each
scripted key. `src/render/gtgl` got `set_present_hook` and `set_hidden` for these. In
the native run the main menu shows from about frame 100 (no intro video natively); the
path Um Jogador (150) → Delivery Express (300) → Corrida Express (450 down, 550 enter)
→ six downs → Iniciar (850) starts the race at about frame 950; the whole path is
`tools/native/race2.txt`.

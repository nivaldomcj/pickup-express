# Our own `Pickup.exe` (the standalone drop-in)

The third build of the ported game logic ([game-port.md](game-port.md)): a 32-bit
`Pickup.exe` built from `src/game` that replaces the original executable on Windows XP.
It runs with the original `Cc.dll` (or ours, [cc-replacement.md](cc-replacement.md)), the
renderer plugins (`gtDirect3D.dll`, `gtSoftware.dll`, our `gtModern.dll`) and the disc's
data. Nothing of the original executable's code runs. Started 2026-11-30.

```
src/pickup/build.sh <disc>        -> build-pickup/Pickup.exe (+ Pickup.map)
```

`<disc>` is the player's disc tree: its `Cc.dll` gives the export list of the import
library (`tools/re/cc_def.py imports`, every export by name, the 54 data exports marked
`DATA`). Toolchain as for `pxgame.dll`: clang-cl, lld-link, llvm-dlltool; no Windows SDK,
no MSVC runtime.

## The three builds

| | substitution (`PUX_SUBST`) | standalone (`PUX_STANDALONE`) | native |
|---|---|---|---|
| Output | `pxgame.dll` inside the original exe | `Pickup.exe` | `pux-game` (SDL3) |
| Arithmetic | x87, `long double` | x87, `long double` (`pux::cc::Real`) | `float` |
| Objects, vtables | the original's | ours (the native arrays) | ours |
| Functions not ported | the original's (`orig<>(addr)`) | none (`not_ported` aborts) | none |
| Win32, DirectInput | the exe's import slots | direct imports | emulated (`sys.cpp`) |
| C runtime | the exe's msvcrt slots | `msvcrt.dll` imports | ours (`crt.cpp`) |
| `Cc.dll` | the exe's slots | import library | `src/cc` linked in |
| Sound, CD music, AVI, network | the original's | native stubs (`platform_stubs.cpp`) | native stubs |
| `exe::` data | the live image | `PickupOriginal.exe` | the folder's `Pickup.exe` |

In the sources, `PUX_STANDALONE` takes the native branches (`#ifndef PUX_SUBST`)
everywhere except the platform layer:

| File | What the standalone build does |
|---|---|
| `src/game/sys.h` | Every `sys::` call is the Win32 function (`src/pickup/win32.h`): message pump, window class and window, `DirectInputCreateA`, `QueryPerformanceCounter`, `GetTickCount`. The renderer dialog's template comes from `PickupOriginal.exe` (below). The CD mixer and MCI are the native stand-ins (`src/pickup/platform.cpp`), as milestone 4 is silent |
| `src/game/crt.h` | msvcrt's functions, as declared for the substitution build; `FindFirstFileA`/`OutputDebugStringA` direct |
| `src/game/crt_subst.cpp` | the functions the original inlined (`memcpy`, `memset`, `strlen`, `strcpy`, `strcat`, `strcmp`), ours as in the substitution build |
| `src/game/sys.cpp`, `crt.cpp`, `exe.cpp` | the native emulation left out |
| `src/game/menu.cpp` | the loading screen's message pump is real; `ShellExecuteA`/`ExA` for the links and the manual (CD, mixer and network stay the native stand-ins) |
| `src/game/input.h` | the force-feedback `DIEFFECT` gets its pointers, as the original's (real DirectInput) |
| `src/pickup/std/` | `<new>`, `<cstdio>`, `<cstdlib>`, `<cstring>`, `<cctype>` declared over msvcrt, for the native branches' few standard calls (the build is freestanding) |
| `src/pickup/entry.cpp` | the C runtime entry |

The native vtable arrays name their template instances `<pux::cc::Real>` (they had
`<float>`, the same natively) so the standalone build's objects run the x87 instances.

## Start-up and `PickupOriginal.exe`

`WinMainCRTStartup` (`src/pickup/entry.cpp`) does what the original's MSVC 6 entry
(`0x43cbd1`) does before `WinMain`: `__set_app_type(_GUI_APP)`, `_controlfp(_PC_53,
_MCW_PC)` (`0x43cd3c`), the command line after the program's name, the show command
from `GetStartupInfoA`, and `exit` with `WinMain`'s result. In between it runs our static
initializers (`.CRT$XC*`) and loads the original's data:

- The original's initialized data (`.rdata`, `.data`: strings, tables, initial values of
  the globals; [stack-research.md](stack-research.md#decisions-for-milestone-4-2026-11-29))
  is read from **`PickupOriginal.exe` in the folder of our `Pickup.exe`**
  (`GetModuleFileNameA`): a copy of the PT-BR disc's `Pickup.exe`, which our exe
  replaces. `exe::load` (`src/pickup/exe.cpp`) checks its size (286,720 bytes), its PE
  link time stamp (`0x3dac4dcb`, 2002-10-15 14:18:03 UTC), the image base and that both
  sections are there. Missing or another version: a message box naming the expected path,
  and exit code 1.
- The same file is loaded as a data file (`LoadLibraryExA(..., LOAD_LIBRARY_AS_DATAFILE)`)
  for its resources: the renderer dialog (`0x65`, `0x66`) that `WinMain` shows unless the
  command line has `-driver`. Our exe carries no resources (no icon, no dialog).

So an install of our exe is: rename the original `Pickup.exe` to `PickupOriginal.exe`,
put ours beside it. The future install script makes that copy (milestone "install from
own disc").

## Imports

From `build-pickup/Pickup.map` (2026-11-30), 233 functions:

| DLL | Count | What |
|---|---|---|
| `Cc.dll` | 152 | the engine's classes, by name (no data imports: our objects have our vtables) |
| `msvcrt.dll` | 35 | C runtime: `rand`/`srand`, `sprintf`, stdio, `_strdup`, `??2`/`??3` (operator new/delete, the same heap as `Cc.dll`), `_chkstk`, `exit`, `_controlfp`, `__set_app_type`, `_iob`, `_vsnprintf` |
| `kernel32.dll` | 22 | performance counter, `Sleep`, `GetTickCount`, file search, modules, `GetVersionExA`, `GetDriveTypeA`, start-up |
| `user32.dll` | 19 | the window, the message pump, the renderer dialog, `MessageBoxA` |
| `shell32.dll` | 2 | `ShellExecuteA`, `ShellExecuteExA` |
| `ntdll.dll` | 2 | `_alldiv`, `_allrem` (XP's msvcrt lacks the 64-bit helpers) |
| `dinput.dll` | 1 | `DirectInputCreateA` |

Not imported, unlike the original: `dsound.dll`, `winmm.dll` (MCI, mixer), `wsock32.dll`,
`rpcrt4.dll`, `avifil32.dll` (silent, single-player, no intro video in milestone 4).
`SHGetFolderPathA` is loaded at run time from `shfolder.dll`, as the original does.

Subsystem and OS version 4.0 as the original's header; image base `0x400000` (the same
range as the original, so a stray absolute address of the original would read our own
image: the sources have none outside `PUX_SUBST`, checked with the preprocessor).

## Status (2026-11-30)

- Builds and links with no undefined symbols; the native and substitution builds still
  build.
- **Not run yet.** Needs the XP VM. Under Wine on the Mac it could not be tried: the
  Mac's antivirus blocks every read of the built exe ("Operation not permitted", as for
  `pxgame.dll`, [game-port.md](game-port.md#substitution)); a bisection by object files
  (linked with `/force:unresolved`) found a 5 KB exe of only `src/pickup/*.cpp` and
  `crt_subst.cpp` already flagged, while a trivial exe with all the same imports is not
  (inferred: a heuristic on the start-up opening another `.exe` and copying its
  sections). `build-pickup/` is blocked the same way. `llvm-objdump -p` works on the linker's output piped through stdin
  (`lld-link ... /out:/dev/stdout | base64`, then `base64 -d | llvm-objdump -p -`).
- Unverified until it runs on XP: the dialog from a data-file module, DirectInput with
  real devices, the `long double` instances of the vtables (only the substitution build's
  x87 code has been checked in the game so far).


## First runs on Windows XP (2026-12-01)

Our `Pickup.exe` runs on the XP VM (`C:\PickupStandalone`: the game files, the original
renamed `PickupOriginal.exe`, our exe; built in Docker and sent as hex text,
`tools/docker/winbuild.sh <disc> pickup`): the menus, the setup screen and a Delivery
Express race in Country, with the original `Cc.dll` and `gtModern` (`-driver gtModern
-windowed`). The problems found on the way, all specific to this build:

| Symptom | Cause | Fix |
|---|---|---|
| "Entry point `_chkstk` not found in msvcrt.dll" | the game folder's own 1999 `msvcrt.dll` has no `_chkstk`; the original links one statically (`0x43cb80`) | our own stack probe (`src/game/leaf.cpp`) |
| a jump into the heap after loading the language file | that probe left every frame of 4 KB or more 4 bytes short (`lea ecx, [esp+8]` for `[esp+4]`) | corrected |
| the sound device's init read a garbage `this` | slot functions of our vtables were not `thiscall` in the 32-bit builds (natively there is one convention) | every vtable entry goes through `core.h`'s `slot()`, which only accepts `PUX_THISCALL` functions on 32-bit: a compile error instead of a crash |
| DirectInput crashed in `kernel32` | `c_dfDIKeyboard` and the other data formats hold the original's absolute addresses (object lists, GUIDs); the lists sit in the tail of `.text` (`0x43b5b0`, `0x43c5c0`, `0x43c630`) | translated copies for DirectInput (`input.h` `di_format`); the exe-data copy starts at `0x43b000` |

Debugging aids: `pickup-crash.log` beside the exe (exception, registers, the stack words
that point into our image; map them with `Pickup.map`, copied out of the container), and
the game's own debug log in `pickup.log` with `PUX_LOG=1`.

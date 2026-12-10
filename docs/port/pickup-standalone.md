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
| DirectSound (since 5.3, 2026-12-02) | the exe's `DirectSoundCreate` (ordinal 1) | dsound.dll's, by name | emulated (`sys_sound.cpp`, 5.4) |
| MCI and the mixer, the CD music (6.4, 6.7: 2026-12-03) | the exe's WINMM imports | the emulation over the track files (`Music\TrackNN.wav`) through a `waveOut` stream when there are track files, else winmm.dll's (the disc in the first CD drive, Windows' CD volume, as the original); `PUX_CD=files\|real` forces one (`src/pickup/cd.cpp`) | the emulation over the track files (6.6) |
| C runtime | the exe's msvcrt slots | `msvcrt.dll` imports | ours (`crt.cpp`) |
| `Cc.dll` | the exe's slots | import library | `src/cc` linked in |
| Network (7.3, 7.4: 2026-12-04) | the exe's WSOCK32 (by ordinal) and kernel32 slots | wsock32.dll by name, kernel32's threads and critical sections, rpcrt4's `UuidCreate` (`sys_winsock.cpp`); the relay client with `PUX_RELAY` (`sys_relay.cpp`, 7.8) | BSD sockets, pthreads, recursive mutexes, a random UUID (`sys_net.cpp`, 7.5); the simulated Internet (7.7) and the relay client |
| AVI | the original's | native stubs (`platform_stubs.cpp`) | native stubs |
| `exe::` data | the live image | `PickupOriginal.exe` | the folder's `pux-exe.dat`, or its `Pickup.exe` (a disc tree, an install before 10.6) |

In the sources, `PUX_STANDALONE` takes the native branches (`#ifndef PUX_SUBST`)
everywhere except the platform layer:

| File | What the standalone build does |
|---|---|
| `src/game/sys.h` | Every `sys::` call is the Win32 function (`src/pickup/win32.h`): message pump, window class and window, `DirectInputCreateA`, `DirectSoundCreate` (the sound engine: [sound.md](../game/sound.md)), `QueryPerformanceCounter`, `GetTickCount`. The renderer dialog's template comes from `PickupOriginal.exe` (below). The CD mixer and MCI are the native stand-ins (`src/pickup/platform.cpp`), as milestone 4 is silent |
| `src/game/crt.h` | msvcrt's functions, as declared for the substitution build; `FindFirstFileA`/`OutputDebugStringA` direct |
| `src/game/crt_subst.cpp` | the functions the original inlined (`memcpy`, `memset`, `strlen`, `strcpy`, `strcat`, `strcmp`), ours as in the substitution build |
| `src/game/sys.cpp`, `crt.cpp`, `exe.cpp` | the native emulation left out |
| `src/game/menu.cpp` | the loading screen's message pump is real; `ShellExecuteA`/`ExA` for the links and the manual; `UuidCreate` for a host's server GUID |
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
  the globals; [stack-research.md](../project/stack-research.md#decisions-for-milestone-4-2026-11-29))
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

Imported since milestones 5 and 6: `dsound.dll` (`DirectSoundCreate`), `winmm.dll`
(`mciSendCommandA` and the four mixer calls; `waveOutOpen`, `waveOutPrepareHeader`,
`waveOutWrite` for the emulated CD music), by name. Since 7.4 (2026-12-04): `wsock32.dll`
(the 13 Winsock 1.1 calls the links make, by name where the original imports them by
ordinal, so pxrec finds them), `rpcrt4.dll` (`UuidCreate`), and kernel32's
`TerminateThread`, `CloseHandle` and the critical sections. Since 7.8: `select` (the relay
client's wait) and `GetSystemTimeAsFileTime` (its clock, which pxrec does not record), both
used only with `PUX_RELAY` ([relay.md](relay.md)). Not imported, unlike the original:
`avifil32.dll` (no intro video).
`SHGetFolderPathA` is loaded at run time from `shfolder.dll`, as the original does.

Subsystem and OS version 4.0 as the original's header; image base `0x400000` (the same
range as the original, so a stray absolute address of the original would read our own
image: the sources have none outside `PUX_SUBST`, checked with the preprocessor).

## Status (2026-11-30)

- Builds and links with no undefined symbols; the native and substitution builds still
  build.
- Not run yet at that date (it has run since: [first runs](#first-runs-on-windows-xp-2026-12-01), [the whole path](#the-whole-path-on-windows-xp-2026-12-01)). Needs the XP VM. Under Wine on the Mac it could not be tried: the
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

## The whole path on Windows XP (2026-12-01)

Runs of our `Pickup.exe` on the XP VM, launched from the Run box (`c:\tools\pxrec.bat`,
`tools/xp/pxrec.bat`, now with a folder and a game option; `c:\tools\pux.bat <folder>
<driver> [option]`: our exe with `PUX_LOG=1`, no pxrec). Folders: `C:\PickupStandalone`
(our exe, the original `Cc.dll`) and `C:\PickupAll` (our exe and our `Cc.dll`, built by
`tools/docker/winbuild.sh <disc> cc`).

| What | Renderer | Result |
|---|---|---|
| Main menu, Finalizar Game, the Gugu Games screen, Sair | gtModern windowed, gtDirect3D full screen, gtSoftware full screen | exits cleanly; the settings file rewritten with its lists reversed, as the original does at every load and save (`settings.h`) |
| Attract demo ("TRAILER", mode 4), left idle on the menu | gtDirect3D full screen | runs; a key returns to the menu |
| Recordes (the tables), Configurações (resolution preview, tutorial switch), Ajuda (`Menu\Help.txt`), Créditos, Multiplayer and its server menu, Patrocinadores | gtSoftware full screen | all shown; Enter on a sponsor opens its site (`ShellExecuteA`, Internet Explorer), the game minimises and comes back full screen |
| Thunder Race: `thunder1.txt` (menus, `GUGUGAMES`, a race, pause, abort, exit), recorded by pxrec | gtDirect3D full screen | the whole script ran and the game exited itself |
| Delivery Express, Formula Express, Thunder Race: the original's recordings replayed | gtDirect3D full screen | below |
| `formula1-cut.pxr` replayed | gtSoftware full screen | runs to its end and exits itself |
| Championship (`champ1.txt`: Delivery Express, Campeonato, Novo, Iniciante, the first race with the throttle held, Enter every 300 polls), in `C:\PickupAll` (our `Cc.dll` too) | gtDirect3D full screen | the race runs out its clock; Bonus, Resultados, "Tentar novamente?" (the player lost; Sim restarts the race), the race again, then by hand Não, "Quer registrar seus pontos?" Não, the main menu, exit. |
| Championship to its trophy (`champ2.txt`: pxrec's `win` in each race, then Enter), in `C:\PickupAll` | gtDirect3D full screen | both Iniciante races won; Resultados (Nivald 300, Johnny 150, Penny 100), "Você é o campeão!", "Quer registrar seus pontos?" Sim opens `www.gugugames.com` (`ShellExecuteA`), "Seguir para o próximo nível?" Sim: the next level's first race (Country) loads |
| `race6.pxr` replayed in `C:\PickupAll` (our exe and our `Cc.dll`: nothing of the original's code) | gtDirect3D full screen | 19,032 steps, 235,811 forces, 5,889 `rand`: none differ |

Network play: [network-protocol.md](../game/network-protocol.md#our-exe-against-the-original-net10-net11-74-2026-12-04); `PUX_CONNECT=host[:port]` joins a server the broadcast cannot reach ([Join by address](../game/network-protocol.md#join-by-address-76-2026-12-04)); `PUX_RELAY` and `PUX_RELAY_CODE` play through `pux-relay` ([relay.md](relay.md)). Sound and CD music: [sound.md](../game/sound.md), [cd-music.md](../game/cd-music.md).

### Replays of the original's recordings

pxrec (`src/pxrec`) works with our exe: the exe exports `pux_pxrec` (`src/pickup/entry.cpp`),
where its car vtable is, and pxrec hooks that instead of the original's `0x43dbb0` (version 2,
7.4: also the four links' vtables, the message free and an allocator, for the network
records); the AI
stack thunks (the original's stray stack read, which ours does not have) and `PXGAME` stay
out. Recorded by the original exe, replayed by ours, gtDirect3D:

| Recording | Physics steps | Forces | `rand` | Control blocks differing (written back) |
|---|---|---|---|---|
| `formula1-cut.pxr` | 3,999, none differ | 49,586, none differ | 558, none differ | 1 (the padding byte +0x130) |
| `formula1.pxr` | 37,647, none differ | 451,848, none differ | 7,042, none differ | 53 |
| `thunder1.pxr` | 26,090, none differ | 321,672, none differ | 5,674, none differ | 805 |
| `race6.pxr` | 19,032, none differ | 235,811, none differ | 5,889, none differ | 1,789 |

The control blocks that differ are the AI's decisions, which do not replay in the original
either ([replay.md](../dev/replay.md)); pxrec writes the recorded ones back. With them written back
our exe reproduces the recordings exactly; the original's own replay of `thunder1.pxr`
differs in 6,596 steps (its AI's stray stack read, [replay.md](../dev/replay.md)).

A replay needs the recording's renderer: with gtModern or gtSoftware the physics differ from
the first step by an ulp (the renderers leave the x87 precision control differently from
gtDirect3D), for the original exe as for ours.

### Screens

`race6.pxr` replayed with gtModern, which writes chosen frames as TGA files
(`GTMODERN_SHOT`, `c:\tools\shotrep.bat <recording> <folder> "<frame>,..."`), by the
original exe (`C:\PickupRec`) and by ours (`C:\PickupStandalone`): frames 100, 300, 700
(menus), 1200, 2000, 3000 and 4500 (the race) are **byte-identical** (`fc /b`), and both
runs report the same differences from the recording (19,015 steps, 235,763 forces: the
renderer's precision, above); only the AI's control blocks differ (2,864 and 2,871).

### A championship recorded by our exe, replayed by the original

`ours-champ1.pxr` (the lost race, its end screens, the retry), recorded by our exe with our
`Cc.dll`: replayed by our exe with the original `Cc.dll`, **none of** 72,612 steps, 950,811
forces, 21,479 `rand` differ. Replayed by the original exe (alone, with `PXGAME=all`, or
with `PXZERO=1`), the physics match until the retry (step 36,309), where the cars start
elsewhere: the end screens' points differ (the original's Bonus: Diana 300, Nivald 0;
ours: Nivald 300, Diana 150), and the retry's start order follows them. pxrec's `PXDBG=1`
samples (below) show why: from about the second minute the **packages** differ (where and
when new ones appear, so who picks up what), with the same `rand` values; and two replays of
the same recording by the original differ from each other there too. So the original's
package spawning does not replay, like its AI's decisions ([replay.md](../dev/replay.md)); not a
difference of our exe that the replays can show.

### pxrec with our exe: the system's `dinput.dll`

pxrec loaded the system's `dinput.dll` from its `DllMain`. In our exe that fails with
`ERROR_NOACCESS` (998), during the static imports, so `DirectInputCreateA` failed, the
keyboard did not open and the game stopped right after "Sound - Off" without a message. pxrec
now loads it at the first `DirectInputCreateA` for our exe, and still from `DllMain` for
the original (its recordings were made that way, and a replay needs the heap laid out as in
the recording). pxrec also logs the devices' set-up calls (`CreateDevice`, `SetDataFormat`,
`SetCooperativeLevel`, `SetProperty`, a failing `Acquire`); the joystick's `CreateDevice`
fails with `REGDB_E_CLASSNOTREG` on the VM (no joystick), as for the original.

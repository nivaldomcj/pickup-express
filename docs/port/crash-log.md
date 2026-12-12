# The crash log

When `pux-game` crashes, it writes a report and says where the report is (ROADMAP 10.10,
[10.10-crash-log.md](../project/roadmap/10.10-crash-log.md); first in `v0.7.0`). The code:
`src/crash/` (the handler), `src/game_main/run.inc` (its header and the message box), the
game's log hook in `src/game/sys.cpp` (and the PUE1 and PUE2 copies), `fail()` in
`src/cc/native/platform.cpp`; the web page's part in `web/pux.js`.

## Where the report goes

`<settings folder>/crashes/crash-<UTC date>-<time>.log`, one file per crash. The settings
folder is the one that holds `PickupExpress.cfg` (SDL's preference folder):

| System | Folder |
|---|---|
| Windows | `%APPDATA%\pux\PickupExpress\crashes\` |
| macOS | `~/Library/Application Support/pux/PickupExpress/crashes/` |
| Linux | `~/.local/share/pux/PickupExpress/crashes/` |
| PUE2 | the same, under `pue2/` (its settings are apart) |
| `PUX_SETTINGS_DIR` set | `$PUX_SETTINGS_DIR/crashes/` |
| the web | no file: the page offers the report as a download (below) |

Then the game says so: a line on stderr, `PickUp Express crashed: a report was written to
<path>`, and a box with the same path and the build's name (the game's window hidden first,
so a fullscreen game does not cover it). Hidden runs (`PUX_HIDDEN=1`) show no box.

After that the process ends as it did before the crash log: on Linux and macOS the signal's
default action (the same exit status, a core dump or macOS's crash reporter as configured);
on Windows the exception's code as the exit code (0xC0000005 for a bad memory access), with
no "stopped working" box of Windows' own (ours replaces it), and 3 after `abort()`.

## What it holds

```text
PickUp Express v0.7.0 crash report
release: the PT-BR release (Pickup.exe)
system: Linux, arm64, SDL 3.2.10
the arena (the game's 32-bit pointers) at 0xaaaab5040000

fault: SIGSEGV (a bad memory access) at 0x0, code 0xaaaab5069d84 in (anonymous namespace)::script_crash(unsigned int) + 0x20

stack (the newest first; the first ones are this report's):
  #00 0x0000aaaab517ebd4 pux::crash::detail::(anonymous namespace)::handler(int, siginfo_t*, void*) + 0x1a0 (PickUpExpress + 0x13ebd4)
  #01 0x0000ffffa95e8800 (linux-vdso.so.1 + 0x800)
  #02 0x0000aaaab5069d84 (anonymous namespace)::script_crash(unsigned int) + 0x20 (PickUpExpress + 0x29d84)
  #03 0x0000aaaab50677e0 (anonymous namespace)::on_present(GtDevice*, unsigned int) + 0x538 (PickUpExpress + 0x277e0)
  #04 0x0000aaaab50bd330 void pux::game::frame_render_0x414960<float>(pux::game::Game*) + 0xc48 (PickUpExpress + 0x7d330)
  #05 0x0000aaaab507cc38 pux::game::win_main_0x42c940(void*, void*, char const*, int) + 0x2a8 (PickUpExpress + 0x3cc38)
  ...

reason: (a fatal error's message, when there was one)

the game's last log lines (64 of 74):
  ...
  Player = 1 - Player
  Creating Vehicle Pop, Success
```

(An excerpt of a real report: Linux arm64, the packages' stripping, the check script below.)

- **The build**: `git describe`'s name ([versioning.md](../project/versioning.md)), the
  release the game folder holds, the system, the processor and SDL's version.
- **The arena's base**: the game's own pointers are 32-bit offsets from it
  ([native-builds.md](native-builds.md)), so a pointer in a log line can be read.
- **The fault**: the signal (Linux, macOS) or exception (Windows), the address it was about
  (for a bad memory access, the address read or written), and the code's address with its
  function.
- **The stack**: each frame's function by name and its offset into it, and the module
  (the program or a library, by its file name only) with the offset into it. The names
  come from the program's own symbol table, read when the game starts; our game functions
  are named after the original's addresses (`frame_render_0x414960` is `Pickup.exe`'s
  0x414960), so the stack says where in the game it broke. Libraries' functions have no
  names (except what Linux's `dladdr` finds).
- **The reason**: a fatal error of the native layer says why before it stops (`arena: out
  of memory`, `Ptr32: ... is outside the arena`, `not ported yet: Pickup.exe 0x...`).
- **The game's last 64 log lines**: its console's lines (what `PUX_LOG=1` prints), kept as
  they are logged. They can hold what the player typed or chose, such as the players'
  names; nothing else about the machine or the player is written (no paths, no user
  names). The player decides whether to send the file.

## How it works

- `pux::crash::install()` (at the start of the runner, once the settings folder is known)
  makes the folder, the header, the alternate signal stack and the table of the program's
  functions. The handler allocates nothing: it formats into static buffers and writes with
  `open`/`write`/`fsync` (`CreateFileW`/`WriteFile` on Windows). Only then the message box,
  which a signal handler cannot promise to show (the report never depends on it).
- **Linux and macOS**: `sigaction` for `SIGSEGV`, `SIGBUS`, `SIGILL`, `SIGFPE`, `SIGABRT`
  and `SIGTRAP`, on a 1 MB alternate stack (a stack overflow still gets its report, and the
  box has room). Linux walks the stack with `backtrace()` (the unwind tables; the first two
  frames are the handler's own and the kernel's return trampoline); macOS walks the frame
  pointers from the fault's registers, since `backtrace()` there loses the faulting frames.
  The names: Linux reads the ELF `.symtab` of `/proc/self/exe` (static functions
  included), macOS the Mach-O symbol table of the loaded image.
- **Windows**: the unhandled-exception filter, the stack walked from the exception's
  context with x64's unwind tables (`RtlLookupFunctionEntry`, `RtlVirtualUnwind`), and a
  `SIGABRT` handler for `abort()`; `SetThreadStackGuarantee` keeps 64 KB for the filter
  after a stack overflow. The names: the COFF symbol table of the `.exe`, which
  llvm-mingw's linker writes.
- **The symbol table stays in the installed program** (the user, 2026-12-11): the installs
  and packages strip the debug information only (`strip --strip-debug` on Linux and
  Windows, `strip -S` on macOS). There are no release binaries to match a log against
  (every player builds their own), so the names have to come from the player's program.
  The cost, measured 2026-12-11 on `pux-game`:

  | Build | Fully stripped | With the symbol table |
  |---|---|---|
  | macOS arm64 (before `src/crash`) | 2.32 MB | 2.99 MB (+0.66 MB) |
  | Linux arm64 | 2.23 MB | 2.66 MB (+0.42 MB) |
  | Linux x86-64 | 2.28 MB | 2.64 MB (+0.36 MB) |
  | Windows x64 (SDL linked in) | 6.06 MB | 7.34 MB (+1.28 MB) |

  A fully stripped program still writes its report, with modules and offsets only.
- The game's log lines reach the crash log through `sys::log_hook`; the native layer's
  fatal errors through `pux::cc::native::fail()` and its hook. `pxgame.dll` and our
  `Pickup.exe` (inside the original's process) have none of it.

## The web version

WebAssembly has no signals: a fault in the game is a trap (`RuntimeError`) that ends the
module, and `abort()` ends it too. The page (`web/pux.js`) then shows "The game crashed
(build ...)" with a **Save the report…** button: the build, the browser, the fault, the
stack (the WebAssembly functions by name, from the module's name section) and the last 200
lines the game printed (the page runs the game with `PUX_LOG=1` for them). A null pointer
does not trap in WebAssembly (address 0 is ordinary memory), so the web version only
catches what traps. `window.pux.crash` holds the report and `pux.exit` is 1, for
`tools/web/run.mjs`.

## Reading a report

1. The build's name says which commit (`v0.7.0-3-gabc1234`: 3 commits after the tag, at
   `abc1234`; `-dirty`: built with uncommitted changes).
2. The fault and the stack's named frames say where: a `_0x4xxxxx` function is the
   original's code at that address (`analysis/` and the docs of its area), a
   `pux::cc::...` one the engine (`src/cc`).
3. A line number, when the name is not enough: the player's own program and
   `llvm-symbolizer --obj=<program> 0x<module offset>` (`addr2line` on Linux), or a build of
   the same commit with the same compiler and options (an unstripped one has the lines).

## Checks

- `pux-crash-check` (`tests/crash_check.cpp`, no disc): the program runs itself again four
  times, each crashing a different way (a null write, a fatal error, a stack overflow, a
  trap), and reads each report back: the child died of it, one report, the build first,
  the fault named, a stack of at least three frames with the function's name, the reason,
  the last 64 lines in order, the message hook run.
- `tools/native/crash-race.txt`: the game into a Delivery Express race, then the script's
  `crash` command (a null write on the game's stack, from the frame's present hook);
  `crash fail` instead stops on a fatal error.

| Where (2026-12-11) | `pux-crash-check` | The game, `crash-race.txt` |
|---|---|---|
| macOS arm64 | all pass | the report names the whole stack, `script_crash` to `main` (unstripped, and `strip -S` keeps the names) |
| Linux arm64 (Docker) | all pass | stripped with `--strip-debug`: the stack named down to the C library's context start (the game's own stack, `run_on_stack`) |
| Linux x86-64 (Docker, emulated) | all pass | the AppImage from `build.sh` (unpacked; its runtime cannot run emulated): the stack named, `script_crash` to the C library |
| Windows x64, the Windows 11 laptop (over SSH) | all pass (`0xC0000005`, `0xC00000FD`, `0xC000001D`, exit 3) | stripped with `--strip-debug`, hidden: the stack named down to `WinMainCRTStartup`; visible in the user's session (2026-12-12): the window hidden and the box shown with the report's path and the build, seen by the user |
| Windows 11 arm64 VM (the x64 programs emulated, 2026-12-12) | all pass | visible in the user's session, fullscreen: the box shown with the path and the build, the stack named |
| Windows x64 under Wine in Docker | only `abort()`: Wine under Rosetta on the Mac cannot deliver a hardware exception ("rosetta error: invalid gdt selector index 5"); a real x86 machine needed | |
| the web (headless Chrome, `tools/web/run.mjs`) | | the trap: the page's message, the report with the stack by name and the last lines, exit 1; `crash fail`: "aborted", the reason the last line |

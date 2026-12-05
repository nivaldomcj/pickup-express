# Installing the game from your own copy (milestone 8.5)

One command builds our programs from this repository and makes a playable game from the
player's own copy of PickUp Express. Nothing of the game is in the repository, and the copy
is only read. Decided 2026-12-04: the script builds from source on the player's machine (no
prebuilt programs are shipped). See [re-feasibility.md](re-feasibility.md#final-goal-2026-11-29-the-last-milestones-deliverable).

```sh
./install.sh <your copy> <output folder>          # macOS, Linux
install.cmd <your copy> <output folder>           # Windows 10 or 11, 64-bit
```

Today the port plays the **Brazilian release** (Gugu Games, 2002). The other discs (the
Swedish PickUp Express, PickUp Express 2) are recognised and refused with a message; they
are milestone 8.4.

## Your copy

| Copy | Example | The CD music |
|---|---|---|
| a disc image with its audio tracks | `PICKUP_EXPRESS.CUE` with its `.BIN`; a CloneCD `.ccd` with its `.img` | yes, from the image's audio tracks |
| a data-only image | an `.iso` | no |
| the CD itself, or a folder | the mounted disc (`/Volumes/PICKUP_EXPRESS`, `D:\`), an installed copy, an extracted disc | no (unless the folder already has `Music/Track02.wav` ...) |
| a folder holding one image | the folder a downloaded image was unpacked into | as for that image |

Without the music the game plays as on a PC without a CD in the drive. For it, make an
image of the CD with its audio tracks (`.cue`/`.bin` or CloneCD), or put the tracks in
`<game folder>/Music` as `Track02.wav` ... `Track07.wav` (16-bit stereo 44,100 Hz;
[cd-music.md](cd-music.md)).

## What the script does

1. **Checks the tools** and says how to get what is missing.
   - macOS: Apple's command line tools (`xcode-select --install`), CMake and Ninja
     (`brew install cmake ninja`, or CMake from cmake.org: Make is used without Ninja).
   - Linux: CMake, Ninja (or Make) and **clang** (a GCC build compiles but crashes at
     start-up: below), and either the system's SDL3 development files (`libsdl3-dev`,
     `SDL3-devel`) or the X11/Wayland and ALSA/PulseAudio development files SDL needs to be
     built here.
   - Windows: nothing first. The script downloads llvm-mingw 20261202 (clang 23, the UCRT),
     CMake 4.5.1 and Ninja 1.13.2 into `build-tools\`, each checked against the SHA-256 in
     `install.ps1` (the digests GitHub lists for those release files).
2. **Builds** `pux-game`, `pux-install` and `pux-relay` in `build-release/`
   (`PUX_BUILD_DIR` to change it), with SDL 3.4.22 built from its source and linked in
   (`PUX_BUNDLED_SDL`; on Linux the system's SDL3 when there is one). The log is
   `build-release/install.log`. No Python is needed (the list of pending callees is made
   by `cmake/game_lists.cmake`).
3. **Makes the game folder** with `pux-install <copy> <game folder>` (`src/install`): every
   file of the copy except what only Windows used (DirectX's installer, the setup, the DLLs:
   the renderer and the engine are ours), `Pickup.exe` included as a data file; from an
   image with audio tracks, the CD music as `Music/TrackNN.wav`. It reads the copy's ISO
   9660 file system itself (Joliet names when the disc has them; raw Mode 1 and Mode 2 XA
   sectors) and checks `Pickup.exe` by its SHA-256. A failure removes the half-made folder.
4. **Lays out** the output folder:

| System | Output |
|---|---|
| macOS | `PickUp Express.app` (the program `Contents/MacOS/PickUpExpress`, the game in `Contents/Resources/game`, the game's icon as `AppIcon.icns`, signed ad hoc) and `pux-relay` |
| Linux | `PickUpExpress` (our `pux-game`), `game/`, `pux-relay` and `pickup-express.desktop` (copy it to `~/.local/share/applications` for a menu entry; its icon is `game/pux-icon.png`, the game's own from `Pickup.exe`, written by `pux-install`) |
| Windows | `PickUpExpress.exe` (our `pux-game.exe`, named apart from the original's `Pickup.exe`, decided 2026-12-05; with the game's icon, linked in from `game\pux-icon.ico`), `game\`, `pux-relay.exe` and a shortcut `PickUp Express` |

On macOS, `PUX_WINDOWED=1 ./install.sh <copy> <out>` makes an app that opens in a window
(the original's `-windowed`, set in the app's `LSEnvironment`); without it the app opens
fullscreen, as the original. `GTGL_SCALE=<n>` with it sets the window's size, n times
640 x 480 (default 2 where it fits; the user plays at 1: 2x looks aliased: [improvements.md](improvements.md) 11.3).

`pux-game` run with no folder looks for `game` beside itself (in the app bundle,
`Contents/Resources/game`), and shows a message box when it is not there. Settings and
records go to the user's folder, as before ([game-port.md](game-port.md)). On Windows the
game has no console window; started from a console it writes its log there.

## A test package for Linux: the AppImage (8.6)

For a tester on Linux, decided 2026-12-04: a ready-made AppImage of our programs instead
of the build (the public install still builds from source). `tools/appimage/build.sh`
makes `dist/PickUp_Express-x86_64.AppImage` (git-ignored) in Docker:

- built on **Ubuntu 22.04** with clang 19 (apt.llvm.org), SDL3 and the C++ runtime linked
  in: the programs need only `libc`, `libm` and the loader, glibc 2.35 at most, so it runs
  on distributions from 2022 on. SDL loads X11 or Wayland, OpenGL and the sound system at
  run time. 3.3 MB.
- **no game file in it:** `pux-game`, `pux-install`, `pux-relay`, the launcher
  (`tools/appimage/AppRun`) and an icon drawn by `tools/appimage/icon.py`.
- appimagetool 1.9.1 and the type-2 runtime 20251108, pinned by SHA-256. Docker's Rosetta
  will not run an AppImage as it is (the `AI` magic at byte 8 of its ELF header): the tool
  is unpacked with those bytes zeroed. The same holds for testing the AppImage in a
  container; on a real Linux it runs as it is.

The tester's steps:

```sh
chmod +x PickUp_Express-x86_64.AppImage
./PickUp_Express-x86_64.AppImage --install <your copy: the .cue (with its .bin), an .iso, or the CD's folder>
./PickUp_Express-x86_64.AppImage                 # play
./PickUp_Express-x86_64.AppImage --relay         # pux-relay, for play over the Internet
```

The game folder goes to `~/.local/share/pickup-express/game` (`PUX_GAME_DIR` to change it).
Started before it exists, the AppImage says how to make it, in the terminal and in the
game's message box (`PUX_HINT`). Settings and records go where the game always puts them
on Linux (`~/.local/share/pux/PickupExpress`).

Checked (2026-12-04) in Docker, x86_64 under Rosetta, the AppImage in extract mode (no
FUSE in a container): **Fedora 45** with the PT-BR `.cue` (the game folder and the six
tracks) and **Ubuntu 24.04** with `track1.iso` (no music, said so); on both, the message
before the install and a 1:30 Delivery Express to its results.

Checked on a real x86_64 Linux (2026-12-05, 8.6.4): **Debian 13** (glibc 2.41) in a VMware
VM on the Windows 11 laptop, GNOME, the VM's 3D driver (VMware SVGA3D, OpenGL 4.3, Mesa 25.0.7), PipeWire,
with the AppImage as it is (mounted through FUSE: `fusermount3`, nothing installed first):

| Step | Result |
|---|---|
| started before the install, from a terminal | the usage in the terminal and the game's message box on the desktop (SDL's box through `zenity`), which waits for OK |
| `--install` the PT-BR `.cue` | 1.9 s; the game folder identical to the Mac's (1000 files, names and contents) |
| a hidden race (`express-end.txt`) | whole, 192 s |
| visible, fullscreen, with sound: GNOME on **Wayland** (SDL's Wayland driver), through **XWayland**, and **GNOME on Xorg** | each whole (205-214 s), 59-60 fps, drawn right; PipeWire listed the game's stream on the VM's sound card |

On Xorg the first run had no sound ("No default audio device available"): it started at
the login, while PipeWire was being restarted for the new session. The game opens its sound
once, at start, as the original opens DirectSound; a run a few seconds later had it.

## The images, read in C++

`pux-install` is the C++ counterpart of `tools/cdtracks.py` and `tools/bin2iso.py`, with
the same track spans (from a track's INDEX 01 to the next one's, the last to the disc's
end; pregaps and postgaps as silence; big-endian `MOTOROLA` files swapped; `WAVE` files read
through their `data` chunk). Checked against them (2026-12-04):

| Copy | Files of the game | Music |
|---|---|---|
| the PT-BR `.cue`/`.bin` | the 994 files of the extracted disc, byte for byte, without the 15 Windows-only ones | the 6 tracks identical to `cdtracks.py`'s |
| the Internet Archive's CloneCD image (`pickupexpress`) | the same 994 files | the 6 tracks identical to `cdtracks.py`'s on the same `.ccd` (a different rip from the `.bin`: its samples differ) |
| the PT-BR `track1.iso`, the extracted folder | the same 994 files | none (said so) |
| the Swedish disc's folder | refused: "not supported yet", nothing left behind | |

The names come out in NFC (the Joliet names' composed letters); the extraction made with
7-Zip had 13 names in NFD (`grassGång01.gti` and the like). The game finds both
([formats/files.cpp](../src/formats/files.cpp) compares names by their base letters).

## Windows details

- **UTF-8 everywhere:** the programs carry a manifest (`src/win/pux.manifest`) that sets the
  process code page to UTF-8 (Windows 10 1903 and later), so a folder like `C:\Users\João`
  and the 13 texture names with Swedish letters work through the C runtime's narrow
  functions as on macOS and Linux. The name matching itself reads names as UTF-8 on every
  platform (`u8string`).
- **The console:** the game is a GUI program (`SDL_main`). It attaches to its parent's
  console only when it has no output of its own: under Wine, where it has one, reopening
  the console crashed it.
- **The log:** `install.ps1` writes `install.log` in UTF-8 itself, one line per line of
  output: Windows PowerShell 5.1's own redirection (`*>>`) wrote UTF-16 and wrapped each
  line a program wrote to stderr in PowerShell's error text.
- **Paths for CMake** go with forward slashes (`To-CMake`).
- Under Wine in Docker the container needs a UTF-8 locale (`LANG=C.UTF-8`, set in
  `tools/docker/wine`): without one, Wine cannot make file names with non-ASCII letters.

## Checked (2026-12-04, 2026-12-05)

| Where | What | Result |
|---|---|---|
| the Mac (arm64) | `./install.sh` from the PT-BR `.cue` | built in 37 s (SDL included), `PickUp Express.app` of 452 MB (the music is 300 MB of it); the app's game, run hidden, found its folder and played the CD music in the menu |
| Debian 13 **arm64** in VMware Fusion on the Mac (2026-12-05, 8.6.4), nothing installed for building | `./install.sh` from the PT-BR `.cue` (no AppImage for arm64) | the same tool message (Make was there, so only `cmake clang` missing); after `apt install cmake ninja-build clang libsdl3-dev` (clang 19, CMake 3.31.6, SDL 3.2.10) the whole build and install in **10 s** from an empty build folder (4 Apple-silicon cores); the game folder identical to the Mac's, `pux-icon.png` too. A hidden race whole (191 s, 60 fps; VMware SVGA3D, OpenGL 4.3); a visible one on GNOME Wayland whole, its sound stream named "PickUp Express" in PipeWire |
| Debian 13 on a VM (2026-12-05, 8.6.4), nothing installed for building | `./install.sh` from the PT-BR `.cue` | the tool check named what was missing (`cmake ninja clang`) with the apt, dnf and pacman lines; after `apt install cmake ninja-build clang libsdl3-dev` (clang 19, CMake 3.31.6, Ninja 1.12.1, SDL 3.2.10, which brought `pkg-config`) the build used the system's SDL and **failed in `cmake/game_lists.cmake`**: a script run with `cmake -P` starts from CMake 3.x's old policies, and `if(... IN_LIST ...)` needs CMP0057 (every earlier build had CMake 4, which has no old behaviours left). Fixed: the script declares the project's minimum (3.24). The rerun built and installed (20 s, most of it compiled by the first try); the game folder identical to the Mac's; the installed `pux-game` (SDL 3.2.10 from Debian) played a visible race whole on GNOME on Xorg, with sound (212 s, 59-60 fps; SDL 3.2 names its sound stream "SDL Application", 3.4 the program) |
| Debian trixie in Docker, nothing but the packages above | `./install.sh` with clang and SDL built from source | the whole install; the installed `pux-game` played a 1:30 Delivery Express to its results under Xvfb |
| the same, with GCC 14 | | compiles (after `__cdecl` and two clang builtins were made portable) but crashes at start in the chunk reader (`CcChunkReadStream::ChunksLeft`), with or without strict aliasing, lifetime DSE and null-pointer-check deletion; open |
| Wine in Docker | `pux-install.exe` from the `.cue`, then `pux-game.exe` on that folder | the same folder as the Mac's, byte for byte; a race |
| the laptop's Windows 11 Pro (build 26300, x64, en-GB), over SSH (2026-12-05, 8.6.3) | `install.cmd` from the PT-BR `.cue`, Windows PowerShell 5.1 | the first run downloaded and checked the three tools, then CMake failed: `install.ps1` gave it the compiler paths with backslashes, and CMake writes the resource compiler's path as it is into a generated file, where `\P` is an escape (fixed: forward slashes). After the fix the whole install in 1 min 29 s with the tools in place, SDL built from source (`build-tools\` 861 MB unpacked, the build 204 MB, the output 450 MB); its game folder identical to the Mac's, all 1000 files, names and contents. The installed `pux-game.exe`, hidden, played `express-end.txt` whole in 195 s, drawing right, on the NVIDIA RTX 3060's OpenGL 4.6, even from the SSH session |
| Windows 11 Pro **arm64** (build 26100) in VMware Fusion on the Mac, over SSH (2026-12-05, 8.6.4) | `install.cmd` from the PT-BR `.cue`: the x64 tools and the x64 game under Windows' x64 emulation | the whole install first time, **5 min 21 s** with the downloads; the game folder identical to the others (1000 files and `pux-icon.png`). Started from the SSH session the game crashed: VMware's OpenGL (`vm3dgl`) cannot reach the SVGA device without a desktop and falls back to Mesa's llvmpipe, x64 under emulation, whose 256-bit (AVX) code stopped on an illegal instruction (0xC000001D), and at 128 bits (`LP_NATIVE_VECTOR_WIDTH=128`) on a fail-fast (0xC0000409) with no message of ours. Started in the user's desktop session (a scheduled task, `tools/native/run-race.ps1 -Visible`) it played the whole session with sound on VMware's SVGA3D OpenGL 4.3, 56-62 fps, drawn right |
| the same, played by the user (2026-12-05) | the shortcut `PickUp Express`, fullscreen, with sound | the user's first play of the port: the sound effects and the CD music right, no distortion; smooth, no tearing; Alt+Tab works (better than the original's). The car's shadow shows artefacts, as in the original (not looked into) |

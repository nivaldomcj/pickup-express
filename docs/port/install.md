# Installing the game from your own copy (milestone 8.2)

One command builds our programs from this repository and makes a playable game from the
player's own copy of PickUp Express. Nothing of the game is in the repository, and the copy
is only read. Decided 2026-12-04: the script builds from source on the player's machine (no
prebuilt programs are shipped). See [re-feasibility.md](../project/re-feasibility.md#final-goal-2026-11-29-the-last-milestones-deliverable).

```sh
./install.sh <your copy> <output folder>          # macOS, Linux
install.cmd <your copy> <output folder>           # Windows 10 or 11, 64-bit
```

The port plays the **Brazilian release** (Gugu Games, 2002), since 10.4 (2026-12-08) the
**Swedish PickUp Express** (2000) and since 10.5 (2026-12-09) **PickUp Express 2**, the
English/Swedish release (2001): `pux-install` recognises each disc by its exe's SHA-256
(`Pickup.exe`, `PickUp.exe`, `Pickup2.exe`) and `pux-game` runs that release's own code
([pue1.md](pue1.md), [pue2.md](pue2.md)). PickUp Express 2 starts in Swedish, as the
original; `-language english` gives English (after the game folder, or alone).

## Your copy

| Copy | Example | The CD music |
|---|---|---|
| a disc image with its audio tracks | `PICKUP_EXPRESS.CUE` with its `.BIN`; a CloneCD `.ccd` with its `.img` | yes, from the image's audio tracks |
| a data-only image | an `.iso` | no |
| the CD itself, or a folder | the mounted disc (`/Volumes/PICKUP_EXPRESS`, `D:\`), an installed copy, an extracted disc | no (unless the folder already has `Music/Track02.flac` or `.wav` ...) |
| a folder holding one image | the folder a downloaded image was unpacked into | as for that image |

Without the music the game plays as on a PC without a CD in the drive. For it, make an
image of the CD with its audio tracks (`.cue`/`.bin` or CloneCD), or put the tracks in
`<game folder>/Music` as `Track02.flac` ... `Track07.flac`, or `.wav` (16-bit stereo
44,100 Hz; [cd-music.md](../game/cd-music.md)).

## What the script does

1. **Checks the tools** and says how to get what is missing.
   - macOS: Apple's command line tools (`xcode-select --install`), CMake and Ninja
     (`brew install cmake ninja`, or CMake from cmake.org: Make is used without Ninja).
   - Linux: CMake, Ninja (or Make) and a C++ compiler: **GCC** (`g++`, 12 or later) when
     there is one, else clang (10.11, 2026-12-11; before, clang only), and either the system's SDL3 development files (`libsdl3-dev`,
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
   the renderer and the engine are ours) and the exe itself: in its place `pux-exe.dat`,
   the exe's strings and tables the game reads ([pux-exe-dat.md](../formats/pux-exe-dat.md),
   since 10.6, v0.4.0), and its icon as `pux-icon.png` and `pux-icon.ico`; from an image with
   audio tracks, the CD music as `Music/TrackNN.flac` (below: the CD music). It reads the copy's ISO 9660 file
   system itself (Joliet names when the disc has them; raw Mode 1 and Mode 2 XA sectors)
   and checks the exe by its SHA-256. A folder it made is a copy too (its `pux-exe.dat`
   checked and copied). A failure removes the half-made folder.
4. **Lays out** the output folder:

| System | Output |
|---|---|
| macOS | `PickUp Express.app` (the program `Contents/MacOS/PickUpExpress`, the game in `Contents/Resources/game`, the game's icon as `AppIcon.icns`, signed ad hoc) and `pux-relay` |
| Linux | `PickUpExpress` (our `pux-game`), `game/`, `pux-relay` and `pickup-express.desktop` (copy it to `~/.local/share/applications` for a menu entry; its icon is `game/pux-icon.png`, the game's own from `Pickup.exe`, written by `pux-install`) |
| Windows | `PickUpExpress.exe` (our `pux-game.exe`, named apart from the original's `Pickup.exe`, decided 2026-12-05; with the game's icon, linked in from `game\pux-icon.ico`), `game\`, `pux-relay.exe` and a shortcut `PickUp Express` |

On macOS, `PUX_WINDOWED=1 ./install.sh <copy> <out>` makes an app that opens in a window
(the original's `-windowed`, set in the app's `LSEnvironment`); without it the app opens
fullscreen, as the original. `GTGL_SCALE=<n>` with it sets the window's size, n times
640 x 480 (default 2 where it fits; the user plays at 1: 2x looks aliased: [improvements.md](../project/improvements.md) 11.3).

`pux-game` run with no folder looks for `game` beside itself (in the app bundle,
`Contents/Resources/game`), and shows a message box when it is not there. Settings and
records go to the user's folder, as before ([game-port.md](game-port.md)). On Windows the
game has no console window; started from a console it writes its log there.

## The CD music: FLAC (10.8, v0.6.0)

`pux-install` writes the image's audio tracks as **FLAC** (lossless: the game plays the
disc's samples exactly) since 10.8, in about 62% of the WAVs' size (PT-BR: 196.9 MB
against 317.8 MB), one track a thread, about 1 s on the Mac. The choice:

| `pux-install` | `install.sh` | `install.cmd` | What |
|---|---|---|---|
| `--music=flac` (default) | `PUX_MUSIC=flac` (default) | `-Music flac` (default) | `Music/TrackNN.flac`, libFLAC 1.5.0 at level 5 (`--flac-level=0..8`) |
| `--music=wav` | `PUX_MUSIC=wav` | `-Music wav` | `Music/TrackNN.wav`, as before v0.6.0 |
| `--music=none`, `--no-music` | `PUX_MUSIC=none`, `PUX_NO_MUSIC=1` | `-Music none`, `-NoMusic` | no music |

A copy that is a game folder with WAVs (an earlier install) gives the same `.flac` files.
A FLAC file is the same, byte for byte, whichever system made it (macOS, Linux, Windows:
[cd-music.md](../game/cd-music.md#flac-and-the-tracks-decoded-as-they-play-108-2026-12-10)).
The game plays `.wav`, `.flac` and `.ogg` tracks. (`PUX_MUSIC` is also, for the game itself,
a folder of tracks to play instead of the game folder's `Music/`: [game-port.md](game-port.md);
`install.sh` reads it before the game ever runs, so the two do not meet, but a shell that
exports `PUX_MUSIC=flac` makes the game look for a folder named `flac`.)

Beside the programs, every install and package carries `LICENSE` (our GPL-3.0-or-later) and
`THIRD-PARTY-LICENSES.md` (SDL3, libFLAC, dr_flac, stb_vorbis, and for the web version libogg
and libvorbis, with the compilers' runtimes: their licenses' whole texts, 10.8.3): beside the
exe on Windows and Linux, in the app's `Contents/Resources` on macOS, in
`/usr/share/doc/pickup-express/` in the deb and rpm (`%license` in the rpm) and the AppImage.

## Packages that carry the game: `build.sh` (8.4)

Decided by the user 2026-12-05: for a tester, a package made from one's own copy that
**carries the game** and plays on another computer as it is (double-click and play; no copy
of the game is needed there). This changes the 2026-12-04 decision of a package with our
programs only. Since v0.6.0 (10.8) they carry the CD music too, as FLAC (above), when the
copy is an image with audio tracks; until then they had none (the WAVs are 300 MB).

```sh
./build.sh --target=appimage --source=<your copy> [--output=<folder>]      # macOS or Linux, with Docker
./build.sh --target=deb --source=<your copy> [--output=<folder>]           # the same
./build.sh --target=rpm --source=<your copy> [--output=<folder>]           # the same
./build.sh --target=dmg --source=<your copy> [--output=<folder>]           # macOS
build.cmd --target=windows --source=<your copy> [--output=<folder>]        # Windows 10 or 11, 64-bit
```

`--source` takes what `pux-install` takes (a `.cue` with its `.bin`, a CloneCD `.ccd`, an
`.iso`, the CD's folder or an installed copy); `--output` defaults to the current folder;
`--target` is matched in any case (`AppImage`). Each package is made on a system of its
kind (the user's design, 2026-12-05; the Linux ones in a Linux container):
`build.sh` refuses `windows` and `build.cmd` the others, each naming the other. All the
targets: `appimage`, `windows`, `dmg`, `deb`, `rpm` (made in the user's order). The
helpers are in `scripts/` (moved there from the root and `tools/` on 2026-12-05, the
user's choice): `install.ps1`, `build.ps1`, `linux/` (the Docker build of the three Linux
packages: `Dockerfile`, `build.sh` outside, `pack.sh` inside, `AppRun`, `icon.py`) and
`dmg/`. `PUX_WINDOWED=1` (and
`GTGL_SCALE=<n>`) before `./build.sh` makes the package open in a window unless told
otherwise, as `install.sh`'s macOS app.

Inside a package the game folder is read-only: the game writes only its settings and its
screenshots, both in the user's folder (screenshots since 8.4.1,
[game-port.md](game-port.md)). `pux-install --music=none` makes the game folder without the
CD music.

**The first tester (2026-12-05, 8.3.2, the user's report):** a friend played the
AppImage that carries the game on his own machine, **Linux Mint** with the **Cinnamon**
desktop, with no problem; everything worked as intended, and he was impressed by its
fidelity to the original.

### The AppImage (8.4.2)

`scripts/linux/build.sh appimage <your copy> <output folder>` (what `build.sh --target=appimage`
runs) makes `PickUp_Express-x86_64.AppImage` in Docker:

- built on **Ubuntu 22.04** with clang 19 (apt.llvm.org), SDL3 and the C++ runtime linked
  in: the programs need only `libc`, `libm` and the loader, glibc 2.35 at most, so it runs
  on distributions from 2022 on. SDL loads X11 or Wayland, OpenGL and the sound system at
  run time.
- **the game in it:** `usr/bin/PickUpExpress` (`pux-game`) and `pux-relay`, the launcher
  (`scripts/linux/AppRun`), and `game/`, made in the container by `pux-install --music=flac`
  from the copy (mounted read-only). The icon is the game's own (`game/pux-icon.png`).
  From the PT-BR `.cue`: 994 files, 149.4 MB, packed into an AppImage of **38.5 MB**
  (2026-12-05, 24 s with the build tree in the Docker volume, now `pux-linux-packages`).
- appimagetool 1.9.1 and the type-2 runtime 20251108, pinned by SHA-256. Docker's Rosetta
  will not run an AppImage as it is (the `AI` magic at byte 8 of its ELF header): the tool
  is unpacked with those bytes zeroed. The same holds for testing the AppImage in a
  container; on a real Linux it runs as it is.

The tester's steps:

```sh
chmod +x PickUp_Express-x86_64.AppImage   # if the download lost the execute bit
./PickUp_Express-x86_64.AppImage                  # play (or double-click it)
./PickUp_Express-x86_64.AppImage -windowed        # in a window (PUX_WINDOWED=1 too)
./PickUp_Express-x86_64.AppImage --relay          # pux-relay, for play over the Internet
```

Settings, records and screenshots go to `~/.local/share/pux/PickupExpress`.

Checked (2026-12-05) on **Debian 13** amd64 in the Windows 11 laptop's VM (GNOME on Wayland, VMware
SVGA3D), the AppImage as it is through FUSE: `--help`; a hidden race (`express-end.txt` and
a Print Screen at frame 4000) whole in 192 s, the settings and `ScreenShots/image000.tga`
(the race, drawn right) in `~/.local/share/pux/PickupExpress`; a visible `-windowed` start
on the desktop ran its 90 s (not seen: the VM's VNC did not answer).

### Linux: deb and rpm (8.4.5)

`scripts/linux/build.sh deb|rpm <your copy> <output folder>` (what `build.sh --target=deb`
and `--target=rpm` run) uses the AppImage's Docker build, the same programs (glibc 2.35 at
most, SDL3 and the C++ runtime linked in) and the same game folder, and lays out one tree
for both:

| Path | What |
|---|---|
| `/opt/pickup-express/PickUpExpress`, `pux-relay` | our programs |
| `/opt/pickup-express/game/` | the game folder (`pux-install --music=flac`); the program finds it beside itself, through the link too (SDL resolves `/proc/self/exe`) |
| `/usr/bin/PickUpExpress`, `/usr/bin/pux-relay` | relative links to them (`rpmbuild` warns about absolute ones) |
| `/usr/share/applications/pickup-express.desktop` | the menu entry (`StartupWMClass=pux.pickupexpress`); with `PUX_WINDOWED=1` at build time its `Exec` sets it with `env` |
| `/usr/share/icons/hicolor/48x48/apps/pickup-express.png` | the game's icon |

- **deb:** `pickup-express_<version>_amd64.deb`, made by `dpkg-deb --root-owner-group
  -Zxz`. `Depends: libc6 (>= 2.35)`, `Recommends: libgl1` (SDL loads OpenGL and the rest at
  run time); section `games`; the maintainer a placeholder (`pickup-express@localhost`).
- **rpm:** `pickup-express-<version>-1.x86_64.rpm`, made by `rpmbuild` (Ubuntu's `rpm`
  package, added to the image), its requirements found by rpm itself (`libc.so.6` up to
  `GLIBC_2.35`, `libm.so.6`, the loader); no debug package, no `brp` post-processing, no
  build-id links; xz payload; `License: GPL-3.0-or-later and Proprietary` (our code, the game).
- The version is the build's name (10.3, [versioning.md](../project/versioning.md)): `0.1.0` on the
  tag, `0.1.0+14.gabc1234` (deb) or `0.1.0^14.gabc1234` (rpm) 14 commits later, so a newer
  package replaces an older one. Until 10.3 it was `1.0` with the build's time as the
  release, which sorts above these: remove such a package first.

The player installs it with the system's tool (`sudo apt install ./pickup-express_….deb`,
`sudo dnf install ./pickup-express-….rpm`, or a double-click into the software center) and
starts PickUp Express from the menu, or `PickUpExpress` in a terminal. Removing it:
`sudo apt remove pickup-express`, `sudo dnf remove pickup-express`. Settings and
screenshots stay in `~/.local/share/pux/PickupExpress`.

Checked (2026-12-05), from the PT-BR `.cue`: the deb 29.5 MB and the rpm 28.8 MB (the
game's 149.4 MB; installed 150 MB); the first build 4.4 min in the new volume (SDL too),
then 36 s each. In clean amd64 containers on the Mac (Rosetta), with only Xvfb and Mesa
added: **Ubuntu 22.04** and **Debian 13** (`apt install ./….deb`) and **Fedora 45**
(`dnf install ./….rpm`): each installed with its dependencies, the links and the menu
entry in place, the 996 files; then `PickUpExpress` from `/usr/bin` with no folder, a
hidden race (`express-end.txt` and a Print Screen at frame 4000) whole in 193-197 s on
llvmpipe, drawn right, and the screenshot in `~/.local/share/pux/PickupExpress/ScreenShots`.

On **Debian 13** in the Windows 11 laptop's VM (GNOME, VMware SVGA3D), the deb installed with `sudo apt
install ./….deb`: the triggers of `hicolor-icon-theme`, `gnome-menus` and
`desktop-file-utils` ran, `desktop-file-validate` passed the menu entry, a newer build
replaced the first as an upgrade, and a hidden race from `PickUpExpress` was whole in
192 s. `gtk-launch pickup-express` (the menu entry's command, as the desktop runs it)
started the game, which showed the main menu, drawn right. The menu itself was not looked
at: the VM's VNC did not answer.

The first deb and rpm (and that day's AppImage) had our drawn 256 x 256 icon instead of
the game's: `pack.sh` moved `game/` into the package before copying `pux-icon.png` out of
it, so the copy failed and the fallback (`icon.py`) was used. Found on the VM (`file` on
the installed icon); fixed by copying from the game's new place. All three now carry the
game's 48 x 48 icon (the rpm's has the same SHA-256 as `game/pux-icon.png`).

### Windows: a folder and a zip (8.4.3)

`build.cmd` runs `scripts/build.ps1` (whatever the PowerShell script policy, as `install.cmd`).
It lays out `<output>\PickUp Express` with `scripts/install.ps1 -Music flac -NoShortcut`: the same
build and tools as the install (llvm-mingw, CMake and Ninja downloaded once into
`build-tools\`), `PickUpExpress.exe` with the game's icon linked in, `pux-relay.exe` and
`game\` (with the CD music as FLAC since v0.6.0, none before), `LICENSE` and
`THIRD-PARTY-LICENSES.md`, but no shortcut (a shortcut holds an absolute path). Then it zips
the folder into `<output>\PickUp_Express-windows-x64.zip`, the folder inside. The player
on the other computer unzips it and runs `PickUpExpress.exe`, which finds `game\` beside
itself. `build.ps1` stops when the folder exists already; the zip is replaced.

**The zip is made entry by entry** (`ZipArchive.CreateEntryFromFile`). The first try,
`ZipFile.CreateFromDirectory` under Windows PowerShell 5.1 (.NET Framework), wrote names
with `\` (`PickUp Express\PickUpExpress.exe`), and, given a `UTF8Encoding` without the BOM,
did not set the UTF-8 flag (bit 11) on the 13 names with Swedish letters
(`Towns/Downtown/textures/väggmur01.gti` and others): .NET sets it only when the encoding
equals `Encoding.UTF8`, so an unzipper read the names' UTF-8 bytes in the DOS code page
(`väggmur01` came out as `vÃ¤ggmur01`). With no encoding given, `ZipArchive` writes ASCII
names as they are and the others in UTF-8 with the flag.

Checked (2026-12-05) on the Windows 11 laptop over SSH, from the PT-BR `.cue`: the package
in 30 s (the build tree there from 8.3.3), the zip **50.4 MB** (998 files: the game's 994,
its icons, the two programs). Unzipped by Windows' `tar.exe`: the same 998 files, names and
SHA-256, `/` in every name, `å` read as `å`. From the unzipped folder, `PickUpExpress.exe`
with no folder given: a hidden race (`express-end.txt` and a Print Screen at frame 4000)
whole in 196 s, 59-60 fps on the NVIDIA's OpenGL 4.6, drawn right; the screenshot in the
settings folder, the game folder left as it was. The exe's resources: the game's icon group
(48 x 48, 32 x 32, 16 x 16).

### macOS: a disk image (8.4.4)

`scripts/dmg/build.sh <your copy> <output folder>` (what `build.sh --target=dmg` runs, on
macOS) makes `PickUp_Express-macOS.dmg`:

- `install.sh` with `PUX_MUSIC=flac PUX_UNIVERSAL=1` (`PUX_NO_MUSIC=1` before v0.6.0), built in
  `build-universal`: the app with the game inside (`Contents/Resources/game`, the CD music as
  FLAC), the licenses in `Contents/Resources`, its program **universal**
  (arm64 and x86_64, macOS 11 on), so it plays on Apple-silicon and Intel Macs. `pux-relay`
  (universal too) goes inside the app, `Contents/MacOS/pux-relay`; beside the app, a link to
  `/Applications` to drag it onto.
- signed **ad hoc** (no Apple Developer ID), then checked (`codesign --verify --deep
  --strict`).
- an **APFS** image, compressed with LZFSE (`hdiutil -format ULFO`). Not HFS+: HFS+ stores
  file names decomposed (NFD), and the 13 game names with Swedish letters, sealed by the
  signature as `pux-install` wrote them (precomposed, NFC), no longer matched: the app in
  the first (HFS+) image failed its check with "a sealed resource is missing or invalid".
  macOS 11 reads APFS images.

The player on the other Mac opens the dmg and drags PickUp Express to Applications. The
first time they open it, macOS refuses it, because it is not signed by a known developer
(Gatekeeper: `spctl` says "rejected" for the ad-hoc signature). Once is enough:

- macOS 15 and later: open it, answer **Done** to "Apple could not verify …", then
  System Settings → Privacy & Security → **Open Anyway** (below Security), and confirm.
- macOS 14 and earlier: Control-click (right-click) the app → **Open** → **Open**.
- or, in Terminal: `xattr -dr com.apple.quarantine "/Applications/PickUp Express.app"`.

(Apple's usual steps for an app from an unidentified developer, not tried here with a
downloaded copy. A notarized app would avoid them; that needs a paid Apple Developer ID.)

Checked (2026-12-05) on the Mac (M3 Max, macOS 27.2.1), from the PT-BR `.cue`: the dmg in 29 s
(9 s again with the build tree), **62 MB** (the game's 149.4 MB; the HFS+ one was 55 MB).
Mounted read-only: the app's signature checked, both programs `x86_64 arm64` with
`minos 11.0`, 996 files in `game/` (the game's 994 and its icons), no `Music/`, the Swedish
names precomposed. From the mounted image, the app's program with no folder given: a hidden
race (`express-end.txt` and a Print Screen at frame 4000) whole natively (arm64, 158 s)
and under Rosetta (`arch -x86_64`, 201 s), no GL errors, drawn right (the fence of a
Swedish-named texture, `stängsel01.gti`, among it); each screenshot in its settings folder.

### Before: the AppImage of our programs (8.3.1, 2026-12-04)

The first test package had no game file in it: `pux-game`, `pux-install`, `pux-relay` and
an icon drawn by `scripts/linux/icon.py` (still the fallback when a copy has no icon),
3.3 MB. The tester made the game folder from their own copy with `--install`, into
`~/.local/share/pickup-express/game`. Its steps:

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

Checked on a real x86_64 Linux (2026-12-05, 8.3.4): **Debian 13** (glibc 2.41) in a VMware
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
| the Swedish `.cue`/`.bin` (10.4, 2026-12-08: `install.sh` on macOS, 8 s with the build up to date) | 827 files, 227.1 MB, in the `.app` | tracks 2-7 (4:27 to 5:23 each) |
| the EN/SV `PUE2.cue` with one `.bin` per track (10.5, 2026-12-09: `install.sh` on macOS, 20 s; `install.cmd` on the Windows 11 laptop, 111 s) | 951 files, 251.3 MB (the disc's Internet Explorer and NT4 installers, setup lists and `TELE2.EXE` left out) | tracks 2-6 (4:29 to 5:12), identical to `cdtracks.py`'s |
| each disc's image and folder with 10.6's `pux-install` (2026-12-10, macOS, `--no-music` from the images), against v0.3.0's from the same image | v0.3.0's folder without the exe, with `pux-exe.dat` (PT-BR 77,976 bytes, PUE1 37,016, PUE2 41,112), every other file byte for byte; no `.exe` left; installing again from the new folder or from a v0.3.0 folder gives the same folder; a damaged `pux-exe.dat` in a copy refused, nothing left behind ([pux-exe-dat.md](../formats/pux-exe-dat.md)) | |

The names come out in NFC (the Joliet names' composed letters); the extraction made with
7-Zip had 13 names in NFD (`grassGång01.gti` and the like). The game finds both
([formats/files.cpp](../../src/formats/files.cpp) compares names by their base letters).

### `--music-spans` (10.7.5)

`pux-install --music-spans <copy>` writes no folder: it lists where each audio track's
samples are in the copy's files, one `music-track <n> <sectors>` line per track and then
its `music-span <n> file <offset> <bytes> <big-endian> <path>` and `music-span <n> silence
0 <bytes> 0 -` lines (the same spans as above, pregaps as silence). The web page reads the
tracks from the dropped image with them ([web.md](web.md#the-cd-music)). A folder or an
`.iso` gives no lines.

## The web version

`./build.sh --target=web [--output=<folder>]` (default `dist/web`) makes the web version's
site: no `--source`, since it holds none of the game. The player gives the copy to the page
itself, which runs this same `pux-install` (compiled to WebAssembly) in the browser:
[web.md](web.md).

## Windows details

- **UTF-8 everywhere:** the programs carry a manifest (`src/win/pux.manifest`) that sets the
  process code page to UTF-8 (Windows 10 1903 and later), so a folder like `C:\Users\João`
  and the 13 texture names with Swedish letters work through the C runtime's narrow
  functions as on macOS and Linux. The name matching itself reads names as UTF-8 on every
  platform (`u8string`). A name the game asks for and no file has (the Swedish release's
  texture search tries each name in several folders) becomes a path through
  `pux::path_latin1` (Latin-1 to UTF-8): built from the raw Latin-1 bytes, Windows' narrow
  to wide conversion threw on `stängsel01.gti` and the game ended (2026-12-08).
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
| Debian 13 **arm64** in VMware Fusion on the Mac (2026-12-05, 8.3.4), nothing installed for building | `./install.sh` from the PT-BR `.cue` (no AppImage for arm64) | the same tool message (Make was there, so only `cmake clang` missing); after `apt install cmake ninja-build clang libsdl3-dev` (clang 19, CMake 3.31.6, SDL 3.2.10) the whole build and install in **10 s** from an empty build folder (4 Apple-silicon cores); the game folder identical to the Mac's, `pux-icon.png` too. A hidden race whole (191 s, 60 fps; VMware SVGA3D, OpenGL 4.3); a visible one on GNOME Wayland whole, its sound stream named "PickUp Express" in PipeWire |
| Debian 13 on a VM (2026-12-05, 8.3.4), nothing installed for building | `./install.sh` from the PT-BR `.cue` | the tool check named what was missing (`cmake ninja clang`) with the apt, dnf and pacman lines; after `apt install cmake ninja-build clang libsdl3-dev` (clang 19, CMake 3.31.6, Ninja 1.12.1, SDL 3.2.10, which brought `pkg-config`) the build used the system's SDL and **failed in `cmake/game_lists.cmake`**: a script run with `cmake -P` starts from CMake 3.x's old policies, and `if(... IN_LIST ...)` needs CMP0057 (every earlier build had CMake 4, which has no old behaviours left). Fixed: the script declares the project's minimum (3.24). The rerun built and installed (20 s, most of it compiled by the first try); the game folder identical to the Mac's; the installed `pux-game` (SDL 3.2.10 from Debian) played a visible race whole on GNOME on Xorg, with sound (212 s, 59-60 fps; SDL 3.2 names its sound stream "SDL Application", 3.4 the program) |
| Debian trixie in Docker, nothing but the packages above | `./install.sh` with clang and SDL built from source | the whole install; the installed `pux-game` played a 1:30 Delivery Express to its results under Xvfb |
| the same, with GCC 14 | | compiles (after `__cdecl` and two clang builtins were made portable) but crashes at start in the chunk reader (`CcChunkReadStream::ChunksLeft`), with or without strict aliasing, lifetime DSE and null-pointer-check deletion. Fixed 2026-12-11 (10.11, [10.11-gcc.md](../project/roadmap/10.11-gcc.md)): `Ptr32`'s offsets computed on integers, and no strict aliasing |
| Debian 13 in Docker (arm64, 2026-12-11, 10.11), GCC 14.2 and clang 19 both there | `./install.sh` from the PT-BR `.cue` | took GCC (`/usr/bin/g++`), built and installed the game (FLAC music); the installed `PickUpExpress` played `express-end.txt` to its end under Xvfb, exit 0. GCC 12, 13 and 15 build the tree and compute as clang too ([10.11-gcc.md](../project/roadmap/10.11-gcc.md)) |
| Wine in Docker | `pux-install.exe` from the `.cue`, then `pux-game.exe` on that folder | the same folder as the Mac's, byte for byte; a race |
| the laptop's Windows 11 Pro (build 26300, x64, en-GB), over SSH (2026-12-05, 8.3.3) | `install.cmd` from the PT-BR `.cue`, Windows PowerShell 5.1 | the first run downloaded and checked the three tools, then CMake failed: `install.ps1` gave it the compiler paths with backslashes, and CMake writes the resource compiler's path as it is into a generated file, where `\P` is an escape (fixed: forward slashes). After the fix the whole install in 1 min 29 s with the tools in place, SDL built from source (`build-tools\` 861 MB unpacked, the build 204 MB, the output 450 MB); its game folder identical to the Mac's, all 1000 files, names and contents. The installed `pux-game.exe`, hidden, played `express-end.txt` whole in 195 s, drawing right, on the NVIDIA RTX 3060's OpenGL 4.6, even from the SSH session |
| Windows 11 Pro **arm64** (build 26100) in VMware Fusion on the Mac, over SSH (2026-12-05, 8.3.4) | `install.cmd` from the PT-BR `.cue`: the x64 tools and the x64 game under Windows' x64 emulation | the whole install first time, **5 min 21 s** with the downloads; the game folder identical to the others (1000 files and `pux-icon.png`). Started from the SSH session the game crashed: VMware's OpenGL (`vm3dgl`) cannot reach the SVGA device without a desktop and falls back to Mesa's llvmpipe, x64 under emulation, whose 256-bit (AVX) code stopped on an illegal instruction (0xC000001D), and at 128 bits (`LP_NATIVE_VECTOR_WIDTH=128`) on a fail-fast (0xC0000409) with no message of ours. Started in the user's desktop session (a scheduled task, `tools/native/run-race.ps1 -Visible`) it played the whole session with sound on VMware's SVGA3D OpenGL 4.3, 56-62 fps, drawn right |
| the same, played by the user (2026-12-05) | the shortcut `PickUp Express`, fullscreen, with sound | the user's first play of the port: the sound effects and the CD music right, no distortion; smooth, no tearing; Alt+Tab works (better than the original's). The car's shadow shows artefacts, as in the original (not looked into) |

## The packages with the CD music (10.8, 2026-12-10)

From the PT-BR `.cue`, after 10.8 (the six tracks as FLAC, 196.9 MB of them):

| Package | Without music (8.4) | With FLAC (10.8) | Made in |
|---|---|---|---|
| AppImage | 38.5 MB | 237.6 MB | 50 s (Docker, the Mac) |
| deb | 29.5 MB | 228.5 MB | 19 s |
| rpm | 28.8 MB | 227.3 MB | 98 s |
| Windows zip | 50.4 MB | 238.6 MB (1,006 files) | 17 s (the Windows 11 laptop) |
| dmg | 62 MB | 253 MB | 29 s |

The FLAC tracks barely compress further, so each package grows by about their 197 MB.
Checked (2026-12-10):

- **Linux:** the deb in clean amd64 containers of **Ubuntu 22.04** and **Debian 13**, the
  rpm in **Fedora 45** (Xvfb and Mesa added): installed with their dependencies, the six
  tracks with the Mac's SHA-256, `LICENSE` and `THIRD-PARTY-LICENSES.md` in
  `/usr/share/doc/pickup-express/` (`rpm -qL` lists both as licenses); a hidden race from
  `/usr/bin/PickUpExpress` with the music played (`SDL_AUDIO_DRIVER=dummy`) and logged
  (`PUX_CDLOG=1`) whole in 193-196 s, the same 17 MCI calls and results as the Mac's.
  (Docker's Ubuntu and Debian images exclude `/usr/share/doc` in
  `/etc/dpkg/dpkg.cfg.d/excludes`: a first run there found the licenses listed by `dpkg -L`
  but not on disk; a real system installs them.)
- **The AppImages** from the PT-BR, Swedish and PUE2 images (237.6, 315.9 and 278.0 MB),
  each unpacked in a clean Fedora 45 container: the licenses in
  `usr/share/doc/pickup-express/`, the tracks with the Mac's SHA-256, a hidden race from
  `AppRun` whole in 195-197 s with the music logged, the same MCI calls as the Mac's.
- **Windows:** the zip on the laptop, unzipped with `tar.exe`: `LICENSE` and
  `THIRD-PARTY-LICENSES.md` beside `PickUpExpress.exe`, the tracks with the Mac's SHA-256;
  a hidden race (`tools/native/run-race.ps1`, the music on and logged) whole in 200 s,
  59-60 fps, the same MCI calls and results as the Mac's.
- **macOS:** the dmg mounted read-only: the signature valid, the program `x86_64 arm64`, the
  licenses in `Contents/Resources`, the tracks with the same SHA-256; a hidden race from the
  mounted image with the music logged natively (197 s) and under Rosetta (201 s), the same
  17 MCI calls and results.
- **`install.sh`** on the Mac with `PUX_MUSIC=flac`, `wav`, `none` and `PUX_NO_MUSIC=1`: the
  app 338 MB, 453 MB, 150 MB, 150 MB; `PUX_MUSIC=bogus` refused before anything is built.
  **`install.cmd`** on the laptop with `-Music flac`, `wav`, `none` and `-NoMusic`: the same
  tracks (the FLAC ones with the Mac's SHA-256), the licenses beside the exe;
  `-Music bogus` refused by PowerShell's parameter check.

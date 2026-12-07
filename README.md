# PickUp Express — reverse engineering and multiplatform port (personal project)

A work-in-progress reimplementation of **PickUp Express**, the 2000 delivery
driving game by Unique Development Studios (Sweden), known in Brazil as
"o jogo do Gugu" (Gugu Games / SBT, 2002). The goal is a faithful port that
runs natively on macOS, Linux and Windows, with LAN and internet multiplayer,
built by reverse engineering the original binaries.

**Status (2026-12-06):** the whole game is ported and runs natively on macOS, Linux
and Windows from your own disc: the menus, the three modes and the championship, the AI, sound, the
CD music, and multiplayer. Multiplayer speaks the original's LAN protocol, so the port
and the original game play together on a LAN. Over the Internet the port plays
through a small relay. The port is checked against the original by recording the original
on Windows XP and replaying its inputs through our code. Milestone 8, done 2026-12-06,
added Linux and Windows builds, a one-script install from your own copy and packages
that carry the game ([docs/port/install.md](docs/port/install.md)). The other disc versions and
a web build are optional work for later (`docs/project/improvements.md`).

## ⚠️ No copyrighted game files here

This repository contains **only our own code and documentation**. It does
**not** contain, and we do **not** distribute:

- the original discs, executables or DLLs (`Pickup.exe`, `Cc.dll`, `gt*.dll`, …),
- any asset or music extracted from them.

The game is © Unique Development Studios / AddGames Advertainment (and Gugu
Games for the Brazilian edition). To build and play, **you supply your own
copy of the game disc**. There is currently no official download; see
`docs/project/distribution.md`.

## Getting the game files (required)

Put your disc images in `originals/` (git-ignored). The tools in `tools/`
read them from there:

```
originals/Pickup-Express_Win_PT-BR_CD.zip   # main target: Brazilian release (BIN/CUE)
originals/Pickup-Express_Win_SV_CD.zip      # optional: Swedish PUE1
originals/PickUp-Express-2_Win_EN-SV_CD.zip # optional: PUE2
```

Extract a disc (Python 3 standard library, 7-Zip and ffmpeg):

```bash
unzip originals/Pickup-Express_Win_PT-BR_CD.zip -d extracted/Pickup-Express_Win_PT-BR_CD
python3 tools/bin2iso.py extracted/Pickup-Express_Win_PT-BR_CD/PICKUP_EXPRESS.BIN \
                         extracted/Pickup-Express_Win_PT-BR_CD/track1.iso
7z x -oextracted/Pickup-Express_Win_PT-BR_CD/disc extracted/Pickup-Express_Win_PT-BR_CD/track1.iso
python3 tools/rip.py extracted/Pickup-Express_Win_PT-BR_CD/PICKUP_EXPRESS.CUE \
                     audio/Pickup-Express_Win_PT-BR_CD
```

`extracted/` and `audio/` are git-ignored.

## Approach

C++20 + SDL3, built with CMake and clang. The original is split into an exe,
an engine DLL (`Cc.dll`, 1,125 exported C++ symbols) and renderer plugins
(`gt*.dll`). The port replaces them **one piece at a time**, with
drop-in replacements that run inside the original game, until everything is
ours and builds natively. See `docs/project/stack-research.md` and
`docs/project/re-feasibility.md`.

## Install and play

With your own copy of the game (the CD, a disc image such as `.cue`/`.bin`, or a folder),
one command builds the programs and makes the game:

```sh
./install.sh <your copy> <output folder>     # macOS, Linux (needs CMake, Ninja, clang)
install.cmd <your copy> <output folder>      # Windows 10/11 (fetches its own compiler)
```

You get `PickUp Express.app` on macOS, or `PickUpExpress` (`PickUpExpress.exe`) with its
`game` folder on Linux and Windows. An image with the audio tracks also gives the CD music.
Today the port plays the Brazilian release (Gugu Games, 2002). Details: `docs/port/install.md`.

A package that carries the game, to play on another computer as it is (no CD music in it
for now):

```sh
./build.sh --target=appimage --source=<your copy> [--output=<folder>]   # Linux x86_64 (needs Docker)
./build.sh --target=deb --source=<your copy> [--output=<folder>]        # the same, or rpm
./build.sh --target=dmg --source=<your copy> [--output=<folder>]        # macOS (Apple silicon and Intel), made on a Mac
build.cmd --target=windows --source=<your copy> [--output=<folder>]     # a folder and a zip, made on Windows
```

## Build for development

```sh
brew install cmake ninja sdl3
cmake -S . -B build -G Ninja && cmake --build build
./build/pux-game extracted/Pickup-Express_Win_PT-BR_CD/disc
```

That is macOS. Linux (arm64, x86_64), Windows x64 and a universal macOS binary build too:
the Linux and Windows builds in Docker (`tools/docker/linux.sh build`,
`tools/docker/windows.sh build`), with SDL3 from your system or, with
`-DPUX_BUNDLED_SDL=ON`, built from its source and linked in (`docs/port/native-builds.md`).

The game reads everything from your disc tree; nothing is bundled. Your settings and
records go to your user folder. For the CD music, write the audio tracks as files next to
the game (or point `PUX_MUSIC` at another folder):

```sh
python3 -I tools/cdtracks.py extracted/Pickup-Express_Win_PT-BR_CD/PICKUP_EXPRESS.CUE \
                             extracted/Pickup-Express_Win_PT-BR_CD/disc/Music
```

**Multiplayer.** On a LAN, Multiplayer works as in the original, with the original too.
The menus are the original's; what it could not do is an environment variable:

| Variable | What |
|---|---|
| `PUX_CONNECT=<host>[:port]` | find a server by address, beyond the broadcast's reach |
| `PUX_RELAY=<relay>[:port]` and `PUX_RELAY_CODE=<code>` | play over the Internet through `pux-relay` (`./build/pux-relay` on a machine both players can reach, UDP 19950): the host gets a code, the others join with it, and no port forward is needed (`docs/port/relay.md`) |

All options: `docs/port/game-port.md`.

The town viewer loads a town with a free camera:
`./build/pux-viewer extracted/Pickup-Express_Win_PT-BR_CD/disc country` (`docs/port/viewer.md`).

## Documentation

| Doc | Content |
|---|---|
| `docs/README.md` | Index of all notes |
| `docs/original/archives.md` | The discs, their layout, file formats (first look) |
| `docs/project/re-feasibility.md` | Binary analysis and milestones |
| `docs/project/stack-research.md` | Language and library choice |
| `docs/original/cheats.md` | The 9 secret passwords |
| `docs/dev/vm-ground-truth.md` | The Windows XP reference VM |
| `docs/original/game-install-and-first-run.md` | What the installer and the first launch do |
| `docs/dev/dev-environment.md` | Mac-side tooling and how the VM is driven |
| `docs/port/viewer.md` | The town viewer: build, controls, how it renders |
| `docs/port/game-port.md` | How the game logic is ported and checked; the native game's options |
| `docs/dev/replay.md` | Recording the original and replaying it through our code |
| `docs/game/sound.md`, `docs/game/cd-music.md` | Sound and the CD music |
| `docs/game/network-protocol.md`, `docs/port/relay.md` | Multiplayer: the original's protocol, and the relay for the Internet |
| `docs/formats/` | File formats (`.gti`, `.ccf`, `.tcfg`, settings file) |

## Legal note

This is an unofficial, personal, non-commercial project for interoperability
and study. It is not affiliated with or endorsed by Unique Development
Studios, AddGames, Gugu Games, SBT, Toyota or any sponsor shown in the game.
All game code, assets, trademarks and the PickUp Express name remain the
property of their respective owners. Do not redistribute the original files
or anything extracted from them.

## License

Copyright (c) 2026 Nivaldo. The original code, tools and documentation written for this
project are released under the [GNU General Public License v3.0 or later](LICENSE)
(GPL-3.0-or-later). That license grants **no rights to PickUp Express itself**.

> This program is free software: you can redistribute it and/or modify it under the terms
> of the GNU General Public License as published by the Free Software Foundation, either
> version 3 of the License, or (at your option) any later version. This program is
> distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even
> the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
> General Public License for more details.

`src/cc/ptrig.h` follows Sun's fdlibm and keeps its notice (free use, the notice kept).

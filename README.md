# PickUp Express — a multiplatform port

A reimplementation of **PickUp Express**, the 2000 delivery driving game by Unique
Development Studios (Sweden), known in Brazil as "o jogo do Gugu" (Gugu Games / SBT, 2002).
Rebuilt from the original's code in C++20 and SDL3, it runs natively on macOS, Linux and
Windows and plays as the original does.

**Status (v0.4.0):** the whole game is ported: the menus, the three modes and the
championship, the AI, sound, the CD music and multiplayer. It plays three releases, each as
its own program does: the Brazilian release (2002), since v0.2.0 the Swedish
PickUp Express (2000) ([docs/port/pue1.md](docs/port/pue1.md)) and since v0.3.0
PickUp Express 2, the English/Swedish release (2001; [docs/port/pue2.md](docs/port/pue2.md)).
Since v0.4.0 the installed game keeps no `Pickup.exe`, only the data it needs from it
([docs/formats/pux-exe-dat.md](docs/formats/pux-exe-dat.md)).
PickUp Express 2 starts in Swedish, as the original does; the option `-language english`
gives English (`./PickUpExpress -language english`; on macOS
`open "PickUp Express.app" --args -language english`).

## No game files here

This repository holds only our own code and documentation: no disc, executable, DLL,
asset or music of the game. To play, you need your own copy of the game. There is no
official download ([docs/project/distribution.md](docs/project/distribution.md)).

## Install and play

With your copy (the CD, a disc image such as `.cue`/`.bin`, or a folder), one command
builds the programs and makes the game:

```sh
./install.sh <your copy> <output folder>     # macOS, Linux (needs CMake, Ninja, GCC or clang)
install.cmd <your copy> <output folder>      # Windows 10/11 (fetches its own compiler)
```

You get `PickUp Express.app` on macOS, or `PickUpExpress` (`PickUpExpress.exe`) with its
`game` folder on Linux and Windows. An image with the audio tracks also gives the CD music.

To play on another computer, a package that carries the game, with the CD music as FLAC
when your copy is an image with audio tracks:

```sh
./build.sh --target=appimage --source=<your copy>   # Linux x86_64 (Docker); deb, rpm too
./build.sh --target=dmg --source=<your copy>        # macOS, made on a Mac
build.cmd --target=windows --source=<your copy>     # a folder and a zip, made on Windows
```

Details: [docs/port/install.md](docs/port/install.md).

### In a browser

The web version is the same game compiled to WebAssembly: the page asks for your copy
once (a `.cue`/`.bin` or CloneCD image, an `.iso`, or the CD's folder), keeps the game's
files in your browser and never uploads them; later visits start at once. Chrome, Firefox
and Safari on a computer. To make the site (it holds none of the game):

```sh
./build.sh --target=web        # into dist/web; serve that folder (HTTPS or localhost)
```

Not published yet. Details: [docs/port/web.md](docs/port/web.md).

## Multiplayer

On a LAN, Multiplayer works as in the original, and the port and the original game play
together. The menus are the original's; the rest is environment variables:

| Variable | What |
|---|---|
| `PUX_CONNECT=<host>[:port]` | find a server by address, beyond the broadcast's reach |
| `PUX_RELAY=<relay>[:port]`, `PUX_RELAY_CODE=<code>` | play over the Internet through `pux-relay`, run on a machine both players can reach (UDP 19950): the host gets a code, the others join with it, no port forward needed ([docs/port/relay.md](docs/port/relay.md)). The web version plays through the relay too (its TCP 19950, WebSocket): `?relay=<relay>:19950&code=<code>` in the page's address |

All options: [docs/port/game-port.md](docs/port/game-port.md).

## Development

```sh
brew install cmake ninja sdl3
cmake -S . -B build -G Ninja && cmake --build build
./build/pux-game <game folder or extracted disc>
```

That is macOS; Linux and Windows build in Docker (`tools/docker/linux.sh build`,
`tools/docker/windows.sh build`; [docs/port/native-builds.md](docs/port/native-builds.md)).
The port replaces the original's exe, engine DLL (`Cc.dll`) and renderer plugins one
piece at a time, and is checked by recording the original on Windows XP and replaying
its inputs through our code ([docs/dev/replay.md](docs/dev/replay.md)).

- Extracting a disc for development: [docs/original/archives.md](docs/original/archives.md)
- All the notes, by subject: [docs/README.md](docs/README.md); the plan: [ROADMAP.md](ROADMAP.md)
- How versions are numbered: [docs/project/versioning.md](docs/project/versioning.md)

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
The libraries built into the programs (SDL3, libFLAC, dr_flac, stb_vorbis, and libogg and
libvorbis in the web version) and the compilers' runtimes keep their own licenses, whose
texts are in [THIRD-PARTY-LICENSES.md](THIRD-PARTY-LICENSES.md); every install and package
carries that file and `LICENSE`.

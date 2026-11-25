# PickUp Express — reverse engineering and multiplatform port (personal project)

A work-in-progress reimplementation of **PickUp Express**, the 2000 delivery
driving game by Unique Development Studios (Sweden), known in Brazil as
"o jogo do Gugu" (Gugu Games / SBT, 2002). The goal is a faithful port that
runs natively on macOS, Linux and Windows, with LAN and internet multiplayer,
built by reverse engineering the original binaries.

**Status:** research and setup. Nothing is playable yet. See `docs/` for what's
known so far.

## ⚠️ No copyrighted game files here

This repository contains **only our own code and documentation**. It does
**not** contain, and we do **not** distribute:

- the original discs, executables or DLLs (`Pickup.exe`, `Cc.dll`, `gt*.dll`, …),
- any asset or music extracted from them.

The game is © Unique Development Studios / AddGames Advertainment (and Gugu
Games for the Brazilian edition). To build and play, **you supply your own
copy of the game disc**. There is currently no official download; see
`docs/distribution.md`.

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
ours and builds natively. See `docs/stack-research.md` and
`docs/re-feasibility.md`.

## Town viewer (first code)

Loads the towns straight from your extracted disc (nothing is bundled):

```sh
brew install cmake ninja sdl3
cmake -S . -B build -G Ninja && cmake --build build
./build/pux-viewer extracted/Pickup-Express_Win_PT-BR_CD/disc country
```

Controls and details: `docs/viewer.md`.

## Documentation

| Doc | Content |
|---|---|
| `docs/README.md` | Index of all notes |
| `docs/archives.md` | The discs, their layout, file formats (first look) |
| `docs/re-feasibility.md` | Binary analysis and milestones |
| `docs/stack-research.md` | Language and library choice |
| `docs/cheats.md` | The 9 secret passwords |
| `docs/vm-ground-truth.md` | The Windows XP reference VM |
| `docs/game-install-and-first-run.md` | What the installer and the first launch do |
| `docs/dev-environment.md` | Mac-side tooling and how the VM is driven |
| `docs/viewer.md` | The town viewer: build, controls, how it renders |
| `docs/formats/` | File formats (`.gti`, `.ccf`, `.tcfg`, settings file) |

## Legal note

This is an unofficial, personal, non-commercial project for interoperability
and study. It is not affiliated with or endorsed by Unique Development
Studios, AddGames, Gugu Games, SBT, Toyota or any sponsor shown in the game.
All game code, assets, trademarks and the PickUp Express name remain the
property of their respective owners. Do not redistribute the original files
or anything extracted from them.

## License

The original code, tools and documentation written for this project are
released under the [MIT License](LICENSE). That license grants **no rights to
PickUp Express itself**.

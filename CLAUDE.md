# PickUp Express RE + port — working notes for agents

## Project

Reverse engineering of PickUp Express (UDS, 2000; Brazilian Gugu Games release
2002) and a faithful multiplatform port. Main target: the **PT-BR disc**
(`Pickup.exe` built 2002-10-15, PUE2 engine). Plan and milestones:
`docs/re-feasibility.md`. Stack: `docs/stack-research.md` (C++20 + SDL3,
incremental drop-in replacement of `gt*.dll` → `Cc.dll` → `Pickup.exe`).

Steps are numbered as a ladder (4, 4.4, 4.4.5, 4.4.5.1), never with letters; commits
before 2026-11-28 used letters (4d5 = 4.4.5).

Progress board: `TODO.md` (committed since 2026-12-05; the repo is private). Keep it updated as tasks
start and finish: `[~]` in progress, `[x]` done with the commit hash.
**Every finding also goes into `docs/`** (the board only tracks steps): VM setup →
`docs/vm-ground-truth.md`, game behaviour → `docs/game-install-and-first-run.md`
or a new topic doc, Mac tooling → `docs/dev-environment.md`; add new docs to
`docs/README.md`.

## Layout

- `originals/`: the user's own game ZIPs (git-ignored, never commit)
- `extracted/<zip-name>/`: BIN/CUE, `track1.iso`, `disc/` file tree (git-ignored)
- `audio/<zip-name>/`: CD-audio WAVs ripped by `tools/rip.py` (git-ignored; deleted 2026-12-05,
  rip again when needed: `pux-install` writes the game's music itself)
- `tools/`: our scripts (Python 3 standard library only); the reference for formats
- `install.sh`/`.cmd`, `build.sh`/`.cmd` (root): what a player types; their helpers in
  `scripts/` (`install.ps1`, `build.ps1`, `linux/`: AppImage, deb, rpm in Docker; `dmg/`).
  See `docs/install.md`
- `src/formats/`, `src/engine/`, `src/viewer/`, `tests/`: the C++20 port (CMake + Ninja, SDL3,
  OpenGL 3.3); build into `build/` (git-ignored). Programs take the disc path;
  never bundle or commit game data or screenshots of it. See `docs/viewer.md`
- `src/gtmodern/`: `gtModern.dll`, our renderer plugin for the original game
  (32-bit MSVC ABI, `src/gtmodern/build.sh` → `build-gtmodern/`). See `docs/gtmodern.md`
- `src/cc/`: our `Cc.dll` for the original game, forwarding what isn't implemented yet to
  the original renamed `CcOrig.dll` (`src/cc/build.sh <disc>` → `build-cc/`). See
  `docs/cc-replacement.md`
- `.wine/`: a Wine prefix with a game copy, from the early milestones (git-ignored, never
  commit; deleted 2026-12-05: Windows tests run in Docker or on the VMs)
- `docs/`: research notes; `docs/sources/` holds the XP tools' download manifest
- `captures/`: run outputs and the original's recordings on XP (`captures/pxrec/`),
  git-ignored. Other
  `captures/...` paths in the docs are records of past runs, not files to look for
- `analysis/`: the decompiler output (git-ignored, never commit)

Disc file tree for analysis: `extracted/Pickup-Express_Win_PT-BR_CD/disc/`.

## Rules

- **Never commit game files** (exe/dll/assets/audio/ISOs) or anything derived
  from them. Same distribution model as `../skifree`: our code only, and the
  player supplies the disc.
- **Private-first repo**: the GitHub repo is private. Personal or private data
  is allowed while private, but flag it in docs as "scrub before public". The
  history gets audited and cleaned before any public release.
- Commits follow **Conventional Commits** (skill `conventional-commits`).
  Commit or push only when asked.
- Docs: plain, concrete English; tables for inventories; cite sources (URLs,
  Wayback timestamps, file offsets). Mark anything inferred or unverified as such.
- Python tools: read untrusted disc data by path argument, and run with `python3 -I`.

## Tooling

- RE: REA MCP (`rea`, user scope in the agent profiles) with
  Ghidra 12.2 from Homebrew (`GHIDRA_INSTALL_DIR=/opt/homebrew/opt/ghidra/libexec`,
  JDK from `/opt/homebrew/opt/openjdk`), plus REA's `reverse-engineer-anything` skill.
- Ground truth: Windows XP VM in VMware on a separate x86 Windows 11 laptop.
  Reachable over the built-in VMware VNC (VNC MCP `@hrrrsn/mcp-vnc`) and SSH
  through VMware NAT port forwarding (`tools/vm/xp.sh`, state in `.vm/`). The
  Mac's own XP VM is emulated and too slow for this. Details and gotchas:
  `docs/vm-ground-truth.md`, `docs/dev-environment.md`.
- VM work goes **one step at a time**: check the VM state first, report each
  step's result, and wait for the user's OK before changes they haven't
  approved. Never install or copy game files into the VM before the user has
  taken the snapshot they asked for.
- Skills: `npx skills experimental_install -a claude-code` restores them from
  `skills-lock.json`.

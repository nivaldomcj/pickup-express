# PickUp Express RE + port — working notes for agents

## Project

Reverse engineering of PickUp Express (UDS, 2000; Brazilian Gugu Games release
2002) and a faithful multiplatform port. Main target: the **PT-BR disc**
(`Pickup.exe` built 2002-10-15, PUE2 engine). Plan and milestones:
`docs/project/re-feasibility.md`. Stack: `docs/project/stack-research.md` (C++20 + SDL3,
incremental drop-in replacement of `gt*.dll` → `Cc.dll` → `Pickup.exe`).

Steps are numbered as a ladder (4, 4.4, 4.4.5, 4.4.5.1), never with letters; files
from before 2026-11-28 used letters (4d5 = 4.4.5). Commit messages use today's numbers (the
curated history renamed them, ROADMAP 12.1).

Progress board: `ROADMAP.md`. Keep it updated as tasks
start and finish: `[~]` in progress, `[x]` done with the commit hash.
The board keeps one short line per step (number, title linked to its details, commits);
the details (plan, decisions, what was found and checked) go in the item's doc in
`docs/project/roadmap/` (one per item, a heading per step; a new item gets its own doc).
**Every finding also goes into `docs/`** (the board only tracks steps): VM setup →
`docs/dev/vm-ground-truth.md`, game behaviour → `docs/original/game-install-and-first-run.md`
or a new topic doc, Mac tooling → `docs/dev/dev-environment.md`; add new docs to
`docs/README.md`, in the folder of its subject (`project/`, `original/`, `engine/`,
`game/`, `formats/`, `port/`, `dev/`). Research about the release, its companies and its people, and
anything machine-specific, goes to `private/` instead (see Rules).

## Layout

- `originals/`: the user's own game ZIPs (git-ignored, never commit)
- `extracted/<zip-name>/`: BIN/CUE, `track1.iso`, `disc/` file tree (git-ignored)
- `audio/<zip-name>/`: CD-audio WAVs ripped by `tools/rip.py` (git-ignored; deleted 2026-12-05,
  rip again when needed: `pux-install` writes the game's music itself)
- `tools/`: our scripts (Python 3 standard library only); the reference for formats
- `install.sh`/`.cmd`, `build.sh`/`.cmd` (root): what a player types; their helpers in
  `scripts/` (`install.ps1`, `build.ps1`, `linux/`: AppImage, deb, rpm in Docker; `dmg/`).
  See `docs/port/install.md`
- `src/formats/`, `src/engine/`, `src/viewer/`, `tests/`: the C++20 port (CMake + Ninja, SDL3,
  OpenGL 3.3); build into `build/` (git-ignored). Programs take the disc path;
  never bundle or commit game data or screenshots of it. See `docs/port/viewer.md`
- `src/gtmodern/`: `gtModern.dll`, our renderer plugin for the original game
  (32-bit MSVC ABI, `src/gtmodern/build.sh` → `build-gtmodern/`). See `docs/port/gtmodern.md`
- `src/cc/`: our `Cc.dll` for the original game, forwarding what isn't implemented yet to
  the original renamed `CcOrig.dll` (`src/cc/build.sh <disc>` → `build-cc/`). See
  `docs/port/cc-replacement.md`
- `.wine/`: a Wine prefix with a game copy, from the early milestones (git-ignored, never
  commit; deleted 2026-12-05: Windows tests run in Docker or on the VMs)
- `docs/`: research notes, a folder per subject (index: `docs/README.md`); `docs/sources/` holds the XP tools' download manifest
- `captures/`: run outputs and the original's recordings on XP (`captures/pxrec/`),
  git-ignored. Other
  `captures/...` paths in the docs are records of past runs, not files to look for
- `analysis/`: the decompiler output (git-ignored, never commit)
- `private/`: a local-only git repository of its own (git-ignored here, never pushed): the
  research about the release, its companies and people, the full machine setup, and the
  pre-public scrub's tools (`private/scrub/`). See `private/README.md`
- `CLAUDE.local.md` (git-ignored): machine-specific instructions (test machines, MCP servers)

Disc file tree for analysis: `extracted/Pickup-Express_Win_PT-BR_CD/disc/`.

## Rules

- **Never commit game files** (exe/dll/assets/audio/ISOs) or anything derived
  from them. Same distribution model as `../skifree`: our code only, and the
  player supplies the disc.
- **Public-safe**: this repository is meant to go public (private until there is a web
  version; its history was curated for that on 2026-12-06, ROADMAP 12.1). Never commit
  personal data of other people (names of private individuals, contacts), machine
  identifiers (LAN addresses, accounts, keys, host-key fingerprints, agent profile names),
  the research about the release, its companies and people, or the game-derived
  `analysis/` and `captures/`. Those go to `private/`, `.vm/config` or `CLAUDE.local.md`;
  public docs never link into `private/`. Write machines generically ("the Windows 11
  laptop", "the XP VM", `<laptop-ip>`). Before a push, `python3 -I
  private/scrub/audit.py tree .` must report no hits.
- Commits follow **Conventional Commits** (skill `conventional-commits`).
  Commit or push only when asked.
- Docs: plain, concrete English; tables for inventories; cite sources (URLs,
  Wayback timestamps, file offsets). Mark anything inferred or unverified as such.
- Python tools: read untrusted disc data by path argument, and run with `python3 -I`.

## Tooling

- RE: REA MCP (`rea`, user scope in the agent profiles) with
  Ghidra 12.2 from Homebrew (`GHIDRA_INSTALL_DIR=/opt/homebrew/opt/ghidra/libexec`,
  JDK from `/opt/homebrew/opt/openjdk`), plus REA's `reverse-engineer-anything` skill.
- Ground truth: Windows XP VMs in VMware on a separate x86 Windows 11 laptop.
  Reachable over the built-in VMware VNC (VNC MCP `@hrrrsn/mcp-vnc`) and SSH
  through VMware NAT port forwarding (`tools/vm/xp.sh`; keys, pinned host keys and the
  machines' addresses in `.vm/`, git-ignored). The Mac's own XP VM is emulated and too
  slow for this. Details and gotchas: `docs/dev/vm-ground-truth.md`,
  `docs/dev/dev-environment.md`; the MCP server names in `CLAUDE.local.md`.
- VM work goes **one step at a time**: check the VM state first, report each
  step's result, and wait for the user's OK before changes they haven't
  approved. Never install or copy game files into the VM before the user has
  taken the snapshot they asked for.
- Skills: `npx skills experimental_install -a claude-code` restores them from
  `skills-lock.json`.

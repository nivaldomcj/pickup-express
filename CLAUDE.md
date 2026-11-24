# PickUp Express RE + port — working notes for agents

## Project

Reverse engineering of PickUp Express (UDS, 2000; Brazilian Gugu Games release
2002) and a faithful multiplatform port. Main target: the **PT-BR disc**
(`Pickup.exe` built 2002-10-15, PUE2 engine). Plan and milestones:
`docs/re-feasibility.md`. Stack: `docs/stack-research.md` (C++20 + SDL3,
incremental drop-in replacement of `gt*.dll` → `Cc.dll` → `Pickup.exe`).

Progress board: `TODO.md` (local, git-ignored). Keep it updated as tasks
start and finish: `[~]` in progress, `[x]` done with the commit hash.

## Layout

- `originals/`: the user's own game ZIPs (git-ignored, never commit)
- `extracted/<zip-name>/`: BIN/CUE, `track1.iso`, `disc/` file tree (git-ignored)
- `audio/<zip-name>/`: ripped CD-audio WAVs (git-ignored)
- `tools/`: our scripts (Python 3 standard library only, so far)
- `docs/`: research notes; `docs/sources/` holds the XP tools' download manifest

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
  through VMware NAT port forwarding. The Mac's own XP VM is emulated and too
  slow for this.
- Skills: `npx skills experimental_install -a claude-code` restores them from
  `skills-lock.json`.

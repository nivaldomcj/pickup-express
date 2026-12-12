# 10 Faithful releases, v0.x

Details of ROADMAP 10; the board with every step's status: [ROADMAP.md](../../../ROADMAP.md).

Faithful releases, v0.x (the user, 2026-12-06): what keeps the game faithful to and compatible with the original (docs/project/versioning.md): first the checks left from earlier milestones (10.1, 10.2: noted 2026-12-03, done 2026-12-06, last b272581), then optional work. 10.3-10.13 were 13.1-13.11 earlier on 2026-12-06 and, before that, the 11.N each one names; older ROADMAP versions use the numbers of their time, commit messages today's (renamed in the curated history, 12.1). Renumbered 2026-12-10 into the order of work (the user): 10.8 was 10.10, 10.9 10.13, 10.10 10.12, 10.12 10.8, 10.13 10.9; 10.11 kept its number.

## When to tag a new MINOR

When to tag a new MINOR (now v0.7.0; docs/project/versioning.md): `v0.N.0` when an item a player can get is done and checked: a disc supported (10.4 PUE1, 10.5 PUE2), the web build (10.7), the game installed without `Pickup.exe` (10.6), the music in the packages (10.8), the crash log and the GCC build (10.10, 10.11: a file and a message on a crash, and a build with GCC alone; new, so a MINOR by [versioning.md](../versioning.md)'s table, both in `v0.7.0`; the user, 2026-12-11). Work players don't see (10.3 versioning) ships inside the next MINOR, or alone as a PATCH (`v0.N.1`), as do fixes. Before any tag: the native builds and their checks pass on every platform, the replays stay exact, and the game still plays the original on a LAN (the web build excepted). The last 0.x is tagged before the first item of section 11 goes in (that one is 1.0.0).

## 10.1 Listen to the native sound and CD music

2026-12-05: the user played the install.cmd build on the Windows 11 laptop with sound: effects and music right, no distortion, smooth, no tearing, Alt+Tab better than the original; car-shadow artefacts as in the original (not looked into). (Was: checked only by measurement; 3D fade/pan/Doppler follow DirectSound's docs; music volume linear, 6.8 inferred)

## 10.2 `pux-game-clock-check` crashes

b272581: it now takes the game folder and loads its Pickup.exe (exe::load), as pux-game does; 57 of 57 lines agree. (Was: segfault in the game's clock log, clock.h:105 -> sys::log at sys.cpp:47: the test did not load the exe's strings; seen 2026-12-02)

## 10.3 Versioning

5c69310, 2026-12-07 (user 2026-12-06, docs/project/versioning.md; was 11.26): releases as SemVer tags (MAJOR 0 faithful and compatible with the original; 1.0.0 the first behaviour change; 2.0.0 and later each a break; the public release any version), the tag v0.1.0 (the faithful port, signed; moved 2026-12-07 to include 10.3, the docs in folders, the GPL-3.0 license and the shorter README, docs/project/versioning.md); every build named by `git describe --tags --dirty` (cmake/version.cmake, scripts/version.sh; without .git passed in by the Docker builds, or from .git-archival.txt in a ZIP), written first in pux-game's log, `--version` on pux-game, pux-relay and pux-install; the deb (0.1.0+14.gabc1234), rpm (0.1.0^14.gabc1234) and macOS app versions from it (was fixed: 1.0 + the build's time). Checked: the macOS app, deb and rpm built and their versions read back, the Windows cross-build. Left for later: the relay protocol's version check (frames' PXR1) with 11.16, the settings magic after PCF3 with 11.20. → docs/project/improvements.md

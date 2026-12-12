# PickUp Express — exploration notes

Research and reverse-engineering notes on **PickUp Express** (Unique Development
Studios, Sweden, 2000), its sequel **PickUp Express 2** (2001), and the Brazilian
release by **Gugu Games / SBT** (2002) known as "o jogo do Gugu".

Where a new doc goes: the folder whose subject it is; add it to its table here.

## The project: `project/`

The plan, the choices behind it, and what comes after the port: improvements, versions, what goes public.

| Doc | Contents |
|---|---|
| [re-feasibility.md](project/re-feasibility.md) | Binary analysis and plan for a cross-platform port + online multiplayer |
| [stack-research.md](project/stack-research.md) | Language/library options for the port and the recommended stack |
| [roadmap/](project/roadmap/README.md) | The details of every ROADMAP item (plan, decisions, results per step), one doc per item; the board keeps a line per step |
| [improvements.md](project/improvements.md) | After the port, two lists: the faithful 0.x releases (ROADMAP 10: versioning, the PUE1 and PUE2 ports, no `Pickup.exe` installed, the web build, the code format and idiomatic C++, the music in the packages, a GCC build) and the behaviour changes from 1.0.0 (ROADMAP 11) |
| [versioning.md](project/versioning.md) | How versions are numbered (2026-12-06): SemVer release tags, MAJOR 0 faithful to the original (`v0.1.0` the faithful port), 1 the behaviour changes, 2+ each a break; builds named by `git describe`; the network protocol and settings file versions |
| [distribution.md](project/distribution.md) | What goes public and what never does (code, docs, a web version; never the game's files), and how a player gets the game (2026-12-06) |

## The original game: `original/`

The releases and their discs, what the installer and the game do on Windows, the passwords.

| Doc | Contents |
|---|---|
| [archives.md](original/archives.md) | The 5 source ZIPs, disc images, how they were extracted, what's on each disc |
| [disc-inventory.md](original/disc-inventory.md) | Every file type on the PUE1/PUE2/PT-BR discs, what changed between releases (towns/cars renamed, de-branded Toyotas, posters, packages) |
| [audio.md](original/audio.md) | CD-audio soundtrack rip and cross-disc comparison |
| [cheats.md](original/cheats.md) | The 9 secret passwords, confirmed in `Pickup.exe` |
| [variants.md](original/variants.md) | The other releases (PUE1 Swedish, PUE2 English/Swedish): their programs against the PT-BR one, and the port on their data (10.4, 10.5) |
| [pue1-exe.md](original/pue1-exe.md) | PUE1's `PickUp.exe` against PT-BR's, for its port (10.4.1): inventory, function pairs and grades, moved offsets, pxrec's addresses, its `Cc.dll`, the tools that made them |
| [pue2-exe.md](original/pue2-exe.md) | PUE2's `Pickup2.exe` and `Cc.dll` against PT-BR's and PUE1's, for its port (10.5.1): function pairs and grades, the game object's moved fields, pxrec's addresses, settings and language, a `Cc.dll` identical to PT-BR's |
| [game-install-and-first-run.md](original/game-install-and-first-run.md) | What the PT-BR installer and the first launch do (files, registry, settings file, renderer choice, menus) |
| [api-trace-menus.md](original/api-trace-menus.md) | API Monitor trace of launch → menus → exit: DirectDraw/DirectInput/DirectSound/MCI usage, per-frame loop, files loaded |
| [api-trace-race.md](original/api-trace-race.md) | API Monitor trace of a Delivery Express race: 3D sound, music track changes, files loaded, blind spots (D3D7, timers) |

## The engine (`Cc.dll`): `engine/`

The original engine read from the code: its classes, the scene and render path, timing, the renderer plugins.

| Doc | Contents |
|---|---|
| [engine-cc.md](engine/engine-cc.md) | **Engine overview** (`Cc.dll`): layers, a session from startup to exit, shared conventions, where each part is documented; 115 classes by subsystem; the `Gt*` side: `GtDevice` base (blits, clip window, clipping, plugin loading), `GT_FMT`, images and `.gti`/TGA/`.pic` files, textures, fonts |
| [engine-scene.md](engine/engine-scene.md) | `Cc.dll` scene engine: camera and render path (portals, projection, culling, sorting), world/rooms/BSP/scene graph, meshes and materials (vertex colour, alpha), lights, projectors, lens flares; class layouts; what the port needs |
| [engine-timing.md](engine/engine-timing.md) | Ghidra: main loop, game clock (10 µs ticks), task scheduler, **physics at a fixed 100 Hz** |
| [renderer-plugin.md](engine/renderer-plugin.md) | The renderer interface, plugin side: launcher button → `gt*.dll`, `GtDevice` vtable (49 slots, names, arguments, base behaviour), batch/blend/Z states, `GtVertex` and the D3D vertex, the 5 plugins compared |

## The game (`Pickup.exe`): `game/`

The original program read from the code: its functions, the car, sound, CD music, the network.

| Doc | Contents |
|---|---|
| [pickup-exe.md](game/pickup-exe.md) | **Inventory of `Pickup.exe`** for the port: all 620 functions (121 that Ghidra misses, found through the vtables) in 23 areas, the 47 vtables and their classes, the globals, the startup path, the state machine with enter/leave per mode, a leaves-first porting order |
| [vehicle.md](game/vehicle.md) | The car's 100 Hz update (`Pickup.exe` `0x435250`, collision, wheels): object fields, what it reads and writes outside the car, what offline verification has to capture |
| [sound.md](game/sound.md) | Sound effects: the DirectSound engine (devices, samples, voices and ids, every DirectSound call, the WAV loader, 2D/3D), every use by the game, the disc's 32 WAVs, what the port needs (milestone 5) |
| [cd-music.md](game/cd-music.md) | The CD music: how the game opens, plays and loops CD tracks and which plays where; the port (MCI/mixer layer, the three functions, pxrec's MCI records), the track files, the emulation natively and in our Windows exe, the volume curve |
| [network-protocol.md](game/network-protocol.md) | LAN multiplayer read from the code: the four link classes (UDP/IPX host/client), the datagram header, discovery by broadcast, joining, acks, resends, ordering and timeouts, the server info, the link events and game messages, IPX unreachable in PT-BR, quirks, what it means for the port; milestone 7's checks on the wire (net1-net15): the originals on the XP VMs, the port against them, the native game, `PUX_CONNECT`, a simulated Internet |

## File formats: `formats/`

The disc's file formats, with the tools that read them.

| Doc | Contents |
|---|---|
| [ccf.md](formats/ccf.md) | `.ccf` scenes: `CcFf` chunks, rooms/BSP, materials, mesh/null/light blueprints and instances, portals, LOD, transforms, load flags; parser/OBJ exporter `tools/ccf.py` |
| [ccm.md](formats/ccm.md) | `.ccm` surface materials (friction, absorption): exporter input, baked into `.ccf` chunk `0x2153` |
| [fnt.md](formats/fnt.md) | `.fnt` bitmap fonts: parsing and drawing rules of `GtFont`, the PT-BR accent additions, glyph coverage |
| [gti.md](formats/gti.md) | `.gti` images: `GtIm` chunks, `Imag` layout (palette, mips), pixel byte orders, `CRC0` checksum; decoder `tools/gti.py` |
| [lang.md](formats/lang.md) | `.lang` UI strings (key table in the exe, an original lookup bug), `.spn` sponsor links |
| [vcfg.md](formats/vcfg.md) | `.vcfg` vehicle configs: 193-byte layout, mass, inertia, wheels, package capacity, menu ratings; PT-BR = PUE2 values |
| [tcfg.md](formats/tcfg.md) | `.tcfg` town variant config: allowed game modes, music track, level-designer credits |
| [markers.md](formats/markers.md) | Gameplay markers in `.ccf` nulls: pickup/drop/spawn/fuel/AI points, package allow/deny lists, the empty `town.pnt` override, the AI graph built at load |
| [pickupexpress-cfg.md](formats/pickupexpress-cfg.md) | `PickupExpress.cfg`: XOR encoding, player profile, records tables, locked-content list (maps to the passwords) |
| [pux-exe-dat.md](formats/pux-exe-dat.md) | `pux-exe.dat`, our file: the exe's data window (strings, tables, globals' starting values) that `pux-install` writes in place of the exe (10.6); each release's window, the header, the checks |

## The port: `port/`

What we build: the game port, our `Cc.dll`, `gtModern.dll` and `Pickup.exe` for the original, the programs, the relay, the install and the packages.

| Doc | Contents |
|---|---|
| [game-port.md](port/game-port.md) | Porting `Pickup.exe`'s game logic (`src/game`): one source, three builds, the object model, substitution inside the original, how to port a function, the native game |
| [pue1.md](port/pue1.md) | PUE1's port, the Swedish release (10.4): its own copy of the game code (`src/pue1`), how the builds pick a release (the exe's stamp, its SHA-256 in `pux-game`), the substitution table as the list of what is ported for PUE1, what was checked |
| [pue2.md](port/pue2.md) | PUE2's port, the English/Swedish release (10.5): its own copy of PT-BR's game code (`src/pue2`), ported function by function and checked inside the original (550 substituted, every recording and the LAN exact), what PUE2 does otherwise, the native game, its install, platforms and LAN |
| [cc-replacement.md](port/cc-replacement.md) | Our `Cc.dll` for the original game: exports forwarded to the original (`CcOrig.dll`) until implemented; maths classes reimplemented bit-exact; differential test `ccdiff`; the game's x87 precision per renderer (24-bit under Direct3D, and under gtModern since it matches); x87 vs SSE; now all 1,125 exports ours |
| [gtmodern.md](port/gtmodern.md) | `gtModern.dll`: our OpenGL renderer plugin for the original game — cross-build from macOS, MSVC-ABI matching and checks, rendering vs. `gtDirect3D`, XP VM results, Wine (dropped) |
| [pickup-standalone.md](port/pickup-standalone.md) | Our own 32-bit `Pickup.exe` (`src/pickup`, `PUX_STANDALONE`): what it imports, `PickupOriginal.exe` for the original's data and dialog, the start-up, status |
| [viewer.md](port/viewer.md) | Town viewer (`pux-viewer`, C++20 + SDL3 + OpenGL 3.3): build, controls, rendering vs. the original, next steps |
| [drive.md](port/drive.md) | `pux-drive`: driving a car around a town in our engine (milestone 3): controls, what is ported and what is ours |
| [relay.md](port/relay.md) | `pux-relay`, network play over the Internet (7.8): the relay client in the port's socket layer (`PUX_RELAY`, `PUX_RELAY_CODE`), virtual addresses, the frames, the relay program, the checks (the Mac and a VM with no port forward, replays exact) |
| [install.md](port/install.md) | The one-command install (8.2): `install.sh` / `install.cmd` build from source and make the game from the player's copy (`pux-install`: a folder, `.iso`, `.cue`/`.bin`, CloneCD; the CD music as WAVs), what each system gets, Windows' UTF-8 manifest; `build.sh` / `build.cmd`, packages that carry the game (8.4: the Linux AppImage, deb and rpm, the Windows folder and zip, the macOS dmg); what was checked |
| [web.md](port/web.md) | The web version (10.7): the game compiled to WebAssembly with Emscripten, the page that asks for the player's copy once and keeps it in IndexedDB, the CD music played from the image and saved as Ogg Vorbis, network games through the relay's WebSocket, `build.sh --target=web`, the address options and `tools/web/run.mjs` (Chrome, Firefox, Safari), what changed from the native game and what was checked |
| [crash-log.md](port/crash-log.md) | The crash log (10.10): where `pux-game`'s report goes on each system, what it holds (the build, the fault, the stack by name from the program's own symbol table, the reason, the game's last log lines), how it works on Linux, macOS and Windows, the web page's report, how to read one, what was checked |
| [native-builds.md](port/native-builds.md) | The native programs on macOS (arm64, x86_64, universal), Linux (arm64, x86_64) and Windows x64 (8.1): building (Docker for Linux and Windows, `PUX_BUNDLED_SDL`), running hidden under Xvfb and Wine, the stacks moved into the arena, the Windows socket layer, a null `this` kept null, what each build played |

## Development: `dev/`

The tools and test machines: the Mac, the XP VMs, recording and replaying the original.

| Doc | Contents |
|---|---|
| [dev-environment.md](dev/dev-environment.md) | Mac-side setup: REA/Ghidra, VNC MCP, SSH helper, building XP helpers |
| [vm-ground-truth.md](dev/vm-ground-truth.md) | The Windows XP reference VM: host, network, access, tools, audio and CD-audio fixes, snapshots |
| [replay.md](dev/replay.md) | Recording and replaying sessions of the original game (`pxrec` DINPUT.dll proxy): what is recorded, the VM setup, first bit-exact replay |

## Repo layout

```
originals/*.zip           original downloads (git-ignored)
extracted/<zip-name>/     unpacked ZIPs, track1.iso, disc/ file tree (git-ignored)
audio/<zip-name>/         ripped CD-audio tracks as WAV (git-ignored)
tools/                    helper scripts (bin2iso, audio rip, audio compare)
tools/vm/                 driving the XP VM from the Mac (SSH helper, XP scripts)
tools/xp/                 small Win32 helpers built for the XP VM
src/formats/, src/viewer/ C++ port: format readers, town viewer (docs/port/viewer.md)
src/engine/               engine logic ported from Cc.dll / Pickup.exe (BSP line test, AI graph)
src/gtmodern/              gtModern.dll renderer plugin for the original game (docs/port/gtmodern.md)
src/cc/                   our Cc.dll for the original game, class by class (docs/port/cc-replacement.md)
src/game/                 Pickup.exe's game logic, ported (docs/port/game-port.md)
src/pue1/                 PUE1's (Swedish) copy of src/game and src/vehicle, being ported (docs/port/pue1.md)
src/pue2/                 PUE2's (English/Swedish) copy of src/game and src/vehicle, ported (docs/port/pue2.md)
src/pickup/               our own Pickup.exe from src/game (docs/port/pickup-standalone.md)
src/web/, web/            the web version: its C++ glue (yields, music, sockets, fibers) and the page (docs/port/web.md)
src/oggenc/, src/relay/   pux-oggenc (Ogg Vorbis encoder) and pux-relay (docs/port/relay.md)
tools/web/                the web version's local server and browser runner (docs/port/web.md)
build-web/                the web build's output, the site in build-web/site/ (git-ignored)
build-gtmodern/, build-cc/ their build output (git-ignored)
.wine/                    Wine prefix with a game copy for testing (git-ignored)
tests/                    pux-formats-check (parses every .gti/.ccf of a disc), pux-engine-check
build/                    CMake build tree (git-ignored)
tools/re/                 static-analysis helpers (read game binaries by path, print only)
.vm/                      VM access state: askpass, known_hosts (git-ignored)
docs/                     these notes, a folder per subject (the tables above)
docs/sources/             the XP tools' download manifest
```

## Tools

- `tools/bin2iso.py <raw.bin> <out.iso>` — converts a raw 2352-byte/sector data track
  (Mode 1 or Mode 2 XA) to a 2048-byte ISO.
- `tools/rip.py <cue> <outdir>` — rips every AUDIO track from a cue/bin to WAV via ffmpeg.
- `tools/cdtracks.py <cue|ccd> <outdir>` — the port's CD music: `TrackNN.wav` per audio
  track of a cue sheet or CloneCD image, spanned as MCI plays them (no ffmpeg).
- `tools/cmp.py <ref.wav> <other.wav>...` — finds the sample offset between two rips
  and checks if the aligned audio is identical.
- `tools/ccf.py verify|summary|dump|obj` — parses `.ccf` scenes strictly; exports OBJ +
  MTL + PNG textures ([formats/ccf.md](formats/ccf.md)).
- `tools/fnt.py info|coverage|render` — reads `.fnt`, checks a `.lang` against a font, renders text.
- `tools/gti.py info|png|pngdir|verify` — reads `.gti` images, exports PNG, checks
  `CRC0` ([formats/gti.md](formats/gti.md)).
- `tools/lang.py dump|check` — reads `.lang`; checks it against the exe's string table.
- `tools/inventory.py types|compare|magic` — file types per disc, differences between discs.
- `tools/vcfg.py dump|table|diff` — reads `.vcfg` vehicle configs.
- `tools/pucfg.py <PickupExpress.cfg> [--raw OUT]` — decodes the game's settings/records
  file to JSON (or writes the decoded bytes).
- `tools/re/gtdevice.py plugins|vftable|dialogs` — dumps and compares the `gt*.dll`
  plugin vtables (slot → `Cc.dll` import or local function + `ret N`), an exported
  `Cc.dll` vftable with names, and a PE's dialog controls. Needs mingw-w64 objdump.
- `tools/re/gtmodern_check.py <gtModern.dll> <map> <gtDirect3D.dll>` — compares our
  plugin's 49 vtable slots with the original's (same Cc.dll imports, same `ret N`).
- `src/gtmodern/package.sh <disc>` — portable test ZIP of the game + `gtModern.dll` for a
  real Windows PC (git-ignored output; contains game files).
- `tools/tga_diff.py <a.tga> <b.tga> [--png diff.png]` — pixel-by-pixel comparison of
  two frames (game screenshots, `gtModern` frame dumps): identical share, histogram,
  bounding box, per-channel bias.
- `tools/re/cc_def.py def|check <Cc.dll> …` — module-definition file for our `Cc.dll`
  (forwarders to `CcOrig.dll` for what isn't implemented) and a check of the built DLL's
  export table against the original.
- `tools/re/exports.py classes|class|free <dll>` — groups an MSVC DLL's exports by class
  (light mangled-name parser, no full demangling).
- `tools/vm/xp.sh` — run commands on / copy files to and from the XP VM over SSH.
- `tools/vm/get.vbs` — HTTP download on XP; `tools/vm/mkshortcuts.vbs` — desktop
  shortcuts for the installed tools.
- `tools/xp/build.sh <outdir>` — builds `mcicd.exe` (MCI CD-audio check), `clipsave.exe`,
  `printkey.exe` (delayed Print Screen, for the game's own screenshots) and the timer
  helpers for XP; see `tools/xp/README.md`. `tools/xp/cdcurve` (the CD volume curve) is
  built by `tools/docker/winbuild.sh <disc> cdcurve`.

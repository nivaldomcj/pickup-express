# Town viewer (`pux-viewer`)

First C++ code of the port (milestone 1): loads the `.ccf` scenes and `.gti`
textures **straight from the player's extracted disc** and flies a free camera.
Nothing from the game is bundled or generated into the repo.

Stack, as recommended in [stack-research.md](../project/stack-research.md): C++20, SDL3,
OpenGL 3.3 core, CMake + Ninja, clang. OpenGL rather than SDL_GPU for now because
it needs no shader cross-compilation step and keeps the WebGL2 path open; all GL
code lives in `src/viewer/` and can be swapped later.

## Build and run (macOS)

```sh
brew install cmake ninja sdl3            # once
cmake -S . -B build -G Ninja
cmake --build build
D=extracted/Pickup-Express_Win_PT-BR_CD/disc
./build/pux-formats-check $D                 # parses every .gti/.ccf (exit 1 on failure)
./build/pux-viewer $D                        # Country (express variant)
./build/pux-viewer $D downtown-stunt         # Towns\<t>\<t>-<variant>.ccf
./build/pux-viewer $D $D/Vehicles/Cars/Mini.ccf
./build/pux-viewer $D country --shot out.png 0 4 86.5 3.1416 -0.12   # one frame, then exit
```

`--shot <png> [x y z yaw pitch]` renders a single frame (camera in game
coordinates; yaw 0 looks along +z) and writes an uncompressed PNG: used to check
rendering without a person at the screen. `PUX_VIEWER_FLAGS` toggles options for
it with the key letters, e.g. `PUX_VIEWER_FLAGS=n` (AI points on). Screenshots are game content: keep them
out of the repo.

## Linux and Windows (8.6, 2026-12-05)

The same CMake target builds on Linux and Windows (`docs/port/native-builds.md`: the system's or
the bundled SDL3, clang; on Windows llvm-mingw). The viewer loads OpenGL through SDL
(`gl.cpp`), so nothing in it is per system. Two fixes were needed:

- **Windows:** `pux-viewer.exe` (and `pux-drive.exe`) needed `libc++.dll` and
  `libunwind.dll`: they were not linked `-static` as the game and the other tools are, so
  Wine refused to start them ("Library libc++.dll ... not found", exit 53). Now `-static`
  and the UTF-8 manifest (`src/win/pux.rc`; paths with the disc's Swedish names) on
  Windows, as `pux-install`; they import only Windows' own DLLs.
- **Linux (Mesa):** the viewer crashed on exit (segfault, after writing its `--shot`): the
  HUD's GL objects were deleted after `SDL_GL_DestroyContext` (the `unique_ptr` outlived
  the context). macOS's OpenGL let it pass; Mesa did not. The HUD is now released with
  the scene, before the context (`main.cpp`; the same in `pux-drive`).

Checked with `--shot` and the default camera (the whole town from above), Country and
Downtown (Downtown has 13 textures with Swedish letters in their names):

| System | OpenGL | Country | Downtown |
|---|---|---|---|
| macOS arm64 (the Mac, reference) | 4.1 Metal, Apple M3 Max | 14,302 triangles drawn | 13,936, no texture warnings |
| Linux arm64 and amd64 (Docker, Xvfb) | 4.5 Mesa llvmpipe | 14,302 | |
| Windows x64 under Wine (Docker, Xvfb) | 4.5 Mesa llvmpipe | 14,302 | |
| Windows 11 x64 on the Windows 11 laptop, built there by its llvm-mingw, run over SSH | 3.3 NVIDIA 621.47, RTX 3060 Laptop | 14,302 | 13,936, no texture warnings, the same picture as the Mac's |
| Debian 13 amd64 in the Windows 11 laptop's VM, built with Debian's SDL3, GNOME on Wayland, from the deb's `/opt/pickup-express/game` | 4.3 Mesa SVGA3D | 14,302, exit 0 | 13,936, exit 0, no texture warnings |

The viewer takes a game folder made by `pux-install` as well as the disc's tree. On
Windows it is a console program (its output in the terminal), unlike the game.

## Controls

| Key | Action |
|---|---|
| right mouse button (hold) | mouse look |
| W A S D | move; Shift = 4× faster |
| E / Space, Q / Ctrl | up, down |
| arrow keys | turn / look up-down |
| Page Up / Page Down | previous / next scene (all towns, then cars, packages, markers) |
| Home | back to the overview camera |
| L | vertex colour on/off (baked paint or material colour; off = texture only) |
| P | show portal polygons |
| O | LOD by distance on/off (off = most detailed level only) |
| F | wireframe |
| M | gameplay markers: pickup green, drop red, spawn white, fuel yellow ([formats/markers.md](../formats/markers.md)) |
| N | AI navigation points (blue) and the AI graph's links (light blue lines, built at load like the game) |
| R | room/portal culling on/off (the HUD shows the camera's room and the room visits drawn) |
| I | also draw hidden objects (`0x4100` flag 0: fences, railings, race arrows…) |
| C | back-face culling on/off |
| B | backdrop (the town's `backdrop.ccf` sky) on/off |
| H | HUD on/off (scene, triangles, fps, toggles), drawn with the game's `font150` ([formats/fnt.md](../formats/fnt.md)) |
| Esc | quit |

The window title shows the scene, drawn/total triangles and the frame rate.

## Code

| Path | What |
|---|---|
| `src/formats/gti.*` | `.gti` reader ([formats/gti.md](../formats/gti.md)), RGBA decode, `CRC0` |
| `src/formats/ccf.*` | strict `.ccf` reader ([formats/ccf.md](../formats/ccf.md)), same read order as `CcRoom::LoadScene` |
| `src/formats/fnt.*` | `.fnt` reader and `GtFont::Print`-style layout ([formats/fnt.md](../formats/fnt.md)) |
| `src/formats/files.*` | file reading; case- and accent-insensitive lookup (Latin-1 names in `.ccf`, NFD names on macOS, `textures` vs `Textures`) |
| `tests/formats_check.cpp` | `pux-formats-check`: the C++ counterpart of `tools/gti.py verify` + `tools/ccf.py verify` |
| `src/engine/line_test.*` | `PhLine::GetBspCollision`: one-sided segment test against a room's stored static BSP, `TraceBspNode` ported literally, following portals |
| `src/engine/ai_graph.*` | the AI navigation graph `Pickup.exe` builds at load ([formats/markers.md](../formats/markers.md#ai-navigation-graph-built-at-load-time)) |
| `tests/engine_check.cpp` | `pux-engine-check <disc>`: AI graph per town; walk vs. brute-force BSP test (information) |
| `src/viewer/gl.*` | OpenGL 3.3 loader through `SDL_GL_GetProcAddress` (no vendored loader) |
| `src/viewer/scene_gpu.*` | scene → one vertex buffer, draw ranges per object and material, textures with mipmaps; rooms, portals, backdrop, blended pass |
| `src/viewer/hud.*` | HUD text: alpha-blended glyph quads, scaled by whole steps of the original 640×480 |
| `src/viewer/main.cpp` | window, camera, input, `--shot` |

The Python tools in `tools/` stay the reference; `pux-formats-check` must agree
with them (it does: 830 `.gti`, 827/1/2 `CRC0`; 60 `.ccf`; 1,561 textures found;
6,675 objects, 157,316 triangles on the PT-BR disc).

## How it renders (and how that maps to the original)

| Aspect | Viewer | Original (`gtDirect3D`, [renderer-plugin.md](../engine/renderer-plugin.md)) |
|---|---|---|
| Coordinates | z negated at load (engine is left-handed like D3D, GL right-handed) | |
| Placement | `world = v · R + t` per object; parent links ignored (positions in the files are already world space for static scenes) | `CcSrtNode` hierarchy |
| Colour | texture × (triangle paint, or the material's colour 1 when unpainted, textured or not); alpha = 1 with paint, else the `0x2140` float | same ([engine-scene.md](../engine/engine-scene.md#vertex-colour-pipeline)) |
| Filtering | trilinear, repeat | trilinear (fixed state) |
| Culling | back faces culled (GL counter-clockwise front after the z flip) | culled on the CPU (`CULLMODE = NONE` in D3D) |
| Hidden objects | not drawn (I shows them) | `0x4100` flag 0 = hidden |
| Alpha | only `GT_ALPHA` 3 blends (1/2 supported), sorted back to front per triangle by camera-space depth of the centre, depth test on, depth write off, after the opaque pass; `GT_ALPHA` 0 is opaque even with an alpha texture | same; no alpha test anywhere |
| LOD | camera-space depth of the object's origin ÷ scale, `0xF0D0` ranges | same |
| Rooms and portals | from the camera's room (plus the world room): rooms behind front-facing portals first, each clipped (scissor) to the portal's screen rectangle (bounding box of its near-clipped triangles ∩ the parent's), at most 5 levels; then the room's opaque objects and its sorted blended triangles. Camera room: the room of the first surface straight below the camera; outside the town (or over the world room) everything is drawn | `CcCamera::RenderRoom`; the game tracks the camera's room by tracing its moves through portals instead |
| Sky | `backdrop.ccf` (one mesh, flag A) centred on the camera, drawn first without depth test | backdrop drawn first, moved to the camera every frame |

Performance: a town (12–15k triangles, ~1,000 draw ranges) loads in 0.1–0.25 s
and renders at the display rate on an M3 Max.

Viewer v2 (2026-11-26): room/portal culling and the AI graph. From a street in Country
the camera's room and what its portals reach draw 5,412 of 14,728 triangles (2 room
visits) with the same picture except objects of rooms no portal reaches (a tree top
behind a roof: the original's rule too); in Downtown 2,131 of 14,576 (10 visits). The AI
graph takes 14–60 ms per town at load.

## Known differences / next steps

Viewer v1 (2026-11-26) applies the rules from [engine-scene.md](../engine/engine-scene.md): colour 1
for unpainted triangles, hidden objects, back-face culling, blending only for `GT_ALPHA`
1–3 with back-to-front sorting, the backdrop, and the LOD measure. Findings while doing it:

- The **black flat roofs** are faithful: their textures `tak` / `taki` (Statoil and ICA
  roofs in Country) average 11–14 % brightness.
- The "**brown beams**" were hidden objects: oversized brown rail fences (and white picket
  fences) placed across streets as road barriers, hidden unless a game mode shows them (I
  shows them in the viewer).
- Seen from far above, a few strips of the town have **no ground** (light blue without the
  backdrop); present with culling off and hidden objects on too, so they are gaps in the
  data that the backdrop shows through in the game.

Still to do:

- Projectors (car shadow, skid marks) need cars and a game loop; lights and lens flares are
  not used on the disc.
- (optional) Windows/Linux builds (code is portable; only macOS has been built so far).
- The camera's room comes from a downward ray; flying over a wall into a neighbouring
  room's area switches rooms at once, while the game would only change room by crossing a
  portal.

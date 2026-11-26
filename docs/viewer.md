# Town viewer (`pux-viewer`)

First C++ code of the port (milestone 1): loads the `.ccf` scenes and `.gti`
textures **straight from the player's extracted disc** and flies a free camera.
Nothing from the game is bundled or generated into the repo.

Stack, as recommended in [stack-research.md](stack-research.md): C++20, SDL3,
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

## Controls

| Key | Action |
|---|---|
| right mouse button (hold) | mouse look |
| W A S D | move; Shift = 4× faster |
| E / Space, Q / Ctrl | up, down |
| arrow keys | turn / look up-down |
| Page Up / Page Down | previous / next scene (all towns, then cars, packages, markers) |
| Home | back to the overview camera |
| L | vertex lighting on/off |
| P | show portal polygons |
| O | LOD by distance on/off (off = most detailed level only) |
| F | wireframe |
| M | gameplay markers: pickup green, drop red, spawn white, fuel yellow ([formats/markers.md](formats/markers.md)) |
| N | AI navigation points (blue) |
| H | HUD on/off (scene, triangles, fps, toggles), drawn with the game's `font150` ([formats/fnt.md](formats/fnt.md)) |
| Esc | quit |

The window title shows the scene, drawn/total triangles and the frame rate.

## Code

| Path | What |
|---|---|
| `src/formats/gti.*` | `.gti` reader ([formats/gti.md](formats/gti.md)), RGBA decode, `CRC0` |
| `src/formats/ccf.*` | strict `.ccf` reader ([formats/ccf.md](formats/ccf.md)), same read order as `CcRoom::LoadScene` |
| `src/formats/fnt.*` | `.fnt` reader and `GtFont::Print`-style layout ([formats/fnt.md](formats/fnt.md)) |
| `src/formats/files.*` | file reading; case- and accent-insensitive lookup (Latin-1 names in `.ccf`, NFD names on macOS, `textures` vs `Textures`) |
| `tests/formats_check.cpp` | `pux-formats-check`: the C++ counterpart of `tools/gti.py verify` + `tools/ccf.py verify` |
| `src/viewer/gl.*` | OpenGL 3.3 loader through `SDL_GL_GetProcAddress` (no vendored loader) |
| `src/viewer/scene_gpu.*` | scene → one vertex buffer, draw ranges per object and texture, textures with mipmaps |
| `src/viewer/hud.*` | HUD text: alpha-blended glyph quads, scaled by whole steps of the original 640×480 |
| `src/viewer/main.cpp` | window, camera, input, `--shot` |

The Python tools in `tools/` stay the reference; `pux-formats-check` must agree
with them (it does: 830 `.gti`, 827/1/2 `CRC0`; 60 `.ccf`; 1,561 textures found;
6,675 objects, 157,316 triangles on the PT-BR disc).

## How it renders (and how that maps to the original)

| Aspect | Viewer | Original (`gtDirect3D`, [renderer-plugin.md](renderer-plugin.md)) |
|---|---|---|
| Coordinates | z negated at load (engine is left-handed like D3D, GL right-handed) | |
| Placement | `world = v · R + t` per object; parent links ignored (positions in the files are already world space for static scenes) | `CcSrtNode` hierarchy |
| Colour | texture × vertex paint (baked lighting, 0.4–1.0) | same data through `GtVertex` colours |
| Filtering | trilinear, repeat | trilinear (fixed state) |
| Culling | none | `CULLMODE = NONE` |
| Alpha | alpha **test** at 0.5 | alpha **blend** (`GT_ALPHA` 3) for textures with alpha |
| LOD | per object, distance from the camera to the object's position, `0xF0D0` ranges | `0xF0D0` ranges (distance measure not checked) |
| Portals | hidden (P shows them); everything drawn every frame | rooms + portals + BSP visibility (`CcCamera::Render`) |
| Sky | plain colour | `Towns\<t>\Backdrop.ccf` |

Performance: a town (12–15k triangles, ~1,000 draw ranges) loads in 0.1–0.25 s
and renders at the display rate on an M3 Max.

## Known differences / next steps

The original's rules for most of these are now in [engine-scene.md](engine-scene.md)
(see its summary table): colour 1 for unpainted textured triangles, hidden objects,
back-face culling, blending only for `GT_ALPHA` 3 (mode-0 alpha textures draw opaque),
backdrop first, portal rectangles for culling, the car shadow projector. The hidden
fences in Country (some 26–93 m long, about 10 m up) are the likely "brown beams"
(inferred).

- **Alpha blending** with sorting, driven by the material's `GT_ALPHA` (probably the
  third value of chunk `0x2150`); foliage edges are jagged with alpha test.
- **Untextured and black surfaces**: some flat roofs render black and some untextured
  walls flat-coloured; how material colours combine with vertex paint is not known
  yet (`CcMaterial`, `CcPolyPaint*`).
- **Long brown "beams"** at roof height along Country's streets (probably cables or
  wires the original draws differently): to identify.
- Backdrop (sky), lights and lens flares, projectors (shadows), room/portal culling.
- AI graph edges (needs the BSP line test, [formats/markers.md](formats/markers.md#ai-navigation-graph-built-at-load-time)).
- Windows/Linux builds (code is portable; only macOS has been built so far).

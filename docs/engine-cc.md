# The engine: `Cc.dll`

`Cc.dll` (PT-BR, 376 KB, sha256 `579eb6a3…a18cee2`, PE timestamp 2002-05-15, imports only
KERNEL32, USER32 and MSVCRT) is a general 3D engine (the "Cc" prefix) with a graphics
layer ("Gt") and a physics layer ("Ph"). It exports **1,125 names**: 1,120 C++ members of
**115 classes** (52 with an exported vftable, so their virtual-slot names can be
recovered with `tools/re/gtdevice.py vftable`) and 5 free functions. Inventory:
`python3 -I tools/re/exports.py classes Cc.dll`.

Every export is now understood and reimplemented bit for bit in `src/cc/`, our drop-in
`Cc.dll` ([cc-replacement.md](cc-replacement.md)), and the game runs on it on gtDirect3D
and gtModern. This page is the map: the layers, what one session does from start to exit,
the conventions the code shares, and where each part is described in detail. It also
holds the details of the `Gt*` side (device base, pixel formats, images, textures, fonts).
The plugin side of the renderer interface is in [renderer-plugin.md](renderer-plugin.md),
the scene engine in [engine-scene.md](engine-scene.md). Addresses are the original's;
decompiler output is in `analysis/cc-dll/functions/` (git-ignored).

## Overview

### Layers

```
Pickup.exe   game logic, input, sound, menus, the 100 Hz task scheduler
    |        153 imports from 39 classes (CcSrtNode, CcCamera, CcProjector, GtImage, GtFont, ...)
    v
Cc.dll
    physics     CcRigidBody, CcODE (Euler, Runge-Kutta), CcConstraint*, Ph* collision
    scene       CcWorld -> CcRoom (portals, BSP) -> CcObject -> CcMesh -> CcPolygon,
                CcMaterial, CcPolyPaint; CcLight, CcProjector, CcTexLayer, CcSprite,
                CcLensFlare; the node hierarchy CcSrtNode -> CcNamedSrtNode -> CcNull
    loading     CcRoom::LoadScene (.ccf through CcChunkReadStream) -> CcLoadedScene,
                CcBlueprint (instancing)
    rendering   CcCamera -> CcRenderList (sorting) -> CcObjPolygon -> the clipping chain
                (CcPolyProcess stages: CcDistClip, CcClippingRect, CcClippingShape)
    graphics    GtDevice base (2D blits and fills, clip window, triangle clipping),
                GtImage and .gti files, GtTexture/GtTextureGroup, GtFont
    maths       CcMatrixRot, Cc3Matrix, CcQuaternion, CcCoord3d, CcSRT, ... (used by all)
    |        the GtDevice vftable (49 slots), GtTexture, GtImage
    v
gt*.dll      renderer plugin (gtDirect3D, gtDirect3D2, gtSoftware, gt3DFX; our gtModern):
             Init, SetMode, Begin/End, DrawTriangle, textures, ReadScreen/WriteScreen, Present
```

`Cc.dll` never draws by itself and never calls `Clear` or `Present`: it turns the scene and
the 2D calls into clipped screen-space triangles and hands them to the plugin in batches.

### A session, end to end

1. **Startup.** The launcher dialog picks a plugin (`-driver <name>`); `GtOpenDevice`
   loads it and calls its `dllCreate(HINSTANCE, HWND)`; the game calls `Init` and
   `SetMode(640, 480, fullscreen)`. Creating a Direct3D device leaves the x87 at 24-bit
   precision for the rest of the session, which is the precision the whole engine then
   computes at ([cc-replacement.md](cc-replacement.md#probe-what-the-game-calls-and-at-which-fpu-precision)).
   Details: [renderer-plugin.md](renderer-plugin.md#loading-and-choosing-a-plugin),
   [Plugins](#plugins-gtenumdevices-gtopendevice) below.
2. **Loading a town.** `CcRoom::LoadScene` reads the `.ccf` chunk file
   ([formats/ccf.md](formats/ccf.md)) into a `CcWorld` (rooms with their portal and static
   BSPs, objects, meshes, materials, corner paints, lights, nulls, blueprints) and a
   `CcLoadedScene` the game queries by name. Material textures go through a
   `GtTextureGroup` (search paths, reuse by file name or by the `.gti` checksum) to the
   plugin's `LoadTexture`; cars are instanced from blueprints. Details:
   [engine-scene.md](engine-scene.md#loading), [Textures](#textures-gttexturegroup) below.
3. **Simulation, 100 times a second.** `Pickup.exe`'s scheduler
   ([engine-timing.md](engine-timing.md)) steps the rigid bodies (`CcODE`, Euler or
   Runge-Kutta), keeps them on planes with constraints, and collides them against the
   rooms' BSPs with `PhSphere`, `PhOBB` and `PhLine`, the results in pooled
   `PhCollidedPolyList`s. Nothing asks which room a point is in: the camera and each car
   carry `{position, room}` and trace every move through the room's portal BSP.
   Details: [cc-replacement.md](cc-replacement.md#step-31-the-rigid-body-integrator-ccode-ccrigidbody)
   (steps 3.1 to 3.3 describe each function).
4. **A frame.** The game places the camera and calls `CcCamera::Render`. Rooms are drawn
   through their portals (each portal's screen rectangle clips the room behind it, 5
   levels deep); objects are culled as spheres; visible polygons go into a render list,
   the opaque ones batched per material, the blended ones radix-sorted back to front with
   the sprites. Each `CcObjPolygon::Render` culls back faces, colours its corners (the
   baked paint, or the material colour, times the object's ambience; there is no dynamic
   lighting) and sends the triangle down the clipping chain (near and far planes, the
   screen or portal rectangle or shape, projection) to `GtDevice::ProcessPoly`, which
   hands it to the plugin's `DrawTriangle` inside `Begin`/`End`. Projector shadows and
   texture layers (skid marks) are drawn over the opaque polygons. Then the HUD:
   `GtFont::Print` and the `Blit`s, each quad its own batch of two triangles through
   `BlitStretch` and `ClipPoly`; full-screen images go through `WriteScreen`. The game
   calls `Present`. Details: [engine-scene.md](engine-scene.md#per-frame-flow),
   [GtDevice base](#gtdevice-base-how-2d-drawing-reaches-the-plugin) and
   [Fonts](#fonts-gtfont) below.
5. **Exit.** The game frees the scene and calls `GtDevice::Release`, which deletes the
   device (its textures with it) and frees the plugin's library.

For scale: in two three-minute races on gtDirect3D our `Cc.dll` counted 3.3 million
`CcObjPolygon::Render` calls (step 4.5.7.3), and 3.6 million triangles through
`ProcessPoly`, 0.9 million 2D quads and 9.2 million `ClipPoly` calls (step 4.6.5;
[cc-replacement.md](cc-replacement.md)).

### Conventions the code shares

- **x87 arithmetic, MSVC 6 style.** Intermediate values stay on the FPU stack in 80
  bits and are rounded only where the code stores them to a float, at the precision the
  game's FPU control word sets. Results depend on the order of operations, on which
  temporaries are stored, and (for NaNs) on whether an operand is read from memory or
  loaded first. A bit-exact port has to follow each function's x87 sequence; how ours
  does it is in [cc-replacement.md](cc-replacement.md#what-is-ours) and step 4.6.4.
- **Intrusive lists.** Objects carry their own next/prev links and the owner keeps the
  head (the world's rooms, a room's objects and lights, a device's textures, a texture's
  references, ...); most destructors unlink themselves, and some delete what still hangs
  from them.
- **Fixed pools.** The collision lists (`PhCollided*`), the clipping shapes and their
  parts, the projector and texture-layer polygons, the affecting-light and -projector
  nodes and the lens effects come from static arrays with a class `operator new`, handed
  out in order with no bounds check and reset when the last one is freed.
- **Thiscall C++ with exported vftables.** The game and the plugins subclass or call
  `Cc.dll` classes directly, so sizes, field offsets and vftable slot orders are part of
  the interface (for example `CcCamera`, `new(0x9e4)` in `Pickup.exe`, and the plugins'
  `GtDevice` and `GtTexture` subclasses).
- **The original's slips are behaviour.** Many functions have small bugs (a correction
  added to the wrong value, a line height measured from the wrong line, a list never
  freed); the game depends on what the code does, so the port keeps them, and each step
  in [cc-replacement.md](cc-replacement.md) lists them.

### Where each part is described

| Part | Classes | Behaviour | Port: code and findings |
|---|---|---|---|
| Maths | `CcMatrixRot`, `Cc3Matrix`, `CcQuaternion`, `CcAxisRot`, `CcCoord3d`, `CcSRT`, ... | [cc-replacement.md](cc-replacement.md#what-is-ours) | `ccmath.cpp`; step 2 |
| Rigid bodies, constraints | `CcRigidBody`, `CcODE`, `CcConstraint`, `CcConstraintPlane` | [cc-replacement.md](cc-replacement.md#step-31-the-rigid-body-integrator-ccode-ccrigidbody), [engine-timing.md](engine-timing.md) | `ccphys.cpp`; steps 3.1, 3.2 |
| Collision | `Ph*` | [cc-replacement.md](cc-replacement.md#step-33-collision-ph) | `ph.cpp`, `phmesh.cpp`; step 3.3 |
| Strings, chunk streams | `CcString`, `CcName`, `CcChunkReadStream`, `CcChunkWriteStream` | [formats/ccf.md](formats/ccf.md) | `ccstring.cpp`, `ccstream.cpp`; steps 4.1, 4.2 |
| Node hierarchy | `CcPosition`, `CcOrientation`, `CcPosNode`, `CcSrtNode`, `CcNamedSrtNode`, `CcNull` | [engine-scene.md](engine-scene.md#scene-graph) | `srtnode.cpp`; step 4.3 |
| World, rooms, portals, BSP | `CcWorld`, `CcRoom`, `CcBsp*`, `CcListVertex` | [engine-scene.md](engine-scene.md#world-rooms-portals-and-bsp) | `room.cpp`, `bsp.cpp`, `paint.cpp`; steps 4.4.1, 4.4.5 |
| Objects, meshes, materials | `CcObject`, `CcCustomObject`, `CcMesh`, `CcPolygon`, `CcVertex`, `CcMaterial`, `CcPolyPaint*` | [engine-scene.md](engine-scene.md#objects-meshes-and-materials) | `object.cpp`, `mesh.cpp`, `polypaint.cpp`; steps 4.4.3, 4.4.4, 4.5.3 |
| Loading | `CcLoaded*`, `CcLoadedScene`, `CcBlueprint`, `CcObjectContainer`, `LoadScene`, `SaveScene` | [engine-scene.md](engine-scene.md#loading), [formats/ccf.md](formats/ccf.md) | `loaded.cpp`, `loadscene.cpp`, `savescene.cpp`; steps 4.4.2, 4.4.5.3 |
| Camera, render path | `CcCamera`, `CcRenderList`, `CcLinkSort`, `CcObjPolygon`, `CcPolyProcess` and its stages, `CcClippingShape` | [engine-scene.md](engine-scene.md#camera-and-render-path) | `camera.cpp`, `renderlist.cpp`, `objpoly.cpp`, `clip.cpp`, `shape.cpp`; steps 4.5.1, 4.5.2, 4.5.4, 4.5.7 |
| Lights, projectors, effects | `CcLight`, `CcProjector`, `CcTexLayer*`, `CcSprite*`, `CcLensFlare`, `CcLensEffect` | [engine-scene.md](engine-scene.md#lights-projectors-and-lens-flares) | `light.cpp`, `projector.cpp`, `sprite.cpp`, `lens.cpp`; steps 4.5.5, 4.5.6, 4.5.7.1 |
| Device base, plugins | `GtDevice`, `GtOpenDevice`, `GtEnumDevices` | [below](#gtdevice-base-how-2d-drawing-reaches-the-plugin), [renderer-plugin.md](renderer-plugin.md) | `gtdevice.cpp`; step 4.6.4 |
| Pixel formats, images, image files | `GT_FMT`, `GtConvert`, `GtImage`, `GtTga`, `GtPict` | [below](#pixel-formats-gt_fmt), [formats/gti.md](formats/gti.md) | `gtformat.cpp`, `gtimage.cpp`, `gtfile.cpp`; steps 4.6.1, 4.6.2 |
| Textures, fonts | `GtTexture*`, `GtFont` | [below](#textures-gttexturegroup), [formats/fnt.md](formats/fnt.md) | `gttexture.cpp`, `gtfont.cpp`; step 4.6.3 |

## Subsystems (from the export names)

| Area | Classes | Notes |
|---|---|---|
| Maths | `CcMatrixRot`, `Cc3Matrix`, `CcQuaternion`, `CcAxisRot`, `CcCoord3d`, `CcSRT`, `CcOrientation`, `CcSplineData` | rotation matrices, quaternions, splines |
| Scene graph | `CcSrtNode` (38 methods), `CcNamedSrtNode`, `CcPosNode`, `CcPosition`, `CcNull`, `CcBlueprint` (`MakeInstance`) | SRT hierarchy; blueprints are templates instanced at runtime (the vehicle uses `CcBlueprint::MakeInstance`) |
| World / visibility | `CcWorld`, `CcRoom`, `CcObject`, `CcMesh`, `CcPolygon`, `CcVertex`, `CcMaterial`, `CcCustomObject`, `CcObjectContainer` | **rooms connected by portals** (`TracePortals`, `SetPosAndTracePortals`, `CreatePortalBsp`), static/dynamic BSP per room |
| BSP | `CcBspTree`, `CcBspNode`, `CcBspNodePoly`, `CcBspPoly`, `CcBspPolyList` | |
| Lighting / effects | `CcLight`, `CcAffectingLight`, `CcProjector` (+`Poly`, `CcAffectingProjector`), `CcLensFlare`, `CcLensEffect`, `CcTexLayer*` | projectors = projected textures (car shadow, `SetDarken`/`SetLighten`); vertex painting (`CcWorld::VertexPaint`); light maps |
| Sprites | `CcSprite`, `CcSpriteTemplate`, `CcTempSprite` | |
| Camera / rendering | `CcCamera` (`Render`, `RenderRoom`, `SetFov`, `SetWindow`, `SetDevice`), `CcCameraData`, `CcRenderList`, `CcObjPolygon`, `CcObjVertex`, `CcLinkSort`, `CcSortObject` | |
| Polygon pipeline | `CcPolyProcess`, `CcPolyVertex` (`Project`), `CcClippingRect`, `CcClippingShape`, `CcDistClip`, `CcScreenClip`, `CcShapeBuilder`, `CcRectBuilder`, `CcPolyCounter`, `CcPolyPaint*` | clip/project chain ending in `GtDevice::ProcessPoly`; `CcPolyPaint*` hold the baked corner colours (`.ccf` chunk `0xF090`) |
| Loading | `CcLoadedScene` (`Get*ByName`/`ByReference`), `CcLoaded*` (Room, Object, Mesh, Light, Material, Null, Blueprint, Entity), `CcChunkReadStream`/`CcChunkWriteStream`, `CcRead/WriteHeaderData` | chunked `.ccf` scenes, read by `CcRoom::LoadScene`: [formats/ccf.md](formats/ccf.md) |
| Physics | `PhWorld`, `PhMesh`, `PhOBB`, `PhSphere`, `PhLine`, `PhPoint`, `PhEdge`, `PhPoly`, `PhCollided*`, `CcRigidBody`, `CcODE` (`EulerODE`, `RungeODE`), `CcConstraint`, `CcConstraintPlane` | collision against BSP/portal BSP; rigid bodies integrated by Euler or Runge-Kutta |
| Graphics layer | `GtDevice`, `GtImage` (63), `GtTexture`, `GtTextureGroup`, `GtTextureReference`, `GtTexturePath`, `GtTga`, `GtPict`, `GtFont`, `GtFontChar`, `GtVertex`, `GtMaterial` | described from [GtDevice base](#gtdevice-base-how-2d-drawing-reaches-the-plugin) on |
| Utilities | `CcName`, `CcString`, `CcCallback`, `CcListVertex`, `CcCS*` | `CcListVertex`: the world's vertex-smoothing lists; `CcCS*`: the parts of a clipping shape; `CcCallback`: formatted text to a slot-0 handler |
| Free functions | `GtOpenDevice`, `GtEnumDevices`, `GtConvert`, `GtGetPixelSize`, `GtGetFormatName` | |

**What the game uses.** `Pickup.exe` imports 153 of these from 39 classes. Most
used: `CcSrtNode` 24, `CcCamera` 14, `CcProjector` 9, `GtImage` 9, `GtFont` 9,
`CcMatrixRot` 8, `CcRigidBody` 8, `CcLoadedScene` 7, `PhSphere` 6, `GtTextureGroup` 5,
`PhCollidedPolyList` 4, `PhOBB` 4, `CcConstraint` 4. The renderer plugins import
46–55 each (the `GtDevice`/`GtImage`/`GtTexture` side).

## `GtDevice` base: how 2D drawing reaches the plugin

Code: `src/cc/gtdevice.h`, `gtdevice.cpp` (step 4.6.4). `GtDevice` (0x58 bytes) derives from
`CcPolyProcess`: it is the last stage of the clipping chain (slot 0, `ProcessPoly`, hands the
`GtVertex` inside each corner to `DrawTriangle`). Its 49-slot vftable is in
[renderer-plugin.md](renderer-plugin.md#gtdevice-vtable-49-slots).

| Offset | Field |
|---|---|
| +0x0c, +0x10 | the mode's width and height (ints, the plugin's) |
| +0x14, +0x18 | the screen's width and height (floats) |
| +0x1c, +0x20 | `SetZRange`'s near and far (0.01, 200) |
| +0x24..+0x30 | the clip window: x0, x1, y0, y1 |
| +0x34, +0x38 | the plugin's `HINSTANCE` (freed by `Release`), the window |
| +0x3c | the textures; +0x40 a second list of objects (both deleted by the destructor) |
| +0x44, +0x48 | the blit depth z and rhw (0, 1) |
| +0x4c, +0x50, +0x54 | fog on, its colour (0xffffff), its density |

- `Blit`, `BlitRotate`, `BlitStretch` and `BlitStretchRotate` (four overloads each: with or
  without a texel rectangle, with or without a colour) add the X/Y/U/V corrections (slots
  9-12) unless their last `bool` is set, then pass the call on with the flag set. A missing
  rectangle is the texture's whole size as loaded (`tex+0x68`, `+0x6c`); a missing colour
  is white (0xffffffff). An angle of exactly 0 (or -0) drops the rotation.
- All roads end in `BlitStretch(tex, x, y, w, h, u0, v0, u1, v1, colour, bool)`
  (`0x1003dd10`) or, rotated, `BlitStretchRotate(..., angle, colour, bool)`
  (`0x1003e5d0`):
  1. four `GtVertex` (0x48 bytes each) for (x, y), (x + w, y), (x + w, y + h), (x, y + h);
     colour `0xAARRGGBB` -> each byte / 255; u, v in texels divided by the size as loaded;
  2. material = `{flat, IsAlpha(tex) ? GT_ALPHA 3 : 0, tex}`;
  3. if blit depth is on (`EnableBlitDepth(z, rhw)` stores `+0x44`/`+0x48`; on unless
     z <= 0), every vertex gets that z/rhw, the "projected" flag, and the colour and uv
     times rhw, and `zmode` 1 (test+write); otherwise `zmode` 4 (no Z) and rhw 1;
  4. `Begin(material, zmode, 3)`, `ClipPoly` x2 (two triangles, clipped to the clip
     window, then `DrawTriangle`), `End()`.

  So **each 2D blit is its own batch of two triangles**. The rotated quad turns about its
  centre: its corners are at the half-diagonal's length r = sqrt((h/2)^2 + (w/2)^2), at
  angle + pi/4 (`fsin`, `fcos`).
- Slips the port keeps: `BlitStretch` adds the X and Y corrections to w and h too;
  `BlitRotate(tex, x, y, u0, v0, u1, v1, angle, colour, bool)` adds the U correction to y
  and the X correction to u0 (the plugins' X correction is 0, so only y moves, by U); the
  `BlitStretchRotate` overloads without a rectangle read the U and V corrections and drop
  them. One texel scale is rounded to a float before its multiply and the other not (u1
  against u0).
- `Fill(colour, x, y, w, h, GT_ALPHA, bool)` (`0x1003eca0`) draws the quad without a
  texture, the corrections or a use for its flag, with its `GT_ALPHA` argument as the
  blend mode; the overload without `GT_ALPHA` passes 0 and a flag of 0.
- `ClipPoly(a, b, c, plane)` clips against x0, x1, y0, y1 in turn (a vertex is out when
  strictly beyond the edge, so a NaN position is in), recursing with one or two triangles;
  `ClipLine` makes the cut vertex (position by the ratio on the cut axis, z and rhw, then
  `GtVertex::ClipFrom`).
- `SetClipWindow(x0, y0, x1, y1)` adds the X and Y corrections and keeps the window on the
  screen ([X, X + screen width] by [Y, Y + screen height]), the second edge not before the
  first; `ResetClipWindow` takes the whole screen.
- `FogEnable`/`FogDisable` only store the flag/colour/density (`+0x4c`/`+0x50`/`+0x54`).
  No caller of the fog slots was found in `Pickup.exe` or `Cc.dll` (every call
  through `+0x34`/`+0x38` there is a COM call or another class), so **the game
  seems never to enable fog**.
- `~GtDevice` (`0x1003d2c0`) deletes the objects on its lists at `+0x40` and `+0x3c`
  (the texture list, next pointer at `tex+0x50`), each through its own deleting
  destructor; `Release` deletes the device and then frees the plugin's library.

## Plugins: `GtEnumDevices`, `GtOpenDevice`

- `GtEnumDevices(cb, user)` lists `gt*.dll` in the current directory, skipping
  `*_profile.dll` and `*_debug.dll` (by the lowercased name), loads each and calls
  `cb(file, dllName, user)` for those whose `dllVer` export is 0x10b, while `cb` returns
  true. False only when no file matches.
- `GtOpenDevice(file, hwnd)` loads the plugin and calls its `dllCreate(HINSTANCE, HWND)`.
  A wrong version or a failed create shows a message box ("GtDevice load failure") and
  returns 0. The version message prints the driver's version as `v >> 8` and `v != 0`
  (always "1" and "01" for a 1.xx driver), the system's as 1 and 1; the create message's
  second `%s` has no argument in the original (it reads the stack; ours prints the file).

### `GT_ALPHA` (the blend mode)

The plugin's `Begin` maps it to D3D blend states
([renderer-plugin.md](renderer-plugin.md#batches-slot-16-begin-in-detail)):
0 opaque, 1 "screen" (INVDESTCOLOR, ONE), 2 multiply (ZERO, SRCCOLOR), 3 alpha
(SRCALPHA, INVSRCALPHA). Enumerator names are not in the binary; ours (`src/cc/gt.h`) are
`GT_ALPHA_NONE`, `_SCREEN`, `_MULTIPLY`, `_BLEND`.

### `GtMaterial` (inferred)

`Begin`'s first argument is a 16-byte struct `{u8 gouraud; GT_ALPHA alpha;
GtTexture* texture; int ?}` (built that way by `BlitStretch`, `Fill` and
`Pickup.exe`). `GtMaterial`'s exported `operator=` copies exactly 16 bytes, so this
is probably `GtMaterial`. The fourth field was 0 everywhere seen.

## Pixel formats: `GT_FMT`

Table at `0x10058c74`, 0x28 bytes per entry (`GtGetPixelSize` reads byte 1,
`GtGetFormatName` the name pointer at +0x20). Entry layout: colour bits, bits per
pixel, bytes per pixel, has-alpha, palette size, R/G/B/A masks, R/G/B/A bit counts,
R/G/B/A shifts. A second copy at `0x100584d8` has the format's index before each entry
(`GtConvert` reads that one); the contents are the same. `GT_FMT_P4` has 4 colour bits
but 0 bits and 0 bytes per pixel.

**`GtConvert(src, fmt, w, h, pitch, dst, fmt, w, h, pitch)`** (`0x1003a7b0`, step 4.6.1)
copies the smaller width and height. With the same format it copies
`GtGetPixelSize · w / 8` bytes per row. Otherwise it calls one of 16 kernels (one per pair
of pixel sizes 1-4 bytes) that build each destination pixel as the OR of the four channels,
each shifted by `(src shift + src bits) − (dst bits + dst shift)` (left when negative, the
count mod 32) and masked by the shifted source mask AND the destination mask: the top bits
line up and nothing is replicated into the low bits (5-bit 31 becomes 8-bit 248). Formats
without masks (the palettized ones) give 0; formats without a pixel size (P4, DXT) do
nothing. 24-bit pixels are read and written big-endian (byte 0 is the high byte), 16- and
32-bit ones little-endian. The kernels patch these shifts and masks into their own code, so
the first call makes their pages writable (`VirtualProtect`, and if that fails it converts
nothing). Their loops run at least once, so a width or height of 0 runs on for 2³² pixels.

| # | Name | bpp | # | Name | bpp |
|---|---|---|---|---|---|
| 0 | `GT_FMT_NONE` | – | 17 | `GT_FMT_DXT5` | – |
| 1 | `GT_FMT_P4` | 4 (16-entry palette) | 18 | `GT_FMT_BGR565` | 16 |
| 2 | `GT_FMT_AP44` | 8 | 19 | `GT_FMT_BGRA4444` | 16 |
| 3 | `GT_FMT_P8` | 8 (256-entry palette) | 20 | `GT_FMT_BGR888` | 24 |
| 4 | `GT_FMT_AP88` | 16 (palette + 8-bit alpha) | 21 | `GT_FMT_BGRA8888` | 32 |
| 5 | `GT_FMT_RGB565` | 16 | 22 | `GT_FMT_BGR233` | 8 |
| 6 | `GT_FMT_ARGB4444` | 16 | 23 | `GT_FMT_BGR555` | 16 |
| 7 | `GT_FMT_RGB888` | 24 | 24 | `GT_FMT_BGRA5551` | 16 |
| 8 | `GT_FMT_ARGB8888` | 32 | 25 | `GT_FMT_BGRA2338` | 16 |
| 9 | `GT_FMT_RGB332` | 8 | 26 | `GT_FMT_ABGR4444` | 16 |
| 10 | `GT_FMT_RGB555` | 16 | 27 | `GT_FMT_ABGR8888` | 32 |
| 11 | `GT_FMT_ARGB1555` | 16 | 28 | `GT_FMT_ABGR1555` | 16 |
| 12 | `GT_FMT_ARGB8332` | 16 | 29 | `GT_FMT_ABGR8233` | 16 |
| 13–16 | `GT_FMT_DXT1`…`DXT4` | – | 30–33 | `GT_FMT_RGBA4444`, `RGBA8888`, `RGBA5551`, `RGBA3328` | 16/32/16/16 |

## `.gti` images

Full format: [formats/gti.md](formats/gti.md). In short: `GtIm`, version 4, chunks
`CRC0` (CRC-32 of the ARGB8888 pixels) and one `Imag` per pixel format. Every texture
on the disc ships **twice: palettized (`P8`/`AP88`) and true colour
(`RGB888`/`ARGB8888`)**, and the renderer picks one. `gtDirect3D` takes `P8` if the
device has a palettized texture format; otherwise the true-colour image converted
to a 16-bit device format first (`ARGB4444` for alpha, `RGB565` for opaque), so
original D3D textures were 8- or 16-bit. Confirmed: the full order is in
[gtmodern.md](gtmodern.md#texture-formats), and a `gtDirect3D` screenshot on XP shows
16 levels per channel in textured areas.

## Textures: `GtTextureGroup`

Code: `src/cc/gttexture.h`, `gttexture.cpp` (step 4.6.3).

- `LoadTexture(fmt, ...)` (`0x10045a20`, printf-style name): for each search path
  (`AddSearchPath`) tries `"<path>\<name>.gti"`; reuses a texture already loaded
  with that file name, or with the same image checksum (`LoadChecksum` vs.
  `GetChecksum`), so identical images share one texture; otherwise calls the
  plugin's `LoadTexture` (slot 47) and wraps the result in a `GtTextureReference`.
  In detail: a path whose file name matches a device texture (`_stricmp`) is taken at
  once; else the first path with a valid `.gti` header (`IsValid`) ends the search. Its
  checksum (0: no texture) is then matched against every device texture's `GetChecksum`
  (which computes and keeps it). No path at all, or none valid: 0.
- The slot-47 flags are the group's `SetFlipParameters(bool, bool)` and
  `SetRotateParameters(bool, bool)` (`+0xc…+0xf`, cleared by `ResetParameters`).
  The plugin applies `GtImage::Flip(a, b)` and, if the third flag is set,
  `GtImage::Rotate(fourth)`.
- The plugin then scales the image (powers of two) into the device's min/max
  texture size, pads it to a power of two, and keeps `used / padded` as the u/v
  scale (`tex+0x88`, `+0x8c`).
- `CreateTexture(w, h, fmt)` is the device's slot 48 wrapped in a reference.
  `Flush` and the destructor delete the references; the destructor then frees the
  search paths.
- `AddSearchPath(fmt, ...)` formats into 1,024 bytes and appends the path unless one
  equal to it (`_stricmp`) is there. The paths are `GtTexturePath`s (0x10 bytes:
  next, prev, group, the `_strdup`'d path).

The objects:

| Class | Size | Layout |
|---|---|---|
| `GtTextureGroup` | 0x18 | +0x00, +0x04 zeroed; +0x08 device; +0x0c..+0x0f flip and rotate flags; +0x10 references; +0x14 search paths |
| `GtTextureReference` | 0x18 | +0x00 next, +0x04 prev (the group's list); +0x08 group; +0x0c next, +0x10 prev (the texture's list); +0x14 texture |
| `GtTexture` | 0x84 | `GtImage` (0x50); +0x50 next, +0x54 prev (the device's list, head at device + 0x3c); +0x58 device; +0x5c references; +0x60/+0x64 width and height after `LoadAs`, a filtered `Resize`, `Scale`; +0x68/+0x6c the original width and height; +0x70 name, +0x74 file name (`malloc`'d, freed by the destructor); +0x78..+0x80 zeroed |

- A reference is made first in both lists. Its destructor unlinks it, and **deletes the
  texture when that was its last reference** (the texture's vftable slot 4, the deleting
  destructor), so the textures live as long as some group uses them.
- `GtTexture`'s vftable: `GtImage::Save`, its own `Resize` (`GtImage`'s, then the size
  at +0x60 when filtered), `Scale`, `NotifyUpdate` (empty here), the deleting
  destructor. The plugins derive their textures from it.
- `GtTexture::LoadAs(fmt)` loads its own file (`GtImage::LoadAs(file, fmt, check
  checksum, no fallback)`) and keeps the size in both pairs. `Scale(f)` (unless f is 1)
  resizes, filtered, to `(int)(w·f) x (int)(h·f)` (truncated) and scales the original size
  the same way, then calls `NotifyUpdate`. `GetOriginalWidth(level)` is the original
  width `>> level`, 0 for a level outside the image's.
- Both `GetNextReference(r)`s are broken: with r null they read address 0xc
  (`GtTexture`) or 0 (`GtTextureGroup`), a crash; with any other r they return the
  first reference. Nothing in the game can use them to walk a list.

## Fonts: `GtFont`

Code: `src/cc/gtfont.cpp` (step 4.6.3). A `GtFont` (0x420 bytes) holds its device (+0), a
texture group of its own (+4, made by the constructor with the given path as its search
path), the settings (+8 subpixel, +0xc scale, +0x10/+0x14 horizontal and vertical
alignment, +0x18 colour, 0xffffffff for none), the spacing `hspace` (+0x1c) and 256 glyph
pointers (+0x20). A glyph (`GtFontChar`, 0x14) is x, y, width, height in its texture
(pixels) and the texture reference.

The font file (`Load`, `Read`) is text read whole. Lines end at `\n`, `\r` or a 0 byte;
one more `\n` or `\r` right after is skipped, so `\r\n` and `\n\n` are one line end.
Lines up to `[Font]` (any case) are skipped; after it, each line is `key = tokens` or
`key tokens` with an `=` after the spaces, the tokens separated by spaces, a key in quotes
keeping a space or `=`:

```
[Font]
HSpace = 1
'A' = 0 0 12 16 font_a
```

- `HSpace = n` (exactly one token) sets the spacing.
- `'c' = x y w h name` (exactly five tokens) makes glyph c, unless c already has one, with
  the texture `name` from the group (`LoadTexture(name)`: the name is used as a format).
  No texture: no glyph.
- A key `[...]` (some tokens after it) ends the section; a bare `[Other]` line is just
  skipped.
- Every other line, or one of 3 characters or fewer, is ignored. `Read` is true when the
  file was read, whatever it held. Lines over 255 characters, or over 80 tokens, overrun
  the stack; tokens past the 16th overwrite the line's own first bytes, so such a line is
  ignored.

Drawing (`Print(x, y, text)`; `Printf`, and `PrintDepth`/`PrintDepthf`, which wrap it in
the device's `EnableBlitDepth(a, b)` and `DisableBlitDepth()`):

- Codes 1-7 set the colour (red, green, blue, yellow, magenta, cyan, white), 10 starts a
  line, everything else is a character: a glyph is blitted at the pen (the device's
  `Blit` with its texture rectangle, or `BlitStretch` to w·scale x h·scale when the scale
  is not exactly 1; the colour variants unless the colour is 0xffffffff). A code without a
  glyph draws `Fill(colour, x, y, 4·scale, 4·scale)`, a box 4·scale a side, and advances `hspace + 4`; a glyph advances its width plus `hspace`, times the scale.
- Alignment 1 centres and 2 right-aligns each line on its own width; vertically, 1 centres
  and 2 bottom-aligns the text on its whole height. Without `EnableSubpixel` the start and
  each line's start are floored to whole pixels.
- The first line break moves down by the first line's height. Each later one moves down
  by the height of the line before the one ending, measured from that line's second
  character (the original measures from the previous line's start + 1, a slip). Uniform
  fonts don't show it.
- `Print` resets the scale (1), alignment, subpixel flag and colour afterwards: they are
  per call. The measures (`GetStringWidth`, `GetStringHeight`, `GetStringRows`) take a
  format too, and `Print` passes the text to them as one, so a `%` in printed text
  is read as a conversion.
- Widths: a glyph's width plus `hspace` per character, `hspace + 4` for a code above 7
  without a glyph, nothing for codes 1-7. Heights: the tallest glyph of the line plus 1;
  `GetStringHeight` sums the lines' heights and adds 1 once. All are times the scale.

## Images: `GtImage`

`GtImage` (0x50, vftable `0x1004a154`: slot 0 `Save`, slot 1 `Resize`; the destructor is not
virtual) holds up to 9 mip levels in one `GT_FMT`, each its own heap block or all in one
("merged", `+0x1c`), and a palette for P4/AP44 (16 entries) or P8/AP88 (256). Fields: `+4`
format, `+8` levels, `+0xc` palette entries, `+0x10` palette (b, g, r, a bytes), `+0x14`
width, `+0x18` height, `+0x1c` merged, `+0x1d` mapped (pixels not owned: `Map`), `+0x20`
checksum (0 = not computed), `+0x24` level pointers. Layout as code: `src/cc/gtimage.h`
(step 4.6.2.1).

- Level k is `w >> k` by `h >> k`; `GetImageSize(k)` is the level-0 byte count shifted right
  by 2k, and a negative `-n` sums the first n levels (`-0x100`: all of them).
- `GetChecksum` is the CRC-32 (table built on first use) of the pixels as ARGB8888: an image
  in another format is duplicated and converted first. Most changes recompute a kept checksum.
- `Convert(fmt, force)`: refused for a mapped image, or between alpha and no alpha without
  `force`. Two formats without a palette go through `GtConvert` level by level; anything
  with a palette goes through ARGB8888 (`ConvertToARGB8888`, then `ConvertTo`). The
  three-argument `Convert` checks its colour count and then passes 0 (all 256).
- To P8/AP88, `ConvertTo` quantises all levels together, each tiled back to full size,
  with a pairwise-nearest-neighbour quantiser (0x100398d0): a 15-bit histogram of 24-byte
  bins merged two at a time by the cheapest cost (each bin's distance to the merged mean,
  √(sum of squares) × count, truncated), then each pixel's nearest entry (no dithering,
  though the mapper has a dithered path). Entries past the bins found keep earlier calls'
  values (static arrays). The bins (`calloc(0x18, 0x8000)`) are scratch: the merge loop
  leaves the last bin's partner as an uninitialised stack value. There is no AP44 path: an image converted back to AP44 keeps its
  pixels zeroed and no palette, and the next conversion of it crashes.
- `Optimize` (P8/AP88): drops unused and repeated palette entries, then sorts the rest by
  brightness (`qsort` on the channel sum × 1/3 × 256, truncated); always true.
- `Resize(w, h, filter)`: without filter each level is tiled (larger) or cropped (smaller);
  with filter the image goes to ARGB8888, every level is resampled by averaging boxes
  (0x10041cd0: each source pixel weighted by its overlap, the sum divided by the pixel count,
  not by the weights), and it goes back to its format.
- `CreateMipmapLevels(n)` (at most 9, each level above 4 pixels and a power-of-two fraction
  of the size) makes levels 1..n-1 by filtered `Resize` of ARGB8888 copies.
- `Rotate` writes outside its buffer: the clockwise turn steps by `h` bytes (not `h ×` pixel
  size) per column, the counter-clockwise one starts a row past the end. `Flip`'s horizontal
  pass for 4-bit pixels never moves its pointers, and does nothing for 1-2 bits.

## Image files: `.gti`, TGA, Softimage `.pic`

`GtImage` reads through `+0x48` and writes through `+0x4c` (msvcrt `FILE*`, 0 when closed);
the exported helpers (`ReadInt` .. `CopyBlock`) do nothing without a file. A helper's read
goes into a stack slot that held `this`, so a read past the end returns `this`'s bytes
(`ReadInt` all four, `ReadShort` the top two, `ReadChar` the top one). Code: `src/cc/gtfile.cpp`
(step 4.6.2.2).

`.gti` (all little-endian; the full format is in [formats/gti.md](formats/gti.md)):

| Offset | Field |
|---|---|
| 0 | `"GtIm"` (0x6d497447) |
| 4 | version, 4 |
| 8 | chunks: id (u32), length of the data (u32), data |

| Chunk | Data |
|---|---|
| `"CRC0"` | the checksum (`GetChecksum`, the CRC-32 of the ARGB8888 pixels) |
| `"Imag"` | format, width, height, palette entries, levels (u32 each), the palette (4 bytes an entry), every level's pixels; one chunk per format |

- `LoadAs(file, fmt, check, any)` takes the last `"Imag"` chunk in `fmt` (all levels in one
  block, merged) with the file's checksum. Without one and with `any` it loads the ARGB8888
  chunk, else the RGB888 one, and converts. With `check` and no saved checksum it prints
  "Performance: %s doesn't contain a saved checksum, generating." (`OutputDebugStringA`)
  and calls `LoadChecksum`, which loads the file again as ARGB8888 to compute it.
- `Save` rewrites a valid file through a temporary (its name + `.$$$`, then `remove` and
  `rename`): the chunks in other formats are kept, this image's chunk goes last, and the
  `"CRC0"` chunk and any unknown chunk are dropped. `SaveChecksum` writes the checksum
  chunk first and keeps every other chunk. A file that is not a `.gti` is overwritten.

TGA (`GtTga`, vftable slot 0 its own `Save`):

- `Load`: types 1 and 9 (colour-mapped: only 24-bit maps; P8, the map's first index
  subtracted from every pixel), 2 and 10 (16, 24, 32 bits: RGB565, RGB888, ARGB8888), 3 and
  11 (grey: P8 with a grey palette); flipped unless the descriptor's bit 5 (origin at the
  top) is set. Types 9-11 go through `ReadPacked`, which reads a raw packet's pixels as
  `GetPixelSize() >> 8` bytes each, that is none (a slip for `>> 3`), and fills a run as
  that many single bytes: only 8-bit run-only data comes out right. Overlong packets write
  past the pixels.
- `Save` converts the image in place to BGR888, or ARGB8888 if it has alpha, then writes a
  type-10 file with the origin at the top: runs of 3-127 equal pixels, raw packets up to
  127.

Softimage `.pic` (`GtPict`, read only, through `CcChunkReadStream`, big-endian):

- Header: magic 0x5380f634, version (float), an 80-byte comment, `"PICT"` at 0x58, width
  and height (u16) at 0x5c, then the channel packets at 0x68: {chained, size, type,
  channels} bytes, each followed by another while chained is set.
- Only the channel masks 0xe0 (RGB) and 0x10 (alpha) are read; others (such as 0xf0) are
  skipped without reading their data. Type 2 is mixed run-length (a count byte: under 0x80
  that many + 1 raw pixels, 0x80 a 16-bit count, above it `(& 0x7f) + 1` repeats of one
  pixel); any other type is read raw. ARGB8888 with alpha, else RGB888, red and blue then
  swapped for ARGB8888 only. The packet list is never freed.
- The stream is made with `CcChunkReadStream(file, 1)`, whose second argument is unused:
  its byte swap is whatever the stack held, and the file only reads right when that is not
  zero. A missing or empty file leaves the stream's position and sizes as the stack had
  them too, and the first read goes through a null `FILE`: a crash.

## Open

- Which objects `Pickup.exe` gives dynamic BSPs (callers of `CreateDynamicBsp` /
  `EnableDynamicBsp`).
- Parts of the engine the game never exercises in the sessions measured, so known only
  from the code and the differential tests: the rotated blits, lens flares, mirrors,
  sprites, custom objects, dynamic lights and fog
  ([engine-scene.md](engine-scene.md#what-the-port-needs-summary)).
- gt3DFX's x87 precision (needs Glide) and whether `-driver gtDirect3D8` works
  ([renderer-plugin.md](renderer-plugin.md#open)).

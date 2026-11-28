# The engine: `Cc.dll`

Static analysis (REA + Ghidra 12.2, objdump) of the PT-BR `Cc.dll`
(376 KB, sha256 `579eb6a3…a18cee2`, PE timestamp 2002-05-15, imports only KERNEL32,
USER32, MSVCRT). Decompiler output: `analysis/cc-dll/functions/` (1,041 functions,
git-ignored). Pass 1: inventory, the `GtDevice` base, images/textures. The
renderer-plugin side is in [renderer-plugin.md](renderer-plugin.md).

`Cc.dll` is a general 3D engine (the "Cc" prefix) with a graphics layer ("Gt") and
a physics layer ("Ph"). It exports **1,125 names**: 1,120 C++ members of **115
classes** (52 with an exported vftable, so their virtual-slot names can be
recovered with `tools/re/gtdevice.py vftable`) and 5 free functions. Inventory:
`python3 -I tools/re/exports.py classes Cc.dll`.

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
| Polygon pipeline | `CcPolyProcess`, `CcPolyVertex` (`Project`), `CcClippingRect`, `CcClippingShape`, `CcDistClip`, `CcScreenClip`, `CcShapeBuilder`, `CcRectBuilder`, `CcPolyCounter`, `CcPolyPaint*` | clip/project chain ending in `GtDevice::ProcessPoly`; `CcPolyPaint*` look like software painters |
| Loading | `CcLoadedScene` (`Get*ByName`/`ByReference`), `CcLoaded*` (Room, Object, Mesh, Light, Material, Null, Blueprint, Entity), `CcChunkReadStream`/`CcChunkWriteStream`, `CcRead/WriteHeaderData` | chunked `.ccf` scenes, read by `CcRoom::LoadScene`: [formats/ccf.md](formats/ccf.md) |
| Physics | `PhWorld`, `PhMesh`, `PhOBB`, `PhSphere`, `PhLine`, `PhPoint`, `PhEdge`, `PhPoly`, `PhCollided*`, `CcRigidBody`, `CcODE` (`EulerODE`, `RungeODE`), `CcConstraint`, `CcConstraintPlane` | collision against BSP/portal BSP; rigid bodies integrated by Euler or Runge-Kutta |
| Graphics layer | `GtDevice`, `GtImage` (63), `GtTexture`, `GtTextureGroup`, `GtTextureReference`, `GtTexturePath`, `GtTga`, `GtPict`, `GtFont`, `GtFontChar`, `GtVertex`, `GtMaterial` | see below |
| Utilities | `CcName`, `CcString`, `CcCallback`, `CcListVertex`, `CcCS*` | |
| Free functions | `GtOpenDevice`, `GtEnumDevices`, `GtConvert`, `GtGetPixelSize`, `GtGetFormatName` | |

**What the game uses.** `Pickup.exe` imports 153 of these from 39 classes. Most
used: `CcSrtNode` 24, `CcCamera` 14, `CcProjector` 9, `GtImage` 9, `GtFont` 9,
`CcMatrixRot` 8, `CcRigidBody` 8, `CcLoadedScene` 7, `PhSphere` 6, `GtTextureGroup` 5,
`PhCollidedPolyList` 4, `PhOBB` 4, `CcConstraint` 4. The renderer plugins import
46–55 each (the `GtDevice`/`GtImage`/`GtTexture` side).

## `GtDevice` base: how 2D drawing reaches the plugin

- `Blit(tex, x, y, …)` and `Blit(tex, x, y, u0, v0, u1, v1, …)` add the X/Y/U/V
  corrections (slots 9–12) unless their last `bool` is set, then call
  `BlitStretch`. All roads end in `BlitStretch(tex, x, y, w, h, u0, v0, u1, v1,
  CcColorInt colour, bool)` (`0x1003dd10`):
  1. builds four `GtVertex` (0x48 bytes each); colour `0xAARRGGBB` → floats /255;
     u, v in texels divided by the image width/height (`tex+0x68`, `+0x6c`);
  2. material = `{flat, IsAlpha(tex) ? GT_ALPHA 3 : 0, tex}`;
  3. if blit depth is on (`EnableBlitDepth(z, rhw)` stores `+0x44`/`+0x48`, `> 0`),
     every vertex gets that z/rhw, the "projected" flag, and `zmode` 1 (test+write);
     otherwise `zmode` 4 (no Z) and rhw 1;
  4. `Begin(material, zmode, 3)`, `ClipPoly` ×2 (two triangles, clipped to the clip
     window, then `DrawTriangle`), `End()`.

  So **each 2D blit is its own batch of two triangles**.
- `Fill(colour, x, y, w, h, GT_ALPHA, bool)` (`0x1003eca0`) does the same without a
  texture and passes its `GT_ALPHA` argument as the blend mode; the overload
  without `GT_ALPHA` uses 0.
- `ProcessPoly(a, b, c, int)` forwards the `GtVertex` inside each `CcPolyVertex`
  (`+0xc`) to `DrawTriangle`.
- `FogEnable`/`FogDisable` only store the flag/colour/density (`+0x4c`/`+0x50`/`+0x54`).
  No caller of the fog slots was found in `Pickup.exe` or `Cc.dll` (every call
  through `+0x34`/`+0x38` there is a COM call or another class), so **the game
  seems never to enable fog**.
- `~GtDevice` (`0x1003d2c0`) deletes the objects on its lists at `+0x40` and `+0x3c`
  (the texture list, next pointer at `tex+0x50`).

### `GT_ALPHA` (the blend mode)

The plugin's `Begin` maps it to D3D blend states
([renderer-plugin.md](renderer-plugin.md#batches-slot-16-begin-in-detail)):
0 opaque, 1 "screen" (INVDESTCOLOR, ONE), 2 multiply (ZERO, SRCCOLOR), 3 alpha
(SRCALPHA, INVSRCALPHA). Enumerator names are not in the binary.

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

- `LoadTexture(fmt, ...)` (`0x10045a20`, printf-style name): for each search path
  (`AddSearchPath`) tries `"<path>\<name>.gti"`; reuses a texture already loaded
  with that file name, or with the same image checksum (`LoadChecksum` vs.
  `GetChecksum`), so identical images share one texture; otherwise calls the
  plugin's `LoadTexture` (slot 47) and wraps the result in a `GtTextureReference`.
- The slot-47 flags are the group's `SetFlipParameters(bool, bool)` and
  `SetRotateParameters(bool, bool)` (`+0xc…+0xf`, cleared by `ResetParameters`).
  The plugin applies `GtImage::Flip(a, b)` and, if the third flag is set,
  `GtImage::Rotate(fourth)`.
- The plugin then scales the image (powers of two) into the device's min/max
  texture size, pads it to a power of two, and keeps `used / padded` as the u/v
  scale (`tex+0x88`, `+0x8c`).

## Open

- ~~Camera → room/portal rendering path, sorting, projectors~~: done in
  [engine-scene.md](engine-scene.md).
- Physics: `CcRigidBody` + `CcODE` integration, `PhOBB`/`PhSphere` collision (needed
  for the 100 Hz simulation in [engine-timing.md](engine-timing.md)).

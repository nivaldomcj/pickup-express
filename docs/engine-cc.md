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

- ~~Camera → room/portal rendering path, sorting, projectors~~: done in
  [engine-scene.md](engine-scene.md).
- Physics: `CcRigidBody` + `CcODE` integration, `PhOBB`/`PhSphere` collision (needed
  for the 100 Hz simulation in [engine-timing.md](engine-timing.md)).

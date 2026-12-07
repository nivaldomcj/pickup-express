# `.gti` images (`GtIm`)

The image/texture format of the engine (`Cc.dll` class `GtImage`). 830 files on the
PT-BR disc: menus, HUD, fonts' pages, town and vehicle textures, posters, sponsors.
Decoder: `tools/gti.py` ([below](#tool)).

Sources: `GtImage::Save` (`0x10041420`, the writer), `FormatAvailable` (`0x100409c0`),
`LoadChecksum` / `SaveChecksum` (`0x10040790` / `0x10041050`), `GetImageSize`
(`0x10041a70`), `GetPitch`, `GetPixel` (`0x10044910`), `GetCRC` (`0x10040550`) in the
PT-BR `Cc.dll`. Verified on all 830 files (`tools/gti.py verify`).

## File

All integers little-endian.

| Offset | Type | Value |
|---|---|---|
| 0 | char[4] | `GtIm` |
| 4 | u32 | version, always 4 |
| 8 | chunks | until the end of the file |

Chunk: `char tag[4]; u32 length; u8 data[length]`. Unknown tags are skipped by the
engine. Two tags exist:

| Tag | Contents |
|---|---|
| `CRC0` | u32 checksum (below). Written first by `SaveChecksum`. 70 files have more than one; the engine uses the first |
| `Imag` | one image in one pixel format. A file can hold several `Imag` chunks, one per format |

## `Imag` chunk

| Offset | Type | Field |
|---|---|---|
| 0 | u32 | format (`GT_FMT`, table in [../engine-cc.md](../engine/engine-cc.md#pixel-formats-gt_fmt)) |
| 4 | u32 | width |
| 8 | u32 | height |
| 12 | u32 | palette entries (256 for `P8`/`AP88`, else 0) |
| 16 | u32 | mip levels (≥ 1) |
| 20 | 4 × entries | palette: per entry bytes **B, G, R, unused** (Windows `RGBQUAD`) |
| … | | pixel data of level 0, 1, …: level *i* is `(width × height × bpp / 8) >> (2·i)` bytes, i.e. width and height halve per level; rows top to bottom, **no row padding** |

Pixel layouts of the formats on the disc:

| Format | bpp | Bytes per pixel |
|---|---|---|
| `P8` | 8 | palette index |
| `AP88` | 16 | byte 0 palette index, byte 1 alpha |
| `RGB888` | 24 | **R, G, B** (`GetPixel` reads byte 0 as the high byte of `0xRRGGBB`) |
| `ARGB8888` | 32 | little-endian `0xAARRGGBB`, i.e. bytes **B, G, R, A** |

The other `GT_FMT` values use the masks/shifts of the format table (16-bit formats
are little-endian u16); none occur on the disc.

## What the disc contains

| `Imag` chunks per file | Files |
|---|---|
| `P8` + `RGB888` (opaque) | 607 |
| `AP88` + `ARGB8888` (with alpha) | 221 |
| `P8` + `RGB888` + `AP88` + `ARGB8888` | 1 |
| `ARGB8888` only | 1 |

Every texture ships **twice: palettized and true colour**, same size and mip count;
the renderer chooses one when loading ([renderer-plugin.md](../engine/renderer-plugin.md),
slot 47). Common sizes: 128×128 with 5 mip levels (356 files), 256×128, 128×64,
128×128, 64×64; full-screen menu images are 640×480 (`Menu\Intro.gti` is 640×481).
Non-power-of-two images (e.g. 62×62) exist; the plugin pads them.

## `CRC0` checksum

`GetCRC`: the standard CRC-32 (zlib/PKZIP, polynomial `0xEDB88320`, init and final
XOR `0xFFFFFFFF`) over the image **converted to `ARGB8888`** (bytes B, G, R, A), all mip
levels in order. Converting an opaque image gives **alpha 0**, so for `RGB888`
images the bytes are B, G, R, 0. The engine uses it only to share identical textures
between files (`GtTextureGroup::LoadTexture`); when a file has no `CRC0` it loads the
image and computes it.

Verified: 827 of 828 files with a `CRC0` match. The exception,
`Towns\Docks\Textures\bak_evening.gti`, matches neither of its images (stale checksum,
probably edited after it was stored). 2 files have no `CRC0`.

## Writing

`GtImage::Save` rewrites the file through a temporary copy: header, then every
existing `Imag` chunk of a *different* format copied as is, then the new `Imag`.
Existing `CRC0` chunks are not copied; `SaveChecksum` adds one at the front.

## Tool

```sh
python3 -I tools/gti.py info <file.gti>...            # formats, sizes, mips, CRC
python3 -I tools/gti.py png <file.gti> out.png [--format RGB888] [--mip N]
python3 -I tools/gti.py pngdir <disc-dir> <out-dir>   # all images (≈9 s for 830)
python3 -I tools/gti.py verify <disc-dir>             # parse all + check CRC0
```

`png`/`pngdir` pick `ARGB8888`, then `RGB888`, `AP88`, `P8`. Exported PNGs are game
content: keep them out of the repo.

## Open

- Whether any other `GT_FMT` (e.g. DXT, 16-bit) appears in other releases (PUE1, PUE2).
- `GtPict` and `GtTga` loaders (`.pic`/`.tga` input to the asset tools?), not needed for
  the disc.

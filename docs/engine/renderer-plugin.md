# Renderer plugin interface (`gt*.dll`)

Static analysis (REA + Ghidra 12.2, objdump) of the PT-BR renderer plugins, mainly
`gtDirect3D.dll` (68 KB, sha256 `12f2f719…ab1c5`), the plugin behind the launcher's
"Placa 3D aceleradora". Decompiler output: `analysis/gtdirect3d-dll/` (git-ignored).
This is the blueprint for our own plugin, `gtModern.dll` ([gtmodern.md](../port/gtmodern.md)).
The other side of the interface, `Cc.dll`'s `GtDevice` base class (the blits, the clip
window, triangle clipping, plugin loading), is described in
[engine-cc.md](engine-cc.md#gtdevice-base-how-2d-drawing-reaches-the-plugin) and is
reimplemented bit for bit in our `Cc.dll` (`src/cc/gtdevice.cpp`, step 4.6.4 of
[cc-replacement.md](../port/cc-replacement.md)).

Slot names come from three sources, marked in the table:
**export** = the name of `Cc.dll`'s base implementation in its exported
`GtDevice` vftable (`??_7GtDevice@@6B@`), so certain; **caller** = how
`Pickup.exe` / `Cc.dll` call the slot; **D3D** = the Direct3D calls and error
strings inside the plugin's body. Names not backed by an export are ours.

## Loading and choosing a plugin

- `Pickup.exe` `FUN_0042c940` (WinMain path) shows the renderer dialog unless the
  command line already contains `-driver`. The dialog's buttons end the dialog
  loop with `PostQuitMessage(code)` (dialog proc `0x42c870`), and the code picks the
  plugin, appended to the command line as ` -driver <name>`:

  | Dialog | Control ID | Button (PT-BR) | Quit code | Plugin |
  |---|---|---|---|---|
  | `0x65`, `0x66` | 2 | Cancelar | 0 | — (exit) |
  | `0x65`, `0x66` | 3 | Placa Normal | 6 | `gtSoftware` |
  | `0x65` | 4 | Placa 3D aceleradora | 2 | `gtDirect3D` |
  | `0x65` | 5 | Placa 3D (com problema de velocidade) | 3 | `gtDirect3D2` |
  | `0x66` | 6 | Placa 3DFX compatível | 1 | `gt3DFX` |
  | — | — | (no button) | 5 | `gtOpenGL` (not on the disc) |

  Dialog `0x66` is used only on Windows NT 4 or older NT (`GetVersionEx`:
  platform NT and major version ≤ 4, where DirectX 7 does not exist); every other
  system gets `0x65`. `gtDirect3D8.dll` is never offered; it can only be loaded
  with `-driver gtDirect3D8` (unverified). The dialog resources carry language
  `0x41d` (Swedish), from the original developer's build.
- Without a choice, `Pickup.exe` (`FUN_00412490`) falls back to `gtSoftware`.
- It calls `GtOpenDevice(name, hwnd)` (`Cc.dll`), which loads the DLL and calls
  its export **`dllCreate(HINSTANCE, HWND)`** → `GtDevice*`. Other exports:
  `dllName` (char array, used in error messages), `dllVer` (int, must be `0x10b`,
  checked by `GtOpenDevice` `0x1003a580`).
- Then `Pickup.exe` calls slot 3 (init) and gives up if it returns false, then
  `SetMode(640, 480, fullscreen)` (`FUN_0041beb0`); if that fails it retries with
  `fullscreen` toggled, and once more toggled back.
- `GtDevice::Release()` (non-virtual, `Cc.dll`) calls slot 46 (deleting destructor)
  and then `FreeLibrary` on the plugin's module handle at `+0x34`.
- `gtDirect3D.dll` imports only `DDRAW.dll` (+ `Cc.dll`, MSVCRT, KERNEL32, USER32).
  Direct3D 7 is reached through `IDirectDraw7::QueryInterface(IID_IDirect3D7)`.

## Classes

The interface is a **C++ class hierarchy exported by `Cc.dll`** (MSVC 6 ABI,
`thiscall`: `this` in `ecx`, callee pops the stack arguments, so `ret N` gives
the argument size):

- `GtDevice` (0x58 bytes, derives from `CcPolyProcess`, the clipping chain's stage
  class, so the device is the chain's last stage): base device, constructor
  `GtDevice(HINSTANCE, HWND)`. `Cc.dll` implements the 2D blitters, fog/Z-range
  defaults and the screen helpers; slots 2–8, 16–20 and 47 are pure virtual
  (`_purecall` in the base vftable), so every plugin must implement them. Its fields
  (screen size, clip window, blit depth, fog, the texture list) are listed in
  [engine-cc.md](engine-cc.md#gtdevice-base-how-2d-drawing-reaches-the-plugin).
- `GtTexture` (derives from `GtImage`): texture. The `gtDirect3D` subclass object
  is 0xa0 bytes, vtable `0x10007214`.
- Helpers from `Cc.dll`: `GtImage` (formats `GT_FMT`, `Convert`, `LoadAs`, mipmaps,
  palettes), `GtTga`, `GtFont`, `GtTextureGroup`, `CcPolyVertex` (holds a
  `GtVertex` at `+0xc`).

## `GtDevice` vtable (49 slots)

"args" = stack-argument bytes from `ret N` (identical in all five plugins).

| Slot | Offset | Name | args | Source | Base (`Cc.dll`) | What the D3D7 plugin does |
|---|---|---|---|---|---|---|
| 0 | +0x00 | `ProcessPoly(CcPolyVertex&, CcPolyVertex&, CcPolyVertex&, int)` | 16 | export | implemented | (inherited) forwards the three embedded `GtVertex` to slot 20 |
| 1 | +0x04 | `DiscardPoly(...)` (from `CcPolyProcess`) | 12 | export | returns false | (inherited) |
| 2 | +0x08 | **`SetMode(int width, int height, bool fullscreen) → bool`** | 12 | caller + D3D | pure | creates surfaces, Z buffer, D3D device, vertex buffer; sets the fixed states below. Returns at once if the mode is unchanged (`+0xc`, `+0x10`, `+0x59`). `true` logs `Fullscreen`, `false` `Windowed` |
| 3 | +0x0c | **`Init() → bool`** | 0 | caller + D3D | pure | `DirectDrawEnumerateEx`, `DirectDrawCreateEx`, find a D3D7 device; "Failed to enumerate DirectDraw Drivers…DirectX 7.0…", "Unable to open a Direct3D screen…" |
| 4 | +0x10 | `Shutdown()` (ours) | 0 | D3D | pure | free textures, release surfaces, `RestoreDisplayMode`, show cursor |
| 5 | +0x14 | **`Activate()`** (ours) | 0 | caller | pure | if fullscreen and the D3D device is gone (`+0x118 == 0`), calls `SetMode(w, h, true)` again |
| 6 | +0x18 | **`Deactivate()`** (ours) | 0 | caller | pure | if fullscreen and the device exists: free textures/surfaces, `RestoreDisplayMode`, show cursor |
| 7 | +0x1c | `Clear()` | 0 | caller + D3D | pure | `IDirect3DDevice7::Clear` |
| 8 | +0x20 | `Present()` (ours) | 0 | caller + D3D | pure | `EndScene`, flip, `BeginScene`; logs `Triangles: %d`. Called once per frame |
| 9 | +0x24 | **`GetXCorrection() → const float`** | 0 | export + caller | returns a constant | returns 0.0 |
| 10 | +0x28 | **`GetYCorrection() → const float`** | 0 | export + caller | | returns 0.0 |
| 11 | +0x2c | **`GetUCorrection() → const float`** | 0 | export + caller | | returns **0.5** |
| 12 | +0x30 | **`GetVCorrection() → const float`** | 0 | export + caller | | returns **0.5** |
| 13 | +0x34 | **`FogEnable(CcColorInt colour, float density)`** | 8 | export | implemented | `FOGENABLE`, `FOGTABLEMODE`, `FOGCOLOR`, `FOGDENSITY` |
| 14 | +0x38 | **`FogDisable()`** | 0 | export | implemented | `FOGENABLE = FALSE` |
| 15 | +0x3c | **`SetZRange(float near, float far)`** | 8 | export | implemented | builds the projection matrix, `SetTransform(PROJECTION)` |
| 16 | +0x40 | **`Begin(const GtMaterial*, int zmode, int primitive)`** (ours) | 12 | caller + D3D | pure | sets Z/shade/blend/texture states, locks the vertex buffer (below) |
| 17 | +0x44 | **`End()`** (ours) | 0 | caller + D3D | pure | unlocks the VB; if any vertices, `DrawPrimitiveVB(TRIANGLELIST)` |
| 18 | +0x48 | **`DrawPoint(GtVertex*)`** (ours) | 4 | D3D | pure | only inside a points batch: `DrawPrimitive(POINTLIST, XYZRHW\|DIFFUSE, 1)` at once |
| 19 | +0x4c | **`DrawLine(GtVertex*, GtVertex*)`** (ours) | 8 | D3D | pure | only inside a lines batch: `DrawPrimitive(LINELIST, XYZRHW\|DIFFUSE, 2)` at once |
| 20 | +0x50 | **`DrawTriangle(GtVertex*, GtVertex*, GtVertex*)`** (ours) | 12 | caller (`ProcessPoly`) + D3D | pure | only inside a triangles batch: converts 3 vertices into the locked VB; counts triangles at `+0xec` |
| 21–22 | +0x54–0x58 | `EnableBlitDepth(float, float)`, `DisableBlitDepth()` | | export | implemented | (inherited) |
| 23–26 | +0x5c–0x68 | `Blit(GtTexture*, …)` ×4 | | export | implemented | (inherited) |
| 27–30 | +0x6c–0x78 | `BlitRotate` ×4 | | export | implemented | (inherited) |
| 31–34 | +0x7c–0x88 | `BlitStretch` ×4 | | export | implemented | (inherited) |
| 35–38 | +0x8c–0x98 | `BlitStretchRotate` ×4 | | export | implemented | (inherited) |
| 39–40 | +0x9c–0xa0 | `Fill(CcColorInt, x, y, w, h, [GT_ALPHA], bool)` | | export | implemented | (inherited) |
| 41 | +0xa4 | **`GetScreenFormat() → GT_FMT`** | 0 | export + caller | implemented | returns the format of the screen surface (`[+0x78]+0xc`) |
| 42 | +0xa8 | **`ReadScreen(GtImage*) → GtImage*`** | 4 | export + caller | implemented | locks the primary surface / window and copies it into the image |
| 43 | +0xac | **`WriteScreen(GtImage*, int x, int y) → bool`** | 12 | export + caller | implemented | points a "copy buffer" surface at the image pixels (`SetSurfaceDesc`) and `Blt`s it to the back buffer |
| 44–45 | +0xb0–0xb4 | `SetClipWindow(x0, y0, x1, y1)`, `ResetClipWindow()` | | export | implemented | (inherited) |
| 46 | +0xb8 | deleting destructor (`flags`; the vector form) | 4 | `Release()` | not exported | |
| 47 | +0xbc | **`LoadTexture(char* name, char* file, bool flipA, bool flipB, bool rotate, bool rotateDir) → GtTexture*`** (ours) | 24 | caller + code | pure | new `GtTexture`, copies both strings, loads the `.gti` image in the device format `gtDirect3D` prefers (`P8` if palettized textures exist, else 16-bit `ARGB4444` / `RGB565`; full order in [gtmodern.md](../port/gtmodern.md#texture-formats)), flips/rotates, fits and pads to a power of two; `+0x85` = has alpha. Only caller: `GtTextureGroup::LoadTexture` ([engine-cc.md](engine-cc.md#textures-gttexturegroup)) |
| 48 | +0xc0 | **`CreateTexture(int w, int h, GT_FMT) → GtTexture*`** | 12 | export | implemented (returns null) | empty texture named `$Internal` |

**X/Y/U/V corrections.** `Cc.dll`'s `Blit(tex, x, y, bool)` (`0x1003d370`) adds slot 9
to the screen x, slot 10 to y, slot 11 to u and slot 12 to v (all four skipped
when the bool is set). The Direct3D plugins return 0, 0, 0.5, 0.5: a half-texel
shift so 2D sprites sample texel centres. `gtSoftware` and `gt3DFX` return 0 for all four.
Every blit overload does the same, with a few slips of the original (the X and Y
corrections also added to the size in `BlitStretch`, the U correction added to y in one
`BlitRotate`); `Fill` takes none. The full list:
[engine-cc.md](engine-cc.md#gtdevice-base-how-2d-drawing-reaches-the-plugin).

`GtTexture` subclass vtable: slots 0–2 inherited (`GtImage::Save`, `GtTexture::Resize`,
`GtTexture::Scale`); slot 3 `0x10006210` (upload to a D3D texture surface:
`CreateSurface(TEXTURE)`, `CreatePalette`, `GetAttachedSurface` for mip levels, `Lock`),
slot 4 destructor.

## Batches: slot 16 `Begin` in detail

Arguments: `state` (struct, below), `zmode`, `primitive`. It does nothing if there is no
D3D device or a batch is already open. Every state is cached in the device and only
sent to D3D when it changes.

`primitive` → `+0x88`: **1 = points, 2 = lines, 3 = triangles**. Slots 18/19/20 check it
and draw nothing in the wrong batch type.

`zmode` (1–4, other values leave the Z state as it is):

| zmode | `ZFUNC` | `ZWRITEENABLE` |
|---|---|---|
| 1 | LESSEQUAL | TRUE |
| 2 | ALWAYS | TRUE |
| 3 | LESSEQUAL | FALSE |
| 4 | ALWAYS | FALSE |

`state` struct (probably `GtMaterial`, 16 bytes, see [engine-cc.md](engine-cc.md#gtmaterial-inferred);
`GtBatchMaterial` in our code; the fourth dword is always 0):

| Offset | Type | Meaning | D3D |
|---|---|---|---|
| +0 | u8 | Gouraud shading | `SHADEMODE` = GOURAUD (2) if set, FLAT (1) if not |
| +4 | `GT_ALPHA` | blend mode 0–3 (below), also used by the vertex conversion | `ALPHABLENDENABLE`, `SRCBLEND`, `DESTBLEND` |
| +8 | `GtTexture*` | texture or null | `SetTexture(0, tex+0x98 or NULL)`. If the texture has alpha (`tex+0x85`): stage 0 `ALPHAOP = MODULATE`, `ALPHAARG1 = TEXTURE`; else `ALPHAOP = DISABLE` |

| Blend mode | Effect | `SRCBLEND` | `DESTBLEND` | Vertex alpha |
|---|---|---|---|---|
| 0 | opaque | (blending off) | | 255 |
| 1 | "screen" (soft additive) | INVDESTCOLOR | ONE | 255 |
| 2 | multiply (shadows, darkening) | ZERO | SRCCOLOR | from vertex |
| 3 | alpha blend | SRCALPHA | INVSRCALPHA | from vertex |

Then it locks the vertex buffer (`Lock(DDLOCK_WAIT | WRITEONLY | NOSYSLOCK |
DISCARDCONTENTS)`) and resets the vertex count. Example from `Pickup.exe`
(`FUN_00417be0`): `Clear()`, `Begin({…, 3 = alpha, texture}, …)`, triangles via
`CcPolyVertex`, `End()`.

`gtDirect3D2` differs only here: it has **no vertex buffer** (`CreateVertexBuffer`,
`Lock`/`Unlock`, `DrawPrimitiveVB` are gone) and `End()` draws the batch with
`DrawPrimitive(TRIANGLELIST)` from system memory, which is why it is the
"com problema de velocidade" option for drivers with slow vertex buffers.

## `GtVertex` and the D3D vertex

`GtVertex` (0x48 bytes; from the plugin's conversion `0x10004800` / `0x10004930` and
`Cc.dll`'s own `GtVertex::ClipFrom` and `CcPolyVertex::Project`, ported in step 4.6.1):

| Offset | Type | Meaning |
|---|---|---|
| +0x00 | u8 | Gouraud: interpolate r, g, b when clipping |
| +0x01 | u8 | alpha: interpolate a when clipping |
| +0x02 | u8 | has uv (the blits set it; `Fill` does not) |
| +0x03 | u8 | rhw valid (set by `Project`) |
| +0x04 | u8 | "projected" flag: the second attribute set is pre-multiplied by `rhw` |
| +0x08, +0x0c | f32 | screen x, y |
| +0x10 | f32 | z (ignored by the plugin, which writes `1 − rhw`) |
| +0x14…+0x20 | f32 ×4 | r, g, b, a in 0…1 |
| +0x24…+0x30 | f32 ×4 | r, g, b, a × rhw (used when +0x04 is set) |
| +0x34, +0x38 | f32 | u, v |
| +0x3c, +0x40 | f32 | u × rhw, v × rhw (used when +0x04 is set, divided back by rhw) |
| +0x44 | f32 | rhw (1/w) |

Plugin vertex: 28 bytes `x, y, z, rhw, diffuse (ARGB), u, v`
(`D3DFVF_XYZRHW | DIFFUSE | TEX1`; points and lines are drawn without the UVs as
`XYZRHW | DIFFUSE`). u and v are multiplied by the texture's scale (`tex+0x88`,
`tex+0x8c`), which accounts for padding to a power-of-two size. Colour bytes are
`ftol(c × 255)`; alpha is 255 in blend modes 0 and 1.

## Fixed state set by `SetMode`

| State | Value |
|---|---|
| `ZENABLE` | `D3DZB_USEW` (W-buffer) if the device flag `+0x5a` is set, else `D3DZB_TRUE` |
| `DITHERENABLE` | device flag `+0x5c` |
| `CLIPPING`, `LIGHTING` | FALSE (vertices arrive transformed and clipped by `Cc.dll`) |
| `CULLMODE` | NONE |
| `ANTIALIAS` | 2 (`SORTINDEPENDENT`; most drivers ignore it) |
| stage 0 `MINFILTER` / `MAGFILTER` / `MIPFILTER` | LINEAR / LINEAR / LINEAR (trilinear) |

`SetMode` also fails ("Aborted: …" strings, `0x10002149`–`0x100023bf`) when there is
no Z buffer, the maximum texture size is under 64, or alpha texturing is unsupported.

## Rendering model

- **3D:** `Cc.dll` transforms, clips and projects polygons and calls `ProcessPoly`,
  which forwards each triangle to slot 20 between `Begin`/`End`. Fog and the
  projection are device state (slots 13–15).
- **2D sprites, HUD, text:** `Cc.dll`'s `Blit*`/`Fill`/`GtFont` draw textured quads
  through the same batches, with the X/Y/U/V corrections: each quad is its own batch
  (`Begin`, two triangles clipped to the clip window by `GtDevice::ClipPoly`, `End`),
  with Z off unless `EnableBlitDepth` set a depth. Only `gtSoftware` overrides the
  blits; on the other plugins every 2D quad goes through `Cc.dll`'s `BlitStretch`.
- **Full-screen images** (menu backgrounds, `Menu\Intro.gti`): loaded with
  `GtImage::LoadAs(file, GetScreenFormat())`, then `WriteScreen(image, x, y)` copies
  them to the back buffer. This is the per-frame `SetSurfaceDesc` + `Blt` seen in
  [api-trace-menus.md](../original/api-trace-menus.md). (Pass 1 called slots 42/43 "lock/unlock
  frame buffer"; the export names correct that.)
- **Screenshots:** `ReadScreen` into a `GtTga`, saved as `ScreenShots\image%03d.tga`
  (RLE, top-down) at the first free number. `Pickup.exe` `FUN_0041e680` handles two
  kinds of input event: type 1 = DirectInput key down, where `0xb7` is `DIK_SYSRQ`
  (Print Screen); type 3 = window key message, where `0x2c` is `VK_SNAPSHOT` (also Print
  Screen). Both need a renderer and game byte `+0x20` = 0; `+0x20` is set by the
  `-cdrun` command-line option, so launches from the CD's autorun take no screenshots.
  A VNC "Print" key does not reach the game; `tools/xp/printkey.exe` (`SendInput`, scan
  code E0 37) does.
- **Present:** slot 8, once per frame.
- **Focus:** `Pickup.exe`'s `WM_ACTIVATE` handler (`FUN_00414090`) calls slot 5 on
  activation and slot 6 on deactivation, and acquires/unacquires the input devices.
  The same handler takes `WM_SYSKEYDOWN` Enter with Alt held (lParam bit 29) as a
  fullscreen/windowed toggle (flips game byte `+0x38`, calls `Game_SetVideoMode`).

## The five plugins compared

All five have the same 49-slot vtable and the same argument sizes per slot
(checked with `tools/re/gtdevice.py plugins`). Differences:

| Plugin | Object | Backend | Notes |
|---|---|---|---|
| `gtDirect3D` | 0x120 | DirectDraw 7 + D3D7 | vertex buffer |
| `gtDirect3D2` | 0x11c | DirectDraw 7 + D3D7 | no vertex buffer (see above) |
| `gtDirect3D8` | 0x1f0 | `d3d8.dll` | not selectable; **fog, points, lines and `Activate` are empty** (`ret`), so unfinished |
| `gtSoftware` | 0x898 | DirectDraw | software rasterizer; inherits `FogEnable`/`FogDisable` from `Cc.dll`; **overrides** `Blit` ×4, `BlitStretch` ×4 and `Fill` (with `GT_ALPHA`) with its own fast paths; `End` and `DrawPoint` are empty |
| `gt3DFX` | 0x98 | `glide2x.dll` (Glide 2) | inherits fog; `Deactivate`/`Activate` almost empty |

## What `gtModern.dll` must implement

Slots 2–8, 16–20 and 47 (pure in the base), plus our own versions of 9–15 and
41–43, 46, 48 where the base default isn't enough (half-texel corrections, fog,
projection, screen format, read/write screen, `$Internal` textures), plus the
`GtTexture` upload/destructor. Everything else stays in `Cc.dll`. For OpenGL the
X/Y/U/V corrections should probably all be 0 (no D3D9-style half-pixel offset);
to verify against screenshots.

## How to reproduce

```sh
D=extracted/Pickup-Express_Win_PT-BR_CD/disc
python3 -I tools/re/gtdevice.py plugins $D/gt*.dll     # vtables, ret N per slot
python3 -I tools/re/gtdevice.py vftable $D/Cc.dll GtDevice
python3 -I tools/re/gtdevice.py dialogs $D/Pickup.exe   # renderer dialog buttons
i686-w64-mingw32-objdump -d -M intel --start-address=0x100030f0 \
    --stop-address=0x10003508 $D/gtDirect3D.dll         # slot 16 Begin
```

Jump tables read by hand: `Begin`'s zmode table at `0x10003508`, blend table at
`0x10003518`; the dialog proc's table at `0x42c8d4`. D3D7 vtable offsets used to read
COM calls: `IDirect3DDevice7` `Clear` +0x28, `SetTransform` +0x2c, `SetRenderState` +0x50,
`DrawPrimitive` +0x64, `DrawPrimitiveVB` +0x7c, `SetTexture` +0x8c,
`SetTextureStageState` +0x94; `IDirect3DVertexBuffer7` `Lock` +0x0c, `Unlock` +0x10.

## Open

Resolved in the `Cc.dll` pass ([engine-cc.md](engine-cc.md)):
- Slot 47's flags are `GtTextureGroup`'s flip (2) and rotate (2) parameters.
- Fog: `EXP2` table fog with the game's density, but no caller was found, so
  the game seems not to use fog.
- Slot 4 `Shutdown` is called directly (not through the vtable) by the plugin's own
  destructor.
- `Begin`'s state struct is probably `GtMaterial`, and its blend field is `GT_ALPHA`.
- `Fill`'s last four floats are x, y, width, height (its quad runs from x to x + w).
- Every `Cc.dll` slot's exact behaviour, including slot 40 passing 0 for its own flag
  and the rotated blits turning the quad about its centre
  ([engine-cc.md](engine-cc.md#gtdevice-base-how-2d-drawing-reaches-the-plugin)).

Still open:
- Confirm `-driver gtDirect3D8` works.
- gt3DFX's x87 precision (it needs Glide to run).

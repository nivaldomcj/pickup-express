# Renderer plugin interface (`gt*.dll`) — from `gtDirect3D.dll`

Static analysis (REA + Ghidra 12.2, objdump) of the PT-BR `gtDirect3D.dll`
(68 KB, sha256 `12f2f719…ab1c5`), the plugin behind the launcher's
"Placa 3D aceleradora". Decompiler output: `analysis/gtdirect3d-dll/` (git-ignored).
This is the blueprint for our own plugin (`gtModern.dll`, milestone 2).

## Loading

- `Pickup.exe` builds the plugin name (`gtSoftware` by default, or the launcher's
  choice), calls `GtOpenDevice(name, hwnd)` (in `Cc.dll`), which loads the DLL and calls
  its export **`dllCreate(HINSTANCE, HWND)`** → returns a `GtDevice*`.
  Other exports: `dllName`, `dllVer` (data).
- Then `Pickup.exe` calls **vtable `+0x0c`** (slot 3, init) and gives up if it returns
  false, and switches the display to 640×480 (`FUN_0041beb0(…, 0x280, 0x1e0)`).
- The plugin imports only `DDRAW.dll` (+ `Cc.dll`, MSVCRT, KERNEL32, USER32).
  Direct3D 7 is reached through `IDirectDraw7::QueryInterface(IID_IDirect3D7)`.

## Classes

The interface is a **C++ class hierarchy exported by `Cc.dll`** (MSVC 6 ABI, `thiscall`):

- `GtDevice` — base device. Its constructor `GtDevice(HINSTANCE, HWND)` and many
  virtual methods (all `Blit*`, `Fill`, clip window, blit depth, `ProcessPoly`) are
  implemented in `Cc.dll`; a plugin subclasses it and implements the hardware slots.
  The D3D7 device object is 0x120 bytes (`dllCreate` → `operator new(0x120)`), vtable
  at `0x10007140`.
- `GtTexture` (derives from `GtImage`) — texture. The plugin subclass adds 0x14 bytes
  (D3D surface pointers etc.), vtable `0x10007214`.
- Helpers used from `Cc.dll`: `GtImage` (formats `GT_FMT`, `Convert`, mipmaps, palettes),
  `GtFont::Printf`, `CcPolyVertex` (vertices handed to `ProcessPoly`).

## `GtDevice` vtable (49 slots)

"Cc.dll" = inherited implementation (the plugin's vtable points to the `Cc.dll` import).
Names for plugin slots are ours, inferred from the D3D/DirectDraw calls and error
strings each one uses.

| Slot | Offset | Implemented by | Role (inferred) | Evidence |
|---|---|---|---|---|
| 0 | +0x00 | Cc.dll | `ProcessPoly(CcPolyVertex&, CcPolyVertex&, CcPolyVertex&, int)` | export name |
| 1 | +0x04 | Cc.dll | `DiscardPoly(...)` (from `CcPolyProcess`) | export name |
| 2 | +0x08 | plugin `0x10001500` | **set video mode** (fullscreen/windowed) | strings `Fullscreen`, `Windowed`, `GetDeviceIdentifier()` |
| 3 | +0x0c | plugin `0x100011c0` | **init**: enumerate DirectDraw drivers, create DirectDraw7, find a D3D device; returns bool | `DirectDrawEnumerateEx()`, `DirectDrawCreateEx`, "Failed to enumerate DirectDraw Drivers…DirectX 7.0…", "Unable to open a Direct3D screen on any device…" |
| 4 | +0x10 | plugin `0x10001390` | **shutdown**: free textures, release surfaces, `RestoreDisplayMode`, show cursor | |
| 5 | +0x14 | plugin `0x10002b00` | release one object (unknown) | |
| 6 | +0x18 | plugin `0x10002b40` | **close mode**: free textures/surfaces, `RestoreDisplayMode`, show cursor | |
| 7 | +0x1c | plugin `0x10002c60` | **clear** | `Clear()` (`IDirect3DDevice7::Clear`) |
| 8 | +0x20 | plugin `0x10002cc0` | **end frame / present**: `EndScene`, flip, `BeginScene`; triangle counter | `EndScene()`, `BeginScene()`, `Triangles: %d`; called every frame by `Pickup.exe` |
| 9, 10 | +0x24, +0x28 | plugin `0x10003530` (same body) | no-op stubs | 11 instructions |
| 11, 12 | +0x2c, +0x30 | plugin `0x10003540` (same body) | no-op stubs | |
| 13 | +0x34 | plugin `0x10002f30` | **fog enable** (colour, density/range) | `SetRenderState( FOGENABLE / FOGTABLEMODE / FOGCOLOR / FOGDENSITY )` |
| 14 | +0x38 | plugin `0x10003080` | **fog disable** | `FogDisable()` |
| 15 | +0x3c | plugin `0x10002e50` | **set projection** | `SetTransform( PROJECTION )` |
| 16 | +0x40 | plugin `0x100030f0` | **begin polygon batch**: set texture + render/texture-stage states, lock the vertex buffer | `Lock()`; D3D `SetRenderState`, `SetTexture`, `SetTextureStageState`, `IDirect3DVertexBuffer7::Lock` |
| 17 | +0x44 | plugin `0x10003550` | **flush batch**: unlock VB, draw | `Unlock()`, `DrawPrimitiveVB( TRIANGLELIST )` |
| 18 | +0x48 | plugin `0x10003620` | **draw points** | `DrawPrimitive( POINTLIST )` |
| 19 | +0x4c | plugin `0x100036b0` | **draw lines** | `DrawPrimitive( LINELIST )` |
| 20 | +0x50 | plugin `0x10003750` | 3 calls to a helper with 3 args (gamma/colour ramp?) | to check |
| 21–22 | +0x54–0x58 | Cc.dll | `EnableBlitDepth(float, float)`, `DisableBlitDepth()` | export names |
| 23–26 | +0x5c–0x68 | Cc.dll | `Blit(GtTexture*, …)` (4 overloads) | export names |
| 27–30 | +0x6c–0x78 | Cc.dll | `BlitRotate` (4 overloads) | |
| 31–34 | +0x7c–0x88 | Cc.dll | `BlitStretch` (4 overloads) | |
| 35–38 | +0x8c–0x98 | Cc.dll | `BlitStretchRotate` (4 overloads) | |
| 39–40 | +0x9c–0xa0 | Cc.dll | `Fill(CcColorInt, x0, y0, x1, y1, [GT_ALPHA], bool)` | |
| 41 | +0xa4 | plugin `0x10003910` | stub (returns) | |
| 42 | +0xa8 | plugin `0x10003920` | **lock frame buffer** for direct pixel access | `GetPixelFormat( PRIMARYSURFACE )`, `Lock( PRIMARYSURFACE )`, `Lock( WINDOW )` |
| 43 | +0xac | plugin `0x10003be0` | **unlock frame buffer**: copy the system-memory "copy buffer" to the back buffer | `SetSurfaceDesc( COPYBUFFER )`, `Blt( COPYBUFFER -> BACKBUFFER )`, `Lock( BACKSURFACE )` |
| 44–45 | +0xb0–0xb4 | Cc.dll | `SetClipWindow(x0, y0, x1, y1)`, `ResetClipWindow()` | |
| 46 | +0xb8 | plugin `0x10001140` | destructor | |
| 47 | +0xbc | plugin `0x100037f0` | **create texture** from a name/file (char*, char*, bool, bool, …) | |
| 48 | +0xc0 | plugin `0x10003880` | **create texture** of a size/format (`$Internal`) | |

`GtTexture` subclass vtable: slots 0–2 inherited (`GtImage::Save`, `GtTexture::Resize`,
`GtTexture::Scale`); slot 3 `0x10006210` (upload to a D3D texture surface: `CreateSurface
(TEXTURE)`, `CreatePalette`, `GetAttachedSurface` for mip levels, `Lock`), slot 4 destructor.

## Rendering model (what the trace + code agree on)

- **3D:** `Cc.dll` clips/projects polygons and calls `ProcessPoly`; triangles are batched
  into a D3D7 **vertex buffer** between slot 16 (begin: texture + states, lock VB) and
  slot 17 (flush: `DrawPrimitiveVB(TRIANGLELIST)`). Fog and the projection matrix are
  device state (slots 13–15).
- **2D (menus, HUD):** drawn **in software** into a system-memory "copy buffer" via slot 42
  (lock), then slot 43 points a DirectDraw surface at it (`SetSurfaceDesc`) and blits it
  to the back buffer — exactly the per-frame `SetSurfaceDesc` + `Blt` seen in
  [api-trace-menus.md](api-trace-menus.md). The many `Blit*`/`Fill` overloads are
  `Cc.dll` code on top of that.
- **Present:** slot 8, once per frame from `Pickup.exe` (`EndScene` → flip → `BeginScene`).

## What `gtModern.dll` must implement

Slots 2–20, 41–43, 46–48 (+ the `GtTexture` upload/destructor), keeping `Cc.dll`'s
inherited slots. Exact argument lists for each plugin slot still need to be read from
the call sites in `Cc.dll` (next file).

## Open

- Argument lists and exact semantics of slots 2, 5, 9–12, 20, 41.
- Render states / texture-stage states set in slot 16 (blend modes, filtering).
- `gtDirect3D2.dll`, `gtDirect3D8.dll`, `gtSoftware.dll`, `gt3DFX.dll`: same vtable?

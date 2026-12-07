# API trace: a Delivery Express race

Recorded with API Monitor v2 on the XP VM, 2026-11-25, PT-BR install, renderer
"Placa 3D aceleradora". The user drove a short Delivery Express race (~1–2 min)
in **Country** (confirmed by the user; also matches the 622 files loaded from `Towns\Country`).

Same API groups as [api-trace-menus.md](api-trace-menus.md) plus Windows System
Information → Time. 107,205 calls. Raw files (git-ignored): `captures/apimon-race.apmx86`,
`captures/apimon-race.txt`.

## Blind spots of this trace

- **Direct3D 7 calls are not visible.** The renderer obtains Direct3D 7
  (`IDirectDraw7::QueryInterface({f5049e77-4861-11d2-a407-00a0c90629a8} = IID_IDirect3D7)`),
  but API Monitor has no definitions for the D3D7 interfaces (`IDirect3D7`,
  `IDirect3DDevice7`), so no draw calls appear. Also queried on surfaces:
  `{1bab8e96-9cfe-4ce3-bc72-d7e9e99a2175}` (not identified yet).
- **The game's timer calls are not visible.** `Pickup.exe` imports
  `QueryPerformanceCounter`, `QueryPerformanceFrequency`, `GetTickCount` and `Sleep`,
  but no call from the game's modules was captured; only system DLLs' `GetTickCount`
  showed up. `Cc.dll` imports no timer; it has 3 `0F 31` byte pairs (possible `rdtsc`,
  unverified). → To answer in Ghidra.

## What the race adds over the menus

| Area | Calls (pickup.exe unless noted) | Notes |
|---|---|---|
| Frames | 6,548 `Flip`, 5,102 `SetSurfaceDesc`, 5,656 `Blt` (gtDirect3D) | ~24–36 frames/s during the race in the VM *with API Monitor attached* — not a reference frame rate |
| Textures | 629 `CreateSurface`, 884 `Lock` / 872 `Unlock`, 489 `GetAttachedSurface` | texture upload (with mip chains) when the town loads |
| 3D sound | 2,454 `IDirectSound3DBuffer::SetPosition` + `SetVelocity`, 1,334 `Listener::SetOrientation`, 943 `Listener::SetPosition`, 42 `SetMin/MaxDistance`, 17 `DuplicateSoundBuffer` | positional sound per object; Doppler from velocities |
| Engine sound | 2,646 `IDirectSoundBuffer::SetFrequency`, 456 `SetVolume`, 3,220 `GetStatus` | pitch follows the engine (inference) |
| Input | 13,378 `GetDeviceData` | same mouse + keyboard devices as the menus |
| Music | `MCI_STOP` + `MCI_PLAY(MCI_FROM\|MCI_TO)` at 11:09:05, 11:09:55, 11:11:03, 11:11:36; `MCI_STATUS` every frame | a new track per scene (menu, race, …); exact track numbers are in the `.apmx86` |

## Files loaded for the race

From the first town file on (`Towns\Chinatown\Images-bomb\icon256.gti`, the
town-selection images):

| Kind | Count | Notes |
|---|---|---|
| `.gti` | 1,587 ok, 114 not found | town textures |
| `.wav` | 74 | includes `Menu\Select/Enter/Exit/Error.wav` (menu sounds) |
| `.pnt` | 40 | **new format**, not seen on the menus — to identify |
| `.fnt` | 15 | |
| `.ccf` | 12 | |
| `.tcfg` | 11 | |

Files per town folder: Country 622, Chinatown 504, Downtown 49, Docks 29,
UpnDownTown 27 (the small counts are the selection images; Chinatown's 504 may be
a second town or its menu art — to check).

## Next

Use Ghidra on `gtDirect3D.dll` (the D3D7 renderer), `Pickup.exe` (timer, main loop,
cfg) and `Cc.dll`. For runtime D3D7 calls a different tool is needed (e.g. a proxy
`ddraw.dll`, or our own `gt*.dll` plugin logging the `GtDevice` calls — which is
milestone 2 anyway).

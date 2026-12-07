# API trace: launch, menus, exit

Recorded with API Monitor v2 on the XP VM ([vm-ground-truth.md](../dev/vm-ground-truth.md)),
2026-11-25, PT-BR install, renderer "Placa 3D aceleradora".

Session: launch → renderer dialog → main menu → Configurações → Voltar →
Recordes → Campeonato (Iniciante / Intermediário / Profissional) → back →
Finalizar Game → Sim → Sair. No race was started.

Monitored API groups: Direct3D, DirectDraw, DirectX Input, DirectSound, Windows
Multimedia, Local File Systems, Windows Sockets 2. 85,526 calls in total.
Raw files (git-ignored, local only): `captures/apimon-menus.apmx86` (API Monitor),
`captures/apimon-menus.txt` (Summary pane: Select All → Copy → `clipsave`).

## Calls by caller module

| Caller | Calls | What |
|---|---|---|
| `pickup.exe` | 36,013 | DirectInput, DirectSound, MCI, mixer, directory scans |
| `gtDirect3D.dll` | 28,427 | DirectDraw only |
| `msvcrt.dll` | 20,322 | file I/O on behalf of the game (`fopen`/`fread` → `CreateFileA`/`ReadFile`/`SetFilePointer`) |
| `cc.dll` | 0 | none of the monitored APIs directly; its file access goes through `msvcrt` |

**No Direct3D call at all** during the menus and no Winsock call (Multiplayer
wasn't opened).

## Per-frame loop (menus)

8,704 frames between the first and last `Flip` (10:53:09.953 → 10:55:41.765, 151.8 s)
= **57.3 frames/s**, i.e. locked to the display refresh (`Flip(DDFLIP_WAIT)`).
Each frame:

| Call | Caller | Count | Meaning (interpretation) |
|---|---|---|---|
| `IDirectDrawSurface7::SetSurfaceDesc(desc, 0)` | gtDirect3D | 8,704 | points a DirectDraw surface at a system-memory buffer: **the menus are rendered in software** into the engine's own buffer |
| `IDirectDrawSurface::Blt(…, DDBLT_WAIT)` | gtDirect3D | 8,724 | copy that buffer to the back buffer (+ a few clears) |
| `IDirectDrawSurface::Flip(NULL, DDFLIP_WAIT)` | gtDirect3D | 8,704 | present, vsync-locked |
| `mciSendCommandA(1, MCI_STATUS, MCI_STATUS_ITEM, …)` | pickup.exe | ~8,700 | polls the CD-audio device every frame (probably mode/position, to restart or advance the music) |
| `IDirectSound3DListener::CommitDeferredSettings` | pickup.exe | 8,704 | 3D sound update every frame |
| `IDirectInputDevice::GetDeviceData` | pickup.exe | 17,459 | two devices polled per frame (mouse + keyboard) |

No `timeGetTime`/`timeBeginPeriod` calls were seen from the game; its timer is
probably `QueryPerformanceCounter` or `GetTickCount` (kernel32, not monitored). To check.

## Graphics setup (`gtDirect3D.dll`)

| # | Call |
|---|---|
| 13 | `DirectDrawEnumerateExA(…, DDENUM_ATTACHEDSECONDARYDEVICES \| DDENUM_DETACHEDSECONDARYDEVICES \| DDENUM_NONDISPLAYDEVICES)` |
| 14 | `DirectDrawCreateEx(NULL, …, IID_IDirectDraw7)` |
| 19 | `IDirectDraw7::GetDeviceIdentifier(…, DDGDI_GETHOSTIDENTIFIER)` |
| 229–230 | `RestoreDisplayMode()`, `SetCooperativeLevel(hwnd, DDSCL_ALLOWREBOOT \| DDSCL_NORMAL)` |
| 344 | `SetCooperativeLevel(hwnd, DDSCL_ALLOWREBOOT \| DDSCL_EXCLUSIVE \| DDSCL_FULLSCREEN)` |
| 345 | `SetDisplayMode(640, 480, 32, 0, 0)` |

Then 230 `CreateSurface` calls, 3 clippers, flip chain via `GetAttachedSurface`.
The plugin is a DirectX 7 (IDirectDraw7) renderer; Process Monitor showed it also
loads `d3dim700.dll` (Direct3D 7 immediate mode), presumably used once a race starts.

## Input (`pickup.exe`, DirectInput 7)

- `DirectInputCreateA(hInstance, 0x0700, …)` — DirectInput **7**.
- Mouse `{6F1D2B60-…}` (`GUID_SysMouse`): `SetCooperativeLevel(DISCL_EXCLUSIVE | DISCL_FOREGROUND)`,
  `SetProperty(DIPROP_BUFFERSIZE)` — the mouse is captured exclusively, which is why
  VNC clicks do nothing in the menus.
- Keyboard `{6F1D2B61-…}` (`GUID_SysKeyboard`): `DISCL_FOREGROUND | DISCL_NONEXCLUSIVE`, buffered.
- `EnumDevices(DI8DEVCLASS_GAMECTRL, …, DIEDFL_ATTACHEDONLY)` looks for joysticks/wheels;
  none attached (one `CreateDevice` with `IID_NULL` → `DIERR_DEVICENOTREG`).

## Sound (`pickup.exe`)

- `DirectSoundCreate(NULL)`, `SetCooperativeLevel(DSSCL_EXCLUSIVE)`,
  `SetSpeakerConfig(DSSPEAKER_SURROUND)`, primary buffer `SetFormat`.
- 3D listener: rolloff, Doppler and distance factors all 1.0.
- 85 `CreateSoundBuffer` (84 `.wav` files loaded at startup + primary), with
  `SetVolume`/`SetFrequency` per buffer; 23 buffers get a 3D interface
  (`IDirectSound3DBuffer::SetMode`).

## CD music (MCI) and mixer

`mciSendCommandA` sequence (message numbers decoded from `mmsystem.h`):

| # | Device | Message | Flags | Meaning |
|---|---|---|---|---|
| 23011 | 0 | `MCI_OPEN` (0x803) | `MCI_OPEN_TYPE` (0x2000) | open the `cdaudio` device type → device 1 (default = first CD drive) |
| 23023 | 1 | `MCI_SET` (0x80D) | `MCI_SET_TIME_FORMAT` (0x400) | set time format |
| 23027 | 1 | `MCI_STOP` (0x808) | 0 | |
| 23028 | 1 | `MCI_STATUS` (0x814) | `MCI_STATUS_ITEM` (0x100) | |
| 23029 | 1 | `MCI_STATUS` | `MCI_STATUS_ITEM \| MCI_TRACK` (0x110) | per-track status (length/position) |
| 23030 | 1 | `MCI_PLAY` (0x806) | `MCI_FROM \| MCI_TO` (0x0C) | play a track range |
| … | 1 | `MCI_STATUS` / `MCI_STATUS_ITEM` | | once per frame |
| 84790 | 1 | `MCI_STOP` | | on exit |
| 84791 | `MCI_ALL_DEVICE_ID` | `MCI_CLOSE` (0x804) | `MCI_WAIT` | close everything |

Around the MCI open the game calls `mixerGetLineInfoA` / `mixerGetLineControlsA` /
`mixerSetControlDetails`, and later `mixerGetControlDetailsA` (117×): the
"Volume da Música" setting is implemented by changing the **system mixer's CD
Audio volume**, not inside the game. (Inferred here from the call pattern; confirmed in
code and with every call logged: [cd-music.md](../game/cd-music.md).)

The struct contents (track numbers, status item) are not in the text export; the
`.apmx86` file has them (Parameters pane).

## Files

| Kind | Opened | Notes |
|---|---|---|
| `.gti` | 1,129 ok, 161 not found | not-found = search-path probing (see [game-install-and-first-run.md](game-install-and-first-run.md)) |
| `.wav` | 84 | sound effects |
| `.ccf` | 40 | bus + 9 cars + 30 package models (`Packages\<name>\<name>.ccf`) |
| `.fnt` | 20 | 5 fonts at startup; `font150.fnt` is reopened ~15 times while the menus run |
| `.spn` | 12 | sponsors |
| `.tcfg` | 11 | town configs |
| `.vcfg` | 10 | vehicle configs |
| `.avi` | 10 not found | `Vehicles\buss\bus.avi`, `Vehicles\Cars\<car>.avi` — optional per-car preview videos; none exist on the PT-BR disc |
| `.lang` | 1 | `Portuguese.lang` (first file opened, #403) |
| `.txt` | 1 | `Menu\Help.txt` |
| `PickupExpress.cfg` | read at start (#7), **rewritten on exit** | `CREATE_ALWAYS` + one `WriteFile` of 1,984 bytes (#84792). The file was 916 bytes after the first run, so its size varies. |

Load order at startup: `Portuguese.lang` → fonts → `Vehicles\*.*` (bus, then
`Vehicles\Cars\*.vcfg`) → `Sponsors\*.gti` → `Packages\*.*` → `Towns\*.*` →
`Menu\Help.txt` → MCI open.

Directory scans (`FindFirstFileA`): `Vehicles\*.*`, `Vehicles\buss\*.vcfg`,
`Vehicles\Cars\*.vcfg`, `Sponsors\*.gti`, `Packages\*.*`, `Towns\*.*`,
`Towns\<town>\*.tcfg` for **Chinatown, Country, Docks, Downtown, UpnDownTown**.
Content is discovered by scanning folders, not from a fixed list.

Cars found: bus, City, Company, Family, Mini, Pop, Sport, Truck, Utility, Van.

## Menus seen

- **Configurações:** Resolução (shows 640X480 with a preview image), Controles,
  Volume do Som, Volume da Música, Tutorial, Voltar.
- **Recordes:** Campeonato, Delivery Express, Formula Express, Voltar.
  Campeonato shows a table per level (← → switch Iniciante / Intermediário /
  Profissional). Default entries, identical in all three levels:

  | Driver | Car | Points |
  |---|---|---|
  | David | City | 600 |
  | Carina | Utility | 500 |
  | Linus | Truck | 400 |
  | Jenny | Sedan | 300 |
  | Eva | Family | 200 |
  | Lennart | Company | 100 |

  ("Sedan" is not one of the ten `.ccf` car names.)
- Keys: arrows + Enter; **Esc goes back** one level; Up/Down don't wrap.

## Takeaways for the port

- Menus = software rendering + a 2D blit per frame. A port can draw them into a
  texture; no 3D needed for the menu system.
- The engine paces itself on vsync (`Flip` wait) in menus; race timing still unknown.
- Music volume lives in the OS mixer (CD line); the port needs its own music volume.
- Content is enumerated from folders, so mods (extra cars/packages) work by
  dropping files in — worth keeping.
- `PickupExpress.cfg` is rewritten in full on exit and probably holds settings
  **and** records.

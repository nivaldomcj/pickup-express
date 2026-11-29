# Recording and replaying sessions (`pxrec`)

Milestone 3's regression harness: record a session of the **original** game, replay it
exactly, and later replay it in our engine and compare. Decision of 2026-11-29
([stack-research.md](stack-research.md#decisions-for-milestone-3-2026-11-29)).

## How it works

`src/pxrec/` builds a `DINPUT.dll` proxy (`src/pxrec/build.sh` → `build-pxrec/DINPUT.dll`;
no CRT, no Windows SDK, like gtModern). Placed beside `Pickup.exe`, it loads before the
system's `dinput.dll` (DirectInput is not a KnownDLL on XP) and forwards
`DirectInputCreateA`, the only DirectInput export the game imports, to the real one.
With `PXREC` set it then patches, in memory only:

| What | How | Why |
|---|---|---|
| `QueryPerformanceCounter`, `QueryPerformanceFrequency`, `GetTickCount` | `Pickup.exe`'s import table | the game clock: the number of 100 Hz physics steps per frame depends on it ([engine-timing.md](engine-timing.md)) |
| msvcrt `time`, `srand` | import table | the random seed (`rand` itself is deterministic) |
| `IDirectInputDevice::GetDeviceData` and `GetDeviceState` | the device vtable, after `CreateDevice` | input: the mouse (device 0) and the keyboard (device 1), both buffered |
| `CcODE::EulerODE` (`Cc.dll`) | import table | after each step, the body's state array (13 floats for a `CcRigidBody`: position, quaternion, momentum, angular momentum), plus `dt` |

Only calls from the game's main thread are recorded or replayed; other threads get the
real values, so a sound thread reading the clock cannot shift the order. A recording is
`PXR1` and then records `{type u8, device u8, payload size u16, value u32, payload}`
in call order. In replay mode each kind of call takes the next record of its kind;
`EulerODE` compares the state it computed with the recorded one and logs the first
differences in `pxrec.log`. When a kind runs out, the game goes on live.

`PXSCRIPT=<file>` (record mode) also injects scripted keyboard input: lines
`<frame> down|up|tap <DIK code in hex>`, where a frame is one keyboard `GetDeviceData`
call (the game polls once per frame). The injected events are recorded like real ones,
so a replay does not need the script. For races without a person at the VM, since VNC
can only tap keys.

## On the XP VM

`C:\PickupRec` is a fresh copy of the installed game (original `cc.dll`, untouched)
plus `DINPUT.dll`. `c:\tools\pxrec.bat` (`tools/xp/pxrec.bat`):

```bat
c:\tools\pxrec.bat record C:\PickupRec\<name>.pxr [script|-] [driver]
c:\tools\pxrec.bat replay C:\PickupRec\<name>.pxr
```

The driver defaults to gtDirect3D, the reference precision (24-bit). Recordings are
derived from the game: copy them to `captures/pxrec/` (git-ignored), never into the repo.

`tools/pxr.py summary|keys|bodies|diff` reads recordings (standard library only).

## First result (2026-11-29)

`menu1.pxr`: menus → Um Jogador → Delivery Express → Corrida Express (Country, 3 min,
2 CPU opponents) → a race of about 20 s with the player's car standing → pause →
abort → back through the menus → Finalizar → Sair. 945 KB: 10,691 clock reads, 21,471
`GetDeviceData` results, 9,390 body steps (three cars × 3,130), one `time` and one
`srand`.

**The replay reproduced the whole session by itself**: it walked the same menus, ran
the race, and quit; **all 9,390 physics steps were bit-identical** to the recording
("replay: 9390 steps compared, 0 differ"). Once its input, clock and seed are fixed,
the original game is deterministic, physics included.

Notes from the session:

- Menu keys: arrows (`DIK_UP` 0xc8, `DIK_DOWN` 0xd0, `DIK_LEFT` 0xcb), Enter (0x1c), Esc
  (0x01). "Voltar" asks for confirmation (Sim / Não); the main menu does not wrap.
- The pause menu (Esc) has **Controles: "Mouse / Teclado"**, the control scheme. Three
  taps of Up through VNC did not visibly move the car, so how the car is driven
  (keys and/or mouse) is still to be read from the code before a scripted race.

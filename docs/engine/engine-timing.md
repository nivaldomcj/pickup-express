# Main loop and timing (`Pickup.exe`)

Static analysis with REA + Ghidra 12.2 of the PT-BR `Pickup.exe`
(sha256 `d62ca4f0…ae6ae61`). Function names are Ghidra's defaults (`FUN_<address>`);
field names are ours. Decompiler output lives in `analysis/pickup-exe/` (git-ignored,
derived from the game — never commit). Everything here is static reading of code,
not observed execution, unless stated.

## Timer imports

`Pickup.exe` imports `QueryPerformanceCounter` (38 call sites), `QueryPerformanceFrequency`,
`GetTickCount` (7 sites, one function at ~`0x410eff`) and `Sleep` (2 sites).
`Cc.dll` imports no timer function. Most QPC sites come in pairs in `0x401165`–`0x40513e`
(looks like section profiling; not analysed yet). The game clock uses the QPC calls in
`0x41cdd0` and `0x41ceb0`.

API Monitor did not capture these calls ([api-trace-race.md](../original/api-trace-race.md)).

## Per-frame tick — `FUN_00419980` (method of the main game object)

```
if (!game->active)            // +0x25, window active
    Sleep(50); return;        // background: idle at ~20 Hz, no simulation
input_update(+0x10b8, +0x10bc, +0x10b0, +0x10b4)   // FUN_0041e030 ×4
scheduler(game, game->paused)                      // FUN_0041ceb0, paused = +0x161c
update(+0x6c), update(+0x68), update(+0x70)        // FUN_0041e680 ×3
if paused: return
state machine (below)
```

**State machine.** `+0x294` = current state (1, 2, 3), `+0x284` = requested state
(applied next frame), `+0x298` / `+0x29c` sub-states, `+0x2a0` = game mode (1–4).

| State | Enter | Per frame | Meaning (inference) |
|---|---|---|---|
| 1 | `FUN_00419c30` | `FUN_0041adc0` | |
| 2 | `FUN_00419f80` | `FUN_0041bc10` | menus? |
| 3 | `FUN_0041aa20` | per mode (below) | in game |

Game mode `+0x2a0` in state 3 (leave / per frame; *corrected 2026-11-29 from the port of
`0x419980`: the first function runs when a state change is requested during state 3,
then `0x4088a0` on `+0x12f0` for any mode; entering state 3 is `0x41aa20`*), mapped through the town
filter in `FUN_00419f80` (mode N requires the town's `.tcfg` flag N, see
[formats/tcfg.md](../formats/tcfg.md)) and the language file's string IDs:

| Mode | Leave / per frame | Town variant | Name (PT-BR) | String ID / internal name |
|---|---|---|---|---|
| 1 | `FUN_00405ac0` / `FUN_00405bd0` | `-express` | Delivery Express | `STRING_EXPRESS_CONTEST` |
| 2 | `FUN_00407550` / `FUN_00407610` | `-stunt` | Formula Express | `STRING_STUNT_RACE`, lock `Gamemode: Stuntrace` |
| 3 | `FUN_00406910` / `FUN_00406960` | `-bomb` | Thunder Race | `STRING_HOT_GOODS`, lock `Gamemode: Hotgoods` |
| 4 | `FUN_004052f0` / `FUN_00405370` | — | unknown | set from state 1 (`FUN_0041adc0`) before switching to state 2; perhaps the menu/attract scene — to confirm |

Campeonato (`STRING_CHAMPIONSHIP`) and Corrida Express (`STRING_SINGLE_RACE`) are
menu entries; how they map onto modes 1–3 is not traced yet. The language file's
first key is `STRING_MOTOR_MANIA` (= "PickUp Express"), apparently the working title.

## Game clock and scheduler — `FUN_0041cdd0` (reset), `FUN_0041ceb0` (tick)

Fields on the game object:

| Offset | Meaning |
|---|---|
| `+0x10c0` (i64) | QPC frequency |
| `+0x10c8` (i64) | QPC value at game-time zero (shifted while paused) |
| `+0x10d0` (i64) | QPC at the last tick |
| `+0x10d8` (i64) | last frame delta, in QPC counts |
| `+0x10e0` (i64) | **game time in ticks of 10 µs** (= counts × 100000 / frequency) |
| `+0x10e8` (i64) | last frame delta in 10 µs ticks |
| `+0x10f0` (f32) | game time in seconds |
| `+0x10f4` (f32) | frame delta in seconds |
| `+0x122c` | head of the task list (next = task `+0x14`, prev = `+0x18`) |

Tick behaviour:

- **Paused:** the start counter is moved forward by the elapsed time, so game time stops.
- **Overrun clamp:** a frame longer than 1 s (> 100,000 ticks) adds only the previous
  frame's length to game time; debug message `"More then 1 second overrun…"`. A zero delta logs `"DeltaTime == 0…"`.
- A value at `+0x78` decays by `5·dt` per frame (unknown purpose; passed to
  `FUN_00433c40` for the first 5 s of the game clock).
- **Fixed-step tasks** (type 1): among the tasks due (game time − last run ≥ period),
  pick the one **least** overdue (on a tie the first in the list, i.e. the most recently
  added), then run it (vtable slot 2, `dt = period`, last run advanced by one period
  first) **until it has caught up**, before choosing the next; repeat until none is due.
  (Read from the tick's code, 2026-11-29; ported in `src/engine/scheduler.cpp`.) If a task is more than
  500,000 ticks (5 s) behind, it jumps forward by whole periods without running.
- **Variable tasks** (type 0): then run once with the real elapsed time.
- Each task receives floats: time since its start, game time, and its delta, all in
  seconds (ticks × 1e-5). A task with its "remove" byte (`+0x20`) set is destroyed
  after its update (vtable slot 0).

### Task object (base constructor `FUN_0042cd90`, vtable `0x43db30`)

| Offset | Field | Default |
|---|---|---|
| `+0x10` | owner (game object) | |
| `+0x14` / `+0x18` | next / prev in the task list | inserted at the head |
| `+0x1c` | type: 0 = variable step, 1 = fixed step | 0 |
| `+0x20` (u8) | remove after update | 0 |
| `+0x28` (i64) | period in 10 µs ticks | 100000 (1 s) |
| `+0x30` (i64) | start time | game time at creation |
| `+0x38` (i64) | next/last run time | game time at creation |
| `+0x40` (i64) | last delta | |
| `+0x48` / `+0x4c` / `+0x50` (f32) | time since start / game time / delta, seconds | |

### Known tasks

| Constructor | vtable | Type | Period | What |
|---|---|---|---|---|
| `FUN_004111c0` | `0x43d830` | **fixed** | **1000 ticks = 10 ms (100 Hz)** | **physics body**: contains a `PhOBB` (Cc.dll oriented bounding box) at `+0x68` and a `CcMatrixRot` at `+0x88`; registered in a body list at `world+0x188`; its last-run time (`+0x38`, not the start `+0x30`) aligned down to a 10 ms boundary. |

Physics-body subclasses (all fixed 100 Hz through the base):

| Constructor | vtable | What | Evidence |
|---|---|---|---|
| `FUN_00432d10` | `0x43dbb0` | **vehicle** | named nodes `wheel0`–`wheel3`, `frontcam`, `backcam`; `CcProjector` shadow; `CcBlueprint::MakeInstance` |
| `FUN_0042b970` | `0x43dac8` | **animated scene prop** | created by `FUN_00430980` for objects tagged `ANIMSF`, called from the town scene loader `FUN_0042d500` |
| `FUN_0042ae40` | `0x43da68` | unknown blueprint-instance body | no direct callers (created through a virtual call) |
| (`FUN_00424aa0`) | — | not a body: the **town list loader** ("Added Town %s %s", scans `Towns\*` and `.tcfg`), refers to the body code | |

Town scene loader `FUN_0042d500`: loads `Towns\<t>\<t>-<variant>.ccf`, `Towns\<t>\Backdrop.ccf`,
`General\Arrow.ccf`, `General\direction.ccf`, `General\pyramid.ccf` and the BSP tree
(`Bsp tree`, `room %s` debug strings).
| `FUN_0042ceb0` | `0x43db3c` | variable | — | **town** (loads textures, `CcWorld`); town IDs: Country 1, Downtown 2, Chinatown 3, Docks 4, … |

## Implications for the port

- **Physics is deterministic at 100 Hz**, independent of the frame rate. The port can
  reproduce it exactly with the same scheduler: earliest-deadline fixed-step tasks,
  10 µs integer clock, 1 s overrun clamp, 5 s catch-up skip.
- Rendering and variable tasks run once per frame with the real delta.
- When the window is inactive, the original idles with `Sleep(50)` and does not simulate.
- Bit-exactness also depends on x87 float behaviour (see `re-feasibility.md`); the
  scheduling itself is integer-exact.

## Other timer uses

- **QPC in `0x401000`–`0x405200`:** small UI/animation classes (e.g. `FUN_004010f0`) kept in
  two lists at `+0x94` / `+0x98` of their owner; each reads QPC/QPF itself for its own
  animation clock. Not profiling, not the game clock.
- **`GetTickCount`** (`0x410eff`…`0x411068`, inside a function Ghidra did not fully
  recover — a jump table): an **input-event generator**. It compares old and new device
  state (32 buttons at `+0x60` vs `+0x80`) and emits events stamped with
  `GetTickCount()` (event types 0xc, 0xe, …); axis values are rescaled with
  `(x − 5000) · 255 / 5000` (DirectInput 0–10000 joystick range). Timestamps only.

## Open

- Game mode 4; how Campeonato / Corrida Express map onto modes 1–3.
- `FUN_0042ae40` body type.

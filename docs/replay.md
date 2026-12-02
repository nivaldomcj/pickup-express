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
| `CcRigidBody::ApplyForce`, `ApplyImpulse`, `StaticCollision` (`Cc.dll`) | import table | every force with its arguments: a replay finds the first force that differs, before it reaches a state |
| msvcrt `rand` | import table | the values (recorded, compared, and fed back) |
| the vehicle update (vftable `0x43dbb0` slot 2, `0x435250`) | vftable | each car's control block `+0x104..+0x133` (throttle, brake, steering…) before its update; **written back in a replay** (below) |
| the AI think methods (vftables `0x43d650`, `0x43d6cc`, `0x43d6f8`, `0x43d76c`, slot 4) | vftable, naked thunks | the caller's stack dword the method reads by mistake (below); written back in a replay |

The vftable addresses are those of the PT-BR `Pickup.exe` (sha256 `d62ca4f0…`).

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

`PXSNAP=<n>` (record mode) snapshots the first n vehicle updates, for the offline
verification of the vehicle port ([vehicle.md](vehicle.md)): around each update the car
(record 14 `VEHPRE`, 15 `VEHPOST`: the whole 0x1250-byte object, value = its address)
and, as 16 `MEM` records (value = the address, device = what it is, `| 0x80` after the
update), its wheel nodes (1), every other collidable object of the level's list (2: 0x1250
bytes for a car, 0x100 for an animated prop, 0x120 for the third body class), the driver
(3, 0x90 bytes), game +0x2a0 / +0x12b0 / +0x12e0 (4), level +0x140 (5), the vehicle record
the first time it is seen (6, 0xe8 bytes), the fuel pumps (8: node; 7: its `CcSrtNode`).
Once: 17 `ROOMS` (each `CcRoom*` of the world, the world first, with its file reference)
and the gear table (9, `0x443a20`, 16 bytes). Set it like `PXZERO`:
`cmd /c set PXSNAP=6000&& c:\tools\pxrec.bat record …`. About 30-40 KB per update with
three cars.
`PXSNAP=events:<n>` keeps only the updates with an event (the car touched an object,
refuelled, or jumped: a restart's teleport), staging each update's records until it is
known; for long runs such as `tools/xp/scripts/idle1.txt` (the player waits at the start
while the AI cars drive).
`PXRESTART=<n>` (record mode) sets the n-th vehicle update's no-contact timer (+0x124) to
499,500, just under its limit, so that update restarts its car on the game's own path.

## On the XP VM

`C:\PickupRec` is a fresh copy of the installed game (original `cc.dll`, untouched)
plus `DINPUT.dll`. `c:\tools\pxrec.bat` (`tools/xp/pxrec.bat`):

```bat
c:\tools\pxrec.bat record C:\PickupRec\<name>.pxr [script|-] [driver|-] [folder|-] [option]
c:\tools\pxrec.bat replay C:\PickupRec\<name>.pxr
```

For a batch of references, `c:\tools\refrec.bat <name>...` (`tools/xp/refrec.bat`)
records each `C:\PickupRec\<name>.txt` into `<name>.pxr` with the original, one after the
other, and `c:\tools\refrep.bat <name>...` (`tools/xp/refrep.bat`) replays each with the
original and then with our `Pickup.exe` (`C:\PickupStandalone`), keeping the logs as
`<name>-rec.log`, `<name>-orig.log` and `<name>-ours.log`. Both copy
`C:\PickupRec\ref.cfg` (a copy of the settings with everything unlocked) over the
settings file before each run: the game rewrites its settings on exit, reversing its
lists ([pickupexpress-cfg.md](formats/pickupexpress-cfg.md)), so each run must start from
the same file. The replays set `PXDBG=1` and `PUX_LOG=1`, which puts our exe's game log
(the town's rooms, `PathFinder: m_nPositions`) in its log; the original's log does not
reach `pxrec` (it has no `OutputDebugStringA`). Restore the real settings file afterwards.

`[folder]` (default `C:\PickupRec`) runs another copy: `C:\PickupStandalone` or
`C:\PickupAll` hold our own `Pickup.exe` ([pickup-standalone.md](pickup-standalone.md#the-whole-path-on-windows-xp-2026-12-01)),
with which pxrec works too (it finds our exe's car vtable through the exported `pux_pxrec`);
`[option]` goes to the game (`-windowed`). Scripts may also have `<frame> win` (record
mode, a test aid as pux-game's: the race in progress won, Delivery or Formula Express).
Since 2026-12-02 a win is recorded as record 18 `WIN` (value: the count of main-thread
vehicle updates at which it was applied), and a replay applies it at the same update;
before, a replay of a recording with wins diverged at the first one.
`PXDBG=1` copies the exe's `OutputDebugStringA` lines into `pxrec.log` and, every 500th
vehicle update, the car's scoring fields, the game's package limits and the town's bodies
(position, carrier, package type): for setting two runs side by side
(`c:\tools\dbgrep.bat <recording> <folder>`). A recording replays only with its renderer (the
x87 precision control differs between gtDirect3D, gtModern and gtSoftware).

**Start it from the desktop session** (Win+R, the Run box, over VNC), **not over SSH**:
Bitvise SSH Server puts an SSH command's child processes in a job and terminates the job
when the command returns, so a game started through SSH dies within seconds with no
window and no error (the Application event log then shows Bitvise's
`W_CHILD_PROCESS_MANAGER_PROCESS_TIMED_OUT`). Copying files and reading logs over SSH is
fine. (Learnt the hard way on 2026-11-29: it looked like a broken VM and cost a reboot.)

The driver defaults to gtDirect3D, the reference precision (24-bit). Recordings are
derived from the game: copy them to `captures/pxrec/` (git-ignored), never into the repo.

`tools/pxr.py summary|keys|bodies|diff` reads recordings (standard library only).

**The end of a replay** (2026-12-01): when the recording's input runs out, the replay ends:
`pxrec` sends `WM_CLOSE` to the game's windows (the game quits as when closed, 0x42c8f0)
and writes the summary. Before, it went on with live input, and a replay whose race went
another way (the AI's decisions are not replayed exactly) never ended: the recording's
way-out keys arrive at other screens. `PXLIVE=1` keeps going on live. Checked with
`formula1.pxr` cut at physics step 4,000 (a record boundary): the replay ended by itself
in about 50 s, mid-race.

## What replays and what does not (2026-11-29)

| Recording | What | Replay |
|---|---|---|
| `menu1.pxr` | menus, a 20 s race standing still, exit (VNC) | **identical**: 9,390 of 9,390 steps |
| `race1`…`race5` | scripted race (`tools/xp/scripts/race1.txt`, `race2.txt`: menus, about 22 s of throttle with a left and a right turn, brake, and the way out) | diverged after 1,770–3,600 steps per car, always in an **AI car**, never the player's |
| `race6.pxr` | the same script, with the AI's controls written back | **identical**: 19,032 of 19,032 steps and 235,811 of 235,811 forces; 1,503 of 19,032 AI control blocks differed and were written back |
| `race6.pxr` in **our engine** (2026-11-29) | the player's car replayed through the vehicle port with the recorded controls (`pux-vehicle-replay-check`) | **identical** for 2,773 updates (27.7 s): every force and state; then float-against-x87 drift ([vehicle.md](vehicle.md)) |
| `thunder1.pxr`, `formula1.pxr` (2026-11-29/30) | references for the other two modes (`tools/xp/scripts/thunder1.txt`, `formula1.txt`; the modes unlocked with `tools/pucfg.py --unlock` on a copy of the settings, the original restored afterwards): about 45 s of hard driving each; three bodies, 9,796 / 12,549 steps | references for porting the modes (step 8) |
| `thunder1.pxr` replayed by the original code alone (2026-12-01) | the baseline for the substituted replays | 26,090 steps, 6,596 differ; 321,672 forces, 79,919 differ; 2,958 of 26,090 control blocks differ (the first at step 2,614); `rand` 0 of 5,310 |
| `thunder1.pxr` with all 442 of our functions substituted (2026-12-01) | the port inside the original | the **same** step and force counts as the original alone (26,090 / 6,596; 321,672 / 79,919), `rand` 0 of 5,310; 2,989 control blocks differ, the first at step 10,629: the port's physics and calls match, only the AI's decisions vary, as they do for the original |
| `formula1.pxr` cut at step 4,000, all substituted (2026-12-01) | the end-of-input check | 3,999 steps, 49,586 forces, 4,000 control blocks, 558 `rand`: **none differ** |

**The physics is deterministic given the controls**: once the cars' control blocks are
the recorded ones, every force and every step repeats bit for bit. **The AI's decisions
do not repeat** from the recorded input, clock and seed. How that was narrowed down, one
cause at a time (each experiment a new recording and its replay):

1. *Heap layout.* The bodies' heap addresses differ between recording and replay (the
   replay buffer, 11-13 MB, was first allocated where the heap would grow; now top-down),
   and between runs by tens of bytes to 64 KB (other threads' allocations: DirectSound,
   Direct3D, CD audio). With `PXZERO=1` (every `operator new`/`malloc` zeroed, in both
   modes) the addresses came out identical in one pair of runs and the AI still diverged:
   not the cause.
2. *Stack leftovers of the proxy.* Every hook clears 24 KB of stack below itself in both
   modes (`scrub`): the AI still diverged.
3. *`rand`.* Recorded and compared: 5,376-5,889 values, none differ (and now fed back).
4. *The AI's stray stack read* (below): constant, 4, in every call: not the cause.
5. *Padding.* The first control block of a Thunder Race differs at +0x130 (+0x131..+0x133:
   ours `faddf800`, recorded `fffffe00`/`ffffff00`): the vehicle constructor (0x432d10)
   writes only the byte +0x130 (`mov byte ptr [esi+0x130], bl`), so the three bytes
   after it are the heap's leftovers. The original code alone shows it too (2026-12-01):
   not the cause, and not a port difference.
6. What is left (not found yet; milestone 4, AI): the first differing values are AI
   outputs (throttle against brake, a steering of 0.8 against 1.0) after identical
   physics. Two replays of one recording diverge at the same step with the same values,
   so it is systematic between recording and replay, as if the AI read something that
   the proxy's recording itself changes (timing, or memory it does not cover).
7. *Packages* (2026-12-02, a lead). A championship recorded by our own `Pickup.exe` and
   replayed by the original (`PXDBG=1` samples every 500 vehicle updates): the physics and
   all 21,479 `rand` values match, but from about update 2,500 the town's packages do not:
   the original creates one where ours created two, at other pickup points, and two
   replays of the same recording by the original differ from each other there as well.
   The AI drives to packages, so a package choice that does not replay would also explain
   its decisions. Not found yet: what the package choice (0x405bd0 → 0x406600, its free
   pickup and drop points 0x42aa20..0x42ad30) reads that the recording does not cover.
   A candidate from the port (2026-12-02, not tested yet): the car's per-frame pass,
   slot 4 `0x435ee0`, calls `rand()` once per frame whenever the car's crash sound is not
   playing (`src/game/vehicle.h`, step 6), and whether a DirectSound buffer is still
   playing depends on real audio time, not on anything recorded. Since the replay feeds
   back the recorded `rand` values in order, a different number of these calls would hand
   the package and AI code other values while the `rand` comparison still finds no
   difference. Every random choice of a package (its type from the bag, `rand() % count`
   for the points, the next timer) would then shift. Supporting it (2026-12-02): the
   original, replaying its own recordings of the other towns, used up to 24 fewer `rand`
   values than it had recording them, while our silent exe used exactly the recorded
   number ([below](#reference-recordings-of-the-other-towns-2026-12-02)).

### The AI's stray stack read (corrected 2026-11-30: there is none)

An earlier reading said the AI think methods (`0x40ae60`, `0x40bf40`, `0x40cc80`,
`0x40d660`) add `[esp+0x18c]`, the dword above their only argument, to their timers. That
missed a `push ebp` at `0x40afe1`: at `0x40b003` the stack holds the locals (`0x178`),
three saved registers and EBP, so `[esp+0x18c]` is the frame-time argument itself. The
same holds in the other three think methods (checked when the AI was ported, step 7 of
[pickup-exe.md](pickup-exe.md)). **The AI reads only its argument.** What `pxrec` records
as the "AI stack value" (`AIEXTRA`) is the caller's saved EDI, a word the AI never reads:
it was the constant 4 because the main loop's EDI is. It stays in the replay comparison
as a harmless measurement; the substitution build still passes the main loop's EDI to
the mode frame functions, which keeps that measurement at 0 differences.

The AI's nondeterminism therefore comes from outside the AI code: the port of the AI
(`src/game/ai.h`) found no uninitialised read in DeliveryAI, the kind race6 uses. Its
inputs are the physics state, the race time left (`game+0x1110`, counted down by the
frame ticks in `0x405bd0`), vehicle-type constants, line checks against static geometry
and `rand`. (DemoAI and ThunderRaceAI do read a few fields before writing them:
`+0xac..+0xb4` at `0x40c088`, `+0xb8` at `0x40b0c6`.)

## Reference recordings of the other towns (2026-12-02)

Delivery Express and Thunder Race in the four towns besides Country (race6 and
thunder1 are Country; Formula Express has only Downtown's stunt track, which formula1
covers). Scripts: `tools/xp/scripts/express-<town>.txt` and `thunder-<town>.txt`, recorded
with `refrec.bat`, replayed with `refrep.bat`, all with gtDirect3D from `ref.cfg`. The
setup's Cenário list starts at Country; Right gives Downtown, Chinatown, Docks, Up'n
DownTown, in both modes. The race time is set to 10:00 (Right ×3 on "Duração do Game" or
"Tempo"; in Thunder Race each bomb then lasts 3 minutes): in a race the keyboard polls,
which are the script's frames, run at about 11 a second on the VM against 36 in the menus,
and a first attempt at 3:00 nearly timed out before its way out. The drive (about 1,300
polls): reverse with the wheel turned (one spawn point faced a wall), throttle with turns,
reverse again, throttle with turns; then race2's way out. Each replay's town was checked
in our exe's log: rooms `Downtown`, `check1`..`check4`; `China`, `1_Torg`; `dock`,
`tunnel`; `a`..`dd` for Up'n DownTown (Country has `Suburb`).

| Recording | Steps | Forces | `rand` in the recording | Original: `rand` used, AI control blocks written back | Our exe: `rand` used, AI control blocks written back |
|---|---|---|---|---|---|
| `express-downtown` | 25,452 | 307,275 | 7,003 | 7,003; 2,520 | 7,003; 2,559 |
| `express-chinatown` | 32,289 | 391,645 | 7,107 | 7,083; 3,021 | 7,107; 3,012 |
| `express-docks` | 25,110 | 304,533 | 7,200 | 7,182; 1,822 | 7,200; 1,905 |
| `express-upndown` | 19,650 | 228,304 | 7,061 | 7,043; 1,232 | 7,061; 2,184 |
| `thunder-downtown` | 25,416 | 307,449 | 6,387 | 6,387; 0 | 6,387; 2 |
| `thunder-chinatown` | 27,516 | 328,792 | 6,195 | 6,195; 255 | 6,195; 1,812 |
| `thunder-docks` | 26,943 | 318,405 | 6,417 | 6,416; 0 | 6,417; 1,684 |
| `thunder-upndown` | 24,057 | 268,591 | 6,338 | 6,337; 116 | 6,338; 1,784 |

**In all sixteen replays no step and no force differs**, and every `rand` value compared
matches (the comparison cannot see a value going to another consumer: item 7 above). The
AI's controls are written back, as for race6 (none needed in two of the original's Thunder
Race replays). Two things to note:

- **The original uses fewer `rand` values replaying its own recording than it did while
  recording** in five of the eight (24, 18, 18, 1 and 1 fewer), each replay ending at
  the same step. Our exe uses exactly the recorded number in all eight. So the original's
  number of `rand` calls for the same input varies between runs, which is what item 7's
  candidate predicts (a call that depends on whether a sound is playing); our exe is
  silent, so it cannot vary that way. A lead for 4.12, not a proof.
- The AI's path differs between the modes: `PathFinder: m_nPositions` is 115 in Thunder
  Race against 198 in Delivery Express for Downtown, 99/193 for Chinatown, 243/308 for
  Docks, 132/280 for Up'n DownTown (Country: 194 in Delivery Express). Each mode loads its
  own files of the town (`Towns/<town>/<town>-bomb.*` and `-express.*` on the disc);
  which of them holds the path was not checked.

**The championship** (`champ2.pxr`, `tools/xp/scripts/champ2.txt`: Delivery Express,
Campeonato, Novo, Iniciante, with `win` in each race), recorded with the original. Its two
races (Country with one opponent, Downtown with two) were won: Bonus Nivald 300,
Resultados Nivald 300 / Sarah 150, Novo recorde, then the questions that follow a won
championship (the trophy screen itself went by between screenshots). The original ran ahead of the script's timing on
our exe, so the last Enters answered "Quer registrar seus pontos?" Sim, which opened
`www.gugugames.com` in Internet Explorer (the VM has no internet: "cannot display the
webpage"), and "Seguir para o próximo nível?" Continuar; Intermediário's loading screen
was closed by hand (Alt+F4). Both replays (each also opening IE; the game was clicked back
to the front, as while recording) apply the two recorded wins and match the recording
completely: 5,322 steps, 66,494 forces, 5,322 control blocks, 989 `rand` values, **none
differ, in the original and in our exe**, and both pass the same screens. The first
recording of this script on the original, before wins were recorded
(`champ2-nowin.pxr`, kept on the VM only), applied three wins, ended with Resultados
Johnny 300, Nivald 150, Penny 100 and "Tentar novamente?", and its replays (original
and ours alike) diverged from step 4,174 on, presumably at the first win, which replays did
not apply then (not checked); why that run lost was not looked into.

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
- The pause menu (Esc) has **Controles: "Mouse / Teclado"**, the control scheme.
- Driving keys (the input handler `0x41fa70`, DirectInput codes): Up or A throttle, Down
  or Z brake, Left / Right steer, Space horn, Shift rear-view mirror, C camera, P pause;
  mouse buttons throttle / brake and the mouse's x axis steering. VNC taps are too short
  to drive; the scripts hold the keys.

# The vehicle (`Pickup.exe`)

The car's 100 Hz update and what it touches, as needed to port it and to verify the port
offline (decision of 2026-11-29: [stack-research.md](../project/stack-research.md#decisions-for-milestone-3-2026-11-29)).
PT-BR `Pickup.exe` (sha256 `d62ca4f0…`). **Static reading** of the disassembly (rizin) and
Ghidra 12.2, 2026-11-29; nothing here is observed in the running game yet unless stated.
Ghidra's pseudocode is wrong in several places (noted below); the assembly is the
authority. Disassembly and pseudocode: `analysis/pickup-exe/vehicle/` (git-ignored, derived
from the game).

## Call path

The vehicle is a physics-body task (vftable `0x43dbb0`, constructor `0x432d10`; fixed
step, 100 Hz: [engine-timing.md](../engine/engine-timing.md)). Its update, slot 2:

| Function | Size | Does |
|---|---:|---|
| `0x435250` | 3.2 KB | the update: gearbox, fuel, engine force, steering, `EulerODE` → `CalcAuxiliary` → `ResetForceAndTorque`, the room trace, gravity, the rest snap, the restart timers, wheel visuals, camera (player only) |
| `0x438480` | 1.2 KB | collision: against the other dynamic objects (sphere, then OBB), then the world (`PhSphere::GetBspCollision`) |
| `0x438940` | | vftable slot `+0x40`, the world contact response: constraint planes, `StaticCollision`, then the wheels |
| `0x4390f0` | 4.5 KB | wheel forces: suspension ray per wheel, grip, drive, steering, skid marks |

Forces applied after `ResetForceAndTorque` (gravity, collisions, wheels) are integrated in
the **next** step's `EulerODE`.

## The vehicle object (about 0x1250 bytes)

W = written by the update's path.

| Offset | Type | Meaning |
|---|---|---|
| +0x10 | ptr | the game object |
| +0x40 | i32 | ticks per step (1000; task base) |
| +0x4c | f32 | timer (camera only) |
| +0x50 | f32 | dt in seconds (task base) |
| +0x60 | ptr | the level (race) |
| +0x64 | u8 | collidable (read on the *other* objects) |
| +0xe0 | f32 | mass |
| +0xf0 | ptr | vehicle record (from the `.vcfg`, 0xe8 bytes, constant) |
| +0xf4 | ptr | the driver (the game's player list at game `+0x1230`) |
| +0x100 | ptr | wheel list (4 nodes, below) |
| +0x104 / +0x108 | f32 | throttle / brake |
| +0x10c / +0x110 | f32 | digital steering left / right (inferred) |
| +0x114 | f32 | analog steering (overrides the digital pair) |
| +0x118 | f32 | signed throttle/brake axis (not steering, as first thought) |
| +0x11c / +0x120 | f32 | camera zoom in / out |
| +0x124 | i32 W | no-contact timer (the wheels reset it; over 500,000 ticks: restart) |
| +0x128 | i32 W | upside-down timer (`R[4] < 0.1`; over 300,000 ticks: restart) |
| +0x12c / +0x130 | i32 / u8 W | boost timer / boost start (momentum × 1.1 once) |
| +0x134 / +0x138 / +0x13c / +0x140 | W | gear index / ratio / previous ratio / shift timer (40,000 ticks) |
| +0x144 | f32 W | engine force |
| +0x148 | f32 W | forward speed: `v.x·R[6] + v.z·R[8]` |
| +0x14c | f32 W | skid intensity sum |
| +0x150 / +0x154 | f32 W | steering target / smoothed angle (clamped to ±0.5) |
| +0x158 | u8 W | coasting (no throttle, brake or steering) |
| +0x159 | u8 W | throttle against the direction of travel (braking) |
| +0x15a | u8 | engine disabled (set elsewhere) |
| +0x15c | u8 W | touched an object (cleared, then set by `0x438e10`) |
| +0x15d | u8 W | touched the world |
| +0x15e | u8 W | refuelling |
| +0x164..+0x1100 | f32[1000] W | consumption history, shifted each step; the newest at +0x1100 (a display value) |
| +0x1128 | f32 W | fuel, 0..100 (the engine needs > 0) |
| +0x112c / +0x1130 | f32 W | fuel used / odometer |
| +0x1134 / +0x1138 | f32 W | peak wall-impact speed / peak impulse |
| +0x113c | f32 W | decays by `dt·10` (set elsewhere) |
| +0x1150 | `CcRigidBody` | mass (f64) +0x1160, position +0x1190, quaternion (w first) +0x119c, momentum +0x11ac, angular momentum +0x11b8, R +0x11c4, v +0x120c, ω +0x1218, force +0x1224, torque +0x1230 |
| +0x123c | `CcRoom*` W | current room (the room trace and the contact moves write it) |
| +0x1240 / +0x1244 / +0x1248 | ptr | front camera / back camera / root model node |

**Wheel node** (0x4c bytes, constructor `0x43b110`; a doubly linked list from +0x100,
next at +0, previous at +4):

| Offset | Content |
|---|---|
| +0x08 | the car |
| +0x0c | the wheel's `CcSrtNode` (visual: suspension y +0x98, spin angle +0xd0, steering +0xd4) |
| +0x10 | type: wheel0/1 = 0 (steered), wheel2/3 = 1 (driven), 2 = both, 3 = slide only |
| +0x14 | u8 ground contact |
| +0x18 / +0x1c | spin / slip peak |
| +0x20..+0x28 | the node's rest translation (+0x24: rest y) |
| +0x2c..+0x34 | attach point |
| +0x38 | radius |
| +0x3c..+0x44 | suspension vector |
| +0x48 | skid-mark object (0x54 bytes; visual) |

## Outside the object

| Through | Offsets | Use |
|---|---|---|
| game (+0x10) | +0x2a0 i32 R | fuel burns only in game mode 1 |
| | **+0x12b0 f32 RW** | camera zoom: `+= (in+0x11c − in+0x120)·dt·10`, clamped to 5..75, written by *every* car |
| | +0x12e0 ptr R | the player's car (runs the camera) |
| level (+0x60) | +0x188 | head of the dynamic-object list (next at object +0x58) |
| | +0x1c4 | head of the fuel-pump list (next at node +8; inferred from the refuel logic) |
| | +0x140 f32 R | fuel price per unit |
| vehicle record (+0xf0) | f32 R: +0x60 gravity, +0x68 fuel rate, +0x6c gear-shift speed, +0x70/+0x74 steering speed thresholds, +0x78..+0x80 box half-extents (sphere radius = their length), +0x84..+0x8c box centre, +0x9c..+0xa4 centre-of-mass offset, +0xa8..+0xb0 where gravity is applied, +0xb4..+0xc8 and +0xd8 wheel coefficients, +0xdc/+0xe0 engine force forward/reverse, +0xe4 steering rate | the car's constants |
| driver (+0xf4) | +0x2c u8 R (restart pending: no engine force), +0x4c f32 RW (money, spent on fuel), +0x34 id | |
| `.data` | 0x443a20 f32[] gear ratios {0.5, 1.0}; 0x443a28 i32 gear count 2 | initialised data, not seen written |

The `.rdata` constants (all f32 unless marked):

| Address | Value | Address | Value | Address | Value |
|---|---|---|---|---|---|
| 0x43d520 | 0.0 | 0x43d640 | 0.3 | 0x43d9c0 | 2000.0 |
| 0x43d52c | 0.5 | 0x43d678 | −2.0 | 0x43dabc | 0.001 |
| 0x43d550 | 1.0 | 0x43d6c4 | −0.5 | 0x43dc10 | 1.1 |
| 0x43d564 | 10.0 | 0x43d714 | 100.0 | 0x43dc18 | f64 0.0 |
| 0x43d578 | 25.0 | 0x43d788 | 1.2 | 0x43dc20 | −0.1 |
| 0x43d57c | 3.0 | 0x43d924 | 0.2 | 0x43dc28 | f64 10.0 |
| 0x43d588 | 5.0 | 0x43d934 | 0.04 | 0x43dc30 | 75.0 |
| 0x43d5d0 | 0.1 | 0x43d968 | 8.0 | 0x43dc38 | f64 1.1 |
| 0x43dc80 | 0.99 | 0x43d530 | f64 100000.0 | | |

## Calls

| Call | Purpose | Affects the physics |
|---|---|---|
| `EulerODE(+0x1150, dt +0x50)`, `CalcAuxiliary`, `ResetForceAndTorque` | the step | yes |
| `PhLine` from the position at entry to the new one, room +0x123c, portals followed, no dynamic BSPs; `GetPortalBspCollision` | the room trace: writes +0x123c | yes |
| `ApplyForce((0, rec+0x60 · mass, 0), Rᵀ·rec+0xa8, world)` | gravity, at a body point (Ghidra misplaces the arguments) | yes |
| collision `0x438480` | for each object of the level's list but this car with byte +0x64 set, through *its* vftable (+0x34/+0x38/+0x3c type tests, +0x28 sphere, +0x24 OBB, +0x2c velocity, +0x30 mass): `PhSphere::GetCollision`, then `PhOBB::GetCollisionAndFree`; move apart (own slot +0x48); if approaching, impulses `j = −2·rel / (1/m₁ + 1/m₂)` on **both** (slot +0x4c), the other's on-collide handler (slot +0x44). Then `PhSphere::GetBspCollision`: on a hit +0x15d = 1 and slot +0x40 with the poly list, else +0x128 = 0 | yes, **on the other car too** |
| `0x438940` (slot +0x40) | `PhCollidedPolyList::GetCollision(OBB, 1)`, constraint loop (`GetCollisionAndBestFree`, `AttemptMove`, `AddPlane`); the hit polygon's material (+0x5c restitution, default 0.9; +0x54 type); `StaticCollision`; a final move; then the wheels | yes |
| wheels `0x4390f0` | per wheel a ray from `R·(attach − CoM) + pos` along the suspension vector (`GetCollision`, normal and t), `GetPointVel`, the polygon's material (+0x58 grip, +0x54 = 0x0f kill surface), `RotateByVector(−steer)`, five `ApplyForce`s at the relative contact point | yes |
| `0x42c470(driver, 0.0)` | restart (no contact for 5 s, upside down for 3 s): handled **synchronously** by the game (`0x41d470`): a spawn point (the farthest from the others, else `rand()`), and the car's slot +0x14 (`0x4343c0`) teleports the body in the middle of the update | yes |
| `0x42c470(driver, 1.0)` | arms the restart countdown (kill surface): driver +0x2c = 1, +0x30 = 100,000 | yes, from the next step |
| `0x431570(pump, &pos)` | a fuel pump's position (refuel within 5 m) | input |
| `0x42c570(driver)` | money message (0x1c) | no |
| `0x43a2b0(this, 0)` | camera, player car only | no |
| `0x431db0`, `0x4322a0` | skid marks (`CcProjector`, heap) | no |
| own slots | +0x20 rotation, +0x18 `CcPosition`, +0x24 OBB, +0x28 sphere, +0x2c velocity (+0x120c), +0x30 mass, +0x48 move by a vector (`SetPosAndTracePortals`, writes +0x1190.., +0x123c), +0x4c `ApplyImpulse` keeping the peak in +0x1138, +0x44 on collide (`0x438e10`: +0x15c = 1, packages, boost +0x12c = 500,000 / +0x130 = 1, messages, sounds) | yes |

Ghidra corrections found on the way: the `unaff_EBP` near the end of the update is the
fuel term stored at `0x4354b9` (`[esp+0xc]`); the rest snap restores the position,
quaternion and matrix saved at entry and zeroes v, with conditions on the values before
the step (`|(v.x, 5·v.y, v.z)| < 0.5` and `|(P.x, 5·P.y, P.z)| < 2000`); the collision's
`unaff_EBX`, `unaff_EBP` and `pfVar16` are the separation direction's x, y, z.

## From the port of the update (2026-11-29)

Translating `0x435250` operation by operation (`src/vehicle/update.h`) refined the reading
above:

- The upside-down timer +0x128 is not the update's: `0x438940` writes it (and `0x438480`,
  `0x432d10`, `0x4343c0` zero it). Only +0x124 (no contact) belongs to the update.
- **Rest snap** (restores position, quaternion and R saved at entry, zeroes v; momentum
  and room untouched): needs +0x15c == 0 and every wheel's contact byte +0x14 set (AND
  of the list), and runs when coasting or when the engine is disabled (+0x15a), with the
  velocity / momentum tests on the values before the step.
- **Engine force** `(max(axis, 0) + throttle)·rec+0xdc − (brake − min(axis, 0))·rec+0xe0`,
  applied only with fuel > 0, no shift lock, and `−0.5·limit < speed < limit` (limit =
  rec+0x6c, ×1.2 while boosting), or else when `|speed| < 10`. rec+0x6c is both the
  shift threshold and that limit.
- **Steering:** above speed rec+0x70 the rate is scaled by
  `max(0.3, 1 − (speed − r70)/(r74 − r70))`; the rate rec+0xe4 is not multiplied by dt
  and is ×5 when returning to centre (|target| < |angle|).
- **Gravity** is `rec+0x60 ×` the car's f32 +0xe0 (not the body's f64 mass), at
  `Mᵀ·rec+0xa8` with M orthonormalised (`CcMatrixRot::operator=`).
- **Fuel:** consumption term `F(F(|speed|·dt)·rec+0x68·load·1.1)` (1.1 an f64; load =
  max(throttle, brake) + |axis| clamped to 0..1); +0x1100 = term / distance / rec+0x68.
  Refuel within 5 m of a pump, measured from the centre of mass
  (`pos + Mᵀ·(−rec+0x9c)`): `dt·10` per step, capped by money / price and by 100 − fuel;
  money −= price·amount; +0x15e set while below 100.
- The wheels' +0x18 / +0x1c decay by `(1 − dt)` and `(1 − 5·dt)` only when the model node
  (+0x1248) and the wheel's node exist: game state, not only a visual.
- The driver's +0x2c is read twice (fuel, engine force); +0x4c (money) is read and written.

## From the port of the wheels (2026-11-29)

`src/vehicle/wheels.h` (`0x4390f0`):

- **Record coefficients** (all × the car's mass where they are forces): +0xb4 slide
  friction (wheel type 3), +0xb8 lateral grip, +0xbc braking (+0x159), +0xc0 rolling
  resistance (coasting, +0x158), +0xc4 lateral factor of the steered wheels, +0xc8 drive
  damping, +0xd8 spring preload.
- Per wheel: a ray from `M·(attach − CoM) + pos` along the suspension vector (M = R
  orthonormalised, slot +0x20 `0x433690`); on a hit the spring
  `sqrt(t)·(V·U)·mass·8 + (1 − t)·rec+0xd8·mass` (0 when negative), the grip
  `G = min(Fn / (mass·3), 1)` times the grip (+0x58) of **every** polygon the contact
  list holds (a type 0x0f material sets the kill flag), then the forces in this order:
  spring, lateral, rolling or braking, drive damping (driven wheels with engine force),
  engine (`+0x144·mass·G` along the forward axis, rotated by −steer: twice for type 2,
  once for the driven rear wheels too). Type 3 applies only the spring and the slide.
- Wheel +0x18 is a **spin speed** `(V·forward) / radius`, +0x1c the peak `|Δspin|`
  (never reset here). Car +0x14c is zeroed on entry, then accumulates the skid
  intensities (which can be negative in the slip branch).
- The no-contact path leaves +0x124 alone; a hit sets +0x14 = 1 and +0x124 = 0. A kill
  surface ends with `0x42c470(driver, 1.0)` and skips the later wheels' spring forces.

## From the port of the collision code (2026-11-29)

`src/vehicle/collide.h`, `slots.h` (`0x438480`, `0x438940`, `0x438e10`, the car's slots):

- `0x438940` runs the **wheels first** (after the upside-down timer), then the box
  contact: it owns +0x128 (`R[4] < 0.1` adds the tick count; over 300,000 it restarts) and
  zeroes +0x124.
- Box contact: a `CcConstraint` loop over `PhCollidedPolyList::GetCollision(obb, 1)`; the
  hit polygon's material +0x5c reaches `StaticCollision` as `(1 − value) / count` (0.9
  without a material; 0.99 or more skips the call); a 0x0f material sets the kill flag.
  The peak of `v·dir` goes to +0x1134 at the end.
- Car–car: sphere test, box test, the AI hook, a second box test; the cars move apart by
  `D·penetration` and, if approaching (`rel = F(v₁·D) − F(v₂·D) < 0`), get
  `±D·F(rel·−2 / (1/m₂ + 1/m₁))` as impulses at their centres. Masses are the cars'
  f32 +0xe0. Then each car's on-collide (`0x438e10`) runs on the other.
- The car's own sphere and box are built with dynamic BSPs off.
- AI hooks: the driver's vftable +4 returns an object whose +0x18 (car hit) or +0x14
  (wall hit) is called.
- More fields: car +0xf8 (i32) packages carried, record +0x48 (i32) capacity, car +0x160
  (u8) a special package taken once; the driver's +0x48, +0x58 and +0x84 (the driver block
  is at least 0x88 bytes).
- Car vftable: +0x34 = `0x40a680` (returns this), +0x38 / +0x3c = `0x42bee0` (return 0),
  +0x1c = `0x42ba40`.

## Construction (`0x432d10`; port: `src/vehicle/build.h`, 2026-11-29)

- The physics-body base (`0x4111c0`) holds a `PhOBB` at +0x68..+0xd3 (the "CcMatrixRot at
  +0x88" of engine-timing.md is its rows; +0xb4..+0xbc its extents, +0xc0..+0xcc its centre
  and room), +0x64 = 1 (collidable), and the spawn velocity at +0xd4..+0xdc.
- Car fields: +0xe0 = the record's mass (+0x5c); gear +0x134 = 1 with ratio +0x138 and
  +0x13c = 1.0; **+0x159 = 1**, **+0x160 = 1**; **fuel +0x1128 = record +0x64 (100.0)**, a
  value only the record's constructor sets (not in the `.vcfg`); +0x1104 the shadow
  projector, +0x1108 the engine sound (both visual / sound).
- The rigid body's mass is **twice** the record's: the constructor stores it, then
  `AddMassiveBlock(record+0x90, mass)` adds it again (4000 for a 2000 kg car); the inertia
  is the box's at the record's mass, inverted in place. Angular damping +0x118c = 5.0.
  The car's own f32 +0xe0 (2000) is what the forces use.
- Position: `M·(record+0x9c) + spawn position` (record+0x9c is the centre-of-mass offset),
  quaternion from M, room from the spawn point.
- Wheels (`0x43b110`), from the model's nodes wheel0..wheel3: attach point = the node's
  position relative to the model root + (0, record+0xcc, 0); suspension (0, record+0xd0,
  0); radius record+0xd4; type 0 for wheel0/1 (steered), 1 for wheel2/3 (driven). Each is
  inserted at the head of the list, so the list runs **wheel3, wheel2, wheel1, wheel0**.
- Spawn (slot +0x14, `0x4343c0`): zeroes P and L, places the body as above (with its own
  sum order), sets room and quaternion, `ResetForceAndTorque`, an `ApplyImpulse` that is
  zero in practice, clears +0x124, +0x128 and the wheels' contact bytes, and driver +0x2d.

A first native run (`pux-vehicle-drive-check`, Country, the Corolla at `start0_1`): the
car settles on its four wheels, reaches 21 m/s in second gear, stops against a wall and
reverses under the brake. That checks the integration, not the faithfulness (the
snapshots will).

## Checked against the original: `race6` replayed in our engine (2026-11-29)

`pux-vehicle-replay-check <disc> Towns/Country/country-express.ccf Cars/Family
captures/pxrec/race6.pxr` replays the player's car of a recorded race (the scripted
Delivery Express race of [replay.md](../dev/replay.md)) through the port, natively on the Mac:

- The player's car is the one whose controls are all 0 or 1. Its model is identified by
  the gravity force's point (`Mᵀ·record+0xa8`, length 0.104: the Avensis, `Cars/Family`;
  the other cars' are 0.03 long). It is built (`build.h`) at the spawn point that puts it
  where the recording starts (`glasso8_1`, 0.00 m away).
- Before each of its updates the recorded controls (`VEHIN`, +0x104..+0x123 only) are
  written into it; the ported `vehicle_update` runs; `src/cc`'s physics observer
  (native builds only) reports its Euler steps and force calls, compared with the
  recording's `ODE` and `FORCE` records.

Result: **every force and every state is bit-identical to the original's for the first
2,773 updates (27.7 s)**, through the whole scripted drive (throttle, left and right
turns, braking), in the native float build against the x87 original. The first difference
is one or two float ulps in the momentum (P.z 1745.98657 against 1745.98669, L.y) at a
step whose forces are still identical: the integrator's float arithmetic against the
x87's, the divergence measured in step 3.1 and accepted with decision B
([cc-replacement.md](../port/cc-replacement.md)). It grows as a race does: over 1 cm from 28.3 s,
over 1 m from 50 s. The other cars are not simulated in this check (none touched the
player's car before the difference). AI cars, car–car collisions, restarts and refuelling
are left for the snapshots.

## Checked against the original: snapshots (2026-11-29)

`snap1.pxr`: the scripted race of `race2.txt` recorded with `PXSNAP=6000` (all three
cars, about 2,000 updates each, 192 MB). `pux-vehicle-snapshot-check <disc>
Towns/Country/country-express.ccf captures/pxrec/snap1.pxr` rebuilds each car from its
bytes before the update and runs the port, the other cars being real cars, then compares
everything the update writes (the car, its wheels, the other cars, the driver, the zoom):

| | Updates |
|---|---:|
| compared (AI cars included) | 6,000 |
| **bit for bit** | **5,790** |
| momentum / angular momentum (+0x11ac..+0x11c0) in the last bits | up to 43 per field: the integrator's float against the x87 (decision B) |
| +0x1100 (the consumption display value, a division) | 101 |
| +0xf8, +0xfc, +0x15c, +0x160 (packages) | 2: the harness does not model the package objects |

Largest relative difference 0.000244. What the race exercised: world contact (5,981
updates), two package pickups; **no** car–car contact, refuelling, boost or restart (a
short scripted race). The first run also found the fourth 64-bit bug: the physics
collision pools (`ph.cpp`: polygons, polygon lists, rooms) had 32-bit slot sizes for
classes with a vtable, so neighbours overwrote each other's vtable pointer.

**Events** (`events2.pxr`: `PXSNAP=events:3000` on `idle1.txt`, the player waiting at the
start for about 150 s while the AI cars drive; 685 updates with an event):

| Event | Updates | Bit for bit | Differences |
|---|---:|---:|---|
| car–car contact (both cars compared: impulses, moves) | 9 | 8 | one update: the horn flag +0x15b, which the AI's reaction to the hit sets (the AI hook; milestone 4) |
| refuelling (fuel, money, +0x15e) | 42 | **42** | none |
| contact with the third body class (0x120-byte objects: packages, boosts) | 634 | 0 | the gameplay flags (+0x15c, packages carried +0xf8 / +0xfc, +0x160): the harness does not model those objects; physics within two ulps |

`chaos1.pxr` (`tools/xp/scripts/chaos1.txt`: the player drives hard, full throttle with
alternating turns, for about 150 s) adds 12 car–car contacts: 10 bit for bit, 2 differing
only in the AI's horn flag.

No restart happened on its own in these recordings, so one was forced: `restart1.pxr`
(`race2.txt` with `PXSNAP=events:3000` and `PXRESTART=1500`: the 1,500th vehicle update starts
with its no-contact timer at 499,500, just under the limit) makes the original restart that
car on its own path (`0x42c470`, the game's spawn choice `0x41d470`, the car's spawn slot
`0x4343c0`, in the middle of the update). The check replays it the same way (the spawn point
the original chose, the ported `car_spawn`): **the restart update is bit for bit identical**
(the car, its wheels, the other cars, the driver).

## What offline verification has to capture

From the list above:

- the whole car object and its four wheel nodes, before and after each update;
- since one car's update writes into another (impulses, the on-collide handler), **every**
  dynamic object at each update's entry and exit, not only the car updated;
- the driver's +0x2c, +0x2d, +0x30, +0x4c; game +0x2a0 and +0x12b0; level +0x140; the
  fuel pumps' positions; the gear table;
- the world: the rooms and BSPs (the town loaded natively by `src/cc`) and a map from the
  game's `CcRoom*` to file references;
- a restart in the middle of an update (teleport, `rand()`): rare in a short race; such an
  update is flagged and compared on its own.

No clock is read by this code: its timers use +0x40 and +0x50, which the scheduler writes.

# The vehicle (`Pickup.exe`)

The car's 100 Hz update and what it touches, as needed to port it and to verify the port
offline (decision of 2026-11-29: [stack-research.md](stack-research.md#decisions-for-milestone-3-2026-11-29)).
PT-BR `Pickup.exe` (sha256 `d62ca4f0…`). **Static reading** of the disassembly (rizin) and
Ghidra 12.2, 2026-11-29; nothing here is observed in the running game yet unless stated.
Ghidra's pseudocode is wrong in several places (noted below); the assembly is the
authority. Disassembly and pseudocode: `analysis/pickup-exe/vehicle/` (git-ignored, derived
from the game).

## Call path

The vehicle is a physics-body task (vftable `0x43dbb0`, constructor `0x432d10`; fixed
step, 100 Hz: [engine-timing.md](engine-timing.md)). Its update, slot 2:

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

# `.vcfg` vehicle configs (`PEV7`)

`Vehicles\<folder>\<name>.vcfg`, one per vehicle, always **193 bytes**. Tool:
`tools/vcfg.py dump|table|diff`.

## How the game loads vehicles

- `FUN_00424c70` lists `Vehicles\*` folders and, in each, `*.vcfg`; every file becomes a
  vehicle record of 0xE8 bytes (constructor `FUN_00432660`, args: folder, file stem)
  and is loaded through its vtable slot 1 (`0x432930`) ("Added Vehicle: %s %s
  [Loaded]").
- The loader (`0x432930`) reads `Vehicles\%s\%s.vcfg` field by field with `fread`
  (layout below), then loads, by name: textures `Vehicles\%s\%s` (picture) and
  `%s-logo`, `General\Shadow` and `General\Blink16`; the engine sound `%s.wav`; checks
  for `%s.avi` (record `+0x12` = video exists); and the model `Vehicles\%s\%s.ccf` with
  `LoadScene` flags `0x2000` (blueprints only), texture path `Vehicles\%s\Textures`.
- The vehicle body (`FUN_00432d10`, a 100 Hz physics body,
  [../engine-timing.md](../engine/engine-timing.md)) reads the record through its pointer at
  `body+0xf0`, instances the model's blueprint and finds the nodes `frontcam`,
  `backcam`, `wheel0`…`wheel3` ([ccf.md](ccf.md)).

## Layout

All little-endian, **no padding** (the fields after the 1-byte flag are unaligned).
"→" = offset in the vehicle record. Names are ours; *inferred* means from use or from
the values, not from a name in the binary.

| File offset | Type | → | Name | Evidence / meaning |
|---|---|---|---|---|
| 0x00 | char[4] | | magic `PEV7` | compared as `'PEV7'` |
| 0x04 | char[32] | `+0x1c` (strdup) | model name | "Yaris", "Corolla", "Landcruiser", "Buss"… (PT-BR keeps the Toyota names) |
| 0x24 | u8 | `+0x11` | `flag_11` | 1 only on the bus; vehicles with it set are skipped in a Delivery-mode check (`FUN_00405e10`) — not a player car *(inferred)* |
| 0x25 | f32×3 | `+0x78` | `vec_78` | e.g. (0.75, 0.5, 1.6) — not traced |
| 0x31 | f32×3 | `+0x84` | `vec_84` | e.g. (0, 0.1, 0) — not traced |
| 0x3d | f32×3 | `+0x90` | inertia box | `CcRigidBody::AddMassiveBlock(box, mass)` |
| 0x49 | f32×3 | `+0x9c` | centre-of-mass offset | added (rotated) to the spawn position; the wheels' rays and the refuel distance start from it ([../vehicle.md](../game/vehicle.md)) |
| 0x55 | f32×3 | `+0xa8` | `vec_a8` | e.g. (0, 0, 0.03) — not traced |
| 0x61 | f32 | `+0x5c` | **mass** | rigid-body mass (2000; Celica 1500; bus 5000) |
| 0x65 | f32 | `+0x60` | `f_60` | e.g. −45 |
| 0x69 | f32 | `+0xdc` | `f_dc` | |
| 0x6d | f32 | `+0xe0` | `f_e0` | |
| 0x71 | f32 | `+0xe4` | `f_e4` | |
| 0x75 | f32 | `+0x70` | `f_70` | |
| 0x79 | f32 | `+0x74` | `f_74` | |
| 0x7d | f32 | `+0xb4` | `k_b4` | wheel force coefficient × mass (`FUN_004390f0`) |
| 0x81 | f32 | `+0xb8` | `k_b8` | wheel force coefficient × mass |
| 0x85 | f32 | `+0xbc` | `k_bc` | wheel force × mass when body `+0x159` is set (brake? *inferred*) |
| 0x89 | f32 | `+0xc0` | `k_c0` | wheel force × mass when body `+0x158` is set (handbrake? *inferred*) |
| 0x8d | f32 | `+0xc4` | `k_c4` | used in a steering rotation |
| 0x91 | f32 | `+0xc8` | `k_c8` | |
| 0x95 | f32 | `+0xcc` | wheel attach dy | wheel attachment = wheel node position + (0, dy, 0) |
| 0x99 | f32 | `+0xd0` | wheel vector y | wheel vector (0, y, 0), e.g. −0.4 (suspension travel? *inferred*) |
| 0x9d | f32 | `+0xd4` | wheel parameter | e.g. 0.5 (wheel radius? *inferred*) |
| 0xa1 | f32 | `+0xd8` | `k_d8` | spring-like term: (1 − x) · k · mass (80; Celica 100; bus 150) |
| 0xa5 | u32 | `+0x48` | **package capacity** | Delivery Express picks up only while carried < this (Celica 1, Yaris 2, Avensis/Hilux/bus 3) |
| 0xa9 | u32 | `+0x4c` | rating: speed | selection screen, `STRING_CARSPEED` "Velocidade" |
| 0xad | u32 | `+0x50` | rating: acceleration | `STRING_CARACCELERATION` "Aceleração" |
| 0xb1 | u32 | `+0x54` | rating: grip | `STRING_CARGRIP` "Dirigibilidade" |
| 0xb5 | u32 | `+0x58` | rating: fuel consumption | `STRING_CARCONSUMATION` "Consumo Combustível" (Prius/Yaris 0, Land Cruiser 5) |
| 0xb9 | f32 | `+0x68` | fuel consumption rate *(inferred)* | 0.02 / 0.03 / 0.04 / 0.05, follows the consumption rating |
| 0xbd | f32 | `+0x6c` | `f_6c` | 23–31 for cars, 100 for the bus |

The ratings (0–5) and the capacity are drawn by the vehicle-selection screen
(`FUN_004289c0`; capacity as one icon per package, `STRING_CARPACKAGES` "Mercadorias").
Assigning the four ratings in this order follows the label order and the values
(the Celica is 5/5/5, the Prius consumes 0); the drawing code was not fully followed.

## The vehicles on the discs

| Model (PT-BR file) | Mass | Capacity | Speed | Accel. | Grip | Consumption |
|---|---|---|---|---|---|---|
| Yaris (`Mini`) | 2000 | 2 | 2 | 3 | 2 | 0 |
| Yaris Verso (`Pop`) | 2000 | 3 | 2 | 3 | 1 | 0 |
| Prius (`Company`) | 2000 | 2 | 1 | 1 | 3 | 0 |
| Corolla (`City`) | 2000 | 2 | 3 | 3 | 2 | 1 |
| Avensis (`Family`) | 2000 | 3 | 4 | 4 | 2 | 1 |
| Celica (`Sport`) | 1500 | 1 | 5 | 5 | 5 | 1 |
| Hiace (`Van`) | 2000 | 3 | 2 | 1 | 3 | 3 |
| Hilux (`Truck`) | 2000 | 3 | 1 | 1 | 3 | 3 |
| Land Cruiser (`Utility`) | 2000 | 3 | 3 | 3 | 3 | 5 |
| Bus (`buss`/`bus`) | 5000 | 3 | 0 | 0 | 5 | 5 |
| Camry (PUE1 only) | 5000 | 2 | 4 | 4 | 2 | 2 |

**Every PT-BR `.vcfg` is byte-identical to the PUE2 file of the same model** (and
PUE1's Yaris is identical too): the PT-BR release renamed the files only, the
handling is unchanged. The PUE2 Corolla mod (`Corolla 2002`, `Old Corolla`) ships the
same values as the stock Corolla.

## Open (milestone 3, physics)

The untraced vectors and coefficients (`vec_78`, `vec_84`, `vec_a8`, `f_60`, `f_dc`…`f_74`,
`k_*`, `f_6c`) belong to the vehicle simulation: the wheel/suspension model in
`FUN_004390f0` and the vehicle update; they get names when that code is read.

The record also holds values no `.vcfg` sets: the constructor (`0x432660`) puts the full
tank, 100.0, at `+0x64`, which the car copies into its fuel (`+0x1128`). The coefficients
`+0xb4`..`+0xd8` are named in [../vehicle.md](../game/vehicle.md) (from the wheels' port).

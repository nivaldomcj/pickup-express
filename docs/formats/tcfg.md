# `.tcfg` — town variant config

One file per town variant: `Towns\<Town>\<town>-<variant>.tcfg`, variant `express`,
`bomb` or `stunt`. Read by the town constructor `FUN_0042ceb0` in `Pickup.exe`
(PT-BR). 102 bytes, little-endian, no padding.

| Offset | Type | Field (town object) | Meaning |
|---|---|---|---|
| 0 | char[4] | | magic `PET0` |
| 4 | u8 | `+0x145` | allowed in game mode 1 (Delivery Express) |
| 5 | u8 | `+0x146` | allowed in game mode 2 (Formula Express, internal "Stunt race") |
| 6 | u8 | `+0x147` | allowed in game mode 3 (Thunder Race, internal "Hot goods") |
| 7 | f32 ×2 | `+0x12c` | unknown (0.26–0.37) |
| 15 | f32 ×2 | `+0x124` | unknown (e.g. 172, 89 — a 2D position?) |
| 23 | i32 | `+0x134` | **CD-audio track played in this town** |
| 27 | u8 ×3 | `+0x138..0x13a` | unknown flags |
| 30 | f32 | `+0x13c` | 150.0 in every file |
| 34 | f32 | `+0x140` | 2.0 in every file |
| 38 | char[64] | `+0x158` | credits string |

## Values on the PT-BR disc

| File | Modes (1,2,3) | Track | `+0x12c` | `+0x124` | Credits |
|---|---|---|---|---|---|
| `Chinatown/chinatown-express` | 1,0,0 | 5 | 0.3676, 0.3676 | 35, 55 | Created by Björn |
| `Chinatown/chinatown-bomb` | 0,0,1 | 7 | 0.3676, 0.3676 | 35, 55 | Created by Björn |
| `Country/country-express` | 1,0,0 | 3 | 0.3317, 0.3412 | 172, 89 | Created by Tomas & Timo |
| `Country/country-bomb` | 0,0,1 | 7 | 0.3317, 0.3412 | 172, 89 | Created by Tomas & Timo |
| `Docks/docks-express` | 1,0,0 | 6 | 0.2650, 0.2650 | 78, 50 | Created by Tomas |
| `Docks/docks-bomb` | 0,0,1 | 7 | 0.2650, 0.2650 | 78, 50 | Created by Tomas |
| `Downtown/downtown-express` | 1,0,0 | 4 | 0.2738, 0.2655 | 82, 109 | Created by Tomas & Timo |
| `Downtown/downtown-bomb` | 0,0,1 | 7 | 0.2718, 0.2718 | 30, 91 | Created by Tomas & Timo |
| `Downtown/downtown-stunt` | 0,1,0 | 7 | 0.2718, 0.2718 | 142, 109 | Timo |
| `UpnDownTown/UpnDownTown-express` | 1,0,0 | 4 | 0.2682, 0.2699 | 80, 24 | Created by Timo |
| `UpnDownTown/UpnDownTown-bomb` | 0,0,1 | 7 | 0.2682, 0.2699 | 80, 24 | Created by Timo |

So Formula Express exists only in Downtown, and every Thunder Race town plays
track 7. The credits name the level designers (Björn, Tomas, Timo — cf. Timo
Pihlajamäki, an artist on the game).

Town IDs assigned in the constructor by name: Country 1, Downtown 2, Chinatown 3,
Docks 4, UpnDown 5 (the last by `_stricmp` order; confirm).

## Tracks on the EN/SV disc (PUE2, 10.5.7)

The same layout. The Delivery Express towns play tracks 3 (`Suburb/suburb-express`), 4
(`Downtown/downtown-express`, `UpnDown/UpnDown-express`), 5 (`Chinatown`) and 6 (`Docks`);
every `-bomb` file and `Downtown/downtown-stunt` ask for track 7, which PUE2's disc does not
have (its audio tracks are 2-6). Read with a few lines of Python over the 11 files (track at
offset 23, the mode flags at 4..6).

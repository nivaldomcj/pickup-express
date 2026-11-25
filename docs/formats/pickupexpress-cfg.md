# `PickupExpress.cfg` (settings, records, locked content)

PT-BR `Pickup.exe`. Path: `%USERPROFILE%\Local Settings\Application Data\PickupExpress.cfg`
(XP; resolved through `shfolder.dll`). Read at startup, rewritten in full on exit
(see [api-trace-menus.md](../api-trace-menus.md)). Decoder/encoder: `tools/pucfg.py`.

Code: object constructor `FUN_0040e5b0` (0x44 bytes), load `FUN_0040e710`, save
`FUN_0040eae0`, add-locked-item `FUN_0040f3d0`, created from `FUN_00412490`
(game init). Verified against a real file from the XP VM (1,984 bytes).

## Encoding

The file is a sequence of blocks; **each block** is XORed with a rolling key:

```
key  = file_size & 0xFF          // the whole file's size
left = block_size
for each byte b in the block:
    b ^= key
    left -= 1
    key = (key + left) & 0xFF
```

The same routine encodes and decodes. Block sizes: header 0x94, records tables
356 each, locked items 64 each, in that order. The loader rejects files shorter
than 0x94 bytes or without the `PCF3` magic.

## Header (0x94 bytes)

| Offset | Type | Meaning | Example |
|---|---|---|---|
| 0x00 | char[4] | magic `PCF3` (checked as big-endian 0x50434633) | |
| 0x04 | char[16] | player name (typed in game) | `Nivald` |
| 0x14 | char[16] | character | `Spike` |
| 0x24 | char[16] | car | `Family` |
| 0x34 | char[16] | unknown (`None` — controller? last town?) | `None` |
| 0x44 | u8 | unknown flag | |
| 0x45 | char[…] | second player name (multiplayer?) | `Player` |
| 0x58 | i32 | unknown | |
| 0x5c | char[16] | second player character | `Spike` |
| 0x6c | char[16] | second player car | `Pop` |
| 0x7c | i32 | number of records tables | 3 |
| 0x80 | i32 | number of locked items | 12 |
| 0x84 | i32 | unknown | 1 |
| 0x88 | f32 | volume (sound or music) | 1.0 |
| 0x8c | f32 | volume (sound or music) | 1.0 |

Bytes not listed are often **uninitialized memory** (stack/heap pointers such as
`…7c90…`, `…de0d…`) written as-is, so two files with the same content can differ.
File size = 0x94 + 356 × tables + 64 × locked.

## Records table (356 bytes each)

`char[16]` level name (`Easy`, `Medium`, `Hard`) + 4 bytes, then 6 entries of 56 bytes:

| Offset | Type | Meaning |
|---|---|---|
| 0 | char[16] | driver name |
| 16 | char[16] | portrait character |
| 32 | char[16] | car |
| 48 | i32 | points |
| 52 | i32 | probably a time in 10 µs ticks (defaults 36,000,000 … = 360 s, +20 s per row) — to confirm |

Defaults (same in all three levels; shown in game as Iniciante / Intermediário / Profissional):

| Driver | Character | Car | Points | field 52 |
|---|---|---|---|---|
| David | Benny | City | 600 | 36,000,000 |
| Carina | Diana | Utility | 500 | 38,000,000 |
| Linus | Johnny | Truck | 400 | 40,000,000 |
| Jenny | Sarah | Sedan | 300 | … |
| Eva | Penny | Family | 200 | … |
| Lennart | Spike | Company | 100 | … |

A fresh file (first run, 916 bytes) has **0 tables**: the defaults are generated
in code and only saved later.

## Locked items (64 bytes each, `char[64]`)

When no valid file exists, the game creates the list below. Each string is
content that is still **locked**; the secret passwords ([cheats.md](../cheats.md))
match them one to one, so unlocking presumably removes the string (to verify):

| Locked item | Unlocked by |
|---|---|
| `Town: Chinatown-express`, `Town: Chinatown-bomb` | CINEMA |
| `Town: Docks-express`, `Town: Docks-bomb` | GAIVOTA |
| `Town: UpnDownTown-express`, `Town: UpnDownTown-bomb` | INTERNET |
| `Championship: Medium`, `Championship: Hard` | COPA |
| `Gamemode: Stuntrace`, `Gamemode: Hotgoods` | GUGUGAMES (Thunder Race / Formula Express — internal names, mapping to confirm) |
| `Vehicle: Sport` | FUTEBOL |
| `Vehicle: Utility` | VIAGEM |

(`-express` / `-bomb` are the two variants of each town, matching the
`downtown-express.ccf` / `downtown-bomb.ccf` naming on the disc.)

## Also in the init code

- Default renderer plugin name: `gtSoftware` (overridden by the launcher choice),
  opened with `GtOpenDevice("<name>" + suffix, hwnd)`; then the display is set to
  640×480 (`FUN_0041beb0(this, 0x280, 0x1e0)`).

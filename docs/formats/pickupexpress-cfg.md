# `PickupExpress.cfg` (settings, records, locked content)

PT-BR `Pickup.exe`. Path: `%USERPROFILE%\Local Settings\Application Data\PickupExpress.cfg`
(XP; resolved through `shfolder.dll`). Read at startup, rewritten in full on exit
(see [api-trace-menus.md](../original/api-trace-menus.md)). Decoder/encoder: `tools/pucfg.py`.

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
| 0x34 | char[16] | the saved championship's level (`Easy`, `Medium`, `Hard`; `None` when there is none) | `None` |
| 0x44 | u8 | that championship's next race | |
| 0x45 | char[…] | the championship player's name | `Player` |
| 0x58 | i32 | the championship player's money so far | |
| 0x5c | char[16] | the championship player's character | `Spike` |
| 0x6c | char[16] | the championship player's car | `Pop` |
| 0x7c | i32 | number of records tables | 3 |
| 0x80 | i32 | number of locked items | 12 |
| 0x84 | i32 | resolution: 0 = 320×240, 1 = 640×480, 2 = 800×600 | 1 |
| 0x88 | f32 | effects volume | 1.0 |
| 0x8c | f32 | CD music volume (read back from the mixer at exit; 0 with `-disablemusic`) | 1.0 |
| 0x90 | u8 | input: 0 mouse and keyboard, 1 the joystick steers | |
| 0x91 | u8 | the Delivery Express tutorial (default 1; cleared at the first Delivery Express town load) | |

Meanings from the port (`src/game/settings.cpp`, `menu.cpp`, 2026-12-02). The game
saves the championship fields from the menu "save championship" (not with `-cdrun`).
**A bug in the original:** load fills the championship player's name, character and car
from the main fields 0x04 / 0x14 / 0x24, so 0x45 / 0x5c / 0x6c are written but never
read, and a continued championship plays as the main player.

Bytes not listed are often **uninitialized memory** (stack/heap pointers such as
`…7c90…`, `…de0d…`) written as-is, so two files with the same content can differ.
File size = 0x94 + 356 × tables + 64 × locked.

## Records table (356 bytes each)

`char[16]` name + `u32` number, then 6 entries of 56 bytes. A table is keyed by both:
the championship tables by level and 0xffffffff, Delivery Express by town and time
limit (ticks), Formula Express by town and laps; Delivery Express and the championship
keep points, Formula Express a time.

| Offset | Type | Meaning |
|---|---|---|
| 0 | char[16] | driver name |
| 16 | char[16] | portrait character |
| 32 | char[16] | car |
| 48 | i32 | points |
| 52 | i32 | a time in 10 µs ticks (defaults 36,000,000 … = 360 s, +20 s per row) |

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
content that is still **locked**; the secret passwords ([cheats.md](../original/cheats.md))
match them one to one, and unlocking removes the string (`0x40f480`). COPA and
GUGUGAMES also unlock "Championship: Easy" and "Gamemode: Express", which are not in
the default list. Winning a championship unlocks by level (pickup-exe.md, state 2
sub-state 8):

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

## Order of the records and locked items

Load inserts each record and each locked item at the head of its list (`0x40e710`,
`0x40f520`), new ones go there too (`0x40ef70`, `0x40f3d0`), and save writes the lists
from the head (`0x40eae0`). So **every load-then-save reverses the on-disc order** of
the records tables and of the locked items; two files with the same content can differ
in order as well as in the uninitialised bytes. The port keeps this.

## PUE2's `Pickup.cfg` (10.5.3)

PUE2, the English/Swedish release (`Pickup2.exe`), keeps the same file under another name,
`%USERPROFILE%\Local Settings\Application Data\Pickup.cfg` ([pue2-exe.md](../original/pue2-exe.md#settings-records-and-the-language)),
with the same encoding, magic, records tables (0x164) and locked items (0x40), and a **0x98-byte
header** (PUE2's load `0x40e410`: `fread(…, 0x98, 1, …)`, files shorter than 0x98 refused).
The header is PT-BR's up to +0x84; after it:

| Offset | PUE2 | PT-BR |
|---|---|---|
| 0x84 | i32 resolution | the same |
| 0x88 | u8 input (settings object +0x38) | f32 effects volume |
| 0x8c | f32 effects volume (+0x3c) | f32 CD music volume |
| 0x90 | f32 CD music volume (+0x40) | u8 input, u8 tutorial |
| 0x94 | u8 the Delivery Express tutorial (+0x39) | (records start) |
| 0x95-0x97 | padding | — |

The settings object's fields in that order are 10.5.1's table
([pue2-exe.md](../original/pue2-exe.md#structures-offsets-that-moved)). Checked on VM1
(2026-12-09): the file the first run wrote after the four unlock cheats is 152 bytes, the
header alone (0 records tables, 0 locks): `PCF3`, Player, Biker, YarisVerso, `None`,
resolution 1, input 0, both volumes 1.0, tutorial 1. `tools/pucfg.py` reads both headers
(it takes the one that decodes to the magic and whose counts give the file's size).

## Also in the init code

- Default renderer plugin name: `gtSoftware` (overridden by the launcher choice),
  opened with `GtOpenDevice("<name>" + suffix, hwnd)`; then the display is set to
  640×480 (`FUN_0041beb0(this, 0x280, 0x1e0)`).

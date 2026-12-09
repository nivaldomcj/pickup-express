# The other releases: PUE1 (Swedish) and PUE2 (English/Swedish) (improvements 10.4 and 10.5)

The port is the Brazilian release's `Pickup.exe` (2002-10-15). Improvements 10.4 and 10.5 ask what it
takes for players of the other two releases to play: **PUE1**, the Swedish disc
(`PickUp.exe`, 2000-04-06), and **PUE2**, the English/Swedish disc (`Pickup2.exe`,
2001-10-24). Their data is compared in [disc-inventory.md](disc-inventory.md); this page
is about the programs, and about running the port on their data. First look 2026-12-05.

## The three programs

`tools/re/variant_strings.py` and `tools/re/variant_code.py` (Python, standard library;
they read the extracted discs and `analysis/pickup-exe/functions`).

| | PUE1 (SV) | PUE2 (EN/SV) | PT-BR |
|---|---|---|---|
| File, size | `PickUp.exe`, 282,624 | `Pickup2.exe`, 282,624 | `Pickup.exe`, 286,720 |
| Built (PE time stamp, UTC) | 2000-04-06 13:45 | 2001-10-24 09:08 | 2002-10-15 17:18 |
| `.text` | 0x401000, 0x3ad00 | 0x401000, 0x3a780 | 0x401000, 0x3bd60 |
| `.rdata` | 0x43c000, 0x30ec | 0x43c000, 0x315c | 0x43d000, 0x31ca |
| `.data` (virtual size) | 0x440000, 0x2a74 | 0x440000, 0x2d18 | 0x441000, **0xcb80** |

**Strings.** The port reads 152 strings from the PT-BR program by address (`exe::str`).
None is at the same address in the others. PUE2 has 126 of them elsewhere (6 more than
once) and lacks 20; PUE1 has 104 and lacks 42. The ones PUE2 lacks are PT-BR features:
`Menu\Help.txt`, the sponsors (`Sponsors\*.gti`, `Sponsors\%s.spn`, "Added Sponsor: %s"),
the settings file in the user's folder (`PickupExpress.cfg`), the language name
`portuguese`, the town names `UpnDown`/`Country` and the cheat messages for
UpnDownTown, two "Vehicle:" cheat messages, the character `Pop`, and BSP debug output.
PUE1 also lacks the 2001 additions (the poster and package lists for town markers,
`SHGetFolderPathA`, ...).

**Code.** Each of the 499 PT-BR functions (241,756 bytes), with call offsets and
image addresses masked, searched in the other `.text`: **309 (23 % of the bytes)** are in
PUE2 as they are, **214 (9 %)** in PUE1. This undercounts what is shared: a structure that
gained a field moves every offset after it, and the function no longer matches byte for
byte though its logic may not have changed (inferred; not checked function by function).
The largest functions differ in both (the input handler `0x41fa70`, 19,788 bytes; the
menus `0x435200`; the game set-up `0x412490`). A port faithful to PUE1 or PUE2 would
re-derive some 190-285 functions each.

## The port on their data (2026-12-05)

Each disc's tree (APFS clones in the scratch folder) with the PT-BR `Pickup.exe` (for its
data) and `portuguese.lang` added, run hidden with `tools/native/express-end.txt`:

- First, both crashed at start in `load_help` (`startup.cpp`): the PT-BR program opens
  `Menu\Help.txt` and reads it without checking (as the original would); neither disc has
  the file.
- With the PT-BR `Menu\Help.txt` added, **both played the script to its end** (158 s,
  exit 0): the menus, a Delivery Express race in Downtown and the results. PUE2 showed its
  own title (PickUp Express 2 with the Corolla), its characters (Dakha, Diana) and its
  banners (Free2Connect); PUE1 its title and line-up (Avensis, Prius, Yaris Verso;
  Biker, Dakha). The data formats the port reads are the same in all three.
- The Portuguese text was drawn with their fonts, which have the Swedish letters but not
  Portuguese ones: "próximo", "você", "Cenário" came out with gaps. Their own
  `english.lang` / `swedish.lang` match their fonts.

So the port's code plays their data. What it lacks for a player who has only one of those
discs is the PT-BR program's data area (0x43b000-0x44e000), which the port copies at start
(`exe::load`) and whose addresses it uses throughout.

## Decision (2026-12-05)

Two ways were put to the user: their discs' data on the port's (PT-BR) engine, with the
port's data area rebuilt from their program by an address map; or a faithful port of each
release's own program. The user wants the faithful ports, and later: 8.4 left the
milestones and became [improvements.md](../project/improvements.md) 10.4, 10.5.

## PUE1, function by function (2026-12-07)

For 10.4, PUE1's program was decompiled and paired with PT-BR's function by function:
[pue1-exe.md](pue1-exe.md). 597 of its 607 functions have a PT-BR counterpart; by their
instructions 303 are the same, 56 the same over moved fields, 244 changed (most of them
slightly), 4 PUE1's own. Its `Cc.dll` exports the same names, but 425 of the 1,071
exported functions are compiled differently.

The faithful port of PUE1 is done (10.4, 2026-12-08, v0.2.0): its own game tree
(`src/pue1/`), every function checked inside the original, an engine exact to its own
`Cc.dll`, the install, the packages and the LAN ([pue1.md](../port/pue1.md)). PUE2's
followed (10.5, 2026-12-09): `src/pue2/`, 550 functions checked inside the original, PT-BR's
engine, the install from its one-BIN-per-track image, the LAN against the original
([pue2.md](../port/pue2.md)).

## PUE2: what built it (2026-12-08, for 10.5)

The PE Rich headers (`@comp.id` entries) name the compiler that built each program's C++
objects:

| File | Built (PE time stamp, UTC) | Visual C++ 6.0 compiler (product id, build) | C++ objects |
|---|---|---|---|
| PT-BR `Pickup.exe` / `Cc.dll` | 2002-10-15 / 2002-05-15 | 49, **9044** | 34 / 21 |
| PUE2 `Pickup2.exe` / `Cc.dll` | 2001-10-24 / 2001-09-18 | 49, **8943** | 33 / 21 |
| PUE1 `PickUp.exe` / `Cc.dll` | 2000-04-06 / 2000-04-06 | 11, **8447** | 33 / 21 |

PUE2's `gtDirect3D.dll` (2001-09-18) is from build 8943 too. Which service pack each build
is was not checked. PUE2's compiler is neither PT-BR's nor PUE1's, so its `Cc.dll` was
expected to round differently from both, as PUE1's did. It does not (10.5.1,
[pue2-exe.md](pue2-exe.md)): PUE2's `Cc.dll` has every section byte for byte the same as
PT-BR's, so builds 8943 and 9044 emit the same code here; only PUE1's 8447 differs. ccdiff
in 10.5.3 is the check.

The image (`PUE2.cue`) has one BIN file per track: track 1 data, tracks 2-6 audio, each
with its 2 s pregap stored in the file (`INDEX 00`). `tools/cue2ccd.py` takes it since
10.5.2 ([pue2-exe.md](pue2-exe.md#tools-per-release-1052)). The disc has both `english.lang` and `swedish.lang`; the program keeps its settings in
`%LOCALAPPDATA%\Pickup.cfg` and starts in Swedish unless it is run with `-language english`
(10.5.1, [pue2-exe.md](pue2-exe.md)).

## PUE2, function by function (2026-12-09)

For 10.5, PUE2's program was decompiled and paired with PT-BR's and PUE1's:
[pue2-exe.md](pue2-exe.md). All 615 of its functions pair with PT-BR ones; 423 have the same
instructions, 145 the same over moved fields (mostly the game object's, which is 0x20 bytes
shorter), 47 changed; against PUE1, 307 the same and 241 changed. So the PUE2 port starts
from PT-BR's tree (`src/game`), and its engine is PT-BR's: the two `Cc.dll`s have the same
code.

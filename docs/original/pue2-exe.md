# PUE2's `Pickup2.exe` against PT-BR's, for porting (ROADMAP 10.5.1)

The English/Swedish release's program (`Pickup2.exe`, 282,624 bytes, built 2001-10-24,
sha256 `5d79f3a4…fa3f`) and its `Cc.dll` (385,024 bytes, 2001-09-18, sha256
`5e53cc69…39e0`) set against the PT-BR ones the port follows
([pickup-exe.md](../game/pickup-exe.md)) and against PUE1's
([pue1-exe.md](pue1-exe.md)), for the faithful port of PUE2 (ROADMAP 10.5; the first look
at the three programs is in [variants.md](variants.md)). Everything here is static, from
2026-12-09; nothing has yet been run on the XP VMs.

**In short.** PUE2 is PT-BR's program a year earlier: 423 of its 615 functions have the same
instructions as PT-BR's, 145 the same over moved fields, 47 changed, none its own (against
PUE1: 307, 54, 241). Its `Cc.dll` is PT-BR's code byte for byte. So:

- **10.5.4 copies `src/game`** (PT-BR's tree), not `src/pue1`.
- **10.5.5 has nothing to do**: every section of PUE2's `Cc.dll` is identical to PT-BR's,
  so `src/cc` and our `Cc.dll` already serve it. Confirmed on the VM in 10.5.3: ccdiff
  bit-identical against PUE2's `Cc.dll`, and the original PUE2 on our `Cc.dll` replays
  `race1` and `race2` exactly ([replay.md](../dev/replay.md)); and in 10.5.5, with the compare
  and arithmetic sites listed per release and none differing
  ([pue2.md](../port/pue2.md#the-engine-1055-2026-12-09)).
- **10.5.6 is smaller than 10.4.5 was**: 47 changed functions to read (PUE1 had 244), no
  NaN-compare idioms to port, but the game object's fields moved almost everywhere.

## How it was made

| Step | Tool | Output (`analysis/`, local) |
|---|---|---|
| Ghidra 12.2 through REA (`decompile_all`, layout address) | REA | `pue2-exe/functions/`, `decompile-index.json`: 494 functions; `pue2-cc-dll/`: 1,041 |
| The inventory | `tools/re/exe_inventory.py <disc>/Pickup2.exe analysis/pue2-exe analysis/pue2-exe/inventory.json` | `pue2-exe/inventory.json` |
| The PT-BR ↔ PUE2 pairs | `tools/re/variant_map.py <PT-BR exe> analysis/pickup-exe/inventory.json <disc>/Pickup2.exe analysis/pue2-exe/inventory.json . analysis/pue2-exe/map.json` | `pue2-exe/map.json` |
| Graded by instructions; moved offsets, image-address pairs | `tools/re/variant_layout.py <PT-BR exe> <disc>/Pickup2.exe analysis/pue2-exe/map.json` + the three outputs | `map.json` (graded), `layouts.json`, `data-map.json` |
| The PUE1 ↔ PUE2 pairs, the same two tools with PUE1 on the left | as above | `map-pue1.json`, `layouts-pue1.json`, `data-map-pue1.json` |
| One class's fields from its own methods | `tools/re/variant_object.py <PT-BR exe> <disc>/Pickup2.exe analysis/pue2-exe/map.json Game` (or `vftable:0x43dbb0`) | stdout |
| Everything pxrec needs | `tools/re/variant_pxrec.py <PT-BR exe> <disc>/Pickup2.exe analysis/pue2-exe/{map,data-map,layouts}.json` | stdout |
| `Cc.dll` export by export, then function by function | `tools/re/variant_exports.py`, `tools/re/variant_dll.py <PT-BR Cc.dll> analysis/cc-dll <PUE2 Cc.dll> analysis/pue2-cc-dll --out analysis/pue2-cc-dll/map.json` (and against PUE1's: `map-pue1.json`) | `pue2-cc-dll/map.json` |

Two tools are new or changed for this step:

- `tools/re/variant_pxrec.py` (new) prints, PT-BR's value against the other release's, every
  address and offset `src/pxrec/pxrec.cpp`'s release table holds, and checks them: the
  vftables slot for slot, the QPC call's return inside the paired tick, the gear table by its
  bytes, the game object's fields from its own methods, the other objects' fields, and every
  `new` site's size. Run on PUE1 it gives exactly the values of PUE1's `kReleases` entry
  (10.4.2).
- `tools/re/variant_map.py`: when two vftables are alike but for one slot, the vote between
  them was a tie and both of PUE2's went to the first PT-BR one, which paired PUE2's
  `NetClient` scalar deleting destructor (0x401d00) with PT-BR's `NetHost` one (0x4010d0)
  and left PUE2's `NetHost` one (0x4010d0) unpaired. A tie now goes to the vftable nearer in
  the order. PUE1's map is unchanged by it.
- `tools/re/variant_object.py` takes `vftable:<address>` as the type, for classes whose
  substitutes take a `void*` (the Vehicle, the PackageBody).

`tools/dis.py` already finds a program's decompile by its sha256, so
`python3 -I tools/dis.py <EN/SV disc>/Pickup2.exe 0x412160` works as for the other two
(vftable slots Ghidra did not make functions still need `start:end`).

## The program

| | PUE2 | PT-BR | PUE1 |
|---|---|---|---|
| PE time stamp (kReleases picks by it) | **0x3bd68527** (2001-10-24 09:08 UTC) | 0x3dac4dcb | 0x38ec94f9 |
| File size | 282,624 | 286,720 | 282,624 |
| `.text` | 0x401000, 0x3a780 | 0x401000, 0x3bd60 | 0x401000, 0x3ad00 |
| `.rdata` | 0x43c000, 0x315c | 0x43d000, 0x31ca | 0x43c000, 0x30ec |
| `.data` (virtual) | 0x440000, 0x2d18 | 0x441000, 0xcb80 | 0x440000, 0x2a74 |
| DirectInput data formats in `.text` | 0x439fd0, 0x43afe0, 0x43b050 | 0x43b5b0, 0x43c5c0, 0x43c630 | 0x43a550, 0x43b560, 0x43b5d0 |
| The data window the port copies (`exe::load`) | **0x439000-0x443000** | 0x43b000-0x44e000 | 0x43a000-0x443000 |
| Functions (Ghidra + found) | **615** (494 + 109 vftable slots, 8 code pointers, 2 data pointers, 1 jump and 1 call target) | 620 (499 + 121) | 607 (485 + 122) |
| vftables | 47 | 47 | 47 |
| Imports | 272: PT-BR's but `fscanf` (the sponsors' `.spn`) and `CcLoadedScene::GetNextRoom` | 274 | 267 |
| Settings file | **`%LOCALAPPDATA%\Pickup.cfg`** | `%LOCALAPPDATA%\PickupExpress.cfg` | `C:\Pickup.cfg` |

PUE2 imports everything PUE1 does plus `LoadLibraryA`, `GetProcAddress`, `FreeLibrary` (for
`SHGetFolderPathA`), `ShellExecuteExA` and `strncmp`.

## Settings, records and the language

**Settings and records.** `Game_Init` (0x412160) loads `shfolder.dll`, calls its
`SHGetFolderPathA` with CSIDL 0x1c (`CSIDL_LOCAL_APPDATA`), and falls back to `C:\` if that
fails; it then appends `\Pickup.cfg` (or `Pickup.cfg` after a trailing `\`) and constructs
the settings (0x40e2b0) with that path. That is PT-BR's code with another file name (PT-BR:
`PickupExpress.cfg`); PUE1 uses `C:\Pickup.cfg` without the call. The records (0x1a0 bytes
each) and the locks (0x4c) live in the same file, as in PT-BR. If the file does not load,
`Game_Init` locks ten items, `Town: Chinatown-express` to `Gamemode: Hotgoods`; PT-BR locks
twelve (`Vehicle: Utility` and `Vehicle: Sport` too, and its town is `UpnDownTown`). The load and save are 98-99 % alike to PT-BR's: the moved fields
below, and PT-BR's load also sets the byte +0x31 from the file where PUE2's does not (read
from the pair's assembly). The file itself, checked on the VM in 10.5.3: PT-BR's format with a
0x98-byte header, the input byte before the two volumes ([pickupexpress-cfg.md](../formats/pickupexpress-cfg.md#pue2s-pickupcfg-1053)).

**The language.** The Game constructor (0x411930) parses the command line as `-name value`
options: `driver`, `language`, `fullscreen`, `windowed`, `stdkeyboard`, `cdrun`,
`disablemusic`. `-language <name>` is kept (game +0x34); without it `Game_Init` uses
`swedish`. It upper-cases the first letter, loads `Swedish.lang` (or `<Name>.lang`) from the
game folder (0x411540, 0x4115e0), and sets the window title to its string 0x37 (`SetWindowTextA`). PT-BR has the same
option, with `portuguese` as the default.

So **PUE2 starts in Swedish** unless it is given `-language english`. Its installer agrees:
`Setup.exe` is in Swedish and copies `swedish.lang` only (`setup.lst`); its shortcuts
(`Pickup Express 2.lnk`, `Avinstallera Pickup Express 2.lnk`) are named in its strings.
`english.lst` and `swedish.lst` on the disc are text lists that name `Pickup.exe`, not
`Pickup2.exe`; they look like the lists of another installer (inferred). Whether a player
of the English release had a way to get English (a shortcut with `-language english`, or
`english.lang` copied by hand) is not known. 10.5.3: no string in `Setup.exe` holds
`-language`, so its shortcut starts the game in Swedish, and the game on the VM started in
Swedish with no option ([game-install-and-first-run.md](game-install-and-first-run.md#pue2-the-englishswedish-release-vm1-and-vm2-2026-12-09-roadmap-1053)).

## The function pairs

All 615 of PUE2's functions pair with a PT-BR one; only five PT-BR functions have no PUE2
counterpart, all the sponsors' (0x424df0 the scan, 0x4287d0 the frontend panel, 0x42c6a0,
0x42c730, 0x42c7c0 the sponsor's constructor, free and load).

| Found by | Pairs |
|---|---|
| the same bytes (call offsets and image addresses masked), one of a kind each side | 315 |
| the n-th call of a paired function | 186 |
| the same vftable slot | 55 |
| position between paired neighbours | 48 |
| the same set of strings | 10 |
| near: the most alike in a gap | 1 |

Only three pairs stray more than 0x2000 from their neighbours' address offset, and they are
the 3-byte virtual stubs (`return 0`, `return this`, `ret 4`) the linker places anywhere,
as in PUE1.

Graded by instructions, against PT-BR and against PUE1:

| Grade | PUE2 vs PT-BR | bytes | PUE2 vs PUE1 | bytes |
|---|---|---|---|---|
| **same** | **423** | 24.6 % | 307 | 11.3 % |
| **shifted** (same shapes, numbers differ) | 145 | 26.0 % | 54 | 3.1 % |
| **changed** | 47 | 49.3 % | 241 | 85.4 % |
| only in PUE2 | 0 | | 13 | 0.2 % |

Of the 47 changed, 28 have 90-99 % of their instructions' shapes in common, 10 have 80-89 %,
6 have 70-79 %, one 60-69 %; only two are below 60 %. PT-BR is the nearer copy by far: PUE1 and PUE2
differ the way PUE1 and PT-BR do (a different compiler, below), PUE2 and PT-BR mostly by
moved fields.

By the PT-BR inventory's areas (513 of the pairs are functions the port already has:
345 same, 123 shifted, 45 changed):

| Area (PT-BR) | same | shifted | changed (bytes) | of the changed, ≥ 90 % alike |
|---|---|---|---|---|
| menus | 29 | 2 | 4 (27,638) | 2 |
| frame rendering, HUD & frontend | 1 | 9 | 6 (21,967) | 5 |
| vehicle | 25 | 7 | 5 (18,130) | 3 |
| main game object & state machine | 4 | 31 | 9 (15,958) | 5 |
| town, scene & markers | 48 | 3 | 5 (7,726) | 1 |
| AI drivers & path finding | 31 | 9 | 3 (7,588) | 2 |
| input | 31 | 0 | 3 (6,221) | 3 |
| settings, records, unlocks & cheats | 12 | 23 | 4 (3,654) | 2 |
| multiplayer / network | 58 | 1 | 1 (1,537) | 1 |
| startup & window | 1 | 0 | 3 (1,273) | 2 |
| sound | 53 | 1 | 1 (299) | 1 |
| language file & strings | 3 | 1 | 1 (161) | 1 |
| skid marks | 6 | 0 | 1 (129) | 0 |
| camera | 9 | 2 | 1 (32) | 0 |
| entities, tasks & physics bodies | 21 | 10 | 0 | 0 |
| players & spawning | 8 | 13 | 0 | 0 |
| packages & delivery | 10 | 8 | 0 | 0 |
| game modes | 0 | 17 | 0 | 0 |
| content lists | 8 | 4 | 0 | 0 |
| game messages | 6 | 4 | 0 | 0 |
| CRT helpers & import thunks | 51 | 0 | 0 | 0 |
| AVI video | 5 | 0 | 0 | 0 |
| CD audio & mixer | 3 | 0 | 0 | 0 |

The "shifted" ones are almost all the game object's moved fields (next section).

### Differences read so far

First reads of changed pairs (10.5.6 reads every one against PUE2's assembly):

| PUE2 | PT-BR | What differs |
|---|---|---|
| 0x433d00 | 0x435250 | **The vehicle update (Vehicle slot 2).** Steering: PT-BR turns the wheels back towards the centre 5 times faster (`src/vehicle/update.h`, step 8: `|target| - |angle| < 0` → ×5); PUE2 has no such clause. PUE1 has none either (3 `fabs` in its update, as PUE2; PT-BR 7), so it is a 2002 change. The gearbox is the same logic (both shifts set the delay +0x140 to 40,000; PUE2 shares the tail). The rest of the 79 % is register allocation and the calls into `Cc.dll` in another order (not yet read in full). |
| 0x437b10 | 0x4390f0 | The wheel forces: the force-normalising branch is laid out otherwise; PT-BR keeps a flag and a zero-length guard on the stack that PUE2 does not have (not yet read). |
| 0x429400 | 0x42a470 | A menu item's constructor (kind 2): PUE2 upper-cases the text (`toupper`) and maps three Swedish letters to their capitals; PT-BR instead breaks the lines at tabs and turns newlines into spaces. Both count the lines. |
| 0x413a30 | 0x414090 | The window-message handler with the typed cheats: [cheats.md](cheats.md), "Other versions". |
| 0x412160, 0x411930 | 0x412490, 0x411c40 | `Game_Init` and the constructor: the settings path, the language default and the help file (above; PT-BR loads `Menu\Help.txt`, which PUE2's disc lacks). |
| 0x41b2c0 | 0x41bc10 | State 2's frame: PT-BR's help screen (sub-states 9 and 10, game +0x58..+0x65, `src/game/states.h`) has no counterpart; PUE2's game object has no fields there (below). |

### Behaviour PUE2 lacks or has otherwise (as far as read)

- No sponsors (the five functions above).
- No help screen and no `Menu\Help.txt` (PT-BR's +0x58..+0x65 of the game object).
- Steering returns to the centre at the same speed it turns (above).
- Menu texts upper-cased.
- The settings in `Pickup.cfg`; the language Swedish unless `-language` says otherwise.

## Structures: offsets that moved

**The game object** is 0x1678 bytes (PT-BR 0x1698, PUE1 0x1688). From its own methods
(`variant_object.py ... Game`: 91 of the 93 methods the substitutes have paired), PT-BR's
offset → PUE2's:

| PT-BR | PUE2 | Seen |
|---|---|---|
| +0x4..+0x54 | the same | 93 |
| +0x58..+0x64 (the help screen) | none | |
| +0x68..+0x10bc | −0xc | 596 |
| +0x10c0..+0x11a0 | −0x8 (PUE2 has one field more at +0x10b4) | 332 |
| +0x11a4..+0x11bc | a few fields in another order (+0x11a4 → +0x11b0, +0x11bc → +0x119c; seen 4-12 times each) | 32 |
| +0x11c0..+0x1244 | −0xc | 151 |
| +0x1248 (the sponsors list) | none | |
| +0x124c..+0x1278 | −0x10 | 45 |
| +0x127c (the sponsor panel's slide) | none | |
| +0x1280..+0x1298 | −0x14 | 55 |
| +0x129c | none (no room: +0x1298 → +0x1284, +0x12a0 → +0x1288) | |
| +0x12a0..+0x12e0 | −0x18 | 360 |
| +0x12e4 (the sponsor) | none | |
| +0x12e8..+0x12f4 | −0x1c | |
| +0x12f5..+0x12f8 (bytes) | one byte less among these: read by hand | |
| +0x12f9..+0x12fb | −0x1d | |
| +0x12fc..+0x1620 | −0x1c | 277 (with the two rows above) |
| +0x1624 | none (no room: +0x1623 → +0x1607, +0x1628 → +0x1608) | |
| +0x1628..+0x1690 | −0x20 | 209 |

(10.5.2 read the edges again, offset by offset: the first version of this table ran
+0x124c..+0x1278 into +0x127c..+0x1298 and +0x12e8 into +0x1623, where single sightings
of +0x1248, +0x127c, +0x129c, +0x12e4 and +0x1624 sit in a neighbour's slot. Those five
leave no room in PUE2's layout, so they are taken as absent; PUE1 lacks four of them as
well, the sponsors'. This layout is `pue2_field` in `tools/re/releases.py`; it agrees with
256 of the 270 offsets `variant_object.py` pairs, the 14 others being the ones above and
the regions read by hand.)

Every other moved offset `layouts.json` shows is the game object reached from other classes'
methods (the AI, the game messages, the entities' constructors that link into its lists, the
vehicle reading the local player).

**The settings object** is 0x44 bytes as in PT-BR, its fields in another order:

| PT-BR | +0x24 int | +0x28, +0x2c floats | +0x30, +0x31 bytes | +0x34 path | +0x38 | +0x3c | +0x40 |
|---|---|---|---|---|---|---|---|
| PUE2 | +0x34 | +0x3c, +0x40 | +0x38, +0x39 | +0x24 | +0x28 | +0x2c | +0x30 |

PUE2 has PT-BR's getters and setters for them (0x40eda0-0x40ee30; PUE1 has none).

**Other objects.** The Vehicle's own methods (`vftable:0x43dbb0`, 20 paired) see every car
field pxrec reads in its place (+0xf0, +0xf4, +0x100, the control block +0x104..+0x133,
+0x1128, +0x112c, +0x1190); four offsets are seen once elsewhere, which is not consistent
enough to call a move. The PackageBody's (`vftable:0x43da68`, 19) all in place. The players
(+0x44, +0x48, +0x5c) and the bodies (+0x58, +0x64) are never seen moved; the level's
(+0x140, +0x188, +0x1c4) once each.

**Object sizes** (`push N` before each `operator new` and the constructor after it): every
class the same size as in PT-BR (37), except the game object (0x1698 → 0x1678) and the
sponsor, which PUE2 does not have.

## What pxrec needs (10.5.2)

`tools/re/variant_pxrec.py` on PUE2 (the PT-BR column is `kReleases[0]`):

| What | PT-BR | PUE2 |
|---|---|---|
| PE time stamp | 0x3dac4dcb | 0x3bd68527 |
| `DirectSoundCreate` (dsound #1) slot | 0x43d2a4 | 0x43c2a0 |
| `QueryPerformanceCounter` slot | 0x43d2c0 | 0x43c2b8 |
| `PeekMessageA` slot | 0x43d414 | 0x43c410 |
| `mciSendCommandA`; mixer `GetControlDetailsA`, `GetLineControlsA`, `GetLineInfoA`, `SetControlDetails` | 0x43d424; 0x43d428, 0x43d42c, 0x43d430, 0x43d434 | 0x43c41c; 0x43c420, 0x43c424, 0x43c428, 0x43c42c (PT-BR's order) |
| WSOCK32 slots (#2, #21, #23, #115, #20, #3, #17, #11, #10, #52, #51) | 0x43d440, 0x43d444, 0x43d44c-0x43d46c | 0x43c438, 0x43c43c, 0x43c444-0x43c464 |
| vftables UdpHost, UdpClient, IpxHost, IpxClient | 0x43d4ec, 0x43d504, 0x43d4a0, 0x43d4b8 | 0x43c4e4, 0x43c4fc, 0x43c498, 0x43c4b0 |
| vftables ThunderRaceAI, DemoAI, DeliveryAI, FormulaAI | 0x43d650, 0x43d6cc, 0x43d6f8, 0x43d76c | 0x43c648, 0x43c6c4, 0x43c6f0, 0x43c764 |
| vftables PackageBody, Vehicle | 0x43da68, 0x43dbb0 | 0x43ca58, 0x43cba0 |
| the vehicle update (Vehicle slot 2) | 0x435250 | 0x433d00 |
| the clock tick, and its QPC call's return | 0x41ceb0, 0x41cec4 | 0x41c480, **0x41c494** |
| message buffer free; `operator new` | 0x401010; 0x43c9b6 | 0x401010; 0x43b3d6 |
| the global game pointer | 0x44db60 | 0x442cf8 |
| the gear table (16 bytes, the same values, one of a kind) | 0x443a20 | 0x4427f4 |
| for comments only: the game's log, sound update, buffer gone, quit, Vehicle slot 4, Delivery enter, ranking | 0x4147e0, 0x4088e0, 0x408850, 0x42c8f0, 0x435ee0, 0x405ac0, 0x41c7a0 | 0x414020, 0x4088e0, 0x408850, 0x42b770, 0x434920, 0x405ac0, 0x41bd70 |

Every slot of the ten vftables pairs with PT-BR's (after the `variant_map.py` fix above).

**The game object's fields pxrec reads.** `kReleases` holds five per release (+0x1228,
+0x1230, +0x12b0, +0x12dc, +0x12e0): in PUE2 **+0x121c, +0x1224, +0x1298, +0x12c4, +0x12c8**.
pxrec also reads ten more at fixed offsets because PUE1 kept them in place; in PUE2 they
moved too, so 10.5.2 has to add them to the release table:

| PT-BR (PUE1) | PUE2 | pxrec uses it for |
|---|---|---|
| +0x294 | +0x288 | the state (3 = a race) |
| +0x2a0 | +0x294 | the game mode |
| +0x2a4 | +0x298 | PXDBG's log |
| +0x10e8 | +0x10e0 | the frame delta |
| +0x1110 | +0x1108 | the race clock |
| +0x1140 | +0x1138 | the package timer |
| +0x116c, +0x1170, +0x1174 | +0x1164, +0x1168, +0x116c | PXDBG's log |
| +0x1178 | +0x1170 | the win cheat's points |

**Done in 10.5.2** (2026-12-09): `kReleases` in `src/pxrec/pxrec.cpp` has PUE2's entry with
the values above, the ten fixed offsets are in the table for every release, and a release is
picked by the PE time stamp and the image size (`SizeOfImage`: PT-BR 0x50000, PUE1 and PUE2
0x45000). See "Tools per release" below.

## Tools per release (10.5.2)

What the tooling knows about PUE2 (ROADMAP 10.5.2, 2026-12-09):

| Tool | For PUE2 |
|---|---|
| `src/pxrec/pxrec.cpp` (`DINPUT.dll`) | `kReleases[2]`: "PUE2, English/Swedish (Pickup2.exe, 2001-10-24)", stamp 0x3bd68527, image size 0x45000; the game object's fifteen fields pxrec reads come from the release (`g_state`, `g_mode`, `g_dt`, `g_clock`, `g_pkg_timer`, `g_laps` and the PXDBG ones), where PT-BR and PUE1 used fixed offsets for ten |
| `src/pxgame/build.sh`, `src/cc/build.sh` | find `Pickup.exe` or `Pickup2.exe` (any case) in the disc and pick the release by its stamp. pxgame builds `src/pue2/game` with `/DPUX_PUE2` and `src/pxgame/subst-pue2`, and until 10.5.4 makes that tree it stops with "not there yet (ROADMAP 10.5.4)". The Cc.dll build passes `/DPUX_PUE2`, which leaves the engine PT-BR's (`src/cc/release.h`; our Cc.dll built from the two discs differs only in its link time stamp). ccdiff's scene tests load Suburb (`src/cc/test/line.inc`) because PUE2 has no Country. Its RVAs are PT-BR's (`kPoolRva`, `kOrigNextRva`), as the DLLs are the same |
| `tools/docker/winbuild.sh` | `XPDIR=C:\PickupRecEn` with the EN/SV disc |
| `tools/xp/refrec.bat`, `refrep.bat` | `REL=en`: `C:\PickupRecEn`, `Pickup2.exe`, its settings `Pickup.cfg` in Local Settings\Application Data, the original only (no standalone exe of ours). `GAMELANG=<language>` adds `-language <language>`. The scripts set no variable of their own that reaches the game: the environment and the command line stay as they were for PT-BR and PUE1 (msvcrt copies both into the exe's heap) |
| `tools/xp/pxrec.bat` | starts `Pickup2.exe` when the folder has one (`C:\PickupRecEn`) |
| `tools/re/pue1_*.py` | each takes `--release pue2` (PUE1 by default): `releases.py` gives the exe, the tree (`src/pue2`, `tests/pue2`), `analysis/pue2-exe`, `analysis/pue2-cc-dll`, `src/pxgame/subst-pue2`, `pux::pue2`, the language table (0x80 ids at 0x440560; PT-BR 0x83 at 0x441558) and the layout above. The rewriting passes (`remap`, `game_offsets`, `lang_ids`) record their run in `src/pue2/rewritten.txt` and refuse a second one. For PUE2 `pue1_game_offsets.py` rewrites the whole object in one pass (+0x58..+0x1698) and lists the absent and by-hand offsets |
| `tools/cue2ccd.py` | takes a CUE with one BIN per track. Each FILE's INDEX times count from that file, so the files are taken one after the other. `PUE2.cue` → 297,693 sectors, 6 tracks, INDEX 01 of tracks 2-6 at LBA 186,773, 209,737, 232,210, 254,047, 277,492 (150 after each INDEX 00). The `.img` is the six BINs end to end |

Checked: for PUE1 every `pue1_*` tool prints what it printed before the change (all 13 run
side by side with their previous versions). Every one runs on PUE2, against a scratch copy of
`src/game` standing in for `src/pue2`. A dry run there:

| Tool | PUE2 dry run |
|---|---|
| `pue1_remap.py` | 3,679 function and 1,211 image addresses; 259 left (5 PT-BR-only, 157 code, 97 data) |
| `pue1_imports.py` | 103 slots |
| `pue1_strings.py` | 415 string addresses; 112 left |
| `pue1_lang_ids.py` | 91 of PT-BR's 131 ids differ or are missing (the help and sponsor strings) |
| `pue1_game_offsets.py` | 1,443 `(g, offset)` rewritten, 42 absent, 25 by hand |
| `pue1_ready.py` | 68 functions in tier 1 |
| `pue1_cc_nan.py` | 1,041 Cc.dll pairs, none with compares that differ |

The Swedish image comes out of the new `cue2ccd.py` byte for byte as before (`.ccd`, `.sub`
and `.img`).

## `Cc.dll`

PUE2's `Cc.dll` is **PT-BR's code**. The two files are the same size (385,024 bytes), and
**every section is byte for byte the same**: `.text`, `.rdata`, `.data`, `.rsrc` and
`.reloc`. Only 294 bytes differ, all in the PE header (the Rich header's entries, the time
stamp: 2001-09-18 against 2002-05-15, the header's layout) and the export directory's time
stamp (`.rdata` RVA 0x4a974). `variant_exports.py`: the same 1,125 exports, all 1,071
exported functions the same. `variant_dll.py`: all 1,041 functions the same. Against PUE1's
`Cc.dll` PUE2's gives what PT-BR's gave in 10.4.3 (647 the same, 340 the same operations, 54
other).

So `src/cc` and our `Cc.dll`, bit-exact to PT-BR's, are bit-exact to PUE2's: 10.5.5 has
nothing to do. 10.5.3 confirmed it: ccdiff reports our `Cc.dll` bit for bit against PUE2's
in the three precisions, as against PT-BR's
([cc-replacement.md](../port/cc-replacement.md#differential-test-ccdiffexe)). ccdiff's
PT-BR RVAs (`kPoolRva`, `kOrigNextRva`) are PUE2's as well.

## The compiler

The Rich headers say PUE2's C++ objects came from Visual C++ 6.0's compiler build 8943, PT-BR's
from 9044 (PUE1's from 8447), and PUE2's linker from build 8797 where PT-BR's is 8047:

| File | Rich entries (product id, build, count) that differ |
|---|---|
| PT-BR `Pickup.exe` / `Cc.dll` | (49, 9044, 34 / 21), (10, 8047), (4, 8047) |
| PUE2 `Pickup2.exe` / `Cc.dll` | (49, 8943, 33 / 21), (10, 8797), (4, 8797) |

Yet the two `Cc.dll`s have the same code, so for this source the two compilers emit the same
instructions (inferred: which service packs or packs these builds are is not checked). The
exe agrees: the 47 changed functions read so far differ in logic or in fields, not in the
x87 order or spill points PUE1 showed. **The NaN compare idioms are PT-BR's**: after `fnstsw`
the exe tests `ah` with 0x5 / 0x44 / 0x41 and a parity jump, as PT-BR does, where PUE1's
build 8447 tests without the parity flag:

| Idiom after `fnstsw` (count) | PUE2 | PT-BR | PUE1 |
|---|---|---|---|
| `test ah, 0x5` + `jp`/`jnp` | 137 | 149 | 0 |
| `test ah, 0x44` + `jp`/`jnp` | 78 | 87 | 0 |
| `test ah, 0x41` + `jp`/`jnp` | 9 | 9 | 0 |
| `test ah, 0x1 / 0x40 / 0x41` + `je`/`jne` | 0 | 0 | 401 |

So the PT-BR code the port has is PUE2's arithmetic too, wherever the logic is the same.

## Ghidra names

PT-BR's 60 names (`tools/re/ghidra-names.json`) carried to PUE2 through the map (all 60
pair) and applied in REA's checkpoint of `Pickup2.exe`; `Cc.dll`'s 3 at the same addresses.
Both are in `ghidra-names.json` under PUE2's sha256s.

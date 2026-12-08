# PUE1's `PickUp.exe` against PT-BR's, for porting (ROADMAP 10.4.1)

The Swedish release's program (`PickUp.exe`, 282,624 bytes, built 2000-04-06, sha256
`7a92d971…403e`) set against the PT-BR `Pickup.exe` the port follows
([pickup-exe.md](../game/pickup-exe.md)), for the faithful port of PUE1 (ROADMAP 10.4;
the first look at the three programs is in [variants.md](variants.md)). Everything here is
static, from 2026-12-07; nothing has yet been run on the XP VMs.

## How it was made

| Step | Tool | Output (`analysis/`, local) |
|---|---|---|
| Ghidra 12.2 through REA (`decompile_all`, layout address) | REA | `pue1-exe/functions/`, `decompile-index.json`: 485 functions |
| The inventory: Ghidra's functions and the ones it missed | `tools/re/exe_inventory.py <exe> <decompile dir> [out]` | `pue1-exe/inventory.json` |
| The PT-BR ↔ PUE1 function pairs | `tools/re/variant_map.py <PT-BR exe> analysis/pickup-exe/inventory.json <PUE1 exe> analysis/pue1-exe/inventory.json . [out]` | `pue1-exe/map.json` |
| Each pair graded by its instructions; the field offsets and image addresses that moved | `tools/re/variant_layout.py <PT-BR exe> <PUE1 exe> <map> [map] [layouts] [data map]` | `map.json` (graded), `layouts.json`, `data-map.json` |
| `Cc.dll` export by export | `tools/re/variant_exports.py <PT-BR Cc.dll> <PUE1 Cc.dll>` | stdout |
| `Cc.dll` function by function, by instructions and by what they do | REA `decompile_all` of PUE1's `Cc.dll`; `tools/re/variant_dll.py <PT-BR Cc.dll> analysis/cc-dll <PUE1 Cc.dll> analysis/pue1-cc-dll [--out] [--show <name>]` | `pue1-cc-dll/` (1,041 functions), `pue1-cc-dll/map.json` |

`exe_inventory.py` does what the PT-BR inventory's one-off scripts did ([pickup-exe.md](../game/pickup-exe.md#how-the-inventory-was-built)):
vtables are runs of `.text` pointers in `.rdata` starting at an address that code stores
as an immediate (MSVC's constructors), plus pushed or stored code pointers, pointers in
the data (SEH scope tables) and call and jump targets outside every body. Run on the
PT-BR program, it finds **the same 620 functions and 47 vtables** as the earlier inventory.
Sizes of the functions Ghidra missed run to the next known start, which is an upper bound,
so 4 of them come out 21-282 bytes longer than PT-BR's branch-followed ones.
`tools/dis.py` now takes the bounds from the decompile made from the exe it is given, so
`python3 -I tools/dis.py <SV disc>/PickUp.exe 0x40e410` works as it does for PT-BR.

## The program

| | PUE1 | PT-BR |
|---|---|---|
| `.text` | 0x401000, 0x3ad00 | 0x401000, 0x3bd60 |
| `.rdata` | 0x43c000, 0x30ec | 0x43d000, 0x31ca |
| `.data` (virtual) | 0x440000, 0x2a74 | 0x441000, 0xcb80 |
| The data window the port copies (`exe::load`: the tail of `.text` with DirectInput's data formats, `.rdata`, `.data`) | **0x43a000-0x443000** | 0x43b000-0x44e000 |
| DirectInput data formats in `.text` | 0x43a550, 0x43b560, 0x43b5d0 | 0x43b5b0, 0x43c5c0, 0x43c630 |
| Functions (Ghidra + found) | **607** (485 + 109 vtable slots, 9 code pointers, 2 data pointers, 1 jump and 1 call target) | 620 (499 + 121) |
| vtables | 47 | 47 |
| Imports | 267 | 274: PUE1 has all but `LoadLibraryA`, `GetProcAddress`, `FreeLibrary` (PT-BR's `SHGetFolderPathA`), `ShellExecuteExA` (the sponsors' links), `fscanf` (the sponsors' `.spn`), `strncmp`, `CcLoadedScene::GetNextRoom` |
| Settings file | **`C:\Pickup.cfg`**, an absolute path: `Game_Init` (0x412840) constructs the settings (0x40e410) with it; the constructor's default, `Pickup.cfg`, is not used | `%LOCALAPPDATA%\PickupExpress.cfg` (`SHGetFolderPathA`) |

The settings object is 0x34 bytes in PUE1. PT-BR's has the getters and setters for
+0x24..+0x31 (0x40f330-0x40f3c0) that PUE1 lacks.

## The function pairs

597 of PUE1's 607 functions have a PT-BR counterpart. The pairing methods, from surest
to least sure:

| Found by | Pairs |
|---|---|
| the same bytes (call offsets and image addresses masked), one of a kind each side | 208 |
| the same vtable slot | 77 |
| the n-th call of a paired function | 229 |
| the same set of strings | 18 |
| position between paired neighbours (the link order is the source order) | 66 |
| near: the most alike in a gap between paired neighbours | 5 |

A sanity check: a pair's address offset should be close to its neighbours'. Only 4 pairs
stray by more than 0x2000. One was a wrong call-graph pair (0x4086b0, the SoundDevice
destructor body), fixed by requiring like sizes for pairs found through calls, vtables or
strings. The other three are identical 3-7 byte virtual stubs (`return 0`, `return this`,
PhysicsBody slot 7), which the linker placed elsewhere. The cheat handler pairs as
expected (PUE1 0x413fa0 = PT-BR 0x414090, [cheats.md](cheats.md)).

Graded by instructions (an instruction's *shape* is its text with the numbers blanked):

| Grade | Functions | Bytes |
|---|---|---|
| **same**: same instructions, apart from call targets and image addresses | 303 | 11.0 % |
| **shifted**: same shapes in the same order, only numbers differ (field offsets, constants) | 56 | 3.1 % |
| **changed**: the shapes differ | 244 | 85.7 % |
| only in PUE1 | 4 | 0.2 % |

The changed ones are mostly close: 135 have 90-99 % of their shapes in common, 41 have
80-89 % and 29 have 70-79 %; only 30 are below 60 %. The furthest apart are rewritten
logic: the record constructor (0x40f550 against 0x40f520: other default names), the
config load and save (0x40e570, 0x40e9e0), the menu action handler (0x420010, 16 KB), the
delivery markers' loader (0x42ebd0), the cheat handler, and the main menus' enter
function.

**PT-BR functions with no PUE1 counterpart (17):** the settings getters and setters
(0x40f330-0x40f3c0, 10), the sponsors (0x424df0 scan, 0x42c6a0 constructor, 0x42c730
free, 0x42c7c0 load, 0x4287d0 the frontend's sponsor panel), 0x40f3d0 (paired by hand:
PUE1 0x40f400 adds a locked item the same way, called with `Town: Chinatown express`
from `Game_Init`; the map leaves it unpaired), and 0x424a00 (load the selected town;
inlined or elsewhere in PUE1, not yet looked at). **PUE1 only:** 0x40f400 (above),
0x4273c0 (196 bytes), 0x4291b5 and 0x439ea8 (found by the inventory, 47 and 28 bytes),
not yet looked at.

By the PT-BR inventory's areas (every pair; 501 of the 597 are paired with a function the
port already has in `src/game`: 230 same, 46 shifted, 225 changed):

| Area (PT-BR) | same | shifted | changed (bytes) | of the changed, ≥ 90 % alike |
|---|---|---|---|---|
| frame rendering, HUD & frontend | 1 | 1 | 14 (32,457) | 6 |
| vehicle | 11 | 3 | 23 (28,280) | 9 |
| menus | 17 | 2 | 16 (28,645) | 9 |
| main game object & state machine | 8 | 19 | 17 (17,898) | 8 |
| network | 37 | 2 | 21 (10,555) | 15 |
| AI drivers & path finding | 17 | 2 | 24 (14,273) | 17 |
| game modes | 0 | 2 | 15 (12,636) | 9 |
| town, scene & markers | 39 | 0 | 16 (10,680) | 7 |
| input | 28 | 0 | 6 (7,580) | 4 |
| sound | 26 | 1 | 28 (5,356) | 20 |
| settings, records, unlocks & cheats | 12 | 6 | 10 (5,833) | 2 |
| players & spawning | 7 | 7 | 7 (4,523) | 2 |
| entities, tasks & physics bodies | 18 | 5 | 8 (2,761) | 6 |
| packages & delivery | 5 | 3 | 10 (3,206) | 5 |
| camera | 6 | 0 | 6 (4,020) | 2 |
| content lists | 5 | 3 | 4 (1,543) | 2 |
| skid marks | 4 | 0 | 3 (1,844) | 2 |
| game messages | 4 | 0 | 6 (1,422) | 3 |
| startup & window | 0 | 0 | 4 (1,420) | 2 |
| CRT helpers & import thunks | 51 | 0 | 0 | 0 |
| AVI video | 2 | 0 | 3 (693) | 2 |
| language file & strings | 2 | 0 | 3 (876) | 3 |
| CD audio & mixer | 3 | 0 | 0 | 0 |

## Structures: offsets that moved

In aligned instructions, `[reg+X]` in PT-BR against `[reg+Y]` in PUE1 (the same register;
which object it holds is not checked, so one X can show more than one Y). 243 PT-BR offsets
are seen moved (`analysis/pue1-exe/layouts.json`). The game object's tail is the clearest:

| PT-BR | PUE1 | Seen |
|---|---|---|
| +0x12c4 | +0x12b8 | 175 |
| +0x12e8 | +0x12d8 | 155 |
| +0x12c8 | +0x12bc | 81 |
| +0x1230 | +0x1228 | 39 |
| +0x12e0 | +0x12d4 | 39 |
| +0x12dc | +0x12d0 | 31 |
| +0x12ec | +0x12dc | 30 |
| +0x12a8 | +0x1298 | 21 |
| +0x12f0 | +0x12e0 | 20 |
| +0x164c, +0x1654 | +0x163c, +0x1644 | 33, 16 |

Smaller objects show fields 4 bytes later in PUE1 (+0x74 → +0x78, +0x94 → +0x98,
+0xa0..+0xac → +0xa4..+0xb0) or 0x10 earlier (+0x38 → +0x28, +0x3c → +0x2c). They are not
yet assigned to classes.

## What pxrec needs (10.4.2)

`src/pxrec/pxrec.cpp` hooks the PT-BR program by address ([replay.md](../dev/replay.md)).
The PUE1 counterparts: import slots by the import's name, vtables by their slots (every
slot of each pairs), functions through the map, data through `data-map.json`.

| What | PT-BR | PUE1 |
|---|---|---|
| `DirectSoundCreate` (dsound #1) slot | 0x43d2a4 | 0x43c2a0 |
| `QueryPerformanceCounter` slot | 0x43d2c0 | 0x43c2a8 |
| `PeekMessageA` slot | 0x43d414 | 0x43c3fc |
| `mciSendCommandA`; mixer `GetControlDetailsA`, `GetLineControlsA`, `GetLineInfoA`, `SetControlDetails` | 0x43d424; 0x43d428, 0x43d42c, 0x43d430, 0x43d434 | 0x43c418; 0x43c408, 0x43c410, 0x43c414, 0x43c40c (another order) |
| WSOCK32 slots (#2, #21, #23, #115, #20, #3, #17, #11, #10, #52, #51) | 0x43d440-0x43d46c | 0x43c424-0x43c450 (same order) |
| vtables IpxHost, IpxClient, UdpHost, UdpClient | 0x43d4a0, 0x43d4b8, 0x43d4ec, 0x43d504 | 0x43c480, 0x43c498, 0x43c4cc, 0x43c4e4 |
| vtables ThunderRaceAI, DemoAI, DeliveryAI, FormulaAI | 0x43d650, 0x43d6cc, 0x43d6f8, 0x43d76c | 0x43c630, 0x43c6ac, 0x43c6d8, 0x43c74c |
| vtables PackageBody, Vehicle | 0x43da68, 0x43dbb0 | 0x43ca40, 0x43cb84 |
| the vehicle update (Vehicle slot 2) | 0x435250 | 0x433f20 |
| the clock tick, and its QPC call's return | 0x41ceb0, 0x41cec4 | 0x41c790, **0x41c7a4** |
| message buffer free; `operator new` | 0x401010; 0x43c9b6 | 0x401010; 0x43b956 |
| the global game pointer | 0x44db60 | 0x442a54 |
| the gear table (16 bytes, the same values) | 0x443a20 | 0x442560 |
| for comments only: the game's log, sound update, buffer gone, quit, Vehicle slot 4, Delivery enter, ranking | 0x4147e0, 0x4088e0, 0x408850, 0x42c8f0, 0x435ee0, 0x405ac0, 0x41c7a0 | 0x414500, 0x408970, 0x4088e0, 0x42b9c0, 0x434b40, 0x405b70, 0x41c080 |

pxrec also reads object fields. Checked in PUE1 (`layouts.json` counts each `[reg+X]`
seen in the same place as well as moved): **the car is laid out as in PT-BR** for
everything pxrec touches (the control block +0x104..+0x133 at its place in 5-31
instructions each, +0x100, +0x124, +0x1128, +0x112c, +0x1190, +0xf0, +0xf4), and so are
the players (+0x44, +0x48, +0x5c), the level (+0x188, +0x1c4, +0x140) and the bodies
(+0x58, +0x64, +0x114). The game object keeps +0x10e8, +0x1110, +0x1140, +0x294 and +0x2a0. Its
tail moved: PT-BR's +0x1228, +0x1230 (the player list), +0x12b0, +0x12dc (the local
player), +0x12e0 are PUE1's +0x1220, +0x1228, +0x12a0, +0x12d0, +0x12d4.

**Object sizes** (the `push` before each `operator new` and the constructor called after
it): every class is the same size in both programs, the Vehicle 0x1250, the PackageBody
0x120 and the AnimatedProp 0x100 included, except **the game object** (PT-BR 0x1698, PUE1
0x1688: the tail 0x10 shorter) and **the settings** (0x44, 0x34). PT-BR's sponsor (0x1c)
has no PUE1 counterpart.

pxrec takes these from its release table since 10.4.2 ([replay.md](../dev/replay.md)).

## `Cc.dll`

PUE1's `Cc.dll` (389,120 bytes, 2000-04-06) exports the same **1,125 names** as PT-BR's
(385,024 bytes, 2002-05-15), class for class. Of the 1,071 exported functions, **646 have
the same code** (masked) and 425 differ, the physics among them: `CcRigidBody::ApplyForce`,
`ApplyImpulse`, `GetPointVel`, `CalcAuxiliary`, the `PhOBB` / `PhSphere` /
`PhCollidedPolyList` collision routines. In `ApplyForce` the difference is the compiler's.
PUE1 stores an intermediate to a 32-bit float on the stack and loads it back (`fstp dword
[esp+4]` … `fld`), where PT-BR keeps it in an 80-bit register. The logic is the same, but
the result can differ in the last bits. So our x87 `Cc.dll`, bit-exact to PT-BR's, is not
bit-exact to PUE1's in at least that function. The native build computes in IEEE `float`
anyway ([cc-replacement.md](../port/cc-replacement.md), decision B). The substitution
checks of the game code run on the original PUE1 with its own `Cc.dll`, so they are not
affected. The sizes compared here run to the next export, which is unreliable where the two
builds order their functions differently, so the counts above are an upper bound.

**Measured on VM1 (10.4.3, 2026-12-07).** `ccdiff.exe` was built from today's sources
(`XPDIR=C:\PickupCcSv tools/docker/winbuild.sh <SV disc> ccdiff`). First the control:
against **PT-BR's** `Cc.dll`, run in the PT-BR game folder (its scene tests load
`Towns\Country\country-express.ccf`), it reports "our Cc.dll matches the original bit for
bit". Against **PUE1's** `Cc.dll`, 2,000 calls per export:

| Precision | maths, physics and simulation exports (filtered run) | Most different |
|---|---|---|
| 24-bit (the game's, under gtDirect3D) | 75 exact, 21 differ | `CcRigidBody::StaticCollision` 269 of 2,000 calls; `Cc3Matrix::Invert`/`operator!` about 60; `EulerODE`, both `Derive`s 1; the 20 × 200-step simulations all drift (ours against PUE1's) |
| 53-bit | 66 exact, 30 differ | `EulerODE` 1,558, `Derive` about 1,630, `StaticCollision` 1,535, `CcQuaternion::TransformToMatrix` 1,279 |
| 64-bit | 66 exact, 30 differ | as at 53 |

Most differ in a few calls of 2,000, which looks like the rounding points of `ApplyForce`
above (inferred: not read function by function). The unfiltered run also had **every
`CcRoom` (23) and `CcWorld` (9) test differing**, objects included. That suggests a
different layout for those two classes. It then crashed in `CcWorld::GetRoomById` inside
PUE1's `Cc.dll` (`c0000005` at `0x10020585`) on an object made the PT-BR way. Not looked
into yet; the scene tests could not run either (PUE1 has no Country town, which they load).
Since explained (10.4.9, [pue1.md](../port/pue1.md), "The engine"): the room and world
tests used PT-BR's data addresses (ccdiff is now built per release), and the crash is
PUE1's own `CcBspPoly::Split` overrunning a piece's vertices; the scene tests load Suburb.

**In the game.** The original PUE1 with our `Cc.dll` in place of its own (a copy of the game
in `C:\PickupRecSvCc`), replaying `race1.pxr`: the first force differs after **757 steps**
(force 7,408, the last bits of two components), and from there the race goes its own way.
18,826 of 24,130 steps, 247,919 of 296,655 forces and 17,372 of 35,268 AI controls differ,
and 82 `rand` callers. With its own `Cc.dll` the same recording replays exactly. So PUE1's
engine is a build of its own whose arithmetic rounds differently, and that shows in a
replay within seconds.

**Why: another compiler (2026-12-07).** The PE Rich headers record what built each file.
PT-BR's `Cc.dll` and `Pickup.exe` have their C++ objects from Visual C++ 6.0's compiler
build **9044** (product id 49: 21 objects in the DLL, 34 in the exe). PUE1's have them from
build **8447** (product id 11: 21 and 33). Both use the same linker 6.0 and the same
libraries otherwise (which service packs those builds are is not checked). `variant_dll.py`
pairs all 1,041 functions of the two DLLs (968 by their exported names, the rest by their place
or identical code) and compares each by its instructions, then by what it does: the fields it
touches, its constants, its calls and its x87 arithmetic, as sets, leaving out register
allocation, stack slots, x87 register numbers and the status-word idioms:

| | Functions |
|---|---|
| the same instructions | 647 |
| other instructions, the same operations | 340 |
| other operations | 54 |

The gameplay classes' 54 were read one by one. All of them are the compiler's doing:
- `PhCollidedPolyList::GetCollision`: PT-BR's `fsubr` against PUE1's `fsub` of the same values, and `fdivr [m]` against `fld [m]; fdiv`.
- `PhLine::TraceBspNode`, `CcMatrixRot::FromAxisRot` and `CcRoom::~CcRoom`: a normalisation, a rotation and a destructor that one compiler calls and the other inlines.
- `PhMesh::GetCollisionList`: `PhCollidedPoly::operator new` called rather than inlined.
- `CcChunkReadStream::ReadShort`: a word assembled from bytes against read whole.
- `CcRoom::LoadScene`: `test dl, dl; js` against `test dl, 0x80; jne`, and a jump table that moved.
- `CcMatrixRot::FastNormalize`: an immediate 1.0.
- `CcObject::~CcObject`: the same list walked from its head's address.
- `PhCollidedPolyList::GetCollisionAndBestFree`: its pools at other addresses.

Not read: the rest of the 54, in strings (`CcString`, 7), images and fonts (`Gt*`), clipping,
the camera and projectors. Two differences change results:
- **Rounding.** 8447 spills intermediates to 32-bit floats at other points than 9044 (`ApplyForce`
  above, `StaticCollision`'s cross products), so the last bits differ.
- **NaN compares.** 8447 tests a float compare as `test ah, 0x40; je`, where 9044 has
  `test ah, 0x44; jp`. They agree for every ordered compare and differ only when one side is
  NaN.
  The exe has the same split (2026-12-07): the players' ranking by money (PUE1 `0x41bda0`,
  PT-BR `0x41c4b0`, the Delivery Express results) tests `fcom` with `test ah, 0x41; je` in
  PUE1 and `test ah, 0x41; jp` in PT-BR, so PUE1 places a player whose money is NaN and
  PT-BR leaves that player out.

`PhMesh::AddPoly` also builds its points one vertex at a time where 9044 searches for all three
first. That gives the same mesh except for a triangle with two equal corners (inferred from the
listings).
So PUE1's engine is PT-BR's source as an older compiler built it. ccdiff's arena tests (every
`CcRoom`/`CcWorld` case and the crash) are not evidence against that: they find the original's
pools and next slots at PT-BR's RVAs (`kPoolRva`, `kOrigNextRva` in `src/cc/test/`), which
are elsewhere in PUE1's DLL (inferred as the cause; the crash's address not traced).

**The same holds for the exes** (Rich: PT-BR 9044, PUE1 8447). Many of the 244 "changed"
pairs above are likely the same logic compiled differently. But a bit-exact port of PUE1's
game code inside the original needs PUE1's own x87 order and spill points, not PT-BR's. So
"identical logic" still means following PUE1's assembly (10.4.5), as for PT-BR.

**Decided (the user, 2026-12-07): a PUE1-exact engine** (ROADMAP 10.4.9). PUE1 gets its own
copy of the engine's functions, re-derived from PUE1's `Cc.dll` so that it matches it bit for
bit, as `src/cc` matches PT-BR's; the duplication is refactored away later (classes or
templates). ccdiff, made per release, is the check.

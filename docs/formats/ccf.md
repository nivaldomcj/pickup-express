# `.ccf` scenes (`CcFf`)

Scene files of the engine: towns, the town backdrops, vehicles, packages and the
`General` markers (60 files on the PT-BR disc). One reader exists: `CcRoom::LoadScene
(char* file, GtTextureGroup*, int flags, CcCallback*)` in `Cc.dll` (`0x10021d20`, with
helpers `0x10024b00` rotation, `0x10024ed0` BSP node, `0x10024fe0` BSP polygon), built
on `CcChunkReadStream` (`OpenChunk` `0x10001a20`, `CloseChunk`, `ChunksLeft`).
Parser/exporter: `tools/ccf.py` ([below](#tool)).

Verified: `tools/ccf.py verify` parses **all 60 files to the exact byte**, with every
chunk consumed and no unknown tag except `0x4500` (below). A Yaris rendered from
`Vehicles\Cars\Mini.ccf` with its `.gti` textures, and a top-down render of
`Towns\Country\country-express.ccf`, both come out right (renders kept out of the repo).

Field names marked *(ours)* are inferred from use or from the data; the rest come
from method or debug-string names in `Cc.dll`.

## Container

Little-endian.

| Offset | Type | Value |
|---|---|---|
| 0 | char[4] | `CcFf` |
| 4 | u32 | `0x98092901` (checked exactly; reads like 1998-09-29 rev. 1) |
| 8 | chunk | `0x0001`, the whole scene |

Chunk: `u16 tag; u32 length; data`, where **length includes the 6-byte header**
(`ChunkLen` returns `length − 6`; `CloseChunk` seeks to `start + length`, so a reader
can always skip a chunk). The stream also supports byte-swapped (big-endian) tags.

Entities are **not** pure chunk trees: an entity chunk holds fixed fields read
directly from the stream, mixed with sub-chunks, in the order below. Every
`Open… Close` pair skips whatever the loader didn't read, so unknown sub-chunks are
ignored by the engine.

## Primitive chunks

| Tag | Contents |
|---|---|
| `0xF010` | name: two `0xF020` strings, **name** and **prefix** (`CcName`) |
| `0xF020` | string: u32 length including the NUL, then the bytes (Latin-1, e.g. `räcke01`) |
| `0xF030` | 3 × f32, a colour (r, g, b in 0…1) |
| `0xF040` | 3 × f32, a vector |
| `0xF050` | three `0xF040` rows: a 3×3 rotation matrix |
| `0xF060` | 6 × f32: u, v for the 3 corners of a triangle |
| `0xF070` | rotation: either one `0xF040` (3 floats: an axis rotation, `CcAxisRot`, `CcSrtNode` rotation mode 1) or one `0xF050` (matrix, mode 0). Every rotation on the disc (19,118) uses the matrix |
| `0xF090` | vertex paint: u32 kind, then 1 (kind 1, `CcPolyPaintFlat`) or 3 (kind 3 `CcPolyPaintTri`, kind 4 `CcPolyPaintTriF`) `0xF030` colours |
| `0xF0A0` | u32 `CC_VAMPIREMODE` (`CcMesh::SetVampireMode`); always 0 on the disc |
| `0xF0B0`, `0xF0B1`, `0xF0B2` | small flags (u32, u32, u8), see the entities |
| `0xF0C0` | BSP node (below) |
| `0xF0C1` | BSP node polygon (below) |
| `0xF0D0` | level of detail *(ours)*: u32 enabled, f32 min distance, f32 max distance |

**Node transform ("SRT")**, used by every node: `0xF040` translation, f32 scale,
`0xF070` rotation. A point is placed as **world = scale × (v · R) + t** (row vectors,
Direct3D style; checked by rendering, the column convention scatters the town).
Vertices are local to their mesh. Scale is 1.0 everywhere on the disc.

**References.** Every entity stores a u32 `ref` (an address from the exporting tool,
e.g. `0x042e30d0`) that other entities use to point at it (`CcLoadedScene::
Get…ByReference`). 0 means none. Parent links are resolved after a section is read
(`CcSrtNode::SetParent`).

## Scene layout

```
0x0001 scene
  0x1000 rooms      : 0x1100 room ×N      (the first one is the world itself)
  0x2000 materials  : 0x2100 material ×N
  0x3000 blueprints : 0x3100 mesh | 0x4200 null | 0x4300 light
  0x4000 instances  : 0x4100 object | 0x4200 null | 0x4300 light
```

Sections appear in that order in every file. Debug strings: "Processing Rooms",
"Processing World", "Processing Room: %s", "Processing Material: %s", "Processing
Blueprints: Mesh/Null/Light: %s", "Processing Instance: Object/Null/Light: %s",
"Post Processing BSP Tree".

### `0x1100` room

`0xF010` name, u32 ref, then any of:

| Chunk | Contents |
|---|---|
| `0x1200` | list of `0xF0C0` BSP trees → the room's static BSP (`room+0x3c`) |
| `0x1201` | list of `0xF0C0` BSP trees → `room+0x40` (probably the portal BSP, `GetPortalBsp`) |
| `0xF0C0` | one BSP tree → static BSP |

The first room is the world (`CcWorld`); later rooms are found by name or created
(`CreateRoom`). Country has 15 rooms named `Suburb`, `a`…`m`, `z`.

**BSP node `0xF0C0`:** u32 has-first, [`0xF0C0` first], u32 has-second, [`0xF0C0` second],
`0xF040`, `0xF040` (two vectors, node fields `+0xc`/`+0x18`: plane or bounds, not
identified), then `0xF0C1` polygons until the end: 5 × `0xF040` and two u32, a
polygon index and the owning object's ref (resolved after loading: "Post Processing
BSP Tree").

### `0x2100` material

`0xF010` name, u32 ref, then any of:

| Chunk | Contents | Seen on the disc |
|---|---|---|
| `0x2110` | `0xF020` texture name → `GtTextureGroup::LoadTexture` | 1,561 materials |
| `0x2140` | `0xF030` colour 1, `0xF030` colour 2, f32 | colour 1 = **base vertex colour** of triangles without paint (also multiplies their texture); colour 2 = light response, used only by the editor's light baker; f32 = vertex alpha of unpainted triangles (1.0 on the disc). Colour 1 is 0.5 grey, 1.0 or 0.0; colour 2 mostly 1.0 |
| `0x2150` | u8, u8, u32 | u8 #1 = the baker's paint mode (0, 1 smooth, 2 faceted); u8 #2 = **gouraud**; u32 = **`GT_ALPHA`** blend mode (0 or 3 on the disc). `GtMaterial` is the first 16 bytes of `CcMaterial` |
| `0x2152` | u32, f32, f32 | not on the disc |
| `0x2153` | u32 surface type (`None` 0, `Tree` 2, `Concrete` 10, `Water` 15), f32 friction, f32 energy absorption, f32 z bias (0 or 2: material `+0xc`, added to the vertex z and then overwritten, so it has no visible effect) | compiled from the `.ccm` files ([ccm.md](ccm.md)); e.g. `(0, 1.0, 0.9, 0.0)` |

### `0x3100` mesh blueprint

| Field | Type |
|---|---|
| name | `0xF010` |
| ref | u32 |
| flag A, flag B | u8, u8. **B = 1 on the 1,170 portal meshes** (exactly the objects with portal type 0); A = 1 on 5 meshes |
| parent | u32 ref |
| transform | SRT |

Then any of:

| Chunk | Contents |
|---|---|
| `0x3110` vertex | `0xF040` position, then optional `0xF030` colour and `0xF040` normal, and `0x4500` (u32, always 0, **not read by the engine**; 123,871 vertices) |
| `0x3120` triangle | u32 i0, i1, i2 (vertex indices in this mesh), u32 material ref; optional `0xF060` UVs and `0xF090` paint |
| `0xF0A0` | vampire mode |
| `0xF0B2` | u8 flag: the mesh's default visibility (mesh `+0x140`) |
| `0xF0D0` | LOD: e.g. the car bodies `car` 0–15, `car2` 15–40, `car_4` 40–∞ (±1.7e38 = unbounded) |

UVs: v = 0 is the top row of the `.gti` image (OBJ export flips it).

### `0x4200` null and `0x4300` light blueprints

name `0xF010`, u32 ref, u32 *(ignored)*, u32 parent, SRT, then:

- **null:** `0x4210` user data: u32 size + bytes (`CcNull+0x110/+0x114`). The game
  uses it for logic markers, identified by a 4-byte magic: `AIP0` 3,172,
  `DRP1` 448 (drop zones), `PKP1` 346 (pickup zones; text list of package names,
  e.g. `philips\r\npolar\r\nheinz…`), `SPWN` 182, `FUEL` 62: see [markers.md](markers.md).
- **light:** any of:

| Chunk | Contents |
|---|---|
| `0x4310` / `0x4311` | (`0x4311`: u8 "casts shadows when painting" first) f32 intensity, `0xF030` colour, f32 inner radius, f32 outer radius, optional `0xF020` light-map texture (`CcLight::SetLightMap`). All 826 lights on the disc are `0x4311`, none has a light map |
| `0x4320` | lens flare: f32 star size, star intensity, star directional size, flare intensity; optional two `0xF020` texture names (**star, then flare**) → `CcLensFlare::Create`. On the disc always four zeros with no names: no lens flares |
| `0x4330` | `0xF040` vector, f32, f32 *(probably spot direction and cone)* |
| `0xF0B0` | u32 "baked" flag (1 on all lights) |

### `0x4000` instances

Each blueprint is instanced once in every disc file.

- **`0x4100` object:** name, u32 ref, u32 mesh ref (if it doesn't resolve, the rest
  is skipped), u32 room ref (0 → the loading room), u32 parent, u8 flag, u32 **portal
  type** (`CcObject::SetPortalType`; 0 = portal, 0xFFFFFFFF = normal; 1,170 / 5,505
  objects), u32 portal room ref (`SetPortalRoom`), SRT, then optional `0x4101`
  (`0xF0C0` list → the object's dynamic BSP), `0xF0B0` (u32), `0xF0B1` (u32).
- **`0x4200` null / `0x4300` light:** name, u32 ref, u32 room ref, u32 parent, SRT, then
  the same chunks as the blueprints.

## Load flags (`LoadScene`'s third argument)

From the checks in the loader (bit meanings by effect):

| Bit | Effect |
|---|---|
| `0x0008` | `CcLoadedScene::OptimizeMaterials` at the end |
| `0x0020` | skip rooms |
| `0x0040` | skip blueprints and object instances |
| `0x0080` | load only meshes with flag A or B |
| `0x0100` / `0x0200` | skip meshes with flag B / flag A |
| `0x0400`, `0x1000`, `0x0800` | skip object / null / light instances (`0x2000` covers all three) |
| `0x2000` | skip all instances: `Pickup.exe` loads `General\Arrow.ccf`, `pyramid.ccf`, `direction.ccf` this way, blueprints only |
| `0x4000` | give the world the file's world name |
| `0x8000` | objects without `0xF0B0` get a virtual call `+0x10(1)` *(unknown)* |

`Pickup.exe` (`FUN_0042d500`) loads `Towns\<t>\<t>-<variant>.ccf` with flags 0 and a
progress callback, then `Towns\<t>\Backdrop.ccf` (takes the null named `backdrop`),
then the `General` markers with `0x2000`.

## Textures

Material texture names are looked up as `<path>\<name>.gti` along the texture
group's search paths. `Pickup.exe` adds (strings): `Towns\%s\Textures`,
`Towns\%s\Images-%s`, `General\Textures`, `Posters`, `Vehicles\%s\Textures`,
`Packages\%s\Textures`. The `skylt_N` billboards live in `Posters\` (the localized
ads). With those paths all **1,561** textured materials on the disc resolve (names
with `ä`/`å` must be compared after Unicode normalization on macOS, which stores
decomposed names).

## What the disc contains

| File | Rooms | Materials | Meshes | Nulls | Lights | Vertices | Triangles |
|---|---|---|---|---|---|---|---|
| Country express | 15 | 144 | 603 | 210 | 10 | 13,996 | 14,656 |
| Downtown express | 47 | 129 | 651 | 222 | 31 | 12,797 | 14,504 |
| Chinatown express | 33 | 126 | 493 | 261 | 121 | 10,224 | 13,010 |
| Docks express | 49 | 139 | 760 | 323 | 29 | 13,578 | 15,425 |
| UpnDownTown express | 41 | 96 | 333 | 348 | 1 | 9,751 | 12,182 |
| a car (`Mini`) | 1 | 19 | 16 | 3 | 0 | 292 | 366 |

Cars: nulls `root`, `frontcam`, `backcam`; meshes `wheel0`–`wheel3`, three body LODs.
Full list: `python3 -I tools/ccf.py summary <disc>`.

## Tool

```sh
python3 -I tools/ccf.py verify <disc-dir>          # strict parse of all files
python3 -I tools/ccf.py summary <disc-dir>         # counts per file
python3 -I tools/ccf.py dump <file.ccf> --max 20   # entities, readable
python3 -I tools/ccf.py obj <file.ccf> <out-dir>   # OBJ + MTL + PNG textures (portals skipped)
```

Exports are game content: keep them out of the repo.

## Runtime meaning (from `Cc.dll`)

Identified in [engine-scene.md](../engine/engine-scene.md) (2026-11-26):

| Chunk / field | Meaning |
|---|---|
| BSP node: first child | the **negative** side of the plane (`node+4`; `PhLine::TraceBspNode` 0x10035380 descends into it when the distance is < 0), second = positive side. `tools/ccf.py` calls them front/back |
| `0x3100` flag A / flag B | backdrop mesh (drawn first, depth test off) / portal mesh |
| `0x4100` u8 | object **visible**; 619 objects (2,884 triangles: fences, railings, race arrows, boxes) start hidden |
| `0xF0B0` / `0xF0B1` on objects | static ("frozen") / collidable |
| `0x3110` `0xF030` / `0xF040` | vertex colour (never used) / normal (recomputed at load) |
| `0x3100` "centre"/"radius" (labels in `tools/ccf.py`) | the mesh's SRT translation and scale |
| load flag `0x8000` | meant to give non-static objects a dynamic BSP; calls it on the template mesh instead (no effect, inferred) |

## Open

- The BSP node/polygon vectors beyond what engine-scene.md lists.

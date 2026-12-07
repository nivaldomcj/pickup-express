# The scene engine: camera, world, objects, lights (`Cc.dll`)

Static analysis of the PT-BR `Cc.dll` (see [engine-cc.md](engine-cc.md) for the
inventory, the `GtDevice` base and pixel formats) from the decompiled functions in
`analysis/cc-dll/functions/` (git-ignored), plus `Pickup.exe` call sites and counts over
the disc's `.ccf` files ([formats/ccf.md](../formats/ccf.md)). Addresses are `Cc.dll`
(`0x1000xxxx`) unless marked `Pickup.exe` (`0x4xxxxx`). "(inferred)" marks what the code
suggests but nothing confirmed at run time. Mapped 2026-11-26 in four parts (camera,
world, objects, lights); spot-checked against the code: `rhw = near/z`
(`CcPolyVertex::Project` 0x1000d700), the BSP child sides (`PhLine::TraceBspNode`
0x10035380), the game's imports (9 `CcProjector` methods, no `CcLight`/`VertexPaint`),
and the absence of alpha-test render states in `gtDirect3D.dll`.

## What the port needs (summary)

| Topic | The original | Where |
|---|---|---|
| Frame | `Cc.dll` never calls `Clear` or `Present`; the game clears only when there is no backdrop and moves the backdrop to the camera every frame (`Pickup.exe` 0x4057f0) | [Per-frame flow](#per-frame-flow) |
| Order per room level | backdrop (depth test off, write on) → rooms behind portals (recursive) → mirrors → opaque polygons (LEQUAL + write, batched per material) → texture layers and projector shadows (test, no write) → one sorted list, back to front (test, no write) | [Per-frame flow](#per-frame-flow) |
| Portals | each portal's screen-space bounding rectangle clips the room behind it; nesting stops at 5 levels; portal triangles are never drawn; one-sided (back-face culled) | [Portals](#portals) |
| Projection | left-handed camera (x right, y up, z forward); horizontal FOV, `focal = (W/2)/tan(fov/2)`; `rhw = near/z`; game FOV 70°, widened with speed: `clamp(70 + 0.01·v², 70, 100)` | [Transform and projection](#transform-and-projection) |
| Culling | back faces culled on the CPU for every triangle; objects as spheres against near/far and the clip rectangle's side planes; LOD by camera-space z / scale | [Clipping](#clipping), [Objects](#objects) |
| Sorting | triangles of materials with blend mode ≠ 0, plus sprites and custom objects: one radix-sorted list, back to front, each item its own batch | [Sorting](#sorting) |
| Colour | vertex colour = triangle paint (baked lighting) if present, else material colour 1 (`0x2140`), × object ambience (1.0), × texture. No dynamic lighting at all | [Vertex colour pipeline](#vertex-colour-pipeline) |
| Alpha | only `GT_ALPHA` 3 blends. Mode-0 materials draw opaque even with an alpha texture (no alpha test anywhere) | [Materials](#materials) |
| Hidden objects | the `0x4100` u8 is "visible": 619 objects start hidden | [Objects](#objects) |
| Rooms | no point-in-room query: the camera and each car carry `{position, room}` and trace moves through the room's portal BSP | [Overview](#overview) |
| BSP | stored in the `.ccf`, used for collision and line of sight only, never for drawing; one-sided line test | [BSP](#bsp) |
| Projectors | car shadow: a multiply projector with `General\Shadow.gti` per vehicle; skid marks: painted, persistent texture layers | [Projectors](#projectors) |
| Not used on the disc | lens flares (no light has one), light maps, dynamic lights, fog, sprites, custom objects, mirrors (checked: no portal of type 1 and no non-zero mirror mode `0xF0A0` in any of the 166 `.ccf` files on the five extracted discs; 3,262 portals, all type 0) | [Lights](#lights), [Lens flares](#lens-flares) |

Corrections this brought to [formats/ccf.md](../formats/ccf.md): the BSP's first child is
the negative side; the 3-float rotation is an axis rotation; `0x2140`/`0x2150`/`0x2153`,
`0x4100`, `0xF0B0`–`0xF0B2` and the light chunks (`0x4311` u8 = casts shadows when
painting; `0x4320` textures are star, then flare) are now identified.

## Camera and render path

Static analysis of the PT-BR `Cc.dll` (decompiler output in `analysis/cc-dll/functions/`,
raw disassembly with `llvm-objdump`) and of the `Pickup.exe` call sites. All addresses are
`Cc.dll` unless prefixed `Pickup.exe`. "(inferred)" marks conclusions not read directly
off the code.

Short version: `CcCamera::Render` sets up projection constants, then `RenderRoom` walks
the camera's room (plus the world room) and recurses through **portals, each clipped to
the screen-space bounding rectangle of the portal polygons** (max 5 levels). Per room
level it draws: backdrop (Z always) → rooms behind portals → mirror glass → opaque
polygons batched by texture/material (Z test + write) → texture layers and projector
shadows (Z test, no write) → **one radix-sorted back-to-front list** of blended polygons,
sprites and custom objects (Z test, no write, one `Begin`/`End` per item). Every triangle
goes through the chain `CcDistClip` (far plane, near plane, project) → clip rectangle(s)
(screen x/y) → `GtDevice::ProcessPoly` → plugin `DrawTriangle`.

### Per-frame flow

What the game does around it (`Pickup.exe` 0x4057f0–0x40589f, inferred from the call
sequence):

1. If there is no backdrop object, or the backdrop is switched off (game byte `+0x12ae`),
   the game hides it and calls `device->Clear()` (vtable `+0x1c`). Otherwise it does
   **not clear**: it unhides the backdrop, copies the camera's world position into the
   backdrop node (`+0x94`, `NotifyChange`), so the sky follows the camera, and relies on
   the backdrop being drawn with Z "always + write" over the whole screen (inferred).
2. `camera->SetDevice(device)`, `camera->Render(true)` (0x40589f, 0x405ec1, 0x406d91;
   `Render(false)` at 0x406370 after `SetRoom`, a variable at 0x407b45).
3. HUD/2D blits, then `Present` (slot 8) elsewhere. `Cc.dll` never calls `Clear` or
   `Present` itself.

`CcCamera::Render(bool includeWorld)` (0x100195d0):

1. Returns unless `SetCentre` (`+0x96c`) and `SetWindow` (`+0x96d`) were called and the
   room (`+0xf4`) and device (`+0xf8`) are set.
2. `windowWidth = x1 − x0`; `GetWorldRelation(camera)`; **`device->SetZRange(near, far)`**
   (vtable `+0x3c`, slot 15).
3. `roll = atan2(R[1][1], R[0][1])` if both are non-tiny (`+0x924`, used by
   `CcSprite::PostSort` to rotate sprites).
4. Projection constants (formulas below): focal length `+0x900`, `1/near` `+0x904`,
   `focal/near` `+0x908`, `far/near` `+0x90c`, `0.5/windowDiagonal` `+0x910`, `1/far`
   `+0x914`, far-corner distance `+0x8fc`.
5. `CcClippingRect::SetRect(windowRect, &window)` (0x10046a40): screen rectangle + the four
   side planes for object culling.
6. `CcRoom::ClearPosFromPortals(room, camPos, near·farCorner/far)` (see the world section; keeps the
   near plane from straddling a portal, inferred).
7. `CalcHashValue`; the camera's own relation matrix (`+0x20`) = identity; hash stamp
   `+0x14 = +0x1c` (each node caches its camera-relative transform keyed by this hash).
8. Motion-blur history: `+0x970 ← +0x9a8` (previous world matrix+pos, 14 dwords),
   `+0x9a8 ← +0x58` (current), `+0x96e = 1`. Used only by `RenderPointMB` (0x10018600):
   a point is transformed by the current and the previous camera and drawn as a line,
   colour `c|0xff000000` → `c&0xffffff` (fading streak).
9. Clears the per-light lens-effect lists of the world room (`room+0x2c`, list at `+100`,
   field `[5]`).
10. Flags: `+0x91f = includeWorld`, `+0x91c` (mirror parity) = `+0x91d` (inside portal) =
    `+0x91e` (inside mirror) = 0.
11. **`RenderRoom(room, windowRect, addBackdrop = 1, depth = 0)`**.
12. Restores the chain `DistClip → windowRect → device`.
13. Lens effects per light of the world room (see the lights section): `CcLensEffect::GetWBufferValue`
    for each, then `Begin(starMaterial, zmode 4, tri)` + `RenderLensStar` + `End`,
    `Begin(flareMaterial, zmode 4, tri)` + `RenderLensFlare` + `End`; the per-frame
    lens list is freed.

`CcCamera::RenderRoom(room, clip, addBackdrop, depth)` (0x1001a210). A `CcRenderList`
lives on its stack (one per recursion level):

1. **Room chain**: `room`, followed (link `room+0x38`) by the world room `room+0x2c` if
   `+0x91f` is set and `room` is not the world itself. Every "for each room" below walks
   this chain.
2. `camera+0x920 = &renderList`; chain `DistClip.next = clip`, and if `clip` is not the
   window rect, `clip.next = windowRect`. `CcRoom::InitializeForRendering` on both rooms.
3. If `addBackdrop`: for each room, `CcRoom::AddVisibleObjectsToRenderList(room+0xc)`
   (the **backdrop object list**, objects whose mesh flag `+0x109` is set, see
   `CcObject::Link` 0x10015e40). For each room: `CcRoom::AddVisibleLights(room, cam, clip)`.
4. `windowRect.next = device`; batch stamp `+0x94c++`.
5. **Backdrop pass**: for objects in `list+4` (backdrop):
   `CcObject::AddVisiblePolygonsToRenderList(obj, cam, list, false)`, then for each texture
   in `list+0x10` and each material of it, and each material in `list+0x14`:
   `Begin(material, zmode 2 = Z ALWAYS + write, 3)`, `CcObjPolygon::Render(poly, cam, 1)`
   for each polygon, `End()`. Mode 1 skips far-plane clipping (backdrop lies beyond far).
6. **Portal pass** (only if `depth < 5`): for each portal object in `room+0x10` (mesh flag
   `+0x10a`) whose type `+0x130 != 0` or whose target room `+0x12c != room`:
   1. If the object has an LOD range (`+0x149`): skip unless
      `+0x14c ≤ zCam/scale ≤ +0x150`.
   2. `AddVisibleObjectsToRenderList(room, …, portal)`; if something visible landed in
      `list+8`, `AddVisiblePolygonsToRenderList(portal, …, force = true)`: all its
      (front-facing) triangles go to the sorted list `list+0x18`.
   3. A stack `CcRectBuilder rb(camera)`; chain `DistClip → [clip →] rb` (the window rect
      is skipped at top level). `CcObjPolygon::RenderToShape` for every polygon in the
      sorted list: they are far/near clipped, projected, clipped by the parent clip, and
      `rb` grows a bounding box of the surviving screen vertices. `rb.Finnish()` turns the
      box into a new `CcClippingRect` (`rb+0x10`).
   4. Visibility test: two triangles covering the whole camera window are sent through
      the new rect into a `CcPolyCounter`. If at least one survives and the portal has a
      target room, recurse. (The fallback read at 0x1001a6a1, when the count is 0, is of a
      slot set to 0 for each portal at 0x1001a515, so the test is just `count > 0`.)
   5. Save the camera matrix/position (14 dwords at `+0x58`) and flags; `+0x91d = 1`.
      - **Type 1 = mirror** (inferred from the maths): plane normal `n` = the portal's
        local Z axis (`obj+0x38..0x40`), normalised, taken to world space; each camera
        axis `r ← r − 2(r·n)n`; camera position reflected about the plane through the
        portal origin. `+0x91e = 1`, `+0x91c` toggled (winding parity), `+0x91f = 1`;
        recurse `RenderRoom(target, rect, addBackdrop = 1, depth + 1)`.
      - Any other type = **normal portal**: `+0x91f = 0`;
        `RenderRoom(target, rect, addBackdrop = 0, depth + 1)`. So through a portal the
        world room and backdrops are not added.
   6. Restore matrix, flags, chain, render-list pointer; `InitializeForRendering` again.
      The sorted list is reset, so **portal polygons are never drawn**.
7. **Mirror glass**: for portals of type 1, add the object and its polygons normally
   (not forced). Polygons whose material blends (`+4 != 0`) are now in the sorted list
   and are drawn at once, each with `Begin(mat, zmode 2, 3)`, `Render(poly, 0)`, `End`:
   blended over the reflection while resetting depth to the mirror plane. Opaque mirror
   polygons are dropped by the reset in step 9.
8. Room chain rebuilt; for each room: `AddVisibleObjectsToRenderList(room+8)` (normal
   objects).
9. Batch stamp `+0x94c++`; texture, material and sorted lists reset.
10. For each room: custom objects in `room+0x18` (flag `+0x110`, link `+0x104`): camera
    relation, then virtual `+0x48(camera, clip)`; if it returns non-zero, the
    `CcSortObject` embedded at `obj+0xf8` gets the key from `z` (`obj+0x54`) and joins
    the sorted list. Then `CcRoom::AddVisibleSpritesToRenderList(room+0x14)` (same key
    from the sprite's camera z, culled by `0 ≤ z ≤ far` and the clip's `IsObjectVisible`).
11. For objects in `list+0` (normal): `AddVisiblePolygonsToRenderList(obj, false)`.
12. **Opaque pass**: textures in `list+0x10` → their materials → polygons, then untextured
    materials in `list+0x14`: `Begin(material, zmode 1 = Z LESSEQUAL + write, 3)`,
    `Render(poly, 0)` …, `End()`. **One batch per material.**
13. `RenderLayerPolys` (0x1001aef0): `CcTexLayerPoly::Render` for `list+0x20`, then for each
    projector of the room and of the world room with polygons: `Begin(projMaterial,
    zmode 3 = Z LESSEQUAL, no write, 3)`, `CcProjectorPoly::Render(cam, projMaterial+0x38)`,
    `End()`.
14. **Sorted pass**: `CcLinkSort::Sort(camera+0xfc, list+0x18)`, then for the 256 output
    buckets in order, each object's virtual slot 0 `PostSort(cameraData)`.
    `CcObjPolygon::PostSort` (0x10017290) = `Begin(poly→CcPolygon→material (+0x14),
    zmode 3, 3)`, `Render(poly, 0)`, `End()`: **one batch per triangle**.
    `CcSprite::PostSort` (0x100153f0) also uses zmode 3.
15. `RenderLayerPolys` again (layers created by the sorted pass); `~CcRenderList` frees the
    per-object affecting light/projector lists.

### Transform and projection

**Matrices** (`CcSrtNode`; `CcMatrixRot` is 0x2c bytes = 3×3 + two floats, inferred
`{m[9], scale, invScale}`):

| Node offset | Meaning |
|---|---|
| `+0x20…+0x54` | relation to the current camera (14 dwords, copied from the world matrix then `ConvertToBase(cameraMatrix)`): `+0x20` 3×3, `+0x44` scale, `+0x4c/50/54` origin in camera space; valid while `+0x14 == camera+0x1c` |
| `+0x58…+0x7b` | world rotation, row-major; **rows = local X, Y, Z axes in world space** |
| `+0x7c` | scale (multiplies the mesh radius, 0x1001b79b) |
| `+0x80` | inverse scale (multiplies world→camera, 0x1001a210) (inferred) |
| `+0x84/88/8c` | world position |

- **World → camera** (`ScalePoint` 0x100192d0, `AddVisibleObjectsToRenderList` 0x1001b640):
  `d = p − camPos; x_c = (d·R0)·s; y_c = (d·R1)·s; z_c = (d·R2)·s` with `R0..R2` the camera
  rows at `+0x58/+0x64/+0x70`, `s = +0x80`.
- **Object vertex → camera** (0x1001b000): `p_c = v.x·M[row0] + v.y·M[row1] + v.z·M[row2] + t`
  using the object's camera relation (row-vector convention, same as the viewer's
  `world = v·R + t`).
- **Axes**: camera X right, Y up, Z forward (into the screen); screen x right, y down.
  **Left-handed**, like D3D.

**Projection constants** (`Render`):

```
fovDeg   = clamp(+0x930, 1, 175)                 // SetFov: HORIZONTAL fov in degrees
W        = x1 - x0                                // window width (+0x918)
focal    = (W/2) / tan(fovDeg * pi/360)           // +0x900 (constant 0.008726646 = pi/360)
k        = focal / near                           // +0x908
farCorner = (far/focal) * sqrt(focal^2 + max|y-cx|^2 + max|x-cx|^2)   // +0x8fc
```

The same `focal` is used for y (square pixels), so vertical fov =
`2·atan((y1−y0)/2 / focal)`. The far corner's y offsets are taken from the centre's **x**
too (`y0 − cx`, `y1 − cx`: 0x10019749, 0x1001977a both `fsub [+0x934]`), a slip of the
original that only changes the radius `ClearPosFromPortals` gets.

**`CcPolyVertex::Project`** (0x1000d700), per vertex after near/far clipping:

```
if !rhwValid:  rhw = (z >= near) ? near / z : 1.0     // NOT 1/z: rhw = near/z, in (0,1]
if hasUV:      u_rhw = u*rhw;  v_rhw = v*rhw
r_rhw,g_rhw,b_rhw,a_rhw = r*rhw, g*rhw, b*rhw, a*rhw
sx = cx + rhw * x * k            // = cx + focal * x / z
sy = cy - rhw * y * k            // = cy - focal * y / z
gt.z = z (camera z);  rhwValid = projected = 1
```

`cx, cy` = `SetCentre` (`+0x934`, `+0x938`); window = `SetWindow(x0, y0, x1, y1)`
(`+0x93c…+0x948`, rejected if `x1 < x0` or `y1 < y0`). All in pixels.

- The plugin writes D3D `z = 1 − rhw = 1 − near/z` and uses `rhw` for perspective
  correction ([renderer-plugin.md](renderer-plugin.md)). That depth is a
  far-at-infinity perspective depth: 0 at the near plane, → 1 at infinity.
- **"Projected" flag** (`GtVertex+4`): the vertex went through `Project`, so the
  pre-multiplied set (colour·rhw at `+0x24…+0x30`, uv·rhw at `+0x3c/+0x40`) is valid. Screen-
  space clipping interpolates those linearly (perspective-correct), and the plugin divides
  them by `rhw` again. Vertices built by 2D blits have it clear (or set with a fixed rhw
  when blit depth is on).
- `CcObjVertex::GetOow` (0x1000d2c0) and inline copies in `Render`/`RenderToShape`
  compute the same `rhw = near/z` once per shared mesh vertex (`CcObjVertex+0xc`,
  valid flag `+0x14`), copied into the `CcPolyVertex` with "rhw valid" set.

**Game settings** (`Pickup.exe`): camera object `new(0x9e4)` (0x412a8e) with a game
subclass vtable `0x43d8d8`; `SetWindow` from four device floats (`+0x24, +0x2c, +0x28,
+0x30` as x0, y0, x1, y1; inferred to be the screen rectangle), `SetCentre` = window
middle; `SetClippingDist(0.01, 100)` (0x412b23), later `(0.01, <game value>)` (0x42da34);
`SetFov(70)` (0x412b40, 0x406231, 0x43af12); camera byte `+0x9e0 = 1` (LOD on). A
**speed-dependent FOV** at 0x434eb9: `fov = clamp(70 + 0.01·v², 70, 100)` with `v` the game
value at `+0x148` (inferred: vehicle speed). Engine defaults (ctor 0x10018220): near 1,
far 100, fov 90, centre (0.5, 0.5), window (0, 0, 1, 1), ambient (1, 1, 1).

### Clipping

The chain is a linked list of `CcPolyProcess` (`+4` next). Every `ProcessPoly(a, b, c,
state)` first asks the optional filter at `+8` (`DiscardPoly`, slot 1), then handles one
clip plane per `state` and calls itself with `state + 1` for each output triangle (one
vertex out → two triangles; two out → one; three out → dropped). Intersections are built
in stack `CcPolyVertex`es, so clipped vertices never touch the mesh.

| Stage | Space | State | Out when | Interpolates | Evidence |
|---|---|---|---|---|---|
| `CcDistClip` (camera `+0x954`) | camera | 0 | `z > far` | x, y; z = far; `GtVertex::ClipFrom` (rgb if flag 0, a if flag 1, uv if flag 2; pre-multiplied only if both ends projected) | 0x100465c0, 0x10046990 |
| | camera | 1 | `z < near` | same, z = near | |
| | | 2 | – | `Project` all three, pass to `next` with state 0 | |
| `CcClippingRect` (window `+0x950`, or a portal rect) | screen | 0 / 1 / 2 / 3 | `sx < x0` / `sx > x1` / `sy < y0` / `sy > y1` | sx or sy, z, rhw, `ClipFrom` | 0x10046d60, 0x10047160 |
| | | 4 | – | pass to `next` with state 0 | |
| `GtDevice::ProcessPoly` | – | – | – | forwards `&v+0xc` (the `GtVertex`) ×3 to slot 20 `DrawTriangle` | 0x1003d320 |

- Split order (both clippers, 0x100465c0 / 0x10046d60): the cuts are made out-corner first
  into three stack vertices `p1` (edge v1-v2), `p2` (v2-v3), `p3` (v3-v1); the parts go
  on as v1 out: `(p1, v2, v3)`, `(p1, v3, p3)`; v2 out: `(v1, p1, p2)`, `(v3, v1, p2)`;
  v3 out: `(v2, p2, p3)`, `(v1, v2, p3)`; v1+v2 out: `(v3, p3, p2)`; v1+v3 out:
  `(p1, v2, p2)`; v2+v3 out: `(v1, p1, p3)`.
- **Stale corners (original bug).** `Project` (state 2) writes into the corners it gets and
  marks them projected. When the far cut makes two triangles, the second shares corners the
  first projected; if the near plane then cuts it between two projected corners,
  `ClipFrom` marks the new corner projected too, state 2 skips `Project`, and the device
  gets that corner's screen position, z and rhw from whatever the stack held. Only a
  triangle that crosses both the far and the near plane can hit this. *(The visual effect
  in the game was not checked.)*
- `DistClip` state 2, after passing the triangle on, falls into the corner tests with
  flags it never set (0x10046654 jumps to 0x100466b2): at most two more calls with state 3,
  which only ask the filter again. Nothing comes of them. It also reads `next` without the
  null check of state 0.
- `ClipFrom` blends towards the other corner's fields whatever that corner's flags are, so
  corners of one triangle must share their Gouraud, alpha and uv flags (they do: they come
  from the material).
- `CcObjPolygon::Render(cam, mode)` enters `DistClip` with state `mode != 0` (0x10017fe6):
  mode 1 (backdrop pass) **skips the far plane**.
- **`CcProjectorPoly::ClipPolygon`** (0x10002b10, projector and texture-layer polygons) has
  six states on the extra dword of `CcPolyVertexClipD` (`+0x54`, w: the alpha the render
  functions put there) and on u, v: `w > 1`, `w < 0`, `u > 1`, `u < 0`, `v > 1`, `v < 0`;
  any other state (compared unsigned) passes the triangle to the camera's chain
  (`cam+0x954`) with state 0. The parts go on in the split order above, but the cuts are
  always made along v1→v2, v2→v3, v3→v1, whichever corner is out. `ClipLine`
  (0x100030a0) sets the state's coordinate to 1 or 0 and interpolates the other one, with
  a slip: it adds the start corner's **x** where its u or v belongs
  (`u' = (u2 − u1)·t + x1`, 0x100030ed, 0x10003201). `GtVertex::ClipFrom`, called next,
  overwrites both when the start corner has uv, and every corner the render functions
  make has, so it never shows. Only the w cuts (states 0, 1) set the new corner's w.
- The far "plane" is the plane `z_cam = far`, not a sphere. There are no frustum side
  planes for triangles: x/y clipping happens after projection, against the rectangle.
- Chains in use: top level `DistClip → windowRect → device`; inside a portal
  `DistClip → portalRect → windowRect → device` (the window clip is redundant there); while
  building a portal rect `DistClip → parentClip → CcRectBuilder` (top level: `DistClip →
  CcRectBuilder`).
- **Portal clip shapes are rectangles.** `CcRectBuilder::ProcessPoly` (0x10049310) only
  grows a min/max box of screen x/y (starting at ±FLT_MAX); `Finnish` (0x10049430) makes it a
  `CcClippingRect`. Because the portal polygons were clipped by the parent rect first, the
  box is nested inside the parent's, so one rect per level is enough.
- `CcClippingRect::SetRect` (0x10046a40) also builds four planes through the eye, in
  camera space, from the rect: left `(−f, x0−cx)·(x, z)`, top `(f, y0−cy)·(y, z)`, right
  `(f, −(x1−cx))·(x, z)`, bottom `(−f, cy−y1)·(y, z)`, normalised. `IsObjectVisible(c, r)`
  rejects a sphere if any plane distance `> r`; `IsPointVisible` with 0. These cull
  objects and sprites in the room behind a portal (render list `+0x1c` is the current clip).
  `DiscardPoly` (all three vertices outside one edge) exists but is only reached through a
  filter slot.
- **Object culling** before any of that (`AddVisibleObjectsToRenderList` 0x1001b79b):
  `r = meshRadius(+0x114) · scale(obj+0x44)`, accept if `z ≥ −r`, `z − r ≤ far`,
  `|p_c|² ≤ (r + farCorner)²`, and `clip.IsObjectVisible(p_c, r)`.
- **Back-face culling, in software, for every polygon** (0x1001b000; the plugin runs with
  `CULLMODE NONE`): with camera-space vertices `v0, v1, v2` (indices at `CcPolygon+8/+0xc/
  +0x10`), the triangle is kept iff `((v2−v0) × (v1−v0)) · v0 ≤ 0` (x87 test at
  0x1001b1d4: skip when `> 0`), i.e. `((v1−v0)×(v2−v0))·v0 ≥ 0`: **counter-clockwise as
  seen by the viewer** (x right, y up). `v1`/`v2` are swapped while the mirror parity
  `+0x91c` is set. This applies to blended polygons and to portals too, so a portal is
  only followed from its front side.
- `CcClippingShape` (arbitrary convex screen polygon: 2D edge lines `a·sx + b·sy − c`, plus
  an optional plane in `(sx, sy, rhw)` space and a camera-space plane) and
  `CcShapeBuilder` (merges vertices within 1e-5, counts edge use) are complete in the DLL
  but **nothing in the camera path creates them** (no caller of
  `CcShapeBuilder::CcShapeBuilder` 0x10048df0). They look like an older, exact portal clip
  replaced by rectangles (inferred).

### Sorting

- **What is sorted**: polygons whose material blend mode (`material+4`, the `GT_ALPHA`
  passed to `Begin`) is **non-zero** (1 screen, 2 multiply, 3 alpha; also the
  unexplained 4, see the open questions), and all portal polygons (forced). Sprites and
  custom objects always. A texture with alpha on a blend-0 material is not sorted
  (0x1001b203).
- **Key** (`CcSortObject+8`, u32): `key = 0x80000000 − ftol(z · (1/far) · S)`.
  - polygon: `z = z0 + z1 + z2` (camera z of its three vertices), `S = 2^28/3`
    (`0x1004a5ac` = 89478488.0): the average depth (0x1001b2a0);
  - sprite (0x1001ba6d) and custom object (0x1001ad69): `z` = camera z of the centre,
    `S = 2^28` (`0x1004a5a8`).
  - Depth is **z along the view axis**, not Euclidean distance.
- **Algorithm**: `CcLinkSort::Sort` (0x100180e0) is an LSD radix sort, 4 passes of 8 bits,
  with two arrays of 256 list heads (`+0x000`, `+0x400`) and head insertion; passes 1 and 3
  index `0xff − byte`, compensating for the order reversal of head insertion. Simulated in
  Python: the output (array `+0x400`, buckets 0→255) is in **ascending key = descending
  z = back to front**. The camera inlines `CcLinkSort::PostSort` (0x100181e0) to draw.
  `Sort` clears both arrays first (and returns there for an empty list); after the last
  pass the first array's heads are left as the third pass set them (stale). `PostSort`
  reads each object's next pointer after its slot-0 call.
- **Scope**: one sorted list per `RenderRoom` level. Rooms behind a portal are completely
  drawn (opaque and sorted) before the nearer room's own passes.
- **State**: each sorted item is its own `Begin`/`End` batch with **zmode 3 (test, no
  write)** and its own material's blend mode.

### Class layouts

Sizes from `operator new` at construction sites unless stated.

**`CcCamera`** (0x9e4: `Pickup.exe` `new(0x9e4)` 0x412a8e; last field byte `+0x9e0`; vftable
`0x1004a408`, 18 `CcSrtNode`-style slots, slot 0 not exported). Derives from `CcSrtNode`
(`+0x00…+0xf7`).

| Offset | Type | Meaning | Evidence |
|---|---|---|---|
| +0x14 / +0x1c | int | relation hash stamp / own hash | 0x100195d0 |
| +0x20 | 14 dwords | relation to self (identity during render) | 0x100195d0 |
| +0x58 | `CcMatrixRot` | world rotation (rows = right, up, forward) | `ScalePoint` 0x100192d0 |
| +0x80 | f32 | world→camera scale factor | `ScalePoint` |
| +0x84 | `CcCoord3d` | world position | `ScalePoint` |
| +0x90 | int | 1 = `PointAt` enabled (set by ctor) | 0x10018590 |
| +0x94 | `CcCoord3d` | local position (`SetPosAndTracePortals` 0x10019400) | |
| +0xd0/+0xd4/+0xd8 | f32 | `PointAt` pitch, yaw, roll (`CcAxisRot`) | 0x10018590 |
| +0xf4 | `CcRoom*` | current room (`SetRoom`/`SetWorld` 0x10018570, needs `room+0x2c`); `Reset` clears it | |
| +0xf8 | `CcCameraData` | 0x870 bytes, returned by `GetCameraData` 0x1001aff0, passed to `PostSort` | `CcCameraData::operator=` 0x1000bb20 (0x21c dwords) |
| +0xf8 | `GtDevice*` | device (`SetDevice` 0x10018560) | |
| +0xfc | `CcLinkSort` | 0x800 bytes | 0x1001ae96 (`Sort(camera+0xfc, …)`) |
| +0x8fc | f32 | distance eye → far-plane corner | `Render` |
| +0x900 | f32 | focal length (pixels) | `Render`, `SetRect` |
| +0x904 / +0x908 / +0x90c | f32 | `1/near`, `focal/near`, `far/near` | `Render`, `Project` |
| +0x910 | f32 | `0.5 / window diagonal` (no reader found) | `Render` |
| +0x914 | f32 | `1/far` (sort keys) | 0x1001b2ac |
| +0x918 | f32 | window width | `Render` |
| +0x91c | u8 | mirror parity (swap winding) | 0x1001b000, 0x10017340 |
| +0x91d | u8 | inside a portal (written only) | `RenderRoom` |
| +0x91e | u8 | inside a mirror (object `+0x134` filter) | 0x1001b640 |
| +0x91f | u8 | include the world room in the chain (`Render`'s bool) | 0x1001986d |
| +0x920 | `CcRenderList*` | current render list (texture-layer polys go here) | 0x10017d2f |
| +0x924 | f32 | camera roll (sprites) | `Render`, `CcSprite::PostSort` |
| +0x928 / +0x92c | f32 | near / far (`SetClippingDist` 0x100194f0) | |
| +0x930 | f32 | horizontal fov, degrees (`SetFov` 0x10019510) | |
| +0x934 / +0x938 | f32 | screen centre (`SetCentre` 0x10019520) | |
| +0x93c…+0x948 | `CcClipWnd` | window x0, y0, x1, y1 (`SetWindow` 0x10019550) | |
| +0x94c | int | batch stamp (texture/material "already listed" marker) | 0x1001b21d |
| +0x950 | `CcClippingRect*` | window clip (`new 0x34`) | ctor |
| +0x954 | `CcDistClip*` | head of the clip chain (`new 0x10`) | ctor |
| +0x958 | ? | not seen used | |
| +0x95c…+0x964 | f32 ×3 | ambient (`SetAmbient` 0x100195b0), default 1, 1, 1 | |
| +0x968 | int | polygons submitted (statistic) | 0x10017ef4 |
| +0x96c / +0x96d | u8 | centre set / window set | |
| +0x96e | u8 | previous-frame matrix valid | `RenderPointMB` |
| +0x970 / +0x9a8 | 14 dwords each | previous / current world rotation+scale+pos | `Render`, `RenderPointMB` |
| +0x9e0 | u8 | LOD ranges enabled (ctor and game set 1) | 0x1001b74c, `Pickup.exe` 0x412b51 |

The constructor (0x10018220) leaves most of it unset: it sets the node part (rotation mode
1, the axis angles 0), no room or device, near 1, far 100, fov 90, centre (0.5, 0.5),
window (0, 0, 1, 1), batch stamp 0, ambient (1, 1, 1), `+0x91f = 1`, `+0x9e0 = 1`, the
three flags at `+0x96c` clear, and `new`s the window clip and the chain head (both are
plain `operator delete`d by the destructor; the copies share them). `+0xfc…+0x91b`,
`+0x958`, `+0x968` and the two SRT blocks keep what the memory held. Layout as code:
`src/cc/camera.h` (step 4.5.7.2).

**Other `CcCamera` functions** (step 4.5.7.2, all bit-exact in our port):

- `RenderLine(a, b, ca, cb, project, transform)` (0x100187b0): copies of `a` and `b`,
  taken to camera space by this frame's SRT (`+0x9a8`) if `transform`; if `project`,
  dropped when both are before near or both beyond far, cut at near then far (each end in
  turn), and projected (`rhw = near/z` written into z, `sx`, `sy` as `Project`);
  then `ClipLineToRect`. Two `GtVertex` get `sx`, `sy`, `rhw` and the colours (ARGB bytes
  × 1/255); `Begin` gets a material on the stack (byte `+0` = 1, three dwords 0, the pad
  bytes unset) with z mode 2 and primitive 2, then device slot 19 (a line) and `End`.
- `ClipLineToRect(a, b)` (0x10018de0): the window's x0, x1, y0, y1 in turn; 0 when both
  ends are beyond one side, else the outside end is moved onto the side (x and z too).
  The four sides round differently (the x sides keep `dx` and `t` rounded, the y sides
  unrounded, the last case goes through the `CcCoord3d` operators).
- `RenderPointMB(p, colour)` (0x10018600): only once a frame has been rendered
  (`+0x96e`). `p` relative to this frame's position and the previous frame's, each by its
  own rotation transposed, unscaled (so in the camera's local axes, not camera space as
  `ScalePoint` makes it); `RenderLine(now, before, colour | 0xff000000, colour & 0xffffff,
  project, no transform)`.
- `ScalePoint(p, rhw*)` (0x100192d0): `p` into camera space in place; 0 when `z < near`
  or `z > far`; else the screen position in `p.x`, `p.y` and `near/z` in `*rhw` (if given).
- `PointAt(p, roll)` (0x10018590): in axis-angle mode (`+0x90 == 1`) only: pitch =
  `atan2(dy, |(dx, dz)|)`, yaw = `atan2(dx, dz)` from the local position, roll as given.
- `CreateTempSprite(list, room, template, p, d, colour, dcolour, size, dsize)`
  (0x10019a40): halves `d`, `dcolour` and `dsize`; one `CcTempSprite` at `p + d` (half
  size `size + dsize`, colour `colour + dcolour`); then, while `size` is below the distance
  of `p` from the sight line to the new sprite, the same for both halves (the second from
  `p + d` with the new size and colour). A size reaching about 0 never stops it.
- The spline overload (0x10019e50) does the same along `CcSplineData::GetPos(t0 + dt/2)`
  (`dt` halved), returning false when it stops; its last argument is not read. It goes on
  while `size² > dist²` is **not** true, so a NaN anywhere recurses without end.
- `GetCameraData` (0x1001aff0) returns `this + 0xf8`, or 0 for a null `this`.

**`CcCameraData`** (0x870, at camera `+0xf8`): camera offsets `+0xf8…+0x967` minus 0xf8
(device, `CcLinkSort`, then the projection block above). `CcSprite::PostSort` reads
`+0x810` (focal/near), `+0x82c` (roll), `+0x830` (near).

**`CcCameraStat`**: only `operator=` (0x10020750) is exported, and it is code-folded with
`CcConstraint`/`CcLoadableEntity` (copies one dword). Layout unknown (≥ 4 bytes).

**`CcRenderList`** (0x28, stack object; ctor 0x1001c870, dtor 0x1001c890)

| Offset | Type | Meaning | Evidence |
|---|---|---|---|
| +0x00 | `CcObject*` | visible normal objects (link `obj+0x11c`) | 0x1001b640 |
| +0x04 | `CcObject*` | visible backdrop objects (mesh `+0x109`) | |
| +0x08 | `CcObject*` | visible portal objects (mesh `+0x10a`) | |
| +0x0c | `CcRoom*` | room chain head | `RenderRoom`, dtor |
| +0x10 | `GtTexture*` | textures with polygons this frame (link `tex+0x7c`, materials `tex+0x78`, stamp `tex+0x80`) | 0x1001b22c |
| +0x14 | material* | untextured materials (link `mat+0x24`, polygons `mat+0x28`, stamp `mat+0x20`) | 0x1001b271 |
| +0x18 | `CcSortObject*` | sorted list | 0x1001b2cb |
| +0x1c | `CcScreenClip*` | current clip (object culling) | 0x1001b79b |
| +0x20 | `CcTexLayerPoly*` | texture-layer polygons | `RenderLayerPolys` |
| +0x24 | ? | zeroed | ctor |

**`CcLinkSort`** (0x800; `operator=` 0x1000afb0 copies 0x200 dwords): `+0x000` 256 list
heads (scratch), `+0x400` 256 list heads (result).

**`CcSortObject`** (0xc; ctors 0x1000afd0/0x1000afe0; vftable `0x1004a3b0`, 1 slot:
`PostSort(void* cameraData)`, pure)

| Offset | Type | Meaning |
|---|---|---|
| +0x0 | vptr | |
| +0x4 | `CcSortObject*` | next |
| +0x8 | u32 | sort key (bytes 8, 9, 10, 11 = radix digits) |

**`CcObjPolygon`** : `CcSortObject` (0x1c: `new(0x1c)` in `CcObject::SetMesh` 0x100160a9;
vftable `0x1004a56c`, slot 0 `PostSort` 0x10017290)

| Offset | Type | Meaning | Evidence |
|---|---|---|---|
| +0xc | `CcObject*` | owner (`+0x13c` = its `CcObjVertex*` array) | `Render` 0x100174f0 |
| +0x10 | `CcPolygon*` | mesh triangle: `+4` uv[6], `+8/+0xc/+0x10` vertex indices, `+0x14` material, `+0x18` vertex-colour source (lighting/paint object, slot 0, or slot 1 when blend == 4) | `Render` |
| +0x14 | ptr | per-polygon data (`new 0xc` when the material has `+0x50` and is not Gouraud; see the objects section) | 0x10016106 |
| +0x18 | list | texture layers → one `CcTexLayerPoly` per frame | `Render` |

**`CcObjVertex`** (0x1c: `new(0x1c)` 0x10016044)

| Offset | Type | Meaning |
|---|---|---|
| +0x0/+0x4/+0x8 | f32 | camera-space position (rewritten every frame, 0x1001b000) |
| +0xc | f32 | rhw = near/z (`GetOow` 0x1000d2c0) |
| +0x10 | int | mesh vertex index (ctor 0x1000d260) |
| +0x14 | u8 | rhw valid this frame |
| +0x15 | u8 | cleared each frame (unknown) |
| +0x18 | `CcColorFlt*` | vertex colour (`PrepAsVisible` 0x1000d300 copies the mesh vertex colour or white) |

**`CcPolyVertex`** (0x54; ctor 0x1000d440). `CcPolyVertexClipD` shares the ctor but its
`operator=` copies 0x58 bytes (one extra dword at `+0x54`; unused here).

| Offset | Type | Meaning |
|---|---|---|
| +0x00/+0x04/+0x08 | f32 | camera-space x, y, z |
| +0x0c | `GtVertex` (0x48) | what the device gets |

**`GtVertex`** (0x48), refining [renderer-plugin.md](renderer-plugin.md):

| Offset | Type | Meaning | Evidence |
|---|---|---|---|
| +0x0 | u8 | interpolate rgb when clipping (= material Gouraud flag) | `ClipFrom` 0x1003a680, 0x10017e72 |
| +0x1 | u8 | interpolate alpha (same flag) | |
| +0x2 | u8 | has uv | |
| +0x3 | u8 | rhw valid | `Project` |
| +0x4 | u8 | projected (pre-multiplied set valid) | |
| +0x8/+0xc | f32 | screen x, y | `Project` |
| +0x10 | f32 | camera z (the plugin ignores it) | `Project` |
| +0x14…+0x20 | f32 | r, g, b, a | |
| +0x24…+0x30 | f32 | r, g, b, a × rhw | |
| +0x34/+0x38 | f32 | u, v | |
| +0x3c/+0x40 | f32 | u, v × rhw | |
| +0x44 | f32 | rhw | |

Vertex values filled by `CcObjPolygon::Render` (0x100174f0): position and rhw from the
`CcObjVertex`; uv from `CcPolygon+4` when the material has a texture (`mat+8`); colour =
`material (+0x38, +0x3c, +0x40 = rgb, +0x34 = a)` or, if the polygon has a colour source,
its per-vertex output (alpha 1); rgb then multiplied by the object tint
(`obj+0x154/+0x158/+0x15c`). `material+0xc` is added to `GtVertex.z`, but `Project`
overwrites z afterwards, so it has no effect (0x10017fa4). The interpolate-rgb and
interpolate-alpha flags both come from the material's byte 0 (0x10017e72). The corners go
in mesh order (a, b, c) in a mirror too: only `RenderToShape` (0x10017340) swaps b and c
when `cam+0x91c` is set. Each `Render` adds 1 to `cam+0x968` (polygons drawn).

**Clip chain classes** (vftables from `tools/re/gtdevice.py vftable`; slot counts from
the next table's start):

| Class | Size | Fields | vftable |
|---|---|---|---|
| `CcPolyProcess` | 0xc | `+0` vptr, `+4` next `CcPolyProcess*`, `+8` discard filter `CcPolyProcess*` (ctor 0x100464e0) | `0x1004a0f0`: 0 `ProcessPoly(v&, v&, v&, int)` pure, 1 `DiscardPoly(v&, v&, v&)` → false |
| `CcDistClip` | 0x10 (`new` in camera ctor) | `+0xc` `CcCamera*` | `0x1004a0f8`: 0 0x100465c0, 1 0x10046530 (all beyond far or all before near) |
| `CcScreenClip` | 0xc | abstract base of rect/shape | `0x1004a100`: 0 pure, 1 base, 2 `IsObjectVisible(c, r)`, 3 `IsPointVisible(c)`, 4 `CopyPlaneClippingTo(shape*)`, all pure |
| `CcClippingRect` | 0x34 (`new` in camera ctor and `CcRectBuilder` ctor) | `+0xc` camera, `+0x10` `CcClipWnd*`, `+0x14/+0x18` left plane (x, z), `+0x1c/+0x20` top (y, z), `+0x24/+0x28` right (x, z), `+0x2c/+0x30` bottom (y, z) | `0x1004a114`: 0x10046d60, 0x10046c80, 0x10046b50, 0x10046be0, 0x10046c70 |
| `CcClippingShape` | 0x44 (pool stride in 0x10048df0) | `+0xc` camera, `+0x10` vertex list, `+0x14` edge list, `+0x18` clip-edge list (`CcCSPoint`), `+0x1c…+0x28` plane in (sx, sy, rhw), `+0x2c…+0x38` camera-space plane, `+0x3c` corners made, `+0x40` u8 no plane (skip both plane tests; `CcClippingRect::CopyPlaneClippingTo` sets it) | `0x1004a128`: 0x10048940, base, 0x100487f0, 0x10048870, 0x100488f0 |
| `CcRectBuilder` | 0x14 (stack) | `+0xc` `CcClipWnd*` (`new 0x10`, starts inverted at ±FLT_MAX), `+0x10` result `CcClippingRect*` | `0x1004a144`: 0x10049310, base |
| `CcShapeBuilder` | 0x10 | `+0xc` `CcClippingShape*` | `0x1004a13c`: 0x10048f80, base |
| `CcPolyCounter` | 0x10 (stack) | `+0xc` triangle count; forwards to `next` if set | `0x1004a14c`: 0x10049460, base |

`CcClipWnd` = `{f32 x0, y0, x1, y1}`.

### What the port needs

1. **Camera**: left-handed view space (x right, y up, z forward). Horizontal FOV:
   `focal = (W/2)/tan(fov/2)`, same focal for y. Game: fov 70°, widening to 100° with speed
   (`70 + 0.01·v²`), near 0.01, far from the game (100 at start), window = whole screen,
   centre = its middle. If our viewport is wider than 4:3, keep the horizontal-FOV rule
   or derive it from the 640×480 vertical FOV; to decide.
2. **Depth**: the original depth is `1 − near/z` (infinite far). Use an infinite-far
   perspective matrix with near 0.01 (or reversed-Z float depth: with near = 0.01 a
   24-bit buffer loses precision, and the original had a 16/24-bit Z or W buffer). No
   depth bias: `material+0xc` is dead.
3. **Far clipping is geometric**: triangles are cut at the plane `z_cam = far`, except
   backdrop polygons. Use `gl_ClipDistance[0] = far − z_view` (disabled for the backdrop
   draw). Near/side clipping can be left to the GPU.
4. **Back-face culling for everything** (opaque, blended, portals): front =
   counter-clockwise as seen by the viewer in the engine's own coordinates. With the
   viewer's z-negation the on-screen image is unchanged, so `glEnable(GL_CULL_FACE)`,
   `glFrontFace(GL_CCW)` should match (inferred; check with one asymmetric mesh), and
   flip it while rendering a mirror.
5. **Object culling**: sphere `(origin in camera space, meshRadius·scale)` against
   `z ≥ −r`, `z − r ≤ far`, `|p| ≤ r + farCorner`, and the four side planes of the current
   clip rect. **LOD**: measure = camera-space **z / scale** of the object origin, not
   distance; ranges `[+0x14c, +0x150]`.
6. **Rooms and portals**: start at the camera's room (`SetPosAndTracePortals` moves it
   through the portal BSP), add the world room at the top level. For each visible,
   front-facing portal (depth < 5): clip its triangles by near/far/parent rect, take the
   screen bounding box → **this is a scissor rectangle** (`glScissor` = the original
   rect clip), skip if empty, render the target room with that rect (no backdrop, no
   world room), restore. Portal polygons are never drawn. Cull objects behind the portal
   with the rect's side planes.
7. **Order per room level** and GL state:

   | Pass | Depth func / write | Blend | Batch |
   |---|---|---|---|
   | backdrop | ALWAYS / on | material | per material, no far clip |
   | rooms behind portals | (recursive) | | |
   | mirror glass (type-1 portals, blended materials only) | ALWAYS / on | material | per triangle |
   | opaque | LEQUAL / on | material (normally 0) | per texture → material |
   | texture layers, projector shadows | LEQUAL / off | projector material | per projector |
   | sorted: blended polys, sprites, custom objects | LEQUAL / off | per item | per item, back to front by view z (polygons: average of 3 vertices) |
   | (after all rooms) lens flares/stars | off / off | material | per light |

   Blending: the viewer's alpha test at 0.5 should become blend modes by `material+4`
   (1 = `ONE_MINUS_DST_COLOR, ONE`; 2 = `ZERO, SRC_COLOR`; 3 = `SRC_ALPHA,
   ONE_MINUS_SRC_ALPHA`) with depth write off and sorting; blend-0 materials stay opaque
   even if the texture has alpha (whether the original then shows hard edges or fully
   opaque texels is a renderer question: D3D7 had no alpha test enabled per
   renderer-plugin.md).
8. **Backdrop**: objects whose mesh has flag `+0x109` (room list `+0xc`), moved to the
   camera position every frame by the game, drawn first with depth ALWAYS + write and no
   far clip. The game clears the screen only when there is no backdrop.
9. **Vertex colour**: material colour (or per-vertex colour from the polygon's colour
   source) × object tint `+0x154…`; texture × colour in the plugin. Flat vs Gouraud from
   material byte 0 (GL: `flat` qualifier plus `glProvokingVertex(GL_FIRST_VERTEX_CONVENTION)`, since D3D7 flat shading
   uses the first vertex).
10. **Mirrors** (portal type 1): reflect the camera about the portal's local XY plane,
    flip winding, render the target room with backdrop and world room, then draw blended
    mirror glass with depth ALWAYS + write. Objects with `+0x134 == 1` are hidden in
    mirrors, `== 2` only appear in mirrors. Whether PickUp Express uses any is unknown.

### Open questions

- `material+4 == 4`: `CcObjPolygon::Render` calls the colour source's slot 1 instead of
  slot 0 (0x10017dea), but the plugin only knows blend modes 0–3. (See the objects section.)
- ~~Does any `.ccf` contain type-1 (mirror) portals?~~ No: on all five extracted discs
  (166 files) objects have portal type −1 (16,051) or 0 (3,262), and every mesh has
  mirror mode `0xF0A0` = 0 (19,313).
- ~~The portal-visibility fallback reads an uninitialised stack slot when the counter is 0
  (0x1001a6a1)~~: no, the slot is set to 0 for each portal (0x1001a515; step 4.5.7.2).
- `AddVisibleObjectsToRenderList(room, …, portal)` walks the list from that portal on
  (link `+0x104`) and stops at the first visible portal, so an invisible portal can make
  the loop use a later portal's visibility while building the earlier portal's rect
  (quirk; effect probably nil because the rect comes out empty).
- Backdrop polygons with a blending material would be in the sorted list when the portal
  pass starts and would enlarge the first portal rect, then be dropped (quirk;
  matters only if the backdrop has blended parts).
- Nothing sets the `DiscardPoly` filter (`CcPolyProcess+8`) in the camera path; who uses
  it? `CcClippingShape`/`CcShapeBuilder` look unused: confirm by checking `Pickup.exe`
  and the plugins for imports.
- Camera fields `+0x910`, `+0x958`, `+0x91d` have no reader found in `Cc.dll`.
- What `device->Clear()` clears (target and Z?) in `gtDirect3D`, which decides whether the
  backdrop really replaces the Z clear.
- The device floats `+0x24…+0x30` that `Pickup.exe` passes to `SetWindow` (screen rect,
  inferred).
- Lens-effect occlusion (`CcLensEffect::GetWBufferValue`) reads the depth buffer?
  (See the lights section.)

## World, rooms, portals and BSP

Static analysis of the PT-BR `Cc.dll` (decompiled sources in `analysis/cc-dll/functions/`,
disassembly with `llvm-objdump`, exported vftables with `tools/re/gtdevice.py vftable`).
Data checks ran `tools/ccf.py` over the disc towns (Country, Downtown, Docks, Chinatown)
from throwaway scripts kept outside the repo. Addresses are `Cc.dll` unless they say `Pickup.exe`.
Anything marked *(inferred)* is not proven by code.

### Overview

```
global list of worlds (DAT_10120650, links world+0x50/+0x54)
CcWorld  (is-a CcRoom, room id 0, size 0x7c)
 ├─ its own CcRoom part: objects, nulls, lights, static BSP, portal BSP   (the file's first 0x1100 room)
 ├─ +0x58 rooms ── CcRoom (0x50) ── CcRoom ── …      doubly linked via room+0x24 (next) / +0x28 (prev)
 │                  ├─ +0x04 CcObjectContainer (7 list heads, see below)
 │                  ├─ +0x30 lights   (CcLight, next at light+0x108)
 │                  ├─ +0x34 projectors (CcProjector)
 │                  ├─ +0x3c static BSP  = chain of CcBspTree (tree+4 = next tree)
 │                  └─ +0x40 portal BSP  = chain of CcBspTree
 ├─ +0x5c blueprints (CcBlueprint, links +8/+0xc)   templates, not in any room
 ├─ +0x60 materials, +0x64 lens flares, +0x68 sprite templates, +0x70 CcListVertex, +0x74 ?
 └─ +0x78 loaded scenes (CcLoadedScene, one per LoadScene call): name/ref lookup tables

CcObjectContainer (at room+4), every list is intrusive and head-inserted:
 +0x00 (room+0x04) objects that have a dynamic BSP   singly linked via obj+0x10c
 +0x04 (room+0x08) normal objects                     obj+0x104 next / +0x108 prev
 +0x08 (room+0x0c) backdrop objects (mesh flag 0x109) same links
 +0x0c (room+0x10) portal objects   (mesh flag 0x10a) same links
 +0x10 (room+0x14) sprites          sprite+0x30 / +0x34
 +0x14 (room+0x18) custom objects   +0x104 / +0x108, room at +0x10c
 +0x18 (room+0x1c) nulls            null+0x104 / +0x108
```

Ownership and containers:

- **Everything is an intrusive linked list**, no arrays, except per-object polygon/vertex arrays
  (`obj+0x13c`, `obj+0x140`). New items are inserted at the head. All lookups (by name,
  by reference, by id) are linear scans.
- The world owns rooms (`~CcWorld` 0x10011800 deletes the room list, blueprints, flares,
  materials, loaded scenes). A room owns its lists (`~CcObjectContainer` 0x1000da90 deletes
  each list; `~CcRoom` 0x10011420 deletes lights, projectors, both BSP chains). The world
  itself is **not** in its `+0x58` room list (`GetFirstRoom` 0x10011ab0 returns `+0x58`,
  the world ctor 0x10011770 sets `world+0x2c = this`, `+0x6c = 1`).
- **Which list an object goes into is decided by its mesh**, in `CcObject::Link` (0x10015e40):
  mesh `+0x10a` (portal, set by `CcMesh::SetPortal` 0x10013500) → `room+0x10`;
  else mesh `+0x109` (backdrop, `CcMesh::SetBackdrop`) → `room+0xc`; else `room+8`. If the
  object has a dynamic BSP (`obj+0x144`), it is also pushed on `room+4`. These mesh flags are
  the `.ccf` mesh blueprint flags: **flag B = portal (`+0x10a`), flag A = backdrop (`+0x109`)**.
- **An object knows its room through `node+0xf4`** (`CcSrtNode::GetRoom` 0x1000f680). Changing
  room is `SetRoom(room, recurse)` (vftable slot 1): `CcObject::SetRoom` (0x10015df0)
  unlinks from the old room's list and links into the new one; `CcNull::SetRoom`
  (0x10010b00) does the same for the null list; the base version just stores `+0xf4`. With
  `recurse` it calls `SetRoom` on every child node.
- Nothing in `Cc.dll` moves objects between rooms on its own. Room tracking is driven by the
  caller through position tracing: `CcPosition::SetPosAndTracePortals` (0x1000dd90),
  `CcCamera::SetPosAndTracePortals` (0x10019400), `CcRoom::TracePortals` (0x1001c470),
  `CcSrtNode::TraceRoomFromRoot` (0x1000e7b0); see Portals. `Pickup.exe` keeps each
  vehicle's room in a `CcPosition` and calls `SetPosAndTracePortals` with a node's world
  position every physics step (`Pickup.exe` 0x4390f0, also 0x405370); the camera uses
  `CcCamera::SetPosAndTracePortals` (`Pickup.exe` 0x43a2b0).
- Room ids: the world is 0; `CcRoom(CcWorld*)` (0x100113b0) takes `world+0x6c` and
  increments it, so ids follow creation order. `Pickup.exe` uses `GetRoomId` /
  `GetRoomById` (0x40fcc0, 0x41d470, 0x433890) *(inferred: to store rooms as integers)*.
- `Pickup.exe` calls `LoadScene` on the world itself (`FUN_0042d500`, `this = world+0x15c`
  field of its game object), and creates one extra `CcRoom(world)` with its own
  `operator new(0x50)` to hold instanced blueprints (0x42d500 line ~150) *(inferred: the
  vehicle/menu room)*.

Rendering use of the room structure (owned by the camera report; only the room side here),
`CcCamera::RenderRoom` (0x1001a210):

1. If called at the top level (or through a mirror) the world is chained after the room
   through the scratch link `room+0x38`, so **world objects are only drawn at the top level**.
2. Backdrop objects (`room+0xc`) of the room chain are added first, only when the `param_3`
   flag is set (top level and mirrors).
3. For each portal object (`room+0x10`) whose destination is not the current room, at
   recursion depth < 5: its polygons are rendered into a `CcRectBuilder` shape
   (`CcObjPolygon::RenderToShape`) to get the screen area of the portal; if any polygon
   survives, `RenderRoom(portalRoom, thatClip, …, depth+1)` draws the room behind it first.
4. Then normal objects (`room+8`, and the world's when chained), custom objects (`+0x18`)
   and sprites (`+0x14`) of the current room are drawn over it. Lights come from the room
   chain (`AddVisibleLights` 0x1001b310), projectors from `room+0x34`.

So rooms are culled only by portal visibility, never by the BSP (the render path does not
read `room+0x3c`/`+0x40`; only `CcRoom::CreateStaticBsp`, `PhLine`, `PhSphere`, `PhOBB` do).

### Portals

**Geometry.** A portal is an ordinary `CcObject` whose mesh has the portal flag (`.ccf`
mesh flag B), with `obj+0x130 = CC_PORTALTYPE` and `obj+0x12c = destination room`
(`SetPortalType` 0x10015d00, `SetPortalRoom` 0x10015cf0). On the disc every portal is a
planar quad of **two triangles** (Country: 38 portals, 76 portal-BSP polygons), lying in the
object's local **XY plane** with the normal along local **+Z** *(inferred from
`ClearPosFromPortals`, which tests the point against the triangles in local x/y only)*.

`CC_PORTALTYPE` (`obj+0x130`):

| Value | Meaning | Evidence |
|---|---|---|
| `0xFFFFFFFF` | not a portal (ctor default) | `CcObject::ResetMembers` 0x10015970; `CcObjPolygon::GetPortalType` 0x10017300 returns -1 when the mesh has no portal flag |
| 0 | room portal | `PhLine::GetPortalBspCollision` only follows type 0; `CreatePortalBsp` only takes type 0 |
| 1 | **mirror** *(inferred)* | `RenderRoom` (0x1001a210) reflects the camera matrix and position across the portal plane, toggles the winding flag `cam+0x91c` and sets `cam+0x91e` "in mirror" before recursing. Objects with render mode `obj+0x134 == 1` are skipped in mirrors, `== 2` only drawn in mirrors (`AddVisibleObjectsToRenderList` 0x1001b640). No type-1 object exists on the disc |

**Linking two rooms.** A portal lives in its source room (`room+0x10` list and the source
room's portal BSP) and names its destination with `obj+0x12c`. Links are one-way; the disc
always has the reverse portal in the destination room (Country 38/38, Docks 150/150 portals
have a reverse). **The BSP normal of a portal triangle points into the destination room**
(checked against room centroids: Country 76/76, Docks 299/307, the rest ambiguous).

**Portal BSP (`room+0x40`).** A BSP built only from the room's portal triangles.
`CcRoom::CreatePortalBsp` (0x1001c6a0) collects, from `room+0x10`, the objects that are
static (`+0x166`), collidable (`+0x167`) and of portal type 0, adds their world-space
triangles to a `CcBspPolyList` (`CcObject::AddToBspList` 0x1001dfd0) and builds the tree.
It exists so that a segment can be tested against just the portals of one room quickly,
without the room's walls. On the disc it is **stored in the `.ccf`** (`0x1201`) and the game
never calls `CreatePortalBsp`/`CreateAllPortalBsp` (not imported by `Pickup.exe`).

**Point to room.** There is no "which room contains this point" query. A room is always
derived from a previous room plus a movement:

- `PhLine::GetPortalBspCollision` (0x100351e0), the core. Input: start `+0x14`, end
  `+0x20`, room `+0x2c`, follow flag `+0x30` (1 by default, `PhLine::PhLine` 0x10034d20).
  ```
  dir = end - start;  if dir == 0: return room
  best_t = FLT_MAX;  hit = false
  for tree in room.portalBsp chain: hit |= TraceBspNode(tree.root, 0, 1)
  if not hit or no polygon: return room
  if follow == 0: return hitPoly.object.portalRoom          # one hop only
  if hitPoly.object.portalType == 0 and hitPoly.object.visible (+0x165):
      return GetPortalBspCollision(start = start + best_t*dir, end, room = portalRoom)
  return room
  ```
  The recursion continues from the crossing point inside the destination room, so a long
  move can cross several rooms. Hits are one-sided (see BSP), which is why the reverse
  portal sitting on the same plane is not hit again.
- `CcRoom::TracePortals(from, to, float)` (0x1001c470): wrapper, returns the new room or
  NULL if it did not change. The float is unused.
- `CcPosition::SetPosAndTracePortals(pos, float)` (0x1000dd90): a `CcPosition` is
  `{CcCoord3d pos; CcRoom* room}`. If `room` is NULL it only stores `pos`; otherwise it
  traces old→new position in `room`, stores `pos`, and if the result differs it stores the
  new room and returns true. The float is unused.
- `CcCamera::SetPosAndTracePortals(pos, float)` (0x10019400): the same for the camera node.
  Without a room it only writes `pos` (local translation `+0x94`) and returns false.
  Otherwise it remembers the old world position, writes `pos`, clears the world and
  relation hashes (`+0x1c`, `+0x14`), recomputes the world position, and traces a `PhLine`
  from the old to the new position in `cam+0xf4` (`GetPortalBspCollision`); a different,
  non-null room is stored and gives true. The float is unused.
- `CcSrtNode::TraceRoomFromRoot` (0x1000e7b0): a root node returns `+0xf4`; a child asks its
  parent (recursively), then traces from the parent's world position to its own. No caller
  in `Cc.dll`, not imported by `Pickup.exe`.

**`CcRoom::ClearPosFromPortals(pos, radius)`** (0x1001c220), called by `CcCamera::Render`
(0x100195d0) with the near-plane half diagonal: for each portal object of the room, the
camera position is moved into the object's local space; if its local z is in
`[-radius/scale, 0]` (just in front of the portal plane, on the source side) and its local
x/y fall inside one of the portal triangles, the position is pushed back along the
portal's z axis to `z = -radius/scale`. This keeps the near plane from cutting through a
portal (and so from culling the room behind it).

### BSP

**Structures** (all sizes from `operator new` in the builders):

- `CcBspTree` (0xc): `{vftable, CcBspTree* next, CcBspNode* root}`. A room holds a
  **chain** of trees (each `0xF0C0` in a `0x1200`/`0x1201` list prepends one,
  `LoadScene` 0x10021d20). Queries loop over the chain.
- `CcBspNode` (0x28): `{vftable, CcBspNode* back(+4), CcBspNode* front(+8), CcCoord3d
  normal(+0xc), CcCoord3d point(+0x18), CcBspNodePoly* polys(+0x24)}`. Plane: `(p − point)·normal`.
  **Child `+4` is the negative side, `+8` the positive side** (`PhLine::TraceBspNode`
  0x10035380 descends into `+4` when the start distance is `< 0`; `CcBspPoly::Split`
  0x1001f6f0 puts an all-positive polygon in the list that becomes `+8`). The file stores
  `+4` first (what `ccf.md`/`tools/ccf.py` call "front" is the negative side).
- `CcBspNodePoly` (0x4c): one **whole original triangle** stored for ray tests:
  `{vftable, next(+4), areaNormal(+8) = e1 × (v2 − v0), unitNormal(+0x14), v0(+0x20),
  e1 = v1 − v0 (+0x2c), e2 = v2 − v1 (+0x38), CcObjPolygon* (+0x44), +0x48 (always 0 when
  loaded)}`. Verified on the disc: all 27,234 Country node polygons satisfy
  `areaNormal = e1 × (e1 + e2)` and `unitNormal = normalize(areaNormal)`, and every node's
  plane equals its first polygon's plane (node `normal` = unit normal, `point` = that
  triangle's `v0`). Every node has at least one polygon (its splitter), so the tree is a
  node-stored ("solid leaves are null") polygon BSP.
- `CcBspPoly` (0x48), build-time only: `{vftable, next, int nVerts, CcCoord3d* verts,
  CcObjPolygon*, ?(+0x14), unitNormal(+0x18), v0(+0x24), e1(+0x30), e2(+0x3c)}` plus the
  clipped vertex array (`CcBspPoly::CcBspPoly` 0x1001ec00). `CcBspPolyList` (0xc):
  `{vftable, int count, CcBspPoly* head}`.

**Normals and sidedness.** The engine's normal is `normalize((v1 − v0) × (v2 − v0))`, which
for this data points **away from the visible face** (Country: 8,221 horizontal polygons
with normal −Y, 491 with +Y, so ground normals point down). The line test accepts a polygon
only if the segment goes from the negative to the positive side (`n·dir ≥ 0`, start at
`≤ 1e-6`, end at `≥ −1e-6`; `TraceBspNode` 0x10035380). In plain terms: **a line hits only
the visible side of a surface**, and passes through a portal only toward its destination.

*Check against the original (2026-11-29):* on the 446,042 AI-graph segments of the 11 town
scenes, `src/engine`'s `LineTest::hits` differs from the original `Cc.dll`'s
`PhLine::GetBspCollision` (pc24) on 43 (0.01%; segments touching portal planes or polygon
edges exactly), while `src/cc`'s port matches the original on all of them
([cc-replacement.md](../port/cc-replacement.md#64-bit-native-build-2026-11-29)).

**Building** (`CcBspPolyList::CreateBspTree` 0x1001ef80, tool-side): for each candidate
splitter count, over the other polygons, `front`, `back` and spanning (`+1` to both) with
a 1e-6 epsilon; pick the maximum of `(2 − (front+back)/n) · (2 − |front − back|/n)`; make a
node from its plane; coplanar polygons become node polygons; others are split
(`CcBspPoly::Split`) into the two child lists; recurse. Split pieces keep the original
triangle's `v0/e1/e2`, so one source triangle can appear in many nodes (Country has
14,656 mesh triangles but 27,234 node polygons). Building happens only in
`CreateStaticBsp`/`CreatePortalBsp`/`CreateDynamicBsp`, which the game never calls: **the
game uses the BSPs stored in the `.ccf`** (rooms `0x1200`/`0x1201`/`0xF0C0`, objects
`0x4101`). `Pickup.exe` imports none of the builders. The progress strings
("Creating BSP: Finding best split", "Building Polygon List for Object/Portal", "Building
BSP Tree", 0x10058278 etc.) belong to the exporter path.

**Which BSPs exist:**

| BSP | Field | Contents (when built by `Cc.dll`) | On the disc |
|---|---|---|---|
| static | `room+0x3c` | `CcRoom::CreateStaticBsp` (0x1001c4d0, vftable slot 0): static + collidable objects of `room+8` **and the portal objects of `room+0x10`**, in world space. `CcWorld::CreateStaticBsp` (0x10012240) instead merges the world's and every room's `room+8` objects | 1 tree per room with geometry; portal triangles are included (Country: 830 portal node polygons in static trees) |
| portal | `room+0x40` | portal objects only (see Portals) | 1 tree per room with portals |
| dynamic | `obj+0x144` | `CcObject::CreateDynamicBsp` (0x10016ac0, vftable slot 4): the mesh triangles in **object-local** space; enabled by `obj+0x164` | none in the towns (every object has `0xF0B0 = 1`, static), and the game builds none at run time ([cc-replacement.md](../port/cc-replacement.md#loading-a-town-in-the-test)) |

`CcRoom::CreateDynamicBsp` (0x1001c660) builds dynamic BSPs for non-static collidable
objects of `room+8`; `CcRoom::Freeze` (0x1001c760) deletes them, marks the objects static,
clears `room+4` and rebuilds the static BSP.

**Uses** (no rendering use found):

- `PhLine::GetBspCollision` (0x10034d40): segment vs. the room's static BSP chain, then
  (if `line+0x31`) every object on `room+4` whose dynamic BSP is enabled and whose
  bounding sphere touches the segment, with the segment moved into object space
  (`line+0x10 = &obj->worldSRT`, used to rotate the hit normal back). Keeps the nearest hit
  (`+0x34` t, `+0x3c` normal, `+0x48` `CcObjPolygon*`). If the nearest hit is a visible
  type-0 portal and `+0x30` is set, it continues in the destination room from the hit
  point and rescales t; if nothing is hit behind the portal it returns false. No `.ccf`
  on the disc has a dynamic BSP (`0x4101`), and the game builds none at run time (traced
  2026-11-29: `Pickup.exe`'s imports of `CreateDynamicBsp` and the others are only
  inherited vftable entries; see [cc-replacement.md](../port/cc-replacement.md)). This is the line-of-sight test `Pickup.exe` uses for the AI graph
  ([markers.md](../formats/markers.md)).
- `PhSphere::GetBspCollision` (0x10033970) and `PhOBB::GetBspCollision` (0x10035a00): same
  BSPs, but over a `PhCollidedRoom` work list (rooms reached through portals); belongs to the
  physics report.
- `PhLine::GetPortalBspCollision`: portal BSP only (room tracking, above).

**`TraceBspNode` in detail** (0x10035380; ported literally in `src/engine/line_test.cpp`).
For the segment S → E (D = E − S) and the part `[ta, tb]` a node covers: `d0`, `d1` = the
signed distances of S and E to the node plane, `tm = d0 / (d0 − d1)` from the **whole**
segment. If `ta ≤ tm`, recurse into the child on S's side (negative if `d0 < 0`) over
`[ta, min(tm, tb)]`. If the segment crosses or touches the plane (`|d| < 1e-6`) and `tm` is
nearer than the best hit: test the node's polygons in order: `N·D ≥ 0`, S at most 1e-6 in
front and E more than −1e-6 behind (distances from the **node** point along the polygon's
normal), and three edge tests on the infinite line (`c = edge × D`, signs of `c·(v0 − S)`
against the opposite vertex). The first polygon that passes sets the hit at `t = tm` with
the node's normal. Then, if `tm < tb`, recurse into the child on E's side over
`[max(tm, ta), tb]`. Because node polygons are whole source triangles, this differs from a
brute-force test over all polygons on a few segments (0–8 of 4,970–96,410 per town).

### Scene graph

`CcSrtNode` (0xf8, vftable 0x1004a1c0) is the base of every placed thing:
`CcNamedSrtNode` (0x100, + `CcName`) → `CcObject` (0x16c), `CcNull` (0x118), `CcMesh`,
`CcLight` (0x178), `CcCamera`. Rooms and the world are not nodes.

- **Hierarchy**: `+4 parent`, `+8 first child`, `+0xc next sibling`, `+0x10 previous
  sibling`; children are head-inserted. `SetParent` (0x1000e9c0) **keeps the world
  transform**: it unlinks, relinks, then rewrites the local rotation/translation as the old
  world transform expressed in the new parent's space (`CcMatrixRot::ConvertToBase` and
  `(Tw − Tp)·Rpᵀ·invScale`). `LinkAsChildOf` (0x1000feb0) relinks without touching the
  transform. Deleting a node reparents its children to its parent the same way
  (`~CcSrtNode` 0x1000e270). `NewParent` (slot 17, empty in the base) is a hook called with
  the old parent and then 0 on every relink.
- **Local transform**: translation `+0x94`, rotation in one of three forms selected by
  `+0x90`: 0 = matrix `+0xa0` (`SetMatrixRotation` 0x1000f2f0), 1 = axis rotation `+0xd0`
  (`SetAxisRotation`; `CcMatrixRot::FromAxisRot`), 2 = quaternion `+0xe0`
  (`SetQuatRotation`; `FromQuat`), scale `+0xcc` (1.0). This explains the `.ccf` rotation
  chunk `0xF070`: the 3-float form is **mode 1 (`CcAxisRot`)**, the matrix form mode 0
  (`FUN_10024b00`).
- **`CcMatrixRot` (0x2c)** = 9 floats, row-major, + `+0x24` scale + `+0x28` inverse scale
  (both 1.0 after `Reset` 0x10026d50). **`CcSRT` (0x38)** = `CcMatrixRot` + translation at
  `+0x2c`.
- **World transform**: `+0x58` `CcSRT` (rotation `+0x58`, translation `+0x84`), computed
  lazily by `GetWorldRelation` (0x1000ef20):
  ```
  if parent: parent.GetWorldRelation()
             if this.parentHash(+0x18) == parent.hash(+0x1c) and this.hash != 0: return
             this.parentHash = parent.hash
  elif this.hash != 0: return
  R = local rotation (matrix / from axis / from quat, with local scale)
  if no parent: world.R = R, world.T = localT
  else:         world.T = localT·parent.R + parent.T      (row vectors)
                world.R = R·parent.R;  scale, invScale multiply
  hash(+0x1c) = Σ int-bits(world matrix and translation) × primes   (CalcHashValue 0x1000e530)
  ```
  The **hash doubles as the dirty flag**: `NotifyChange` (0x1000e520) zeroes `+0x1c` and
  `+0x14`; children notice a changed parent through the hash. World point:
  `p_world = v·R + T` (`CcObject::AddToBspList` 0x1001dfd0), matching `ccf.md`. Parent scale
  is not applied to the child translation; scale is 1.0 everywhere on the disc.
- **Relative transform cache**: `+0x20` `CcSRT` = this node in another node's space,
  `GetNodeRelation(other)` (0x1000ec50), valid while `+0x14 == other.hash`. The renderer uses
  it for object-in-camera space.
- `+0xf0` byte: 1 = do not propagate recursive calls (`Hide`, `SetVampireMode` …) to
  children. Set to 1 by the ctor, cleared on a blueprint node that receives children
  (`LoadScene` blueprint parenting) and on blueprint instances (`MakeInstance`).
- `CcPosNode` (0x24, not a `CcSrtNode`): a point attached to a node: `{CcSrtNode* parent,
  int relHash, int parentHash, CcCoord3d world(+0xc), CcCoord3d local(+0x18)}`
  (`GetWorldRelation` 0x1001e5c0, `SetParent` 0x1001e660 keeps the world position). Sprites
  embed one at `sprite+0xc`.
- `CcPosition` (0x10): `{CcCoord3d pos; CcRoom* room}`; ctor 0x10027e40 only zeroes `room`.

**Blueprints.** A `CcBlueprint` (0x20, vftable 0x1004a3a0) wraps one template node that is
not in any room: `+0x14` mesh, `+0x18` null or `+0x1c` light (`GetNode` 0x1001e9b0 returns
the first non-null), and is linked into `world+0x5c`. Created by `CcMesh::AddToWorld` +
`GetBlueprint` (slot 18), `CcNull::MakeBlueprint` (0x10010bb0, refuses a null that has a
room) and `CcLight::MakeBlueprint`. A null/light that is a template has `+0x10c` = its
blueprint, and `AddToRoom` then clones instead of moving it.

`CcBlueprint::MakeInstance(room, recursive)` (0x1001e9f0):
```
mesh  → tmp = CcObject(); tmp.SetMesh(mesh); inst = tmp.AddToRoom(room)   (new 0x16c object)
null  → inst = CcNull::Clone(null, room)
light → inst = CcLight::Clone(light, room)
if recursive:
    for child in templateNode.children:
        inst.+0xf0 = 0
        b = child.GetBlueprint()          (vftable slot 18)
        if b: c = b.MakeInstance(room, true); c.SetParent(inst)
return inst
```
`SetMesh` (0x10015f90) copies the mesh's world transform into the object's local
transform, so an instance starts at the template pose relative to its new parent. The game
instances vehicles, packages and markers this way (`Pickup.exe` 0x42ae40, 0x42b970,
0x42d500, 0x430980, …).

### Loading

`CcRoom::LoadScene(file, textures, flags, callback)` (0x10021d20) creates a
`CcLoadedScene` (0x2c, linked into `world+0x78`) and fills runtime objects directly; the
`CcLoaded*` records (0x18 each) only map file references and names to the runtime objects.
Chunk ids are those of [ccf.md](../formats/ccf.md).

| Chunk | Runtime result |
|---|---|
| `0x1000`, first `0x1100` | **always the world** (`this->world`, `room+0x2c`), whatever room `LoadScene` was called on. Name copied to the world only with flag `0x4000`. `CcLoadedRoom(scene, world, ref)` |
| later `0x1100` | `CcWorld::GetRoomByName` (0x10011b00), else `CcWorld::CreateRoom` (0x10011a90, `new 0x50`) + name: **rooms with the same name in several files merge** |
| `0x1200` / `0xF0C0` in a room | each tree prepended to `room+0x3c` (`FUN_10024ed0` reads a node, `FUN_10024fe0` a node polygon) |
| `0x1201` | each tree prepended to `room+0x40` |
| `0x2100` | `CcMaterial` + `CcLoadedMaterial` |
| `0x3100` mesh | a stack `CcMesh` is filled, then `CcMesh::AddToWorld` (copy into the world) → `CcLoadedMesh` + `CcLoadedBlueprint` (via slot 18 `GetBlueprint`) |
| `0x4200` / `0x4300` blueprint | `new CcNull(0x118)` / `new CcLight(0x178)` + `MakeBlueprint` + `CcLoadedBlueprint` |
| end of `0x3000` | parent refs resolved with `GetBlueprintByReference`: `child.node.SetParent(parent.node)`, `parent.node.+0xf0 = 0` |
| `0x4100` object | mesh by ref (unresolved → object skipped); stack object + `SetMesh` + `AddToRoom(roomByRef or the loading room)` (`new 0x16c`); then u8 → `+0x165` visible, portal type → `+0x130`, portal room → `+0x12c`, SRT, `0x4101` trees → `+0x144` (then `SetRoom(world)`+`SetRoom(room)` to get onto the dynamic list `room+4`), `0xF0B0` → `+0x166` static, `0xF0B1` → `+0x167` collidable |
| `0x4200` / `0x4300` instance | stack node → `CcNull::AddToRoom` / `CcLight::AddToRoom` (copies to the heap) + `CcLoadedNull` / `CcLoadedLight` |
| end of `0x4000` | parent refs resolved with `GetSrtNodeByReference` (searches nulls, objects, lights, meshes) + `SetParent` |
| end of file | "Post Processing BSP Tree": every node polygon gets `+0x44 = GetObjectByReference(objRef)->GetPolygon(index)` (pending list at `DAT_10120694`, entries `{next, nodePoly, index, objRef}`) |

Notes:

- Parent links are deferred through a temporary list (`DAT_10120690`, entries
  `{next, childRef, parentRef}`) because a child can precede its parent in the file.
- Object refs in BSP polygons resolve **only within the same file** (`GetObjectByReference`
  on this `CcLoadedScene`).
- Load flags (decompiled checks agree with `ccf.md`): `0x8` OptimizeMaterials; `0x20` skip
  rooms; `0x40` skip blueprints and objects; `0x80` only meshes with flag A or B; `0x100` /
  `0x200` skip meshes with flag B / A; `0x400`|`0x2000` skip objects, `0x1000`|`0x2000` skip
  nulls, `0x800`|`0x2000` skip lights; `0x4000` name the world. **`0x8000`** (disassembly
  0x10024838–0x10024859): for an object without `0xF0B0` (not static) it calls the
  **mesh's** slot 4, i.e. `CcSrtNode::CreateDynamicBsp(true)` on the template mesh, which
  only recurses into the mesh's child nodes. *(inferred: intended to build the object's
  dynamic BSP; as compiled it does nothing useful.)* No disc object is non-static anyway.
- `CcLoadedEntity` records sit in per-type lists of the scene: `+0xc` meshes, `+0x10`
  objects, `+0x14` materials, `+0x18` rooms, `+0x1c` nulls, `+0x20` lights, `+0x24`
  blueprints. Each runtime object points back to its record (`node+0x100`, `room+0x20`,
  `material+0x10`, `blueprint+4`), so `GetNextRoom(r)` walks `r+0x20 → record.next`.
  `Get*ByName(name[, prefix])` compares `CcName` name (and prefix); `Get*ByReference(ref)`
  compares the file ref (`record+0x10`). `~CcLoadedScene` (0x1001ccb0) frees only the
  records; runtime objects stay in the world.

### Class layouts

Exported vftables (one slot each unless listed): `CcSrtNode` 0x1004a1c0 (18 slots),
`CcNamedSrtNode` 0x1004a208 (19), `CcNull` 0x1004a4d0, `CcObject` 0x1004a520, `CcMesh`
0x1004a458, `CcRoom` 0x1004a450 (slot 0 `CreateStaticBsp` 0x1001c4d0), `CcWorld`
0x1004a454 (slot 0 `CcWorld::CreateStaticBsp` 0x10012240), `CcBlueprint` 0x1004a3a0,
`CcBspTree` 0x1004a37c, `CcBspNode` 0x1004a380, `CcBspNodePoly` 0x1004a384,
`CcBspPolyList` 0x1004a388, `CcBspPoly` 0x1004a38c (the BSP ones hold only the
deleting destructor *(inferred)*).

`CcSrtNode` slots (from `gtdevice.py vftable`): 0 deleting dtor, 1 `SetRoom(room,bool)`,
2 `Hide`, 3 `Unhide`, 4 `CreateDynamicBsp(bool)`, 5 `EnableDynamicBsp`, 6
`DisableDynamicBsp`, 7 `CreateLoadedEntity`, 8 `Duplicate`, 9 `CalcBox(a,b,bool)`, 10
`CalcBox(a,bool)`, 11 `IsObject`, 12 `IsNull`, 13 `IsLight` (11–13 share one body in the
base; assignment from which class overrides which slot), 14 `SetVampireMode`, 15
`SetObjectID`, 16 `SetAmbience`, 17 `NewParent`; `CcNamedSrtNode` adds 18 `GetBlueprint`.

#### `CcSrtNode` (0xf8)

| Offset | Type | Meaning | Evidence |
|---|---|---|---|
| 0x00 | vftable* | 0x1004a1c0 | ctor 0x1000e120 |
| 0x04 | CcSrtNode* | parent | `SetParent` 0x1000e9c0 |
| 0x08 | CcSrtNode* | first child | same |
| 0x0c | CcSrtNode* | next sibling | same |
| 0x10 | CcSrtNode* | previous sibling | same |
| 0x14 | int | hash of the node `+0x20` is relative to | `GetNodeRelation` 0x1000ec50 |
| 0x18 | int | parent hash at last world update | `GetWorldRelation` 0x1000ef20 |
| 0x1c | int | world hash; 0 = dirty | `CalcHashValue` 0x1000e530, `NotifyChange` 0x1000e520 |
| 0x20 | CcSRT (0x38) | transform relative to another node | `GetNodeRelation` |
| 0x58 | CcSRT (0x38) | world transform (rotation 0x58, scale 0x7c, inverse scale 0x80, translation 0x84) | `GetWorldRelation`, `InheritParentSRT` 0x10028270 |
| 0x90 | int | rotation mode 0 matrix / 1 axis / 2 quaternion | `SetMatrixRotation` 0x1000f2f0 … |
| 0x94 | CcCoord3d | local translation | `GetWorldRelation` |
| 0xa0 | CcMatrixRot (0x2c) | local rotation matrix | same |
| 0xcc | float | local scale (1.0) | ctor |
| 0xd0 | CcAxisRot | local axis rotation | `SetAxisRotation` 0x1000f310 |
| 0xe0 | CcQuaternion | local quaternion (w first: `+0xe0 = 1.0`) | `SetQuatRotation` 0x1000f330 |
| 0xf0 | u8 | 1 = do not recurse into children | `CcObject::Hide` 0x10015d70, `MakeInstance` |
| 0xf4 | CcRoom* | room | `GetRoom` 0x1000f680 |

#### `CcNamedSrtNode` (0x100) and `CcNull` (0x118)

| Offset | Type | Meaning | Evidence |
|---|---|---|---|
| 0xf8 | CcName (8) | name + prefix | `CcNamedSrtNode` ctor 0x10010200 |
| 0x100 | CcLoadedEntity* | loaded-scene record (each subclass); a 4-byte `CcLoadableEntity` base (ctor 0x100483d0 zeroes it; conversions to it are null-checked) | `GetSrtNodeByReference` 0x1001d8b0 (`record+8 − 0x100`), `CcNull::CreateLoadedEntity` 0x10010f20 |
| 0x104 | CcNull* | next null in room (`room+0x1c`) | `CcNull::AttachToRoom` 0x100109b0, `GetNextNull` 0x10011720 |
| 0x108 | CcNull* | previous null | same |
| 0x10c | CcBlueprint* | set if this null is a template | `MakeBlueprint` 0x10010bb0, `AddToRoom` 0x100107f0 |
| 0x110 | u32 | user data size (`0x4210`) | `CcNull` ctor 0x100104b0, ccf.md |
| 0x114 | void* | user data | `~CcNull` 0x10010570 frees it |

#### `CcObject` (0x16c), world-related fields only

| Offset | Type | Meaning | Evidence |
|---|---|---|---|
| 0xf4 | CcRoom* | room | `Link` 0x10015e40 |
| 0x104 / 0x108 | CcObject* | next / previous in the room list chosen by mesh flags | `Link`, `Unlink` 0x10015ed0 |
| 0x10c | CcObject* | next on the room's dynamic-BSP list (`room+4`) | `Link` |
| 0x110 / 0x114 | CcObject* | next / previous instance of the same mesh (head `mesh+0x104`) | `AttachToRoom` 0x10016440 |
| 0x118 | CcMesh* | mesh | `SetMesh` 0x10015f90 |
| 0x11c | CcObject* | render list link | `RenderRoom` |
| 0x120 / 0x124 | CcAffectingLight* | this frame's lights; `+0x124` those with light `+0x130 != 0` | `AddAffectingLights` 0x1001bbb0 |
| 0x128 | CcAffectingProjector* | this frame's projectors (static objects only) | `AddAffectingProjectors` 0x1001bab0 |
| 0x148 | u8 | passed the camera's culling this frame (before the clip's test) | `AddVisibleObjectsToRenderList` 0x1001b640 |
| 0x12c | CcRoom* | portal destination room | `SetPortalRoom` 0x10015cf0, `CcObjPolygon::GetPortalRoom` 0x10017320 |
| 0x130 | CC_PORTALTYPE | −1 none, 0 portal, 1 mirror *(inferred)* | `SetPortalType` 0x10015d00, `ResetMembers` 0x10015970 |
| 0x134 | int | mirror render mode 0/1/2 (from mesh `+0x130`) | `AddVisibleObjectsToRenderList` 0x1001b640 |
| 0x138 | float | current radius = mesh radius (`+0x114`) × scale | `GetCurrentRadius` 0x1001bdf0 |
| 0x13c | void** | per-vertex records | `SetMesh` |
| 0x140 | CcObjPolygon** | per-polygon records (`poly+0xc` = object) | `SetMesh`, `AttachToRoom` |
| 0x144 | CcBspTree* | dynamic BSP (object space) | `CreateDynamicBsp` 0x10016ac0, `GetDynamicBsp` 0x1000f020 |
| 0x149, 0x14c, 0x150 | u8, float, float | LOD enabled, min, max distance *(inferred from defaults FLT_MIN/FLT_MAX and `0xF0D0`)* | `ResetMembers`, `SetMesh` |
| 0x164 | u8 | dynamic BSP enabled (default 1) | `Enable/DisableDynamicBsp` 0x10016c60/0x10016c30 |
| 0x165 | u8 | visible (`.ccf` object u8 flag) | `LoadScene`, `CcObjPolygon::GetObjectVisible` 0x10017330 |
| 0x166 | u8 | static (`0xF0B0`), default 0 | `LoadScene`, `CcRoom::Freeze` |
| 0x167 | u8 | collidable / goes into BSPs (`0xF0B1`), default 1 | `LoadScene`, `CreateStaticBsp` |

Disc: every Country object is static; visible+collidable 519, invisible+collidable 53
(invisible walls), visible+not collidable 31.

#### `CcRoom` (0x50)

| Offset | Type | Meaning | Evidence |
|---|---|---|---|
| 0x00 | vftable* | 0x1004a450 (slot 0 `CreateStaticBsp`) | ctor 0x100113b0 |
| 0x04 | CcObjectContainer (0x1c) | list heads, table below | `~CcRoom` 0x10011420 |
| 0x20 | CcLoadedEntity* | `CcLoadedRoom` record | `CcLoadedRoom` ctor 0x1001dbe0 |
| 0x24 | CcRoom* | next room (older) | ctor, `GetNextRoom` 0x10011740 |
| 0x28 | CcRoom* | previous room (newer) | ctor |
| 0x2c | CcWorld* | world (self for the world) | ctor, `GetWorld` 0x10011750 |
| 0x30 | CcLight* | lights (next at `light+0x108`) | `GetNextLight` 0x10011700 |
| 0x34 | CcProjector* | projectors | `~CcWorld`, `RenderRoom` |
| 0x38 | CcRoom* | scratch render chain (room → world) | `RenderRoom` 0x1001a210 |
| 0x3c | CcBspTree* | static BSP chain | `GetStaticBsp` 0x1000c0d0 |
| 0x40 | CcBspTree* | portal BSP chain | `GetPortalBsp` 0x1000c0e0 |
| 0x44 | int | room id | ctor, `GetRoomId` 0x10011760 |
| 0x48 | CcName (8) | name + prefix | ctor, `GetRoomByName` |

`GetNextRoom` and `GetPrevRoom` are one folded body that returns `+0x24`, so
**`GetPrevRoom` returns the next room** (a bug in the original, or identical code folded
by the linker).

#### `CcObjectContainer` (0x1c, at `room+4`)

| Offset | Room offset | List | Link fields | Evidence |
|---|---|---|---|---|
| 0x00 | 0x04 | objects with a dynamic BSP | `obj+0x10c` (singly) | `CcObject::Link`, `PhLine::GetBspCollision` |
| 0x04 | 0x08 | normal objects | `obj+0x104/+0x108` | `GetNextObject` 0x100116e0 |
| 0x08 | 0x0c | backdrop objects (mesh `+0x109`) | same | `Link`, `RenderRoom` |
| 0x0c | 0x10 | portal objects (mesh `+0x10a`) | same | `Link`, `CreatePortalBsp` |
| 0x10 | 0x14 | sprites | `sprite+0x30/+0x34` | `CcSprite::AddToRoom` 0x10015190 |
| 0x14 | 0x18 | custom objects | `+0x104/+0x108`, room `+0x10c` | `CcCustomObject::AddToRoom` 0x10014cf0 |
| 0x18 | 0x1c | nulls | `null+0x104/+0x108` | `CcNull::AttachToRoom` |

`~CcObjectContainer` (0x1000da90) deletes lists `+0x04…+0x18` but not `+0x00` (those
objects are also on `+0x04`).

#### `CcWorld` (0x7c, derives from `CcRoom`)

| Offset | Type | Meaning | Evidence |
|---|---|---|---|
| 0x00–0x4f | CcRoom | the world's own room part, vftable 0x1004a454, id 0 | ctor 0x10011770 |
| 0x50 / 0x54 | CcWorld* | next / previous world (head `DAT_10120650`; nothing else reads it) | ctor, dtor 0x10011800 |
| 0x58 | CcRoom* | room list (world not included) | `GetFirstRoom` 0x10011ab0 |
| 0x5c | CcBlueprint* | blueprints | `GetNextBlueprint` 0x10011ae0 |
| 0x60 | CcMaterial* | materials (next at `mat+0x14`) | `GetNextMaterial` 0x10011ac0 |
| 0x64 | CcLensFlare* | lens flares | dtor |
| 0x68 | CcSpriteTemplate* | sprite templates `{next, prev, world, CcMaterial*}`; the destructor deletes each with its material (`FUN_100119f0` is `CcMaterial`'s deleting destructor) | dtor, `CcSpriteTemplate` ctor 0x10014790 |
| 0x6c | int | next room id (starts at 1) | ctor, `CcRoom` ctor |
| 0x70 | CcListVertex* | general list of smoothing vertices (`CcListVertex` 0x20: x, y, z, next +0xc, prev +0x10, world +0x14, +0x18, +0x1c) | ctor 0x10013c10, `LinktoGeneral` 0x10013ca0 |
| 0x74 | CcListVertex* | temporary list of the same | `LinktoTemp` 0x10013d00 |
| 0x78 | CcLoadedScene* | loaded scenes | `CcLoadedScene` ctor 0x1001cc60 |

Size from the copy constructor 0x1000c1f0 (copies up to `+0x78`).

#### `CcBlueprint` (0x20)

| Offset | Type | Meaning | Evidence |
|---|---|---|---|
| 0x00 | vftable* | 0x1004a3a0 | ctor 0x1001e7c0 |
| 0x04 | CcLoadableEntity | back pointer to `CcLoadedBlueprint` | `CcLoadedBlueprint` ctor 0x1001ddc0 |
| 0x08 / 0x0c | CcBlueprint* | next / previous in `world+0x5c` | `Link` 0x1001e8f0 |
| 0x10 | CcWorld* | world | ctor |
| 0x14 / 0x18 / 0x1c | CcMesh* / CcNull* / CcLight* | template (one is set) | ctors 0x1001e7c0/0x1001e810/0x1001e860 |

#### BSP classes

| Class (size) | Offset | Type | Meaning | Evidence |
|---|---|---|---|---|
| `CcBspTree` (0xc) | 0x04 | CcBspTree* | next tree in the chain (deleted with it) | ctor 0x1001eac0, dtor 0x1001eae0 |
| | 0x08 | CcBspNode* | root | `CreatePortalBsp`, `LoadScene` |
| `CcBspNode` (0x28) | 0x04 | CcBspNode* | negative-side child (file: first) | `TraceBspNode` 0x10035380, `FUN_10024ed0` |
| | 0x08 | CcBspNode* | positive-side child | same |
| | 0x0c | CcCoord3d | plane unit normal | `CreateBspTree` 0x1001ef80 |
| | 0x18 | CcCoord3d | point on the plane (splitter `v0`) | same |
| | 0x24 | CcBspNodePoly* | coplanar polygons | `AddToNode` 0x1001f5f0 |
| `CcBspNodePoly` (0x4c) | 0x04 | CcBspNodePoly* | next | `AddToNode` |
| | 0x08 | CcCoord3d | `e1 × (v2 − v0)` (2 × area normal; unused by `PhLine`) | `AddToNode`, `FUN_100200e0` |
| | 0x14 | CcCoord3d | unit normal | `TraceBspNode` |
| | 0x20 | CcCoord3d | `v0` | same |
| | 0x2c | CcCoord3d | `e1 = v1 − v0` | same |
| | 0x38 | CcCoord3d | `e2 = v2 − v1` | same |
| | 0x44 | CcObjPolygon* | source polygon (file: polygon index + object ref) | `LoadScene` post-processing |
| | 0x48 | ? | copied from `CcBspPoly+0x14`, 0 when loaded | `AddToNode` |
| `CcBspPoly` (0x48) | 0x04 | CcBspPoly* | next in list | `AddToList` 0x1001f5d0 |
| | 0x08 / 0x0c | int / CcCoord3d* | vertex count / vertices (clipped) | ctor 0x1001ec00, `Split` |
| | 0x10 | CcObjPolygon* | source polygon | ctor |
| | 0x18, 0x24, 0x30, 0x3c | CcCoord3d | unit normal, `v0`, `e1`, `e2` | ctor |
| `CcBspPolyList` (0xc) | 0x04 / 0x08 | int / CcBspPoly* | count / head | `AddToList` |

#### `CcLoadedScene` (0x2c) and `CcLoadedEntity` (0x18)

| Class | Offset | Type | Meaning | Evidence |
|---|---|---|---|---|
| `CcLoadedScene` | 0x00 / 0x04 | CcLoadedScene* | next / previous in `world+0x78` | ctor 0x1001cc60 |
| | 0x08 | CcWorld* | world | ctor |
| | 0x0c, 0x10, 0x14, 0x18, 0x1c, 0x20, 0x24 | CcLoadedEntity* | meshes, objects, materials, rooms, nulls, lights, blueprints | the `Get*ByReference` functions 0x1001d230…0x1001d6e0, `CcLoaded*` ctors |
| | 0x28 | char* | file name (`_strdup`) | ctor |
| `CcLoadedEntity` | 0x00 | CcLoadedEntity* | previous record | `Link` 0x1001da20 |
| | 0x04 | CcLoadedEntity** | list head in the scene | `Link` |
| | 0x08 | void** | back-pointer slot in the runtime object | `CcLoadedRoom` ctor 0x1001dbe0 |
| | 0x0c | CcName* | name of the runtime object | same |
| | 0x10 | u32 | file reference | same |
| | 0x14 | CcLoadedEntity* | next record | `GetRoomByReference` 0x1001d480 |

#### `PhLine` (0x4c), fields used for portal tracing

Full layout and exact behaviour (ported bit for bit): [cc-replacement.md](../port/cc-replacement.md#phline-5-exports).

| Offset | Type | Meaning | Evidence |
|---|---|---|---|
| 0x00 | CcCoord3d | `end − start` | `GetPortalBspCollision` 0x100351e0 |
| 0x10 | CcSRT* | world transform (`obj+0x58`) of the object whose dynamic BSP is being traced, else 0; left set after the object loop | `GetBspCollision` 0x10034d40 |
| 0x14 / 0x20 | CcCoord3d | start / end | same |
| 0x2c | CcRoom* | room to start in | same |
| 0x30 | u8 | follow portals (default 1) | ctor 0x10034d20 |
| 0x31 | u8 | also test dynamic BSPs (default 1) | ctor, `GetBspCollision` |
| 0x34 | float | nearest hit t (0…1) | `TraceBspNode` |
| 0x3c | CcCoord3d | hit normal | same |
| 0x48 | CcObjPolygon* | hit polygon | same |

### What the port needs

1. **Room graph at load.** Map the `.ccf` rooms to runtime rooms in file order (first = world,
   id 0; others ids 1…n; same-named rooms in later files merge). Put each object in one of
   the room lists by its mesh flags (portal / backdrop / normal) and keep `portal_type`,
   `portal_room`, visible, static, collidable. Unresolved instance rooms go to the room
   `LoadScene` was called on (the game calls it on the world).
2. **Keep the stored BSPs.** Read `0x1200`/`0xF0C0` (static) and `0x1201` (portal) as
   chains of trees, child order negative-then-positive, node = `{normal, point}`, node
   polygon = `{area normal, unit normal, v0, e1, e2, polygon index, object ref}`. No BSP
   compiler is needed for the shipped data.
3. **Segment test** (`PhLine::TraceBspNode`): front-to-back descent with the node plane's
   t as the hit distance, one-sided acceptance (start on the negative side of the polygon
   normal, end on the positive side, `n·dir ≥ 0`), triangle containment with the edge
   tests on `v0/e1/e2`, nearest hit wins. Hitting a visible type-0 portal continues in the
   destination room from the hit point. This one function serves the AI graph line test
   ([markers.md](../formats/markers.md)), room tracking, and part of physics.
4. **Room tracking.** Every tracked thing (camera, each vehicle) keeps `{position, room}`
   and on each move traces old → new position against the current room's **portal** BSP
   (`GetPortalBspCollision`); switch room on a crossing, recursively. The initial room
   comes from the `.ccf` instance or from the game (`SetRoom`). There is no point-in-room
   lookup to fall back on, so a missed crossing leaves the object in the wrong room until
   it crosses back.
5. **Portal rendering** (fixes the viewer's "room/portal culling" gap, `docs/port/viewer.md`):
   start in the camera room; for each portal of the room (depth < 5, destination ≠
   current room) project its triangles, take their screen bounding rect intersected with
   the current clip rect, and if non-empty render the destination room inside that rect
   first; then draw the current room's objects. Backdrop objects and world objects only
   at the top level. Do not draw portal triangles themselves. Before rendering, push the
   camera out of any portal it is within near-plane distance of (`ClearPosFromPortals`).
6. **Transforms.** Row vectors, `world = local·parent`, translation `T = t·Rp + Tp`
   (no parent scale on translation; scale is 1.0 on the disc). The hash-as-dirty-flag
   scheme is an optimisation the port can replace with an explicit dirty flag.
7. **Blueprint instancing** as `MakeInstance`: an instance starts from the template's
   world pose (copied into its local transform by `SetMesh`), children instanced
   recursively and reparented with `SetParent` (which keeps world poses).

### Open questions

- Mirror portals (type 1) and render modes 1/2 are unused on the disc; their exact
  semantics are inferred from `RenderRoom` only.
- What `world+0x74` holds, and who fills it (`OptimizeMaterials` 0x1001cea0,
  `CcListVertex`?). (`world+0x68` is the list of sprite templates: step 4.5.6.)
- `CcBspNodePoly+0x48` and `CcBspPoly+0x14` are never non-zero in the paths read; purpose unknown.
- Scale handling: `CcMatrixRot+0x24/+0x28` are named scale/inverse scale here from `Reset`
  and their use as multipliers; with non-unit scale the parent translation path looks
  inconsistent. Irrelevant for the disc (scale 1.0), unverified.
- The `0x8000` load flag calls the mesh's `CreateDynamicBsp` instead of the object's; check
  whether any caller passes it (`Pickup.exe` passes 0 and `0x2000` per `ccf.md`).
- Room `Suburb` (Country) and `A`, `B`, `Downtown` (Downtown) have no BSP and the world
  room has none either; what they hold (nulls/lights only?) and how the game uses them
  is not checked.
- How `Pickup.exe` seeds the first room of the camera and vehicles (`CcCamera::SetRoom`
  calls at `Pickup.exe` 0x405e10, 0x43a2b0) is not traced here.
- `PhSphere`/`PhOBB` room flooding through `PhCollidedRoom` belongs to the physics report.

## Objects, meshes and materials

Static analysis of the PT-BR `Cc.dll` (decompiler output in `analysis/cc-dll/functions/`,
checked against `llvm-objdump` where the decompiler was unclear), plus disc statistics
computed with `tools/ccf.py` / `tools/gti.py` (scratch scripts, nothing written to the
repo). Addresses are `Cc.dll` unless marked. "(inferred)" = read from use, not from a
name. Camera/portal/BSP and light/projector internals are only touched where a mesh,
object or material reaches them.

### In short

- A **mesh** (`CcMesh`, blueprint) owns positions, per-corner UVs, per-corner paint and a
  material pointer per triangle. An **object** (`CcObject`) points at a shared mesh and
  owns only per-frame scratch arrays (`CcObjVertex`, `CcObjPolygon`). There is **one UV set**;
  extra UV sets exist only as runtime texture layers (projected decals).
- A **`CcMaterial` starts with a `GtMaterial`** (16 bytes): the engine passes the material
  pointer itself to `Begin` (`CcObjPolygon::PostSort` 0x10017290, `CcCamera::RenderRoom`
  0x1001a210). So `GtMaterial = {u8 gouraud; GT_ALPHA alpha; GtTexture* texture; float zbias}`,
  filled from chunks `0x2150` (gouraud, alpha), `0x2110` (texture) and `0x2153` (4th float).
- **Vertex colour** = paint colour (`0xF090`) if the triangle has paint, else material
  colour 1 (`0x2140`), always × the object's ambience (default 1). Alpha = `0x2140`'s float
  if unpainted, 1.0 if painted. **No runtime lighting** changes vertex colours: lights were
  baked into the paint by the editor (`CcWorld::VertexPaint`, not called by the game).
- **z mode is chosen by the pass, not by the material**: 1 for normal opaque geometry,
  2 for the backdrop mesh (and per-polygon special cases), 3 for anything blended (GT_ALPHA ≠ 0),
  texture layers, projector polys and sprites, 4 for lens flares and 2D.
- The engine **back-face culls on the CPU** (0x1001b000), **hides objects whose instance flag
  is 0**, and blends **only** GT_ALPHA 3; alpha textures on GT_ALPHA 0 materials are drawn
  opaque (gtDirect3D never enables alpha test). The viewer differs on all four points.

### Mesh data

Per mesh (`CcMesh`, 0x144 bytes, one per `0x3100` blueprint):

| Data | Runtime form | From `.ccf` | Evidence |
|---|---|---|---|
| Position | `CcVertex` +0..+8 (3 × f32, mesh-local) | `0x3110` → `0xF040` | loader 0x10021d20, `CcMesh::AddVertex` 0x100136e0 |
| Normal | `CcVertex` +0x10 → heap `float[3]` | `0x3110` → `0xF040` (2nd) | loader; **discarded and recomputed** by `RecalcVertexNormals` 0x10013870 when the mesh is finished (`SetBuildState(false)` 0x10013540), and only for vertices used by triangles whose material is gouraud **and** paint mode 1 |
| Vertex colour | `CcVertex` +0x14 → heap `float[3]` | `0x3110` → `0xF030` | loader; only read by `CcObjVertex::PrepAsVisible` 0x1000d300, which has no caller. **No vertex on the disc has one** (75,424 without, 60,171 with normal only) |
| Triangle | `CcPolygon` (0x20): indices +8/+0xc/+0x10, material +0x14, paint +0x18, mapping coords +4, own index +0x1c | `0x3120` | `CcPolygon::AddToMesh` 0x10013de0, `CcMesh::AddPolygon` 0x100137c0 |
| UVs | `CcMappingCoords` = 6 × f32 (u0 v0 u1 v1 u2 v2), allocated on first `SetMappingCoord` | `0x3120` → `0xF060` | 0x10013e90, 0x10013f00. Every textured triangle on the disc has UVs; untextured ones (3,308) have none |
| Paint | `CcPolyPaint*` object per triangle (below) | `0x3120` → `0xF090` | loader: kind 1 → `new(8) CcPolyPaintFlat`, 3 → `new(0x10) CcPolyPaintTri`, 4 → `new(0x34) CcPolyPaintTriF` |
| Plane, flags | **none stored**; the cull test computes the plane per frame | – | 0x1001b000 |
| Bounds | radius = max ‖v‖ of the local positions (sphere centred on the mesh origin) | – | `AddVertex`, `CalcSphere` 0x10013670 |
| Type | `CC_MESHTYPE` 0 normal, 1 backdrop (flag A), 2 portal (flag B) | `0x3100` u8, u8 | `GetType` 0x10013520, `SetBackdrop` 0x10013510, `SetPortal` 0x10013500. Flag A is set exactly on the 5 `Towns\*\backdrop.ccf` `layer0` meshes |
| LOD | +0x134 enabled, +0x138 min, +0x13c max | `0xF0D0` | loader; defaults FLT_MIN / FLT_MAX (0x100129e0) |
| Default visibility | +0x140 u8 (default 1) | `0xF0B2` | loader; copied to the object by `SetMesh` but then **overwritten by the instance flag** |
| Vampire mode | +0x130 | `0xF0A0` | `SetVampireMode` 0x10012d90 |

Build cycle: while `+0x108` (build state) is 1, vertices and triangles are linked lists
(`+0x120`/`+0x128` head/tail, `+0x11c`/`+0x124`). `CcMesh::AddToWorld` (0x100132b0) copies the
temporary loader mesh into a `new(0x144)` mesh, calls `SetBuildState(false)`, which turns
both lists into pointer arrays at `+0x128` (vertices) and `+0x124` (triangles) and recomputes
normals, then wraps the mesh in a `CcBlueprint` (`new(0x20)`, 0x1001e7c0).

**Sharing (blueprints).** `CcObject::SetMesh` (0x10015f90) refuses a mesh still in build state,
stores the mesh pointer (`+0x118`), copies the mesh's world transform into the object's local
SRT, and allocates per-object scratch: one `CcObjVertex` (0x1c) per vertex and one
`CcObjPolygon` (0x1c) per triangle. Geometry, UVs, paint and materials stay in the mesh and are
shared by every object made from it (`CcBlueprint::MakeInstance` 0x1001e9f0: new `CcObject` +
`SetMesh` + `AddToRoom`, recursively for children). In the town files every blueprint is
instanced exactly once; `Pickup.exe` instances the `General\*.ccf` blueprints itself.

### Materials

`CcMaterial`, 0x60 bytes (`operator new(0x60)` in `CcMaterial::AddToWorld` 0x1000d020 and
`CcSpriteTemplate::CcSpriteTemplate` 0x10014790). Defaults from the constructor 0x1000c990 /
`ResetMembers` 0x1000cdc0. Chunk mapping from `CcRoom::LoadScene` 0x10021d20 (material locals:
`local_5a0` = +0).

| Offset | Type | Default | Chunk / source | Meaning at draw time |
|---|---|---|---|---|
| +0x00 | u8 | 0 | `0x2150` **second** u8 (`!= 0`) | **gouraud**: `GtMaterial.gouraud` → `SHADEMODE` GOURAUD/FLAT; also copied into each `GtVertex` flag bytes (0x100174f0) |
| +0x04 | `GT_ALPHA` (u32) | 0 | `0x2150` u32 | **blend mode**. ≠ 0 → triangle goes to the depth-sorted list and is drawn with zmode 3 (0x1001b000, 0x10017290). Value 4 makes `Render` call `PaintPolyA` (alpha from paint, 0x100174f0) but the D3D `Begin` ignores modes > 3 (jump table guarded by `cmp eax,3; ja` at gtDirect3D 0x10003343). Disc: 0 or 3 only |
| +0x08 | `GtTexture*` | null | `0x2110` name → `GtTextureGroup::LoadTexture` | texture; null → untextured triangle (own render bucket). Decides whether UVs are used |
| +0x0c | f32 | 0 | `0x2153` 4th float (the `.ccm` "fifth column", 0 or 2) | added to `GtVertex.z` of the three vertices (0x10017fa4–0x10017fd0), but `CcPolyVertex::Project` (0x1000d700) later overwrites `GtVertex.z` with the camera z, and the plugins ignore `GtVertex.z` anyway. **No visible effect found** (inferred: an unfinished z-bias for decal surfaces such as bike paths) |
| +0x10 | `CcLoadedEntity*` | null | – | back-link to the `CcLoadedMaterial` (0x1001da40) |
| +0x14 / +0x18 / +0x1c | ptr | null | – | next / prev in the world's material list, owning `CcWorld*` (world+0x60 = head) (0x1000d200) |
| +0x20 | int | 0 | – | frame stamp (camera+0x94c) of the last time the material was put in a render bucket |
| +0x24 | `CcMaterial*` | – | – | next material in this frame's bucket (per texture or untextured) |
| +0x28 | `CcObjPolygon*` | – | – | head of this frame's triangle list for the material |
| +0x2c | `CcName` (8) | – | `0xF010` | name, prefix |
| +0x34 | f32 | 1.0 | `0x2140` f32 | **vertex alpha for unpainted triangles** (1.0 on the whole disc) |
| +0x38..+0x40 | f32 × 3 | 1, 1, 1 | `0x2140` colour 1 | **base colour**: vertex rgb of unpainted triangles; start colour of the light baker |
| +0x44..+0x4c | f32 × 3 | 1, 1, 1 | `0x2140` colour 2 | **light response**: only used by the light baker (`CcLight::PaintObject` 0x10007a10), never at draw time |
| +0x50 | u32 | 0 | `0x2150` **first** u8 | **paint mode** for the baker: 0 = never repainted, 1 = smooth (vertex normals), 2 = faceted (face normal). `SetMesh` allocates per-object light buffers for modes ≠ 0; `VertexPaint` deletes the paint of mode ≠ 0 triangles before rebaking |
| +0x54 | u32 | 0 | `0x2153` / `0x2152` u32 | surface type (`Pickup.exe` 0x4390f0 tests `== 15` Water) |
| +0x58 | f32 | 1.0 | `0x2153` / `0x2152` f32 | friction (`Pickup.exe` 0x4390f0 multiplies by it) |
| +0x5c | f32 | 0.9 | `0x2153` / `0x2152` f32 | energy absorption (physics; not traced here) |

`operator==` (0x1000ca90) compares +0, +4, +8, +0xc and +0x34…+0x5c (not name or links);
`CcLoadedScene::OptimizeMaterials` (0x1001cea0, load flag 0x0008) uses it to merge duplicates and
repoint triangles. The game loads towns with flags 0, so no merging.

**`GtMaterial`** is exactly the first 16 bytes. `GtMaterial::operator=` (0x100053f0, an
identical-code-folded 16-byte copy shared with `CcSpriteTemplate`, `CcQuaternion`, etc.) copies
16 bytes; `Begin` reads +0, +4, +8 ([renderer-plugin.md](renderer-plugin.md)). The
"fourth field" is the material's +0xc float, so it can be 2.0 for town materials.

**Where Begin's arguments come from** (z modes as in renderer-plugin.md: 1 test+write,
2 always+write, 3 test only, 4 none):

| Caller | Material | zmode | What |
|---|---|---|---|
| `RenderRoom` 0x1001a210, main pass | each bucket's `CcMaterial*` | **1** | opaque triangles of normal objects, grouped per texture then per material, then untextured materials |
| `RenderRoom`, first pass | same | **2** | opaque triangles of backdrop objects (mesh flag A, room list +0xc); drawn before the world with no depth test |
| `RenderRoom`, per-polygon loop | the triangle's material | **2** | triangles of objects with portal type 1 (portal/mirror path) |
| `CcObjPolygon::PostSort` 0x10017290 | the triangle's material | **3** | depth-sorted triangles: every triangle whose material has GT_ALPHA ≠ 0, plus forced ones (`AddVisiblePolygonsToRenderList(..., true)`) |
| `CcTexLayerPoly::Render` 0x10003630 | layer's material | **3** | texture layers (projected decals, below) |
| `RenderLayerPolys` 0x1001aef0 | projector's material | **3** | projector polygons (see the lights section) |
| `CcSprite::PostSort` 0x100153f0 | template's material | **3** | sprites |
| `CcCamera::Render` 0x100195d0 | flare materials | **4** | lens star / flare (see the lights section) |

There is **no double-sided flag**, no multi-pass material, no environment mapping (no
such names or code in `Cc.dll`). Texture layers are the only extra pass.

### Vertex colour pipeline

`CcObjPolygon::Render(CcCamera*, int)` (0x100174f0), per triangle, with `mat = poly+0x14`,
`paint = poly+0x18`, `obj = objpoly+0xc`:

```
for corner i in (i0, i1, i2):  pos = obj->objVertex[i] (camera space), oow cached
if mat->texture:  flags.textured = 1;  uv_k = mappingCoords[k]          (one UV set)
if paint == null: rgb = mat->colour1 (+0x38..),  a = mat->+0x34          (same for 3 corners)
else:             a = 1.0
                  if mat->alpha == 4: paint->PaintPolyA(A,B,C)  (rgb + a)
                  else:               paint->PaintPoly(A,B,C)   (rgb only)
rgb *= obj->ambience (+0x154, +0x158, +0x15c)                            (default 1.0)
z   += mat->+0xc                                                         (overwritten later)
flags.gouraud = mat->gouraud
camera->polyProcess->ProcessPoly(A, B, C, int != 0)   → clip, project, DrawTriangle
```

Then the plugin draws `texture × diffuse` (stage 0 left at the D3D default MODULATE,
inferred: gtDirect3D's `Begin` only touches the alpha ops). Paint classes:

| Class | `.ccf` kind | Size | Storage | `PaintPoly` |
|---|---|---|---|---|
| `CcPolyPaintFlat` | 1 | 8 | one `CcColorInt` (bytes B, G, R, A at +4..+7) | same colour on all three corners, `byte/255` (0x10013fd0) |
| `CcPolyPaintTri` | 3 | 0x10 | three `CcColorInt` (+4, +8, +0xc) | one colour per corner (0x100142c0) |
| `CcPolyPaintTriF` | 4 | 0x34 | three `CcColorFltA` (r, g, b, a floats at +4, +0x14, +0x24) | float colours, no quantisation (0x100146c0) |

Kinds 1 and 3 are **quantised to 8 bits per channel** at load (`ftol(c × 255)`, alpha 0;
ctors 0x10013f60, 0x10014110; `ftol` truncates, inferred). The loader picks the class from the
`0xF090` kind; colours map to corners in index order (i0, i1, i2). `GetPaintType` returns
1 / 3 / 4. The abstract `CcPolyPaint` vftable (0x1004a4a4) is three `_purecall`s: `PaintPoly`,
`PaintPolyA`, `GetPaintType`.

**What sets the paint.** `CcWorld::VertexPaint(bool, CcCallback*)` (0x10011e00) deletes the paint
of every triangle whose material has paint mode ≠ 0 (only on objects with the static flag
+0x166), then `CcLight::PaintRoom` → `CcLight::PaintObject` (0x10007a10) rebakes: start colour
= existing paint, else colour 1; per light `I` (after `LitPoint`):
`c = 1 − (1 − base) × (1 − I × colour2)` ("screen" of base and light × colour 2), clamped to
0…1; flat materials get a `CcPolyPaintFlat` from the face centre, gouraud ones a
`CcPolyPaintTriF` per corner (mode 1 vertex normals, mode 2 face normal). `Pickup.exe` does not
import `VertexPaint`, so **the paint in the `.ccf` is final**; this is editor-time code
(the light maths is in the lights section).

**Runtime lights do not touch vertex colours.** `CcObject::AddAffectingLights` (0x1001bbb0)
fills per-frame lists at object +0x120 / +0x124 (a light counts when it is enabled
(`+0x14d`), its intensity `+0x140` is not at or below 0, it is not static-only (`+0x14c`)
for a static object, and its range `+0x148` reaches the object's sphere, an infinite range
(FLT_MAX) always; its camera relation, and a spot's camera-space direction `+0x118` from
`+0x164` when the cone `+0x170` is below π, are made once a frame), and `SetMesh` allocates light buffers
(`CcObjVertex`+0x18, `CcObjPolygon`+0x14), but nothing in the draw path reads them (only
`CcRoom::InitializeForRendering` and the editor baker touch them; inferred). Projectors and
texture layers are separate polygons drawn on top.

**What the disc contains** (all 60 files, 157,316 triangles):

| Case | Triangles | Colour in the original |
|---|---|---|
| textured, painted (all kind 3) | 131,978 | texture × paint (paint 0.3…1.0) |
| textured, unpainted, colour 1 = 1.0 (materials `0x2150` = (0,0,0) or (0,0,3), (x,1,y) white) | 14,248 | texture × 1.0 |
| textured, unpainted, colour 1 < 1 (e.g. (2,1,0) c1 = 0.3: `stolpe02` poles, `SKYLT_*`, 5,650; c1 = 0.8: packages `ajos` etc., 974; `staket02` 0.3, 652; `helix` 0.8, 282; `icaexpress3` 0.9, 160) | 7,782 | **texture × colour 1** (0.3…0.9) |
| untextured, unpainted: `DefaultMaterial` / `Default16` on portal meshes (flag B, portal type 0) | 2,344 | not drawn as geometry (portals) |
| untextured, unpainted, other (e.g. `Statoil_NYA_6` mat551 c1 = 0.3) | 40 | flat colour 1 |
| untextured, painted kind 1 (`DefaultMaterial`, colour 1 black; flat paint from black to white, e.g. docks `obj27`, Chinatown `cube82`) | 728 | flat paint colour; **all 728 are on hidden objects** |
| untextured, painted kind 3 (e.g. docks `cube9_2_2_2_1` mat171, Statoil parts) | 196 | gouraud paint colour, no texture |

No kind-4 paint is on the disc.

### Objects

`CcObject` (0x16c bytes, `operator new(0x16c)` in `AddToRoom` 0x100161f0 and `Duplicate`
0x10016560) derives from `CcSrtNode` (common node part up to +0x103). Exported vftable
`??_7CcObject@@6B@` 0x1004a520 (19 slots): 0 deleting dtor (not exported, 0x1000f6c0),
1 `SetRoom`, 2 `Hide`, 3 `Unhide`, 4 `CreateDynamicBsp`, 5 `EnableDynamicBsp`,
6 `DisableDynamicBsp`, 7 `CreateLoadedEntity`, 8 `Duplicate`, 9 `CalcBox(min,max,bool)`,
10 `CalcBox(CcCoord3d&,bool)` (base), 11 `IsObject` (true), 12–13 `IsLight`/`IsNull` (false),
14 `SetVampireMode`, 15 `SetObjectID`, 16 `SetAmbience`, 17 `NewParent`, 18 `GetBlueprint`.

**Loading (`0x4100`, loader 0x10021d20).** name; u32 ref; u32 mesh ref → `SetMesh`; u32 room ref
(0 → loading room) → `AddToRoom` (links into room list +8 normal, +0xc backdrop, +0x10 portal by
mesh type, `CcObject::Link` 0x10015e40); u32 parent; **u8 → +0x165 visible**; u32 →
`SetPortalType` (+0x130); u32 → `SetPortalRoom` (+0x12c); SRT written straight into +0x94
(translation), +0xcc (scale), +0xa0 (rotation, helper 0x10024b00); then `0x4101` → dynamic BSP
list +0x144, **`0xF0B0` → +0x166 static**, **`0xF0B1` → +0x167 collidable**. Load flag 0x8000:
objects left non-static get a virtual `CreateDynamicBsp(true)` call on their **mesh** (see the
load flags above: it only recurses into the mesh's children).

On the disc the instance flag always equals the mesh's `0xF0B2` byte: 6,056 objects visible,
**619 objects (2,884 triangles) hidden**: fences `staket01/02/41`, railings `räcke01`, race
arrows `racepil`/`raceplate`, barriers `avspr01`, `bomb_plakat`, black `DefaultMaterial` boxes
and cones (docks `obj27`, downtown `cone*_1_2`). Most are in the `-stunt`/`-bomb` variants and
are presumably unhidden per game mode through the `Hide`/`Unhide` virtuals (inferred).

Flag meanings from use:

| Field | Chunk | Used by |
|---|---|---|
| +0x165 visible | instance u8 / `Hide` 0x10015d70, `Unhide` 0x10015db0 | `CcRoom::AddVisibleObjectsToRenderList` 0x1001b640 skips the object when 0 |
| +0x166 static | `0xF0B0` (6,547 × 1, 128 × 0) | static BSP (`CreateStaticBsp` 0x1001c4d0) vs dynamic BSP (0x1001c660); receives projectors (0x1001b640); is vertex-painted (0x10011e00); lights flagged "baked" (+0x14c) skip it dynamically (0x1001bbb0) |
| +0x167 collidable | `0xF0B1` (5,693 × 1, 982 × 0) | only objects with it go into static / dynamic / portal BSPs (0x1001c4d0, 0x1001c660, 0x1001c6a0) |
| +0x134 vampire mode | `0xF0A0` via mesh (all 0) | 0x1001b640: mode 1 hides the object when camera byte +0x91e is set, mode 2 shows it only then (camera +0x91e is probably the mirror/reflection pass: "vampires have no reflection"; camera section) |
| +0x154..+0x160 ambience r, g, b, a | `SetAmbience(CcColorInt, bool)` 0x10016a10, default 1.0 | rgb multiply every vertex colour (0x100174f0); alpha unused |

**How it is drawn** (per camera frame, details of order and clipping belong to the camera section):

1. `CcRoom::AddVisibleObjectsToRenderList` (0x1001b640): skip if hidden, no mesh, or excluded by
   vampire mode. Compute the camera-relative transform (cached by stamp +0x14). LOD: if the mesh
   has LOD, the object is kept when `min ≤ z_cam / scale ≤ max` where `z_cam` is the camera-space
   depth of the **object origin** (not the distance) and scale is the camera-relative scale
   (+0x44); with camera byte +0x9e0 clear only LODs with `min ≤ 0.01` are drawn. Sphere test:
   radius `+0x138 = mesh radius × scale`, against near (`z ≥ −r`), far (`z − r ≤ camera+0x92c`), a
   distance limit (camera+0x8fc) and the room's clip shape. Then collects affecting lights and
   (static objects only) projectors, and links the object into the normal / backdrop / portal
   list (+0x11c = next).
2. `CcObject::AddVisiblePolygonsToRenderList` (0x1001b000): transforms every mesh vertex to
   camera space into `CcObjVertex` (`v_cam = v · M + p`, row vectors, M at +0x20, p at +0x4c),
   **culls back faces**, and buckets each front triangle:
   - material GT_ALPHA ≠ 0 (or forced): sorted list, key from the sum of the three camera z
     (× camera+0x914 × constant at 0x1004a5ac, 0x1001b2a0);
   - else textured: bucket per texture (texture +0x78 material list, +0x7c next texture, +0x80
     stamp), then per material (+0x24/+0x28);
   - else untextured: bucket per material.
3. `RenderRoom` draws the buckets (`Begin(material, zmode, 3)`, `CcObjPolygon::Render` per
   triangle, `End`), then texture layers, then the sorted list through `CcLinkSort` (256
   buckets at camera+0x4fc), each sorted triangle as its own `Begin`/`End` (`PostSort`).

**Back-face rule** (0x1001b000): with camera-space corners v0, v1, v2 (camera at the origin),
the triangle is drawn iff `v0 · ((v1 − v0) × (v2 − v0)) ≥ 0`; the camera's mirror byte +0x91c
swaps v1/v2. Since the camera transform is a rotation plus translation, the same test holds in
file/world coordinates with `v0 − eye`. Check on the data: in Country 1,600+ upward-facing
ground triangles (`grass01`, `road0x`) all have `(v1 − v0) × (v2 − v0)` pointing down (n.y < 0),
so they pass the test from above. In the viewer (z negated at load, a reflection) this becomes
the usual OpenGL rule: **front = counter-clockwise on screen, cull back faces** (inferred from
the formula; check one frame).

**Bounding volumes.** Mesh: sphere around the mesh origin (`+0x114`). Object: same radius ×
world scale (`GetCurrentRadius` 0x1001bdf0 uses world +0x7c). `CalcBox` (0x10016c90) builds a
world AABB from the mesh vertices on demand.

### Texture layers (`CcTexLayer*`)

Persistent extra UV sets per triangle, created by `CcProjector::PaintObject` (0x100049d0; the game
calls `CcProjector::PaintProjection` from `Pickup.exe` 0x431db0 and 0x432350, e.g. permanent
marks; which effect it is belongs to the lights section):

- `CcTexLayer` (0x48, `new(0x48)` in 0x100049d0; ctor 0x10018010): linked into
  `CcObjPolygon+0x18`; +0xc refcount (`AddReference` 0x100180d0, `Release` 0x10018080),
  +0x10 material (the projector's, projector+0x68), +0x14…+0x34 three (u, v, w) projected
  coordinates (u, v offset by 0.5), +0x38 colour (copied from the material's colour 1),
  +0x44 intensity (projector+0xc4).
- `CcTexLayerReference` (8 bytes, {next, layer}): the list handed back to the caller so it can
  release its layers later (`~CcTexLayerReference` 0x100054a0).
- Each frame `CcObjPolygon::Render` turns every layer into a `CcTexLayerPoly` (0x68, pool at
  `PTR_DAT_1005808c`, render list +0x20): camera-space corners, the layer's (u, v, w), colour,
  intensity. `CcTexLayerPoly::Render` (0x10003630) **scales the corners by 0.99 toward the
  camera** (cheap polygon offset), alpha per corner = `(1 − w) × intensity`, then
  `Begin(layer material, 3, 3)` and `CcProjectorPoly::ClipPolygon`. The base's intensity
  (`+0x50`) is never set: the layer's own is at `+0x64`.
- Both polygon kinds come from fixed pools of 0x1000 slots in `.bss` (projector
  polygons 0x10059250, texture-layer polygons 0x100b8650; next slot 0x10058088 /
  0x1005808c; live, in use and high-water counters at 0x10120654 / 0x10120660). Each
  class's `operator new` hands out the next slot with no bounds check; `operator delete`
  pops the top slot, and the last one out resets the pool. The slots are constructed at
  load (vftable, next 0). The polygons are freed with `DeleteAll` (each through its
  deleting destructor, slot 0).

### Sprites

- `CcSpriteTemplate` (16 bytes: +0 next, +4 prev, +8 `CcWorld*`, +0xc own `CcMaterial*`; ctor
  0x10014790): creates a material named `SpriteTemplate`, **flat, GT_ALPHA 1 (screen), no
  texture**, attached to the world's material list. `SetTexture` (folded with
  `CcLensFlare::SetFlareTexture`, 0x10002820) and `SetAlphaMode` (0x10014a50) write that
  material's +8 / +4; `GetTexture` 0x10014a40.
- `CcSprite` (0x80, `new(0x80)` in `AddToRoom` 0x10015190): a `CcSortObject` (vftable
  0x1004a4c8, single slot `PostSort`) and a **`CcPosNode` at +0xc** (parent node +0xc,
  hashes +0x10/+0x14, result +0x18…+0x20, local position +0x24…+0x2c):
  `AddVisibleSpritesToRenderList` calls that node's `GetNodeRelation(camera)`, so +0x18 is
  the camera-space position. Room list +0x30/+0x34/+0x38 (room+0x14 = head), template
  +0x3c, bounding radius +0x40, half width/height +0x44/+0x48 (`SetSize(w, h)` stores
  halves; default 5 × 5), a "detached" byte +0x4c (1 until the sprite is in a room's list;
  `AddToRoom` copies only a detached sprite), a visible byte +0x5d (the render pass skips
  the others), (0, 1, 0) at +0x60 (unused by the drawing), colour r, g, b, a +0x6c…+0x78,
  rotation angle +0x7c. Full layout: `src/cc/sprite.h`.
- **Drawing** (`CcSprite::PostSort` 0x100153f0): a **screen-aligned billboard**. Scale
  `s = camera+0x928 / z`; half size `= half extents × camera+0x810 × s`, clamped to at least one
  pixel; rotated by camera +0x82c plus the sprite's angle; the same rgba on the four corners;
  one rhw for all corners; `Begin(template material, 3, 3)`, two triangles through the
  camera's clip chain (corners 0, 1, 2 and 0, 2, 3), `End`. No texture animation. The UVs
  go in pre-multiplied by rhw (`uw`, `vw` = 0 or rhw: corners (0, 0), (1, 0), (1, 1),
  (0, 1)), with the has-uv, rhw-valid and projected flags set; the plain `u`, `v` and the
  camera z are not written. The pixel clamp scales both half sizes by the same factor
  (1 / the smaller one), so the aspect is kept.
- `CcTempSprite` (0x84 = sprite + next pointer in the render list +0x24): made per frame by
  the two `CcCamera::CreateTempSprite` overloads (0x10019a40, 0x10019e50), which subdivide a
  segment or spline into overlapping sprites with interpolated size and colour. Their only
  callers are each other.
- **The game does not use sprites**: `Pickup.exe` imports nothing from `CcSprite`,
  `CcSpriteTemplate`, `CcTempSprite` or `CcCustomObject` (inferred unused; lens flares have their
  own path).

`CcCustomObject` (`CcSrtNode` + a `CcSortObject` at +0xf8; vftables 0x1004a3b8 / 0x1004a3b4;
ctor 0x10014a60; room list +0x104/+0x108/+0x10c, room+0x18 = head): an application-drawn object.
`RenderRoom` calls its virtual +0x48 (camera, clip; slot 18, `_purecall` in `CcCustomObject`'s own
vftable) to test it and, if visible, sorts it with the transparent triangles; drawing happens in the subclass's `PostSort`. Unused by the game.

### Class layouts

Common `CcSrtNode` prefix (only what objects/meshes use here; the camera section owns the
transform maths): +0x00 vftable, +0x08 first child, +0x0c next sibling, +0x14 camera-relation
stamp, +0x20 camera-relative `CcMatrixRot` (0x2c: 9 floats, +0x24 scale, +0x28 ?), +0x4c
camera-space position, +0x58 world `CcMatrixRot` (+0x7c world scale), +0x84 world position,
+0x94 local translation, +0xa0 local rotation, +0xcc local scale, +0xd0 `CcAxisRot`, +0xf0 u8,
+0xf4 `CcRoom*`, +0xf8 `CcName`, +0x100 `CcLoadedEntity*`.

**`GtMaterial`** (16 bytes)

| Offset | Type | Meaning | Evidence |
|---|---|---|---|
| +0x0 | u8 | gouraud | `Begin`; 0x10017290 passes `CcMaterial*` |
| +0x4 | `GT_ALPHA` | blend mode 0–3 (4 = paint alpha, engine only) | 0x1001b000, 0x100174f0 |
| +0x8 | `GtTexture*` | texture | `BlitStretch` 0x1003dd10 |
| +0xc | f32 | z bias from `0x2153` (no effect found) | 0x10017fa4 |

**`CcMaterial`**: table in "Materials" above (0x60).

**`CcVertex`** (0x18; mesh-owned, `new(0x18)` in 0x100136e0)

| Offset | Type | Meaning | Evidence |
|---|---|---|---|
| +0x00 | f32 × 3 | local position | 0x100136e0 |
| +0x0c | `CcVertex*` | next (build list) | 0x10013ba0 |
| +0x10 | f32* (3) | normal or null | `RecalcVertexNormals` 0x10013870 |
| +0x14 | f32* (3) | colour or null (unused at draw time) | loader, 0x1000d300 |

**`CcPolygon`** (0x20; `new(0x20)` in 0x100137c0)

| Offset | Type | Meaning | Evidence |
|---|---|---|---|
| +0x00 | `CcPolygon*` | next (build list) | 0x100137c0 |
| +0x04 | `CcMappingCoords*` | 6 × f32 UVs or null | 0x10013e90, `GetMappingCoords` 0x100359f0 |
| +0x08, +0x0c, +0x10 | int | vertex indices i0, i1, i2 | loader, 0x1001b000 |
| +0x14 | `CcMaterial*` | material (`0x3120` ref) | loader `GetMaterialByReference` |
| +0x18 | `CcPolyPaint*` | paint or null | loader, 0x100174f0 |
| +0x1c | int | index in the mesh | 0x100137c0 |

**`CcMesh`** (0x144; vftable `??_7CcMesh@@6B@` 0x1004a458, 19 `CcSrtNode` slots with
`SetVampireMode` 0x10012d90 and `GetBlueprint` 0x10012d80 overridden)

| Offset | Type | Meaning | Evidence |
|---|---|---|---|
| +0x000 | `CcSrtNode` | node; SRT from `0x3100` (translation +0x94, scale +0xcc, rotation +0xa0) | loader (locals `local_540` = +0) |
| +0x0f8 | `CcName` | name | loader |
| +0x104 | int | ? (0) | 0x100129e0 |
| +0x108 | u8 | build state (1 = editable lists, 0 = finished arrays) | 0x10013540 |
| +0x109 | u8 | flag A = backdrop | 0x10013510 |
| +0x10a | u8 | flag B = portal | 0x10013500 |
| +0x10c | int | vertex count | 0x100136e0 |
| +0x110 | int | next vertex index | 0x100136e0 |
| +0x114 | f32 | radius | 0x100136e0, 0x10013b90 |
| +0x118 | int | triangle count | 0x100137c0 |
| +0x11c | `CcPolygon*` | first triangle (list) | 0x100137c0 |
| +0x120 | `CcVertex*` | first vertex (list) | 0x100136e0 |
| +0x124 | `CcPolygon**` | triangle array (list tail while building) | 0x10013540 |
| +0x128 | `CcVertex**` | vertex array (list tail while building) | 0x10013540 |
| +0x12c | `CcBlueprint*` | blueprint | 0x100132b0 |
| +0x130 | `CC_VAMPIREMODE` | `0xF0A0` | 0x10012d90 |
| +0x134 | u8 | LOD enabled | loader (`0xF0D0`) |
| +0x138, +0x13c | f32 | LOD min, max | loader |
| +0x140 | u8 | default visible (`0xF0B2`) | loader, `SetMesh` |

**`CcObject`** (0x16c; vftable 0x1004a520)

| Offset | Type | Meaning | Evidence |
|---|---|---|---|
| +0x000 | `CcSrtNode` | node (room at +0xf4) | 0x10015750 |
| +0x104, +0x108 | `CcObject*` | next / prev in the room's object list | `Link` 0x10015e40 |
| +0x10c | `CcObject*` | next in the room's dynamic-BSP list (room+4) | 0x10015e40 |
| +0x110, +0x114 | ? | 0 | 0x10015970 |
| +0x118 | `CcMesh*` | shared mesh | `SetMesh` 0x10015f90 |
| +0x11c | `CcObject*` | next in this frame's visible list | 0x1001b640 |
| +0x120, +0x124 | list | affecting lights this frame (type 0 / others) | 0x1001bbb0 |
| +0x128 | list | affecting projectors this frame | 0x1001bab0 |
| +0x12c | `CcRoom*` | portal room | 0x10015cf0 |
| +0x130 | `CC_PORTALTYPE` | −1 normal, 0 portal, 1 (mirror-like path in `RenderRoom`) | 0x10015d00, 0x1001a210 |
| +0x134 | `CC_VAMPIREMODE` | from mesh +0x130 | 0x10015ca0 |
| +0x138 | f32 | current radius | 0x1001b640, 0x1001bdf0 |
| +0x13c | `CcObjVertex**` | per-vertex scratch | 0x10015f90 |
| +0x140 | `CcObjPolygon**` | per-triangle scratch | 0x10015f90 |
| +0x144 | `CcBspTree*` | dynamic BSP (`0x4101`) | loader, 0x1000f020 |
| +0x148 | u8 | in view this frame | 0x1001b640 |
| +0x149 | u8 | LOD enabled | `SetMesh` |
| +0x14c, +0x150 | f32 | LOD min, max | `SetMesh` |
| +0x154…+0x160 | f32 × 4 | ambience r, g, b, a | 0x10016a10 |
| +0x164 | u8 | dynamic BSP enabled (default 1) | 0x10016c30, 0x1000f020 |
| +0x165 | u8 | visible | loader, 0x10015d70 |
| +0x166 | u8 | static (`0xF0B0`) | loader, 0x1001c4d0 |
| +0x167 | u8 | collidable (`0xF0B1`) | loader, 0x1001c4d0 |
| +0x168 | u32 | object ID | 0x100169d0 |

**`CcObjVertex`** (0x1c; `new(0x1c)` in `SetMesh`)

| Offset | Type | Meaning | Evidence |
|---|---|---|---|
| +0x00 | f32 × 3 | camera-space position | 0x1001b000 |
| +0x0c | f32 | oow = camera+0x928 / z (1.0 if nearer than that) | `GetOow` 0x1000d2c0 |
| +0x10 | int | mesh vertex index | 0x1000d260 |
| +0x14 | u8 | oow valid | 0x1000d2c0 |
| +0x15 | u8 | ? (cleared per frame) | 0x1001b000 |
| +0x18 | f32* (3) | light buffer (paint mode ≠ 0, gouraud) | 0x10015f90, 0x1000d300 |

**`CcObjPolygon`** (0x1c; vftable 0x1004a56c = {`PostSort`})

| Offset | Type | Meaning | Evidence |
|---|---|---|---|
| +0x00 | vftable | `CcSortObject` | 0x10017200 |
| +0x04 | `CcObjPolygon*` | next in bucket / sorted list | 0x1001b000 |
| +0x08 | int | sort key | 0x1001b000 |
| +0x0c | `CcObject*` | owner (`GetOwnerObject`, set by `AddToRoom` 0x100161f0) | 0x10001520 |
| +0x10 | `CcPolygon*` | mesh triangle (`GetMeshPoly` 0x10041ae0) | 0x10017200 |
| +0x14 | f32* (3) | light buffer (paint mode ≠ 0, flat) | 0x10015f90 |
| +0x18 | `CcTexLayer*` | texture layers | 0x10018010 |

**`CcPolyPaintFlat` / `Tri` / `TriF`**: see the paint table (8 / 0x10 / 0x34 bytes; vftables
0x1004a348, 0x1004a4b0, 0x1004a358).

**`CcTexLayer`** (0x48), **`CcTexLayerReference`** (8), **`CcTexLayerPoly`** (0x68: +0 vftable
0x1004a0e0, +4 next, +8…+0x28 three camera-space corners, +0x2c…+0x4c three (u, v, w),
+0x54 material, +0x58…+0x60 colour, +0x64 intensity): see "Texture layers".

**`CcSprite`** (0x80), **`CcTempSprite`** (0x84, vftable 0x1004a4cc), **`CcSpriteTemplate`** (0x10),
**`CcCustomObject`** (0x114: the vector deleting destructor 0x1000b850 steps by 0x114; +0x110 u8,
copied but never set): see "Sprites".

**`CcBlueprint`** (0x20): +0 vftable, +4 `CcCSEdge`-like link, +8 next in world list (world+0x5c),
+0xc prev, +0x10 `CcWorld*`, +0x14 `CcMesh*`, +0x18 `CcNull*`, +0x1c `CcLight*` (0x1001e7c0,
0x1001e9f0).

### Chunk → runtime field summary (for `docs/formats/ccf.md`)

| Chunk / field | Runtime field | Meaning |
|---|---|---|
| `0x2140` colour 1 | material +0x38 | base colour; vertex colour of unpainted triangles |
| `0x2140` colour 2 | material +0x44 | light response (baker only) |
| `0x2140` f32 | material +0x34 | vertex alpha of unpainted triangles |
| `0x2150` u8 #1 | material +0x50 | paint mode 0 / 1 smooth / 2 faceted (baker) |
| `0x2150` u8 #2 | material +0x00 | gouraud |
| `0x2150` u32 | material +0x04 | `GT_ALPHA` |
| `0x2153` f32 #4 | material +0x0c | z bias (no visible effect found) |
| `0x3100` flag A / flag B | mesh +0x109 / +0x10a | backdrop / portal mesh |
| `0x3100` "centre"/"radius" in `tools/ccf.py` | mesh +0x94 / +0xcc | actually the SRT translation and scale (`ccf.md` is right, the tool's labels are not) |
| `0x3110` `0xF030` / `0xF040` | vertex +0x14 / +0x10 | colour (unused) / normal (recomputed) |
| `0xF0B2` | mesh +0x140 | default visible |
| `0x4100` u8 flag | object +0x165 | **visible** |
| `0xF0B0` / `0xF0B1` | object +0x166 / +0x167 | static / collidable |
| load flag 0x8000 | – | non-static objects' meshes get `CreateDynamicBsp(true)` (no tree for the object) |

### What the port needs

1. **Unpainted triangles use material colour 1 even when textured.** The viewer uses white for
   textured, unpainted triangles; the original multiplies the texture by colour 1 (and alpha by
   the `0x2140` float). About 7,700 triangles are drawn too bright today (`stolpe02` poles and
   sign posts at 0.3, packages at 0.8, `staket02` 0.3, `helix` 0.8…). Rule:
   `rgb = paint ? paint[corner] : colour1; a = paint ? 1 : f2140; rgb *= ambience (1)`;
   pixel = `texture × (rgb, a)`; untextured = `(rgb, a)`. Quantise kind 1/3 paint to 8 bits if
   aiming for pixel parity.
2. **Hide objects whose `0x4100` flag is 0** (619 objects, 2,884 triangles: fences, railings,
   race arrows, barriers, black `DefaultMaterial` boxes/cones). This is the best candidate for
   the viewer's black blocks, and probably for the "long brown beams at roof height" in Country:
   Country hides 53 fence objects (`staket01/02`), several 26–93 m long, some with their base at
   y ≈ 10–11 (inferred; check by toggling). Keep the flag so game modes can unhide them.
3. **Cull back faces**: draw iff `(v0 − eye) · ((v1 − v0) × (v2 − v0)) ≥ 0` in file coordinates;
   with the viewer's z flip that is OpenGL's default CCW-front / cull-back (verify once). The
   original never draws back faces even though D3D `CULLMODE` is NONE. Without culling, faces such
   as down-facing roof undersides (`house22under`, `taktak` on `sf1_2…sf4_2` at y 4.4, paint 0.40)
   and interior faces become visible or z-fight.
4. **Black flat roofs**: the colour data does not explain them. No up-facing triangle above
   y = 3 in any `*-express` town has paint below 0.35 except a few Chinatown poles; every textured
   triangle has UVs; the only black untextured triangles are portals and hidden objects. So the
   cause is on the viewer side: hidden objects (point 2), missing culling / coplanar
   undersides (point 3) or texture decoding (check those roof textures). The "flat-coloured
   untextured walls" are faithful: untextured materials draw paint (or colour 1) with no texture
   in the original too.
5. **Alpha.** Blend only when `0x2150`'s u32 is 3: `SRCALPHA/INVSRCALPHA`, depth test on, depth
   write off, drawn after all opaque geometry, sorted back to front **per triangle** by the sum of
   corner depths. GT_ALPHA 0 materials are opaque **even if the texture has alpha**: gtDirect3D
   never sets `ALPHATESTENABLE`/`ALPHAREF`/`ALPHAFUNC` (no `SetRenderState` with states 15/24/25
   in `gtDirect3D.dll`), and blending is off. Disc: 203 materials (20,617 triangles) alpha
   texture + mode 3; 34 materials (5,212 triangles) alpha texture + mode 0 (car `*_low` LODs,
   `Gate`, `maxi2`, `tree01`/`staket03`/`veranda02/03` in Country, `stolpe02` in Docks) that the
   original draws opaque (confirmed 2026-11-26, see below); 3 `bomb_plakat` materials are
   mode 3 with an opaque texture (sorted, look opaque). Replace the viewer's global alpha test
   with this rule. Vertex alpha is 1.0 on the whole disc, so the blend comes only from texture
   alpha.
6. **Shade mode**: honour `gouraud` (flat = first-vertex colour). On the disc only the hidden
   black `DefaultMaterial` boxes are flat with per-corner data, so this rarely matters.
7. **LOD**: use the camera-space depth of the object origin divided by scale, not the Euclidean
   distance, and render LOD ranges only when the camera's LOD switch (+0x9e0) is on, otherwise only
   LODs with `min ≤ 0.01` (camera section: what sets +0x9e0).
8. **Backdrop**: mesh flag A → draw first with depth test off and depth write on (zmode 2).
9. **Material z bias (`0x2153` 4th float, 2.0 on bike paths/grass)**: ignore; it is overwritten
   before reaching the renderer. Coplanar decals in the original rely on draw order and the
   0.99 pull of texture layers instead.
10. Ignore `0x3110` normals and colours for rendering (recomputed / unused); ignore colour 2 and
    paint mode (baker inputs). Keep surface type and friction for physics.

### Open questions

- Sprite UVs: `CcSprite::PostSort` writes none; irrelevant unless something in `Cc.dll` really
  adds sprites (no caller of `CreateTempSprite` found).
- What `Pickup.exe` does with `Hide`/`Unhide`/`SetAmbience`/`SetVampireMode`: it imports the
  `CcSrtNode` versions, possibly only for its own subclasses' vftables. Which hidden objects each
  game mode unhides is for the game-logic pass.
- The meaning of portal type 1 and camera bytes +0x91c/+0x91d/+0x91e/+0x9e0 (camera section);
  the exact sort key constant at 0x1004a5ac.
- Whether the per-object light buffers (`CcObjVertex`+0x18, `CcObjPolygon`+0x14, object light
  lists +0x120/+0x124) are read anywhere (none found in the draw path; maybe left over from a
  dynamic-lighting mode).
- The real cause of the viewer's black roofs (see point 4): check after hiding flag-0 objects
  and enabling culling.
- ~~Alpha textures on GT_ALPHA 0 materials drawn opaque~~: **confirmed** (2026-11-26). At run
  time in the XP VM (Country race, `gtModern` logging the blend mode each alpha texture is
  first drawn with), the engine submits `staket03` with `GT_ALPHA` 0; every other alpha texture
  seen (fonts, HUD, portraits, `tree01`, `staket01/02`, `kuliss01`, car wheels) came with mode 3.
  `gtDirect3D` draws mode 0 with `ALPHABLENDENABLE` off and never sets `ALPHATESTENABLE` (15),
  `ALPHAREF` (24) or `ALPHAFUNC` (25) (its 32 `SetRenderState` calls use 19 other states), and
  D3D's default is alpha test off, so the alpha channel has no effect. Visible effect is small:
  `staket03` is a mostly opaque hedge strip whose transparent top fringe is black underneath; the
  mode-0 meshes in Country (one `tree01` grid, `staket03`, `veranda02/03`, `house22under`) are
  100–400 m from every race start, so no screenshot of them was taken. The wooden fence
  `staket01` (mode 3) shows the grass through its gaps, as expected.
- Far car LODs (`car_3`/`car_4`, the `*_low` textures, used beyond 40 m): not drawn once in a
  3-minute Country race with a parked camera (opponents probably never in view beyond 40 m
  within the 150 m draw distance, `tcfg` `+0x13c`); unverified either way.

## Lights, projectors and lens flares

Sources: decompiled `Cc.dll` (`analysis/cc-dll/functions/`), `Pickup.exe` disassembly
(`llvm-objdump`) and decompiles (`analysis/pickup-exe/functions/`), disc data parsed with
`tools/ccf.py` (all 11 town `.ccf` files). Addresses: `Cc.dll` 0x1000xxxx, `Pickup.exe` 0x4xxxxx.
"(inferred)" marks anything not read directly from code or data.

### Summary

- **All lighting is baked.** `CcLight` is a point/spot light used offline by
  `CcWorld::VertexPaint` to compute per-vertex colours (`CcPolyPaint*`, the `.ccf`
  `0xF090` chunk). `Pickup.exe` never imports `VertexPaint` or any `CcLight` method, so at
  runtime the lights do nothing visible: the per-frame "affecting light" lists are built
  but **nothing reads them**, and **no light on the disc has a lens flare**.
- **Projectors** are orthographic projected textures (a box). The game uses two:
  the **car shadow** (dynamic, `SetDarken` = multiply, `General\Shadow.gti`) and the
  **skid marks** (one shared projector, `SetPartial` = alpha blend, untextured black,
  painted permanently onto the town polygons with `PaintProjection`).
- **Lens flares/stars** are 2D screen quads (15-element flare line + star); the code is
  intact, but the disc data never creates one, and this build's occlusion test is a stub.
- **Fog:** not used (no caller of `GtDevice::FogEnable`, as `docs/engine/engine-cc.md` says; nothing
  new found here).

### Lights

**Types.** One class, `CcLight` (0x178 bytes). It is a point light with optional spot cone:

- point: position = node translation; range attenuation (inner/outer radius);
- spot: `0x4330` gives a direction and inner/outer cone angles; cone angle ≥ π
  (the default, 0x40490fdb) means no cone (every test is `angle < 3.1415927`,
  0x10007890, 0x1001b310);
- no directional or ambient light class. There is a per-object "ambience" colour
  (`CcObject::SetAmbience`, 0x10016a10 → `obj+0x154..+0x160`, default 1.0) that multiplies
  the vertex colour in `CcObjPolygon::Render` (0x100174f0), and a write-only
  `CcCamera::SetAmbient` (0x100195b0, `cam+0x95c..0x964`, never read).

**Fields from the file** (`CcRoom::LoadScene` 0x10021d20, light blueprint branch at the
`0x4300` case; same chunks for instances):

| Chunk | Contents → field |
|---|---|
| `0xF040` + f32 + SRT | node position / scale (as other nodes) |
| `0x4310` | f32 intensity → `+0x140`; `0xF030` colour → `+0x134/138/13c`; f32 inner radius → `+0x144`; f32 outer radius (range) → `+0x148`; optional `0xF020` light-map texture → `SetLightMap` |
| `0x4311` | u8 **casts shadows when painting** → `+0x14f`, then the same as `0x4310` |
| `0x4320` | f32 star size → `+0x154`, f32 star intensity → `+0x158`, f32 star directional size → `+0x15c`, f32 flare intensity → `+0x160`; optional two `0xF020`: **first = star texture, second = flare texture** → `CcLensFlare::Create(world, star, flare)` → `+0x150` (`docs/formats/ccf.md` lists them as "(flare, star)"; the code passes the first to the star material `+0x10`, 0x10002870) |
| `0x4330` | `0xF040` spot direction → `+0x164..0x16c`; f32 inner cone → `+0x170`; f32 outer cone → `+0x174` (radians) |
| `0xF0B0` | u32 → `+0x14c` "baked" flag (see below) |

**What the disc contains** (826 lights, `tools/ccf.py` parse of all town files):
every light is `0x4311`; `0xF0B0` = 1 on all 826; intensity 1.0 (816), 0.4 (6), 0.2 (4);
cast-shadow u8 = 1 on 565, 0 on 261; inner/outer radii mostly (3, 26), (0, 20),
(10, 12) and some effectively infinite (10000–1e7); **no light-map texture on any light**;
`0x4330` is always direction (0,0,1) with cones (π, π) → **all omni**; `0x4320` is always
four zeros **with no texture names** → `CcLensFlare::Create` is never called. Light counts
per file: Chinatown 242, Downtown 60–62, Docks 58, Country 20, UpnDownTown 2.

**Lighting formula** (`CcLight::LitPoint` 0x10007650, `CcLight::PaintObject` 0x10007a10,
`CcLight::PaintRoom` 0x10007890). Per light, per sample point P with normal N:

```
d = Lpos - P;  if light disabled (+0x14d == 0) → no contribution
if N·d < 0 or |d|² ≥ outer²  → no contribution
f = (N·d)/|d|                                   // Lambert
if outer != FLT_MAX and |d| > inner: f *= (outer - |d|) / (outer - inner)   // +0x110
f *= intensity                                  // +0x140, clamped to ≤ 1 (PaintRoom)
// accumulate in "darkness" space, i.e. a screen blend of the lights:
paint = 1 - (1 - f · lightColour · matDiffuse) · (1 - paint)     // per channel, clamp 0..1
```

- Start value of `paint`: the polygon's existing paint, else the material colour
  `mat+0x38..0x40` (alpha `mat+0x34`). `matDiffuse` is `mat+0x44..0x4c` (inferred name).
- Sample points by material `+0x50` (shading kind): 0 = not painted;
  flat material (`mat+0` == 0) → one sample at the centroid with the face normal,
  stored as `CcPolyPaintFlat` (4 bytes B,G,R,A); kind 1 → three vertex samples with the
  mesh vertex normals (rotated by the object matrix) → `CcPolyPaintTriF` (3 × RGBA float);
  kind 2 → three vertex samples with the face normal → `CcPolyPaintTriF`. Any other kind
  (3 and up) gets no light, but its paint is rebuilt all the same (the colours pass through
  the blend unchanged but for rounding).
- Face normal = (v2−v0)×(v1−v0), normalised (skipped when its squared length is exactly 1).
  The corners are the object's vertices in world space, which `PaintObject` first writes
  into the object's `CcObjVertex` list (x, y, z; `+0x14`/`+0x15` cleared).
- The start colours come from the polygon's old paint through its `PaintPolyA` (the old
  paint is then freed with a plain `operator delete`, no destructor), else from the
  material. Per sample a factor starts at 1 and `LitPoint` multiplies it by `1 − f·L`
  per channel; the blend above uses `1 −` that factor as `f·L`.
- Shadows while baking: only if the light's `+0x14f` and `VertexPaint`'s bool are set,
  and only for points in range (|d| < outer; a point out of range gets no light and no
  test): a `PhLine` from the light's world position to P, with `follow` and `dynamic`
  off and the light's room's world (`room+0x2c`) as its room. If it hits and the rest of
  the segment after the hit is 0.1 or longer (squared length ≥ 0.01, 0x3c23d70b), the
  light is skipped for that sample. In ccdiff's loaded town the `CcWorld` itself has no
  static BSP, so these rays hit nothing there (observed; the test gives the light a room
  whose world is a town room with a BSP).
- **The spot cone is not used when painting** (`LitPoint` ignores `+0x170/+0x174`).
- `PaintObject` only paints **frozen** objects (`obj+0x166`, set from the instance's
  `0xF0B0` or by `CcWorld::FreezeAll`/`CcRoom::Freeze`). `PaintRoom` only runs for a
  light that is baked (`+0x14c`) and enabled; it copies the world transform into the
  relative one (which `LitPoint` reads), clamps the intensity to 1 and sets `+0x110` =
  1/(outer − inner) and, with a cone, `+0x114` = 1/(outer cone − inner cone).
- Node functions (step 4.5.5.2 of [cc-replacement.md](../port/cc-replacement.md); layout in
  `src/cc/light.h`): `Duplicate` puts the copy in the original's room (a light without a
  room would crash it) and **shares its "LightMap" material** (the copy's `AttachToRoom`
  then makes none, so deleting one light leaves the other with a freed material:
  inferred, the disc's lights have no light map); `Clone` leaves out the axis angles, the
  shadow flag and `+0x110..+0x128`, which the new light takes from an uninitialised stack
  light; `GetCameraRelation` is `GetNodeRelation` plus the spot direction in camera space
  (`+0x118`) when the inner cone is under π.
- `CcWorld::VertexPaint(bool shadows, CcCallback*)` (0x10011e00): deletes the paint of
  every frozen object with a paintable material, optionally calls the world's virtual
  slot 0, then paints every room's objects with every light of the world and of every
  room (strings "Clearing World", "Painting World with [%s]", "Painting Room [%s] with [%s]").

**Static vs dynamic.** Static. The runtime reads only the stored `CcPolyPaint` colours:
`CcObjPolygon::Render` (0x100174f0) calls the paint's `PaintPoly` (vtable slot 0; slot 1
`PaintPolyA` also writes alpha) which **replaces** the vertex RGB, then multiplies by the
object ambience `obj+0x154..0x15c`. Without paint, the vertex colour is the material colour.

Per frame, `CcRoom::AddVisibleObjectsToRenderList` (0x1001b640) calls
`CcObject::AddAffectingLights` (0x1001bbb0) for each visible object with the lights of the
object's room and of the world: a light is added unless it is baked (`+0x14c`) **and** the
object is frozen; it must be enabled, have intensity > 0, and (if the range is finite)
overlap the object's bounding sphere. Lights without a light map go to `obj+0x120`, with
one to `obj+0x124` (`CcAffectingLight` nodes from a bump pool). **No function reads
`obj+0x120` or `obj+0x124`** apart from the clean-up in `CcRoom::InitializeForRendering`
(0x1001be10) and `~CcRenderList` (0x1001c890) (searched all decompiled functions for
`+0x120`/`+0x124` and `[0x48]`/`[0x49]`). So non-frozen objects (cars: 123 of 133 vehicle
objects have `0xF0B0` = 0) get no dynamic lighting either; the lists are vestigial.

**Light maps.** `CcLight::SetLightMap` (0x10006480) builds a material "LightMap" (Gouraud,
blend 1 = screen, the texture). Only consumer would be the `obj+0x124` list, which is never
read; no disc light has one. Unused.

### Projectors

A `CcProjector` (200 bytes, **not** a scene node) is a box: origin `+0x70`, orientation
matrix `+0x7c` (rows = u axis, v axis, projection direction), half-width `+0xb8`,
half-length `+0xbc`, depth `+0xc0`, intensity `+0xc4`. The projection is orthographic.
When `+0x6c` is set (the default) `GetCameraRelation` and `PaintProjection` first rebuild the
matrix from the axis angles at `+0xa8` (a `CcAxisRot`, `CcMatrixRot::FromAxisRot`); `+0x6d`
enables it. The full layout is in `src/cc/light.h` (step 4.5.5.1 of
[cc-replacement.md](../port/cc-replacement.md)).
`AttachToRoom` (0x10003c80) links it into `room+0x34` and builds a material "Projector"
(`+0x68`): Gouraud 1, blend = `+0x54`, texture = `+0x58`, colour = `+0x5c..0x64` at
`mat+0x38`.

| Setter | `+0x54` | `GT_ALPHA` / D3D blend |
|---|---|---|
| `SetLighten` (0x10003a90, default) | 1 | screen: INVDESTCOLOR, ONE |
| `SetDarken` (0x10003ad0) | 2 | multiply: ZERO, SRCCOLOR |
| `SetPartial` (0x10003ab0) | 3 | alpha blend: SRCALPHA, INVSRCALPHA |

Setters also patch the material if it exists (`SetTexture` 0x10003af0, `SetColor` 0x10003b10).
`AddToRoom` (0x10003b50) heap-copies a stack-built projector (`operator new(200)`), resets
the template and attaches the copy.

There are two ways to apply a projector.

**1. Dynamic (per frame), used for the car shadow.**

1. `CcRoom::AddVisibleObjectsToRenderList` → `CcObject::AddAffectingProjectors`
   (0x1001bab0) for **frozen objects only**, with the projectors of the object's room and
   of the world room. A projector counts if enabled (`+0x6d`) and the object's sphere
   overlaps it in the projector's u/v plane:
   `(Δ·u)² + (Δ·v)² < (objRadius + projRadius)²` with `projRadius = √(sx²+sy²)` (`+0x18`).
   No depth test. `CcProjector::GetCameraRelation` (0x10003ec0) is called once per frame
   (`+0x50` flag) and puts origin and axes in camera space (`+0x1c`, `+0x28/+0x34/+0x40`),
   plus `1/sx` `+0x10`, `1/sy` `+0xc`, `1/depth` `+0x14`. Nodes: `CcAffectingProjector`
   (8 bytes) in `obj+0x128`.
2. `CcObjPolygon::Render` (0x100174f0), for each affecting projector: unless the face
   normal · projection direction is above 0 (the face looks at the projector; a NaN normal
   passes; normal sign flipped when the camera mirror flag `cam+0x91c` is set; the normal
   is `e2 × e1` with e1 = b − a, e2 = c − a, e2.x and e2.y rounded to floats), compute per vertex
   `u = (p−o)·U / sx`, `v = (p−o)·V / sy`, `w = (p−o)·D / depth` (camera space).
   Reject when all three vertices are outside the same side of u∈[−1,1], v∈[−1,1],
   w∈[0,1]. Otherwise append a **`CcProjectorPoly`**: a copy of the receiving triangle's
   three camera-space vertices plus the three (u,v,w), linked into `projector+0x4c`.
   So projector polygons are copies of the receiving polygons, clipped later. Their
   intensity (`+0x50`) is the projector's `+0xc4`.
3. `CcCamera::RenderLayerPolys` (0x1001aef0), for each projector of the camera's room and
   of the world room with polygons: `Begin(projector material, zmode 3, triangles)`,
   `CcProjectorPoly::Render` each, `End`, free the list.
4. `CcProjectorPoly::Render` (0x10003300): vertex positions × 0.99 (pulled 1 % towards
   the camera against Z-fighting), texture `u' = (u+1)/2`, `v' = (v+1)/2`, colour = material
   colour, alpha = `(1 − w) · intensity`. `ClipPolygon` (0x10002b10) recursively clips the
   triangle against `(1−w)·I ∈ [0,1]`, `u' ∈ [0,1]`, `v' ∈ [0,1]` (`ClipLine` 0x100030a0
   interpolates), then hands it to the camera's polygon chain (`cam+0x954`, near clip,
   project, screen clip, `GtDevice::ProcessPoly`).

**2. Painted (persistent), used for skid marks.** `CcProjector::PaintProjection(
CcTexLayerReference**)` (0x10004120):

1. builds a `PhOBB` (centre = origin + D·depth/2, half-extents sx, sy, depth/2, room `+8`)
   and runs `PhOBB::GetBspCollision`;
2. for every distinct collided polygon (polygon pointer at entry `+0x10`, world-space v0
   at `+0x14`, v1 − v0 at `+0x20`, v2 − v0 at `+0x2c`; of a polygon listed twice only the
   last entry counts) computes
   `u = (p−o)·Û·(0.5/sx) + 0.5`, `v = (p−o)·V̂·(0.5/sy) + 0.5`, `w = (p−o)·D̂ / depth`
   (unit axes, world space), rejects the triangle when all three w < 0, all w > 1, all
   u > 1, all u < −1, all v > 1 or all v < −1 (the box is u, v ∈ [0, 1] after the + 0.5,
   so triangles up to one box width beyond its u = 0 and v = 0 sides get a layer too),
   skips a null polygon, and
   creates a **`CcTexLayer`** (0x48 bytes)
   on the polygon (`poly+0x18` list) with the three (u,v,w), colour, alpha `+0xc4` and the
   projector material, reference count 0; a `CcTexLayerReference` (8 bytes) is pushed on
   the caller's list (when the list pointer is not null) so the caller can `Release` the
   layers later. The box is a `PhOBB` centred half a depth along the direction, with the
   orthonormalised matrix, half extents (sx, sy, depth / 2), following portals and the
   objects' dynamic BSPs.
3. Every frame `CcObjPolygon::Render` turns each layer of a rendered polygon into a
   `CcTexLayerPoly` (0x68 bytes) in the render list (`cam+0x920` → `+0x20`), and
   `RenderLayerPolys` draws each one in its own batch (`CcTexLayerPoly::Render`
   0x10003630: `Begin(layer material, zmode 3, 3)`, same 0.99 pull, UVs used as stored,
   alpha `(1−w)·a`, same `ClipPolygon`, `End`).

`CcProjector::PaintObject` (0x100049d0, protected) does the same for one object's polygons
without the BSP query, in object space (axes and origin taken into the object's world
transform), after the same u/v-plane sphere test as `AddAffectingProjectors` (a NaN
passes); it uses the 1/sizes the last `GetCameraRelation` or `PaintProjection` stored and
does not test for a null polygon. Nothing calls it.

**When they are drawn** (`CcCamera::RenderRoom` 0x1001a210): opaque material batches
(`zmode 1`) → `RenderLayerPolys` (texture layers, then projector polygons) → sorted
transparent polygons (`CcLinkSort`, 256 buckets) → `RenderLayerPolys` again (layers and
projector polygons created while drawing the transparent polygons). Projector and layer
passes use `zmode 3` (LESSEQUAL, no Z write).

### Lens flares

Data: `CcLensFlare` (0x18 bytes) per (star texture, flare texture) pair, shared by lights,
linked in `world+0x64`; owns two materials "LightStar" (`+0x10`) and "LightFlare" (`+0xc`),
both non-Gouraud, blend 1 = screen (ctor 0x100024e0). Light → flare via `light+0x150`.
`CcLensFlare::Create(world, star, flare)` (0x10002870) returns the world's flare with that
pair or a new one; it reads the star material unchecked when the flare material is there
(a flare with a flare material and no star material would crash it).

Per frame (inferred order from `CcCamera::RenderRoom`/`CcCamera::Render` 0x100195d0):

1. `CcRoom::AddVisibleLights` (0x1001b310): for each light of the room with a flare,
   enabled, and star or flare intensity > 0: camera-space position; kept if
   `near < z < far` (`cam+0x928/0x92c`, `SetClippingDist`) or `+0x14e` is set, and the
   point is inside the current portal screen clip. Allocates a `CcLensEffect` (0x2c, bump
   pool) on the flare's list `+0x14` with: screen x = `cx + x·(near/z)·focal`,
   y = `cy − y·(near/z)·focal` (`cam+0x934/0x938`, focal `cam+0x908`), rhw = `near/z`,
   fade = `cos((z − near)·(π/2)/(far − near))` (× spot-cone factor
   `(outer − angle)·(+0x114)` when a cone exists and the angle is past the inner one, 0
   beyond the outer angle), and a flag `+0x28` = 0 when the main screen clip also contains
   the point. The angle is `acos(−(p̂ · d))`, p̂ the point's camera-space direction and d
   the spot direction in camera space (`+0x118`; rotated here with other groupings than
   `CcLight::GetCameraRelation`'s, when the camera relation is recomputed). An effect
   beyond the outer angle keeps the flag at 1. The effects come from a pool of 256 at
   0x100b5a50 (`CcLensEffect::operator new`, counter 0x1012066c), freed in one go when
   the last one goes; layout in `src/cc/camera.h` (step 4.5.7.1).
2. After the whole scene, per `CcLensFlare`: `CcLensEffect::GetWBufferValue` (0x1000a5f0)
   for each effect, then `Begin(star material, zmode 4 = no Z, triangles)` +
   `RenderLensStar` for each, `End`; then the same with the flare material and
   `RenderLensFlare`. Quads go straight to the screen-clip chain (`cam+0x950`), two
   triangles each; no `Blit` calls.

**Visibility test.** `GetWBufferValue` sets `+0x20` to 1.0 when the flare intensity or
the star intensity × fade is above 0.001 (a double constant; NaN counts as above), and
leaves it otherwise. Both render functions draw only if `effect+0x20 ≤ effect+0x1c`
(sampled depth ≤ the point's rhw). In this build `GetWBufferValue` does no depth read: it
just stores 1.0 in `+0x20` when the flare or star intensity is > 0.001 (disassembly
0x1000a5f0–0x1000a623). Since `near/z < 1` for every point beyond the near plane, the test
fails, so **flares and stars would never be drawn** even if the data had them (inferred
from code; the data has none, so it cannot be checked in game).

**RenderLensStar** (0x1000b1f0), with `S = starSize(+0x154)·focal·rhw`,
`c = (z−near)/|(x, y, z−near)|`, `k = starIntensity(+0x158)·fade`:
a quad of half-size `starDir(+0x15c)·rhw·c²·S`, colour `k·lightColour`, UV (0,0)–(1,1);
plus, when `+0x28` = 0, a second quad of half-size `S` with grey colour `k`.

**RenderLensFlare** (0x1000a6c0): intensity
`k = [ (far − z)·fade/(far − near) · c ]³ · flareIntensity(+0x160)`, grey colour, alpha 1.
15 elements along the line from the light through the screen centre C:
`centre_i = C − (L − C)·pos[i]`, half-size `= (windowRight − windowLeft)·size[i]/640`
(`cam+0x944 − cam+0x93c`, × 0.0015625), texture cell `i` of a 4 × 4 atlas
(`u0 = (i & 3)/4`, `v0 = (i >> 2)/4`, cell 0.25).
Tables at `Cc.dll` 0x100580d0 (pos) and 0x10058094 (size):

| i | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| pos | −1.3195 | −1.0863 | −0.5112 | −0.4473 | −0.4153 | −0.2045 | −0.0160 | 0.2652 | 0.4026 | 0.4409 | 0.4633 | 0.6390 | 0.6709 | 0.9904 | 1.3099 |
| size (px @ 640) | 77 | 9 | 5 | 15 | 7 | 5 | 2 | 3 | 10 | 19 | 5 | 8 | 5 | 25 | 50 |

(pos = −1 is the light itself; positive values are on the far side of the centre.)

### Game usage (`Pickup.exe`)

Imports from `Cc.dll` in this area: the 9 `CcProjector` methods (ctor, dtor, `SetColor`,
`SetDarken`, `SetPartial`, `SetTexture`, `SetRoom`, `AddToRoom`, `PaintProjection`),
`CcTexLayer::Release`, `~CcTexLayerReference`, `CcSrtNode::IsLight`,
`CcSrtNode::SetAmbience` (only through a jump thunk 0x43c944 that sits in a vtable at
0x43d918; no direct call found). **No `CcLight`, `CcLensFlare`, `VertexPaint`, `Freeze`
or fog imports.** IAT: `Cc.dll` block at 0x43d034.

| What | Where | Setup | Per update |
|---|---|---|---|
| **Car shadow** (one per vehicle, if the vehicle config's `+0x38` texture exists) | ctor `FUN_00432d10`, 0x433480–0x4334f2; config texture `LoadTexture("General\Shadow")` at 0x432be7 | `SetDarken`, `SetTexture(General\Shadow)`, depth `+0xc0` = 5.0, `AddToRoom(world room)` → `vehicle+0x1104`; colour stays 1,1,1, intensity 1.0 | `FUN_00434570` (0x434f1e–0x4350f6): axis rot x = −π/2, y = `atan2` of the car heading, z = 0; origin = car position + config offset (`+0x84`), y − config `+0x7c`; half-extents = car box extents projected on the projector axes × 1.1 (0x43dc10); depth 3.0. Drawn dynamically (step 1 above) on frozen town polygons only. Deleted in `FUN_00433710` |
| **Skid marks** (one shared projector) | town load `FUN_0042d500` (0x42da3e–0x42da96) | `SetColor(0.5,0.5,0.5)`, `SetPartial`, `AddToRoom(world room)` → `game+0x1e8`, then **disabled** (`+0x6d` = 0) so it never draws dynamically | per wheel tracker (0x54 bytes, ctor `FUN_00431ce0`, made in the vehicle ctor with width 0.3 and colour 0x7f000000 → black): `FUN_00431db0` re-paints the current segment each update (release old layers, move projector to the segment midpoint, `FromDirection` then x − π/2, half-width = width/2, half-length = segment/2, depth 5.0, intensity `+0xc4` = 0.5 × mean skid strength, `SetRoom`, `SetColor`, `PaintProjection`). The segment keeps growing while `(direction change ≤ 0.1 or length ≤ 0.5) and length ≤ 5.0 and (length grew or length ≤ 0.1)`; otherwise it is frozen into a permanent segment (`FUN_00432350`, 0x14 bytes, list `game+0x1e4`, count `+0x1e0`). All released at level end (`FUN_0042dbe0`). No cap on the number of segments was found |

So: shadow per car = yes; headlight projectors = **no** (no `SetLighten` import; the only
other projector is the skid one).

### Class layouts

**`CcLight`** (0x178, `operator new(0x178)` in `AddToRoom` 0x10005b30 and `LoadScene`;
vftable `??_7CcLight@@6B@` 0x1004a170: slot 0 0x1000dba0 (deleting dtor, inferred),
1 `SetRoom`, 2 `Hide`, 3 `Unhide`, 7 `CreateLoadedEntity`, 8 `Duplicate`, 13 `IsLight`,
18 `GetBlueprint`, 19 `GetAttenuationAtDist`, others from `CcSrtNode`).

| Offset | Type | Meaning | Evidence |
|---|---|---|---|
| +0x00 | vftable* | 0x1004a170 | 0x10005580 |
| +0x04–0x1c | | `CcSrtNode` header (`+0x8` child list, `+0x14` camera-relation stamp) | 0x10005580, 0x10006350 |
| +0x20–0x57 | matrix | camera-relative transform; `+0x4c..0x54` position (camera space at render, world space while painting) | 0x10006350, 0x10007890 |
| +0x58–0x8f | matrix | world transform; `+0x84..0x8c` world position | 0x10007a10 |
| +0x90–0xcf | | local SRT (`+0x94` translation, `+0xa0` rotation, `+0xcc` scale) | `LoadScene`, 0x10005580 |
| +0xd0 | `CcAxisRot` | | 0x10005580 |
| +0xf0 | u8 | node flag (default 1) | 0x10005580 |
| +0xf4 | `CcRoom*` | room | 0x10005ec0 |
| +0xf8 | `CcName` | name | `LoadScene` |
| +0x100 | ptr | loaded-entity link | 0x100067d0 |
| +0x104 | `CcBlueprint*` | blueprint (set by `MakeBlueprint`) | 0x10006730 |
| +0x108 / +0x10c | `CcLight*` | next / prev in `room+0x30` | 0x10005ec0 |
| +0x110 | f32 | 1 / (outer − inner) | 0x10007890, 0x1001be10 |
| +0x114 | f32 | 1 / (outer cone − inner cone) | 0x1001be10 |
| +0x118–0x120 | vec3 | spot direction in camera space | 0x10006350 |
| +0x124, +0x128 | ? | copied only | 0x1000d460 |
| +0x12c | `GtTexture*` | light map | 0x10006480 |
| +0x130 | `CcMaterial*` | light-map material ("LightMap", screen) | 0x10006480 |
| +0x134–0x13c | f32 ×3 | colour (default 1) | `0x4310`, 0x10005930 |
| +0x140 | f32 | intensity (clamped ≤ 1 per frame) | `0x4310`, 0x1001be10 |
| +0x144 | f32 | inner radius (default 0) | `0x4310` |
| +0x148 | f32 | outer radius / range (default FLT_MAX = no falloff) | `0x4310`, 0x10005ab0 |
| +0x14c | u8 | baked: painted into frozen objects, skipped for them at runtime (`0xF0B0`) | 0x1001bbb0 |
| +0x14d | u8 | enabled (`Hide`/`Unhide`, default 1) | 0x100074b0 |
| +0x14e | u8 | flare ignores the near/far test (default 0, never set) | 0x1001b310 |
| +0x14f | u8 | cast shadows when painting (`0x4311` u8, default 1) | `LoadScene`, 0x10007a10 |
| +0x150 | `CcLensFlare*` | flare | `LoadScene` |
| +0x154 / +0x158 / +0x15c / +0x160 | f32 | star size / star intensity / star directional size / flare intensity | `0x4320`, 0x1000b1f0, 0x1000a6c0 |
| +0x164–0x16c | vec3 | spot direction (default 0,0,1) | `0x4330`, 0x10005930 |
| +0x170 / +0x174 | f32 | inner / outer cone angle (default π) | `0x4330` |

**`CcProjector`** (200 = 0xc8; `operator new(200)` in 0x10003b50, `operator=` copies 0x32
dwords 0x1000de30; no vftable).

| Offset | Type | Meaning | Evidence |
|---|---|---|---|
| +0x00 / +0x04 | `CcProjector*` | next / prev in `room+0x34` | 0x10003e60 |
| +0x08 | `CcRoom*` | room | 0x10003c80 |
| +0x0c / +0x10 / +0x14 | f32 | 1/sy, 1/sx, 1/depth | 0x10003ec0 |
| +0x18 | f32 | √(sx²+sy²) culling radius | 0x10003ec0 |
| +0x1c–0x24 | vec3 | origin, camera space | 0x10003ec0 |
| +0x28 / +0x34 / +0x40 | vec3 ×3 | u axis, v axis, projection direction, camera space | 0x10003ec0, 0x100174f0 |
| +0x4c | `CcProjectorPoly*` | this frame's polygons | 0x100174f0, 0x1001aef0 |
| +0x50 | u8 | camera relation done this frame | 0x1001bab0, 0x1001be10 |
| +0x54 | int | blend 1/2/3 | 0x10003a90 |
| +0x58 | `GtTexture*` | texture | 0x10003af0 |
| +0x5c–0x64 | f32 ×3 | colour (default 1) | 0x10003b10 |
| +0x68 | `CcMaterial*` | "Projector" material | 0x10003c80 |
| +0x6c | u8 | rebuild matrix from axis rot (default 1) | 0x10003ec0 |
| +0x6d | u8 | enabled (default 1) | 0x1001bab0 |
| +0x70–0x78 | vec3 | origin, world | 0x10004120 |
| +0x7c–0xa7 | `CcMatrixRot` | rows: u axis, v axis, direction | 0x10004120 |
| +0xa8–0xb7 | `CcAxisRot` | Euler angles (x, y, z, +0xb4 ?) | 0x10003850, `Pickup.exe` 0x434f44 |
| +0xb8 / +0xbc / +0xc0 | f32 | half-width sx, half-length sy, depth (default 1) | 0x10004120 |
| +0xc4 | f32 | intensity / alpha (default 1) | 0x10004120, 0x10003300 |

**`CcProjectorPoly`** (0x54; bump pool from 0x10059250, pointer 0x10058088; vftable
0x1004a0c8: slot 0 0x1000e040 deleting dtor (inferred), slot 1 `DeleteAll`).

| Offset | Type | Meaning | Evidence |
|---|---|---|---|
| +0x00 | vftable* | 0x1004a0c8 | 0x100174f0 |
| +0x04 | ptr | next | 0x10002a10 |
| +0x08–0x28 | vec3 ×3 | triangle, camera space | 0x100174f0 |
| +0x2c–0x4c | (u,v,w) ×3 | u,v ∈ [−1,1], w ∈ [0,1] | 0x100174f0, 0x10003300 |
| +0x50 | f32 | projector intensity | 0x100174f0 |

**`CcTexLayer`** (0x48, `operator new(0x48)` in 0x10004120) and helpers:

| Class | Offset | Meaning | Evidence |
|---|---|---|---|
| `CcTexLayer` | +0x00 / +0x04 | next / prev in `CcObjPolygon+0x18` | 0x10018010 |
| | +0x08 | `CcObjPolygon*` | 0x10018010 |
| | +0x0c | reference count (`AddReference`/`Release`) | 0x100180d0, 0x10018080 |
| | +0x10 | `CcMaterial*` (projector's) | 0x10004120 |
| | +0x14–0x34 | (u,v,w) ×3, u,v ∈ [0,1] | 0x10004120 |
| | +0x38–0x40 | colour | 0x10004120 |
| | +0x44 | alpha (projector `+0xc4`) | 0x10004120 |
| `CcTexLayerReference` (8) | +0 / +4 | next / `CcTexLayer*` | 0x10004120, 0x100054a0 |
| `CcTexLayerPoly` (0x68, pool 0x100b8650, ptr 0x1005808c, vftable 0x1004a0e0) | +0x08–0x28 / +0x2c–0x4c / +0x54 / +0x58–0x60 / +0x64 | vertices / uvw / material / colour / alpha | 0x100174f0, 0x10003630 |

**`CcAffectingLight` / `CcAffectingProjector`** (8 bytes; same code, ctor 0x1000c4c0 is
exported under both names): `+0` next, `+4` light / projector. Bump pools: lights
0x100ad250 (pointer 0x1005810c, 0x8000 bytes = 4096 nodes before the next pool, inferred),
projectors 0x100b5250 (pointer 0x10058110, 2048 bytes = 256 nodes, inferred). The pools
are reset when their live count drops to 0 (0x1000c4e0). `operator new` does no bounds
check.

**`CcLensFlare`** (0x18, `operator new(0x18)` in 0x10002870): `+0` next, `+4` prev
(`world+0x64`), `+8` `CcWorld*`, `+0xc` flare material, `+0x10` star material, `+0x14`
`CcLensEffect` list.

**`CcLensEffect`** (0x2c, bump pool 0x100b5a50, pointer 0x10058090; `operator=` copies 11
dwords 0x10001990): `+0` next, `+4` `CcLight*` (0xc0decafe when freed), `+8..0x10`
camera-space position, `+0x14/+0x18` screen x/y, `+0x1c` rhw (near/z), `+0x20` sampled
depth (stub, 1.0), `+0x24` fade, `+0x28` u8 not-in-main-clip (0x1001b310, 0x1000b1f0).

**`CcPolyPaint*`** (baked colours, `.ccf` `0xF090`): `CcPolyPaintFlat` (8 bytes, vftable
0x1004a348) B,G,R,A bytes at `+4..+7`; `CcPolyPaintTri` (vftable 0x1004a4b0) 3 × BGRA
bytes at `+4..+0xf`; `CcPolyPaintTriF` (0x34, vftable 0x1004a358) 3 × RGBA floats at
`+4..+0x33`. Slots: `PaintPoly`, `PaintPolyA`, `GetPaintType` (0x10013fd0…0x10014780).

### What the port needs

1. **No runtime lights.** Keep using the baked `0xF090` paint as the vertex colour
   (replaces the material colour), times the object ambience (1.0 unless something sets
   it). Lights can be parsed for a debug view only. If we ever need to re-bake (editor),
   use the formula above (screen-blend accumulation, Lambert, linear inner→outer falloff,
   optional BSP shadow ray, no spot cone).
2. **No lens flares, no fog.** The disc data creates none; skip both (keep the 15-element
   table above in case a mod adds flare textures).
3. **Car shadow** (dynamic projector): orthographic box projection of `General\Shadow.gti`
   onto **frozen** (static town) triangles that face the projector; per triangle compute
   (u,v,w) from the box, reject, clip to u,v ∈ [−1,1] and w ∈ [0,1], map UV to
   `(u+1)/2, (v+1)/2`, colour (1,1,1), alpha `(1−w)`, multiply blend (dst × src), depth
   test LESSEQUAL with no depth write, positions pulled 1 % towards the camera (or a
   polygon offset). Draw after the opaque pass, before the transparent pass. Place it
   each frame as `FUN_00434570` does (heading, offset, extents × 1.1, depth 3.0, pointing
   down). A shader version (projective texture in the static-geometry pass) is fine if it
   matches the clipping and the facing test.
4. **Skid marks** (painted projector): a persistent per-polygon decal layer: OBB query
   against the static BSP, per-polygon (u,v,w) in [0,1], alpha blend, black, alpha
   `(1−w)·0.5·strength`, width 0.3, segments up to 5 units, re-painted while growing;
   drawn as an extra pass after the opaque geometry, same depth state and 1 % pull.
5. Draw order to match: opaque → texture layers (skid marks) → projector polygons
   (shadows) → sorted transparent polygons → layers/projector polygons produced by those.

### Open questions

- Multiply blend (ZERO, SRCCOLOR) ignores the vertex alpha, so the `(1−w)` fade should not
  show on the D3D path: does the shadow really keep full strength through its 3-unit
  depth? Check on the XP VM (car on a ramp/kerb).
- Which car axis maps to u (width) and v (length) of the shadow, and the exact meaning of
  vehicle config `+0x78/+0x7c/+0x80/+0x84` (inferred: box half-extents and an offset);
  needs `Pickup.exe` `FUN_00434570` decompiled.
- `RenderLayerPolys` draws only the projectors of the camera's room and of the world room;
  how this interacts with portal recursion (projectors in other rooms) was not checked.
  Both game projectors live in the world room, so it should not matter for this game.
- `+0x14e`, `+0x124/+0x128` of `CcLight`, and the exact meaning of `CcLensEffect+0x28`
  are unknown (no data uses them).
- The `acos` argument of the spot-cone fade in `AddVisibleLights` was not recovered
  (Ghidra hides it); irrelevant for the disc data (no cones).
- No cap on skid-mark segments was found (`game+0x1e0` is only counted); confirm whether
  they accumulate for the whole level, and the bump pools' real sizes (4096 projector
  polygons, 256 lens effects, inferred from adjacent pool addresses) were not checked for
  overflow handling.

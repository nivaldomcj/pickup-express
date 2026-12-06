# TODO

Progress board for the PickUp Express reverse engineering + multiplatform port.
Local only (git-ignored). Stack and strategy: `docs/stack-research.md`,
`docs/re-feasibility.md`.

Legend: `[x]` done · `[ ]` to do · `[~]` in progress · `[!]` blocked · `[-]` dropped (won't do)

- [x] 0.0 Phase 0 — Exploration (done)
  - [x] 0.0.1 Identify the 5 source ZIPs (SV PUE1, PUE2 EN/SV, PT-BR, IA dump, Corolla mod) → `docs/archives.md`
  - [x] 0.0.2 Extract discs: raw BIN → ISO (`tools/bin2iso.py`) → `extracted/*/disc/`
  - [x] 0.0.3 Confirm IA `pickupexpress` dump = PT-BR disc (byte-identical data track)
  - [x] 0.0.4 Rip CD-audio tracks to WAV (`tools/rip.py`) → `audio/<zip-name>/`
  - [x] 0.0.5 Prove all discs share one soundtrack (`tools/cmp.py`) → `docs/audio.md`
  - [x] 0.0.6 Research history: UDS, AddGames, PUE2, Gugu Games / SBT
  - [x] 0.0.7 Recover the archived gugugames.com.br (rules, FAQ, tips, ranking)
  - [x] 0.0.8 All 9 secret passwords, confirmed in `Pickup.exe` → `docs/cheats.md`
  - [x] 0.0.9 First binary survey (MSVC 6, `Cc.dll` 1,125 exports, `gt*.dll` renderer plugins) → `docs/re-feasibility.md`
  - [x] 0.0.10 Rights holders + community/mods research
  - [x] 0.0.11 Stack research → C++20 + SDL3, incremental drop-in strategy → `docs/stack-research.md`

- [x] 0.1 Phase 1 — Project setup
  - [x] 0.1.1 Create private GitHub repo `nivaldomcj/pickup-express` and add `origin` (SSH)
  - [x] 0.1.2 First commit: docs + tools + `.gitignore` (no discs, no extracted files, no `TODO.md`) — `d753ec7`
  - [x] 0.1.3 Agent skills like SkiFree (`skills` CLI → `skills-lock.json` committed, `.agents/` + `.claude/skills/` ignored): `conventional-commits` — `bba9ea2`. Restore: `npx skills experimental_install -a claude-code`
  - [x] 0.1.4 `CLAUDE.md` / project conventions (commit style, docs style, private-first workflow)
  - [x] 0.1.5 `README.md` with the SkiFree distribution model (our code only; player supplies the disc) + MIT `LICENSE`
  - [x] 0.1.6 `originals/` folder convention (+ `.gitignore`); the 5 ZIPs moved there — `c70327f`
  - [x] 0.1.7 Ghidra 12.2 (Homebrew, JDK 27) + REA MCP in the agent profiles (Claude Code, Codex, Kimi Code, Orca) + `reverse-engineer-anything` skill per profile
  - [x] 0.1.8 Smoke-test REA: open `Pickup.exe` / `Cc.dll` in Ghidra through REA (done during the RE passes)
  - [x] 0.1.9 VNC MCP (`@hrrrsn/mcp-vnc`, entry `dist/index.js`) in the agent profile → <laptop-ip>:5901
  - [x] 0.1.10 REA `REA_GHIDRA_CHECKPOINT_DIR=~/.rea/ghidra-checkpoints` in all 4 agent configs (`ff3214b`); survived the restart (checked 2026-11-25)
  - [x] 0.1.11 CMake + clang skeleton: native target (SDL3) (`4f48d5c`); Windows-x86 drop-in target (`d301d3f`): `src/gtmodern/build.sh`, `clang-cl --target=i686-pc-windows-msvc` + `lld-link`, no SDK/CRT (xwin not needed)

- [x] 0.2 Phase 2 — Ground-truth environment (Windows XP VM)
  - Setup, access and fixes: `docs/vm-ground-truth.md`; game install: `docs/game-install-and-first-run.md`.
  - [x] 0.2.1 (User) The Windows 11 laptop: VMware Workstation + Windows XP Professional SP3 en-US guest
  - [x] 0.2.2 (User) VMware Tools → Legacy Update → all available updates (10 rounds; POSReady, MSE declined)
  - [x] 0.2.3 (User) Readiness checks: winver SP3, updates empty, Tools, DD/D3D accel, 32-bit, password, firewall, static IP <vm1-ip> (gw/DNS <vmnet8-gateway>). Display for VNC: 1024×768 32-bit, Autofit off, no wallpaper, Windows Classic theme, ClearType off, black background (screenshots ~14 KB, 1:1 coords). VM: 4 vCPUs
  - [x] 0.2.4 ~~XP: DirectX 9.0c end-user runtime~~ Not needed: the game only imports DDRAW, d3d8, DINPUT, DSOUND (no D3DX/d3d9), all in XP SP3's built-in DirectX 9.0c. Glide (`glide2x.dll`) only for gt3DFX
  - [x] 0.2.5 (User) VMware built-in VNC (port 5901, password) + VMnet8 NAT port forward 2222 → <vm1-ip>:22
  - [x] 0.2.6 (User) Windows Firewall rules on the Windows 11 laptop: 5901/2222 only from the Mac's IP. No DHCP reservations on the LAN, so fixed IPs at the top of the pool: Mac <mac-ip>, laptop <laptop-ip>
  - [x] 0.2.7 After the VMware reinstall: VMnet8 <vmnet8-subnet>, port forward 2222, VNC 5901 re-checked; SSH + VNC from the Mac in daily use
  - [x] 0.2.8 XP: SSH/SFTP server — Bitvise SSH Server **9.66** Personal Edition (last XP version), only account `<user>`, XP firewall exception TCP 22 from <vmnet8-subnet> + <mac-ip>. Mac side: `tools/vm/xp.sh` (run/put/get, password auth, state in `.vm/`). Control Panel removed from logon
  - [x] 0.2.9 XP: choppy / 0.25x-speed audio. **Cause: VMware running on top of Hyper-V** on the Windows 11 laptop; fixed by disabling Hyper-V/VBS and reinstalling VMware. Guest-side tweaks (1 ms timer) removed
  - [x] 0.2.10 Tools installed, each with a desktop shortcut: 7-Zip, OllyDbg 1.10, x64dbg (last XP build), Process Explorer, Process Monitor, Dependency Walker, API Monitor, Virtual CloneDrive. Manifest with sources + sha256: `docs/sources/xp-tools-manifest.txt`
  - [x] 0.2.11 (User) Snapshots "tools baseline" and "game installed, never run" (no more snapshots: they slow work down)
  - [x] 0.2.12 Game disc: IA CloneCD image mounted with Virtual CloneDrive (audio tracks work, unlike a plain ISO); CD-audio verified with `tools/xp/mcicd.exe`
  - [x] 0.2.13 Game installed (PT-BR): `C:\Program Files\Addgames\Pickup Express`, DirectX update unticked; footprint and registry in `docs/game-install-and-first-run.md`
  - [x] 0.2.14 First run under Process Monitor: renderer dialog every launch, `PickupExpress.cfg`, files opened, keyboard-only menus, exit screen = Gugu Games ad
  - [x] 0.2.15 **CD music**: MCI uses the first CD drive → diskpart: VMware CD → Z:, Virtual CloneDrive → D:; automount + autorun off keep it across reboots — `966171a`
  - [x] 0.2.16 API Monitor traces: menus (`5a05384`) and a race (`bd8afd3`) → `docs/api-trace-menus.md`, `docs/api-trace-race.md`
  - [x] 0.2.17 Capture reference material: menu flow and settings done (`docs/game-install-and-first-run.md`); in-game screenshots and timings moved to milestone 3 (input capture + replay harness)
  - [-] 0.2.18 Mac: Wine (Rosetta/WoW64) prefix running the original: `.wine/`; crashes while loading (all renderers) → `docs/gtmodern.md`. Dropped (2026-11-25): it would only show Wine's behaviour, and the end goal is a native port

- [x] 0.3 Phase 3 — Static RE passes (Ghidra/REA)
  - [x] 0.3.1 Decompiler output in `analysis/` (git-ignored).
  - [x] 0.3.2 Pickup.exe: main loop + clock + scheduler, physics fixed 100 Hz (`docs/engine-timing.md`, `6390091`); PickupExpress.cfg format + `tools/pucfg.py` (`091a5f4`)
  - [x] 0.3.3 Pickup.exe pass 1: CD music + `.tcfg` (`2b2c12b`), modes 1–3, bodies, other timers (`1411efa`). Open items (mode 4, Campeonato/Corrida mapping, body `FUN_0042ae40`) moved to milestone 4
  - [x] 0.3.4 gtDirect3D.dll pass 1: GtDevice vtable map + rendering model (`docs/renderer-plugin.md`, `110f62f`)
  - [x] 0.3.5 gtDirect3D.dll pass 2 — file closed (`883ef2a`): all 49 slots named, Begin states, GtVertex layout, renderer dialog → DLL map, 5 plugins compared; `tools/re/gtdevice.py`
  - [x] 0.3.6 Cc.dll pass 1 (`9f545f5`) → `docs/engine-cc.md`: class inventory (115 classes; `tools/re/exports.py`), GtDevice base 2D path, GT_FMT table, renderer leftovers closed
  - [x] 0.3.7 Cc.dll pass 2:
    - [x] 0.3.7.1 `.gti` → `docs/formats/gti.md`, `tools/gti.py` (`1100f93`)
    - [x] 0.3.7.2 `.ccf` → `docs/formats/ccf.md`, `tools/ccf.py` (`8e8b994`)
    - [x] 0.3.7.3 gameplay markers → `docs/formats/markers.md` + viewer overlay (`95fb352`)
    - [x] 0.3.7.4 `.fnt` → `docs/formats/fnt.md`, `tools/fnt.py`, C++ reader + viewer HUD (`3c81f03`)
    - [x] 0.3.7.5 `.vcfg` → `docs/formats/vcfg.md`, `tools/vcfg.py` (`1e6b5cf`)
    - [x] 0.3.7.6 physics: `CcRigidBody` + `CcODE`, `PhOBB`/`PhSphere` collision → every function in `docs/cc-replacement.md` steps 3.1–3.3
    - [x] 0.3.7.7 camera/portal render path `CcCamera::Render` → `docs/engine-scene.md` (`34c4f16`)
  - [x] 0.3.8 .pnt: text pickup lists; empty on PT-BR (data moved to `PKP1` nulls) — `docs/disc-inventory.md`

- [x] Milestone 1 — Asset formats + town viewer (closed 2026-12-01)
  - [x] 1.1 Ghidra/REA: import `Cc.dll` (exports), then `Pickup.exe`; apply exported names — both decompiled (`analysis/cc-dll`, 1,041 functions; `analysis/pickup-exe`, 499); export/import names applied by Ghidra
  - [x] 1.2 Persist our own function names in Ghidra: rename survives close/reopen (checkpoint restore, no re-analysis); 91 documented names applied (Pickup.exe 60, gtDirect3D 28, Cc 3) → `tools/re/ghidra-names.json`
  - [x] 1.3 Decode `.gti` (`GtIm` chunked container: `CRC0`, `Imag`, …): images, palettes, mipmaps (`1100f93`)
  - [x] 1.4 Decode `.ccf` (scene/town/mode definitions; `downtown-bomb.ccf` vs `-express.ccf`) (`8e8b994`)
  - [x] 1.5 Decode `.vcfg` (vehicle config, `PEV7` header) and car `.ccf` (`1e6b5cf`)
  - [x] 1.6 Decode `.lang` (UI strings), `.spn` (sponsor links), `.ccm` (`04d86a4`): `.ccm` = exporter input baked into s`.ccf` 0x2153; `.lang` key typo bug in every release
  - [x] 1.7 Inventory every file type on the three discs; note differences SV / PUE2 / PT-BR (`04d86a4`, `docs/disc-inventory.md`)
  - [-] 1.8 `tools/extract_assets` → `assets/`: not needed, the C++ code reads the disc directly (dropped 2026-12-01)
  - [x] 1.9 Town viewer v0: load a town, free camera, textured rendering (`4f48d5c`, `docs/viewer.md`): all 11 town variants + cars load in 0.1–0.25 s; `pux-formats-check` agrees with the Python tools
  - [x] 1.10 Viewer v1: colour 1, hidden objects, culling, GT_ALPHA blending + sort, backdrop, LOD measure (`15f7ef2`); black roofs are faithful, brown beams = hidden barriers
  - [x] 1.11 Viewer v2: room+portal culling, AI graph edges (BSP line test ported) (`eeb6cdb`)
  - [x] 1.12 Docs: one per format (`docs/formats/*.md`): gti, ccf, ccm, fnt, lang/spn, markers, tcfg, vcfg, pickupexpress-cfg

- [x] Milestone 2 — Renderer plugin + engine core (closed 2026-12-01)
  - [x] 2.1 RE the `GtDevice` plugin interface (`dllCreate/dllName/dllVer`, vtable, `ProcessPoly`, `Blit*`, `Fill`, `Fog*`, clip) → `docs/renderer-plugin.md` (`110f62f`, `883ef2a`)
  - [x] 2.2 `gtModern.dll`: our renderer plugin for the **original** game → `docs/gtmodern.md`
    - [x] 2.2.1 Cross-build from macOS (clang-cl + lld-link, no SDK/CRT; `src/gtmodern/build.sh`) (`d301d3f`)
    - [x] 2.2.2 MSVC ABI: Cc.dll class declarations; 49/49 slots match gtDirect3D (`tools/re/gtmodern_check.py`)
    - [x] 2.2.3 GL 1.x fixed-function device: batches, z/blend modes, textures (pad to pow2), WriteScreen, ReadScreen, scaled window / borderless fullscreen; trace, frame dump and crash-log switches
    - [x] 2.2.4 Loads in the real game under Wine: Init, SetMode, GL context, frame 1 drawn
    - [x] 2.2.5 Runs on the XP VM (VMware GL 2.1): menus, race, pause, quit; no GL errors (`1c7b6f3`)
    - [x] 2.2.6 Draw at game resolution + scale (fixes tile seams / glyph bleed); 60 fps cap when vsync is ignored (`1c7b6f3`)
    - [x] 2.2.7 Compare with gtDirect3D: main menu matches within JPEG noise (offset 0, mean diff 3.8) (`1c7b6f3`)
    - [x] 2.2.8 Lossless comparison via the game's own screenshot (`printkey.exe`, `tools/tga_diff.py`) (`1fef707`): 16-bit textures like gtDirect3D (ARGB4444/RGB565) → main menu 100% pixel-identical, fullscreen and windowed; ReadScreen works; windowed scale fits the screen (`607df80`)
    - [x] 2.2.9 Run on a real Windows GPU (Win11 laptop, Intel UHD, 165 Hz): menu 99.989% vs XP gtDirect3D, races fine
      - [x] 2.2.9.1 Round 2 after fixes (`a749cb6`): focus, no flicker, 165 Hz vsync, Alt+Enter all OK (`ffc2734`)
    - [-] 2.2.10 Wine/Rosetta crash during loading: dropped (not how the game runs on Windows; native port is the goal)
  - [x] 2.3 Original game runs in a window on modern Windows through `gtModern.dll` (Wine is not a target) (`ffc2734`)
  - [x] 2.4 Map `Cc.dll` classes: scene, rooms, BSP, portals, camera, lights, projectors, meshes → `docs/engine-scene.md` (`34c4f16`)
    - [x] 2.4.1 Check on XP: alpha textures on GT_ALPHA 0 materials draw solid: confirmed (staket03 submitted as mode 0; no alpha test in gtDirect3D) (`e2c687b`)
    - [x] 2.4.2 Check the discs for mirrors: none (166 .ccf on 5 discs: portal types −1/0 only, mirror mode 0) (`d751d5c`)
  - [x] 2.5 `Cc.dll` replacement (same mangled exports, `.def` file), class by class: all 1,125 exports ours
    - [x] 2.5.1 pass-through Cc.dll forwarding every export to the original (renamed CcOrig.dll); game runs on XP (`915247b`)
    - [x] 2.5.2 maths classes ours (59 exports, bit-exact at pc24/53/64); `ccdiff.exe` differential test; probe; x87 vs SSE measured → `docs/cc-replacement.md` (`711661a`)
      - [x] 2.5.2.1 gtModern sets 24-bit x87 precision like Direct3D (`007f`; gtDirect3D/D3D2 007f, gtSoftware 027f, D3D8 inferred 007f) (`bfc5ebe`)
    - [x] 2.5.3 physics
      - [x] 2.5.3.1 `CcODE`, `CcRigidBody` (22 exports) bit-exact, simulations, in-game (`d21f603`)
      - [x] 2.5.3.2 `CcConstraint`, `CcConstraintPlane` (10 exports) bit-exact, in-game (`867a9d3`)
      - [x] 2.5.3.3 collision `Ph*` (104 exports, 12 classes, ~8,000 lines of x87; biggest: PhCollidedPolyList::GetCollisionAndBestFree ~13 KB, GetCollisionAndFree ~7 KB, PhOBB::TraceBspNode ~4.6 KB)
        - [x] 2.5.3.3.1 ccdiff loads Country through the original's LoadScene (no renderer) + 64 dynamic BSPs built with the original's code (`e25159b`)
        - [x] 2.5.3.3.2 PhLine (5 exports): bit-exact, in game 47k GetBspCollision / 4.7k GetPortalBspCollision (`e25159b`); viewer line test `<=`/NaN fix (`7434e4e`)
        - [x] 2.5.3.3.3 PhSphere (13 exports) bit-exact (`c71b93f`); PhOBB (13 exports) bit-exact (`05fd7ac`); in game: 32k sphere-sphere, 5k sphere BSP walks, 11k OBBs
        - [x] 2.5.3.3.4 PhCollided* pools, links, GetAvgNormal (30 exports): our own pools (static objects built in DllMain), coexisting with the original's; bit-exact, in game 75k polys new = delete (`ac1468e`)
        - [x] 2.5.3.3.5 PhCollidedPolyList queries: [x] GetCollision(CcCoord3d&, CcCoord3d&), GetPlaneCollisionAndFree (`39f979d`), GetCollision(PhOBB&, bool) (`99fd1c8`), GetCollisionAndFree (`a8be4d9`), GetCollisionAndBestFree (`81262cb`); in game 63k segment, 16k box, 257 best-free
        - [x] 2.5.3.3.6 PhPoint/Edge/Poly/Mesh/World (39 exports; dead code in the game: nothing imports or calls them)
          - [x] 2.5.3.3.6.1 classes, AddPoly, CreatePhysMesh ×2, sphere and segment queries (35 exports): bit-exact, arena-based test (`00b0f69`)
          - [x] 2.5.3.3.6.2 box queries: PhMesh/PhWorld::GetCollision(CcSRT&), GetCollisionList: bit-exact; original pools now unused during play (`dbf3a00`)
        - [x] 2.5.3.3.7 trigger PhOBB::GetCollisionAndFree in game: 25 calls on ours in a race where an AI car bumped ours
        - [x] 2.5.3.3.8 which objects does Pickup.exe give dynamic BSPs? None: the imports are only inherited slots of the game's camera class vftable (0x43d8d8), and the probe saw no call in two races (`d8c091f`)
    - [x] 2.5.4 scene classes (929 exports; order in docs/cc-replacement.md "Step 4"): all 1,125 Cc.dll exports ours, game runs clean on gtDirect3D and gtModern (aec973b)
      - [x] 2.5.4.1 CcString, CcName (33 exports): bit-exact (`eb979ff`)
      - [x] 2.5.4.2 CcChunkReadStream, CcChunkWriteStream (30 exports): bit-exact (`3516d9f`)
      - [x] 2.5.4.3 CcPosition, CcOrientation, CcPosNode, CcSrtNode, CcNamedSrtNode, CcNull (82 exports): bit-exact, in-game race OK (`888de9f`)
      - [x] 2.5.4.4 objects, meshes, materials, rooms, world, BSP, blueprints, loading (620 of 1,125 exports ours)
          - [x] 2.5.4.4.1 BSP classes (32 exports): bit-exact (`a42c34d`)
          - [x] 2.5.4.4.2 CcLoadableEntity, CcLoadedEntity, CcLoaded*, CcLoadedScene, CcBlueprint, CcObjectContainer (88 exports): bit-exact (`ba1aaa2`)
          - [x] 2.5.4.4.3 CcMaterial, CcPolygon, CcVertex, CcMesh (50 exports): bit-exact (`1a8bc89`)
          - [x] 2.5.4.4.4 CcObject, CcCustomObject, CcSortObject (50 exports; ListVertices to 4.4.5, render functions to 4.5): bit-exact (`8c91885`)
          - [x] 2.5.4.4.5 CcRoom, CcWorld, LoadScene, vertex smoothing (render functions go to 4.5); about 65 exports, proposed split:
              - [x] 2.5.4.4.5.1 CcRoom, CcWorld, CcListVertex (53 exports): bit-exact (`1ec1f88`)
              - [x] 2.5.4.4.5.2 SmoothAll, VertexPaint, CcRoom/CcObject::ListVertices, ClearPaint (5 exports): bit-exact (`1de5c94`)
              - [x] 2.5.4.4.5.3 LoadScene and SaveScene: bit-exact on all 60 scene files (`b0c8c6b`); in-game race OK (`c89373f`)
      - [x] 2.5.4.5 camera and render path, lights, projectors, sprites, lens flares (305 exports; split by pool):
          - [x] 2.5.4.5.1 clipping chain: CcPolyProcess, CcPolyVertex(ClipD), CcDistClip, CcClippingRect, CcScreenClip, CcClipWnd, CcPolyCounter, CcRectBuilder; leftovers CcCameraStat, CcCallback, PhPhysEntity::operator= (53): bit-exact (`0625581`)
          - [x] 2.5.4.5.2 clipping shapes: CcClippingShape, CcCS*, CcShapeBuilder (43, pools): bit-exact (`9fdf023`)
          - [x] 2.5.4.5.3 polygon paints: CcPolyPaint, Flat, Tri, TriF (30): bit-exact (`db3e524`)
          - [x] 2.5.4.5.4 render lists and polygons: CcRenderList, CcLinkSort, CcAffecting*, CcObjVertex, CcObjPolygon, CcProjectorPoly, CcTexLayer*, CcObject/CcRoom render functions (73, pools) (94eb95e, be0da1a)
              - [x] 2.5.4.5.4.1 polygons and decals: CcObjVertex, CcObjPolygon (Render, RenderToShape), CcProjectorPoly, CcTexLayer, CcTexLayerPoly, CcTexLayerReference (46; projector/tex-layer poly pools) — 94eb95e
              - [x] 2.5.4.5.4.2 render list: CcRenderList, CcLinkSort, CcAffectingLight/Projector, CcObject::AddVisiblePolygonsToRenderList/AddAffectingLights/Projectors, CcRoom::AddVisibleObjects/CusObjects, InitializeForRendering (24; affecting pools; RenderLayerPolys and CreateTempSprite moved to 4.5.7) — be0da1a
          - [x] 2.5.4.5.5 lights and projectors: CcLight, CcProjector, CcLensFlare (48)
              - [x] 2.5.4.5.5.1 projectors and lens flares: CcProjector, CcLensFlare (24) — ad6f4f7
              - [x] 2.5.4.5.5.2 lights: CcLight (24) — 1e0e9bb
          - [x] 2.5.4.5.6 sprites: CcSprite, CcSpriteTemplate, CcTempSprite, AddVisibleSpritesToRenderList (27) — 4ee0043
          - [x] 2.5.4.5.7 camera: CcCamera (+RenderLayerPolys, CreateTempSprite x2), CcCameraData, CcSplineData, CcLensEffect, AddVisibleLights; in-game run (43, pool)
              - [x] 2.5.4.5.7.1 lens effects, splines, camera data: CcLensEffect, CcSplineData, CcCameraData, CcRoom::AddVisibleLights (15, lens pool) — 5da0b55
              - [x] 2.5.4.5.7.2 camera: CcCamera (25) — ca4de42
              - [x] 2.5.4.5.7.3 in-game run (proxy.bat gtdirect3d, choose "Sair") — 5984f0c
      - [x] 2.5.4.6 Gt* (images, fonts, textures, device base; 191 exports)
          - [x] 2.5.4.6.1 pixel formats and leaves: GtConvert, GtGetPixelSize, GtGetFormatName, GtVertex, GtMaterial, GtMappingCoord, GtFontChar, CcCamera::SetDevice (11) — 6a2e23f
          - [x] 2.5.4.6.2 images: GtImage, GtTga, GtPict (81) — cdb3ec6, 769b7f9
              - [x] 2.5.4.6.2.1 image core: GtImage memory, pixels, conversions (palette quantiser), Resize, Flip, Rotate, mipmaps (42) — cdb3ec6
              - [x] 2.5.4.6.2.2 image files: .gti load/save and checksums, stream helpers, GtTga, GtPict (39) — 769b7f9
          - [x] 2.5.4.6.3 textures and fonts: GtTexture, GtTextureGroup, GtTexturePath, GtTextureReference, GtFont (53) — 805f2bb
          - [x] 2.5.4.6.4 device base: GtDevice, GtOpenDevice, GtEnumDevices (46) — 91bbe4a
          - [x] 2.5.4.6.5 in-game runs (gtDirect3D, gtModern; choose "Sair") — both clean, every export ours — aec973b
      - [x] 2.5.4.7 Cleanup: remove `defs/ccorig.def` and the `ccorig.lib` link (they no longer do anything: our Cc.dll imports nothing from CcOrig.dll; CcOrig.dll is still needed by the differential test); built DLL byte-identical but the timestamp (`d8c091f`)
  - [x] 2.6 Per-function differential tests against the original `Cc.dll`: `ccdiff.exe` covers every export (`docs/cc-replacement.md`)
  - [x] 2.7 Docs: engine overview (`docs/engine-cc.md`), renderer interface (`docs/renderer-plugin.md`) — d2f7434

- [x] Milestone 3 — Driving (2026-11-29)
  - [x] 3.1 Port `CcRigidBody`, `CcODE` (Euler integrator), `Ph*` collision (sphere, OBB, line, BSP): bit-exact in `src/cc` (x87 drop-in), and as the portable `float` instance measured against it (see "Portable numerics")
  - Decisions (2026-11-29, `docs/stack-research.md` "Decisions for milestone 3"): vehicle as shared templated code tested inside the real game + replays; the native engine links all of `src/cc`; capture through a `dinput.dll` proxy
  - [x] 3.2 Vehicle model from `.vcfg`/`.ccf` (mass, grip, suspension…)
    - [x] 3.2.1 Decompile the vehicle: `tools/re/ghidra/DecompileVtables.java` (headless): 18 functions created at vtable entries, 58 decompiled into `analysis/pickup-exe/vehicle/` — 06f6317
    - [x] 3.2.2 Read and document the vehicle body (`docs/vehicle.md`): fields, the 100 Hz update, wheel forces (`0x4390f0`), input → steering/throttle/brake, the `.vcfg` fields still untraced
    - [x] 3.2.3 Offline snapshots (decided 2026-11-29): `pxrec` PXSNAP (+ `events:` mode) — dd75654, d633d83, c1e517c
    - [x] 3.2.4 Port as `vehicle_impl.h` (templated on the value type, Env for the game objects)
      - [x] 3.2.4.1 skeleton: `vehicle.h` (raw 32-bit blocks + native CcRigidBody), `vehicle_impl.h`, `controls.h` (setters, keys of 0x41fa70), `snapshots.{h,cpp}`
      - [x] 3.2.4.2 `update.h` (0x435250), `wheels.h` (0x4390f0), `collide.h` + `slots.h` (0x438480, 0x438940, 0x438e10, own slots) — 9713dc0
      - [x] 3.2.4.3 `build.h` (vcfg record, 0x432d10, spawn 0x4343c0); native drive check — 49a10aa
      - [x] 3.2.4.4 **replay of the original's race6 in our engine: player car bit-exact for 27.7 s** (forces + states), then decision-B float drift — 3443cda
      - [x] 3.2.4.5 snapshot harness (`tests/vehicle_snapshot_check.cpp`) written and built — 9713dc0
      - [x] 3.2.4.6 snapshot harness on snap1 (5,790/6,000 exact) and events2 (car–car 8/9, refuelling 42/42) — d633d83, a5d9e73
      - [x] 3.2.4.7 restarts: forced with PXRESTART (restart1): the restart update bit for bit; chaos1 adds 12 car–car contacts (10 exact, 2 horn flag) — 7b7a5ad, bfa65bb
  - [x] 3.3 Measure x87 vs SSE float divergence → decide "bit-exact" vs "faithful": **faithful** (IEEE `float` = pc24, x87 `Cc.dll` kept as the oracle; `docs/cc-replacement.md` "Decision") — 20faf22
  - [x] 3.4 Portable numerics (one source, templated value type; target ≥99.9% of calls identical to the x87 oracle): met; on ordinary inputs 100% except NaN signs
    - [x] 3.4.1 trig products in double, rounded once (rotations at pc24: 2-62% → 99.88-99.99%; 100% without special inputs) — c7f7119
    - [x] 3.4.2 our own sine/cosine (`src/cc/ptrig.h`, fdlibm-based, x87 rule from 2^63): same results as the x87's trig — 2baf9cf
    - [x] 3.4.3 portable `atan2` (fdlibm) and `asin` (`asin_pc24`: msvcrt's algorithm at 24-bit, from the XP `msvcrt.dll`): FromDirection, FromMatrixRot, GetAxisRotation 100% at pc24 without specials — 5767271
    - [x] 3.4.4 the 2/20,000 pc24 SSE-float GetBspCollision differences: both have ±1e30 inputs (float overflow) — 7abd437
    - [x] 3.4.5 GetCollisionAndBestFree SSE-float port at pc24 matches only 98.3%: injected special area normals (squared length overflows); 100% without; PhSphere/PhOBB GetCollisionAndFree and PhOBB::GetBspCollision traced too (test garbage beyond float range) — 7abd437
    - [x] 3.4.6 scene arithmetic that can change game state templated (`scene_impl.h`: srtnode, object, room, mesh; bsp left out, tool-side only) and measured: 100% at pc24 without specials (ClearPosFromPortals 99.98%, NaN signs) — 060d365
    - [x] 3.4.7 display side: value type at build time (`pux::cc::Real`), no x87 code under `CC_PORTABLE`; `src/cc/portable-check.sh`: all 33 sources compile for wasm32; portable helpers tested against the x87 code (`Portable:`) — bc47ca6
  - [x] 3.5 Input capture + replay harness (positions per frame) for regression tests; with reference screenshots and timings from the original (from phase 2)
    - [x] 3.5.1 `dinput.dll` proxy (`src/pxrec`): input, clocks (QPC/QPF/GetTickCount), time/srand and EulerODE body states; `C:\PickupRec` + `c:\tools\pxrec.bat` on the VM; `tools/pxr.py` — 06f6317
    - [x] 3.5.2 Replay mode: `menu1.pxr` (menus + 20 s race + exit) replayed by itself, 9,390/9,390 physics steps bit-identical — 06f6317
    - [x] 3.5.3 Scripted input (`PXSCRIPT`): `tools/xp/scripts/race2.txt` drives a Delivery Express race and quits by itself — 2f8ec78
    - [x] 3.5.4 Physics replays bit-exact with the AI's controls written back (`race6`: 19,032/19,032 steps, 235,811/235,811 forces) — 2f8ec78
    - [x] 3.5.5 Comparison tool: `tools/pxr.py diff` (overall and per body); in our engine `pux-vehicle-replay-check` — dc8d8a7, 3443cda
  - [x] 3.6 64-bit for all of `src/cc` (the engine links it), decided 2026-11-29: **32-bit pointers in an arena** (`docs/stack-research.md`, `docs/cc-replacement.md` "64-bit native build")
    - [x] 3.6.1 `ptr32.h`: `Ptr32<T>` (plain pointer on 32-bit builds), helpers, `CC_LAYOUT` packing — 42ed425
    - [x] 3.6.2 pointer fields of every class typed `Ptr32<T>`; the drop-in DLL stays byte-identical — 42ed425, f8d428a
    - [x] 3.6.3 the vtable pointer's extra 4 bytes on 64-bit: typed `field`/`at`/`byte_of`, layout checks, sizes — b7c4fb7, 5d7561f
    - [x] 3.6.4 pointer-to-unsigned casts; objects built word by word; export-name calls (`ccsyms.h`); Itanium `vdelete` — f8d428a, 5918797
    - [x] 3.6.5 arena (base = the image, heap above it), platform layer (`native/`), CMake `pux_cc` — 5918797
    - [x] 3.6.6 `portable-check.sh arm64-apple-macos` clean; native run: `pux-cc-native-check` loads + deletes all 11 town scenes, Country's counts = the original's — 5918797
    - [x] 3.6.7 `GtDevice` slot dispatch by MSVC offset with floats as words: `gtvcall.h` offset → member table; native check draws a `Fill` — 21f35e5
    - [x] 3.6.8 native collision vs the original (`linedump.exe` under Wine): `PhLine` bit-identical on 446,042 segments at pc24 — 6567aa5
    - [x] 3.6.9 native physics vs the original (`simdump.exe` under Wine): within 1.7e-5 m over 200 steps, 9/20 + 11/20 bit-exact; fixed the `CcODE` state offset — fa96086
  - [x] 3.7 Drive a car around a town in our engine
    - [x] 3.7.1 The engine links `src/cc` (CC_PORTABLE) and loads towns and cars through it: `pux-drive` (physics, collision, cars through src/cc; drawing through the viewer's loader) — 62b3e88
    - [x] 3.7.2 Game loop: the 100 Hz fixed-step scheduler (`docs/engine-timing.md`), keyboard/gamepad input
      - [x] 3.7.2.1 `src/engine/scheduler.{h,cpp}`: clock + tasks as the original's tick (least overdue first, caught up each), pc24 float conversions; `pux-scheduler-check` — 4873022
      - [x] 3.7.2.2 the drive program's loop (`pux-drive`): SDL keys as the game's handler (`0x41fa70`), the scheduler on the performance counter — 62b3e88
    - [x] 3.7.3 A car driven by the ported vehicle model, chase camera, rendered by the viewer (`pux-drive`, docs/drive.md) — 62b3e88
    - [x] 3.7.4 Replays of the original's recordings run in our engine and match: the player's car of race6 is bit-exact for 27.7 s (3443cda); the AI cars' decisions need the AI (milestone 4)

- [x] Milestone 4 — Game logic (all items done, last 1167c3b, 2026-12-02)
  - [x] 4.0 Decisions (2026-11-29/30): faithful from assembly; the game's own drawing path (native GtDevice on OpenGL); also a drop-in Pickup.exe, reached by substitution inside the original; the exe's strings/tables read from the player's Pickup.exe; silent and single-player (sound, CD music, network are milestones 5-7) (docs/stack-research.md)
  - [x] 4.1 Inventory of Pickup.exe: 620 functions, 47 classes, porting order (docs/pickup-exe.md) — 639d562
  - [x] 4.2 Substitution framework (pxgame.dll inside the original) — bf33f67, 748385b, d0989f3
  - [x] 4.3 Native GtDevice on OpenGL (src/render/gtgl) — 6638c1a
  - [x] 4.4 The whole game logic ported (inventory steps 1-12, ~480 functions incl. the vehicle as a game object; sound/CD/AVI/network as silent single-player stubs) — ddb537c, c878df6, 062c739
    - [x] 4.4.1 The AI graph through src/cc's PhLine instead of src/engine's LineTest: the ported graph (town.h) uses PhLine
    - [x] 4.4.2 Pass-1 leftovers: mode 4 is the attract demo; 0x42ae40 is PackageBody's constructor; the Campeonato/Corrida Express mapping is in the menu action handler (menu.cpp)
  - [x] 4.5 Native program `pux-game`: menus, races, out — a658709
    - [x] 4.5.1 every single-player mode and screen natively: Delivery/Thunder/Formula, championship, passwords (GUGUGAMES etc.), setup selections (name, character, car, town, time, players), records, settings, help, credits, sponsors (scripts in tools/native/) — 68d5d69, 75a77a5
    - [x] 4.5.2 scripted runs to the championship trophy and a Formula Express finish: the runner's `win` command (the original has no end-race shortcut), `tools/native/champ-end.txt`, `formula-end.txt`; `PUX_SETTINGS_DIR` for a run's own settings (2026-12-01)
  - [x] 4.6 In-game verification (substitution inside the original, replays of recordings)
    - [x] 4.6.1 race6 (Delivery Express) with 442 functions substituted: identical steps, forces, rand — 8069be6
    - [x] 4.6.2 thunder1 / formula1 with 442 substituted: match until the AI's own nondeterminism, after fixing two AI constants written as rounded decimals (0x43d6a0, 0x43d698) (2026-12-01)
    - [x] 4.6.3 the car's +0x130 on the first update in thunder1: padding after a byte field (0x432d10 writes only +0x130); the original code alone differs the same way (2026-12-01)
    - [x] 4.6.4 the original settings file restored on the VM after the mode replays (2026-12-01)
    - [x] 4.6.5 replays end when the recording's input runs out (WM_CLOSE; PXLIVE=1 to go on live); thunder1 with all substituted matches the original's own replay in steps and forces (2026-12-01)
  - [x] 4.7 Our standalone 32-bit Pickup.exe (our code only; the original's data from PickupOriginal.exe) — 68d5d69, d0998ed, 6eadf09
    - [x] 4.7.1 runs on XP: menus, setup, a Delivery Express race (gtModern, windowed) — d0998ed
    - [x] 4.7.2 the whole path on XP: every menu screen, attract demo, Thunder Race, a championship race to its retry, a championship to its trophy and next level (pxrec `win`), exit; gtDirect3D full screen, gtModern, gtSoftware — 6eadf09, 03755b8
    - [x] 4.7.3 with our own Cc.dll as well (C:\PickupAll): a championship race, race6 replayed with no difference — 6eadf09
    - [x] 4.7.4 compare with the original: formula1, thunder1, race6 replay with no physics difference; gtModern frames of race6 byte-identical to the original's — 6eadf09
  - [x] 4.8 Docs: the area ports' findings folded into docs/pickup-exe.md (corrections, game-mode rules, packages, AI, frame, menu engine, input and debug keys, sub-states, the Game object) and docs/formats/pickupexpress-cfg.md; the port's contradicting comments fixed — 100befc
  - [x] 4.9 Docs: the Docker build route and the hex transfer in docs/dev-environment.md (why, the image, winbuild.sh's targets, the steps, hex instead of base64, the VM setup, the limits) — e559963
  - [x] 4.10 Debug words, keys and the console: tried on the original and our Pickup.exe on XP (Ctrl+D console, F, B, P, L, S, I; showpoints, showlines; Ctrl+D on the title starts the demo); 0x4147e0 is the console's log, now ported (native and standalone); docs/cheats.md — 516f6d1
  - [x] 4.11 Reference recordings of the original: Delivery Express (race6, snap1, events2, chaos1, restart1), Thunder Race (thunder1), Formula Express (formula1) — 019018c; Delivery Express and Thunder Race in Downtown, Chinatown, Docks, Up'n DownTown, and the championship to its end (champ2, wins now recorded): all replay with no difference in the original and in our exe — 1e2434f; recorded again with the sound status after 4.12: the original repeats all nine completely (AI included) — d204fd5
  - [x] 4.12 Why the original's package spawning does not replay: a car calls rand() for its crash sound only while that sound's DirectSound buffer is gone, and buffers are deleted once GetStatus stops reporting them playing, so rand calls per frame followed real audio time and fed-back values went to other callers (package timer, package choice, AI). pxrec records GetStatus and buffer creation (DSSTATUS, DSCREATE), rand/QPC/GetTickCount callers, PXFRAMES; c412c (Delivery Express) and t412b (Thunder Race, twice) replay by the original with no difference at all, AI controls included — 1457277. Left: t412 (recorded before DSCREATE) still differs, inferred from a buffer creation; our exe (silent) still needs AI write-back until its sound layer takes buffer lifetimes from the recording (Milestone 5)
  - [x] 4.13 Why the AI's decisions do not replay: the same cause as 4.12 (rand values handed to other callers by the crash sounds' real playback time), not the port's zeroed uninitialised reads; race7 (race6's script) replays in the original and with PXGAME=all (twice) with no AI control block differing — 1167c3b. Our exe still needs AI write-back until its sound layer takes buffer lifetimes from the recording (Milestone 5)

- [x] Milestone 5 — Sound (decided 2026-11-30: its own milestone; Milestone 4 is silent) — done 2026-12-02, last 8ec0d74
  - [x] 5.1 Map the sound engine (0x408590–0x40a610, 54 functions): SoundDevice / 2D / 3D, samples and buffers, ids and lists, every DirectSound call with its parameters, and which game code plays which of the disc's 32 WAVs how (one-shot, looped, 3D, engine pitch) → docs/sound.md — 1d7eeef
  - [x] 5.2 Port the sound layer (src/game) behind a DirectSound-shaped interface; substitution build (PXGAME) still replays exactly; our DirectSound calls compared with the original's on XP — 2cb96d4 (race7: 493 substituted, the same 30,802 DirectSound calls as the original)
  - [x] 5.3 Windows backend: real DirectSound in our standalone Pickup.exe (heard and traced on XP) — 6bb3ea3 (race7: the original's 30,802 DirectSound calls, identical; not listened to)
  - [x] 5.4 Native backend: SDL3 audio with DirectSound's volume (hundredths of dB), frequency, looping and DirectSound3D's distance, panning and Doppler — c6a6837 (race2 WAV checked; not listened to; 2D device not exercised)
  - [x] 5.5 Replays of our exe: the buffers' status from the recording (as pxrec does for the original), so its AI needs no write-back; done for our standalone exe (6bb3ea3: race7 with no AI control block written back); native: nothing to replay (no .pxr replay natively, float physics) — closed 87655e9
  - [x] 5.6 Volume settings (the menu's sound volume, case 40: sound device +0x12f0 +0xc) — 8ec0d74 (already ported; volume1: 33,034 identical DS calls; native levels and persistence checked)

- [x] Milestone 6 — CD music (its own milestone, 2026-11-30; planned 2026-12-03) — done 2026-12-03, last 93e7a66
  The original plays the disc's audio tracks 2-7 through MCI `cdaudio` (the first CD drive) and sets the music volume on Windows' CD mixer line (docs/cd-music.md). Port state: the three MCI functions are unported (0x424fc0 open + mixer line, 0x425150 play a track, 0x425270 resume after pause); the other MCI/mixer calls (render.cpp per-frame poll, menu.cpp pause and music volume item, states.cpp cd_stop/mixer_value, startup.cpp volume at start/quit) are ported but each goes through its own wrapper, natively inconsistent (the menu says "no mixer", start-up's mixer remembers). Track spans: MCI's lengths on the VM = the cue sheet's INDEX 01 differences (track 2: 05:06:14).
  - [x] 6.1 One MCI/mixer layer: every call through `sys::mci_send_command` / `sys::mixer_*` (add `mixer_get_line_info`, `mixer_get_line_controls`); substitution build unchanged (the exe's import slots); natively one consistent stand-in. Check: race7 still replays exactly with PXGAME=all — 7606cec (race7 PXGAME=all exact; native music volume item now kept and saved)
  - [x] 6.2 Port 0x424fc0, 0x425150, 0x425270 (src/game/cdaudio.h, subst/cdaudio.inc), TMSF packing as the original's — b75e5c0 (race7 with 496 substituted exact)
  - [x] 6.3 pxrec: log MCI and mixer calls (with PXDSLOG, or PXMCILOG) and record MCI_STATUS replies, so a replay does not depend on where the music is; a `music1` script (menus on track 2, pause and resume, music volume steps, a town's track, back to the menu); on XP (image at D:) the original alone vs PXGAME=all: identical logs, exact replays — 58db692 (music1: 6,471 MCI/mixer calls among 38,592 logged lines, identical)
  - [x] 6.4 Our standalone exe on real winmm (MCI + mixer imported by name, pxrec hooks them): the original's calls, checked on XP as 5.3. Needs the disc in the first CD drive, like the original — f451037 (music1 in our exe: the original's 38,592 calls, identical)
  - [x] 6.5 Track files from the player's copy: a stdlib tool writing `Music/Track NN` from BIN/CUE and CloneCD .img/.ccd, spans as MCI reports (INDEX 01 to the next INDEX 01; checked against the VM's lengths). Format: **WAV** (decided 2026-12-03: 1:1 with the disc; another format later only if needed, checked against the WAV implementation; measurement in docs/cd-music.md) — 482847d (tools/cdtracks.py; lengths = MCI's but the last track's, one frame longer; identical to the ffmpeg rip)
  - [x] 6.6 (note from 6.5: MCI on XP reports the last track one frame short, 05:22:61 for 24,212 sectors: report that length and stop there) Native emulation of MCI `cdaudio` (open, set TMSF, status: tracks / length / mode / position, play from-to, stop, close) and of the CD mixer line, streaming the track files into the native mix at the line's gain (music volume item, saved setting); PUX_MUSIC (folder), off with PUX_HIDDEN. Checks with PUX_SOUND_WAV: track 2 in the menus, the town's track in a race, pause/resume position, volume steps, the restart at a track's end — afbe274 (32-check test; output = the track's samples; volume and restart checked)
  - [x] 6.7 Our Windows exe without the disc: the emulation of 6.6 there too (DirectSound streaming), the default (decided 2026-12-03: both; real MCI of 6.4 behind an option) — 977b7a5 (waveOut tap = the tracks' samples; real MCI still identical)
  - [x] 6.8 (optional, only if the native music volume sounds off; decided 2026-12-03) XP's CD-line volume curve measured (the VM's output recorded at each music volume step); until then linear amplitude, marked as inferred — ee4ee0f: not measurable in the VM (VMware's Stereo Mix does not capture the output); kept linear, inferred (decided 2026-12-03)
  - [x] 6.9 Docs: cd-music.md (the port, the layer, the checks), pickup-standalone.md, game-port.md options, platform_stubs table — 93e7a66

- [x] Milestone 7 — Network / multiplayer (its own milestone, 2026-11-30; planned 2026-12-03)
  The original's network code is 0x401000-0x405280 (docs/pickup-exe.md "Multiplayer / network"): four link classes over Winsock (UdpHost, UdpClient, IpxHost, IpxClient), receive threads, critical sections, acknowledged packets timed by QPC; the network input 0x41e030 and the server list 0x429750. UDP host on port 19900 (0x4dbc); the client binds any port with SO_BROADCAST; datagrams have a 9-byte header (type, sequence, ack flag) and carry several messages; host thread types 0x11 disconnect, 0x12 ack, 0x13/0x14 (discovery?). The server menu lists only servers found (no address entry). No single-instance guard found. Port state: every link a stub (WSAStartup fails; platform_stubs.cpp). Decisions (2026-12-03): two XP VMs (clone now); IPX ported but unavailable natively (socket(AF_IPX) fails, as a PC without IPX); join by address through an option only (PUX_CONNECT, menus unchanged); relay = the program, run locally (public hosting goes to milestone 8). Internet play is for the port; the original stays LAN (and plays the port there)
  - [x] 7.1 RE (static): the four link classes, 0x41e030, 0x429750, the game messages' send path (0x40f9c0..0x40fcc0): datagram format, discovery, connect / handshake, acks, resends and timeouts (QPC constants), peers, the 0x38 packet queues and the threads; every type and constant with its address -> docs/network-protocol.md (draft) — docs/network-protocol.md; IPX unreachable in PT-BR (no IpxHost open, no IPX discovery); host acks not per peer (quirk); decompiles in analysis/pickup-exe/network — 9a70188
  - [x] 7.2 Two originals talking (reference captures) — done 2026-12-03 (net1-net7; last cc0df63)
    - [x] 7.2.1 (User) Clone the XP VM (2026-12-03): VM1 silver = <vm1-ip> vm-xp1, VNC 5901, SSH 2222; VM2 blue = <vm2-ip> vm-xp2, VNC 5902, SSH 2223 (XP_PORT=2223); vnc2 MCP added (needs a session restart); reverse name lookup fails both ways (XP firewall blocks NetBIOS) ("I copied it": new MAC); then the clone's own IP (<vm2-ip>), computer name, SSH forward (laptop 2223 -> <vm2-ip>:22), VNC port (5902), laptop firewall rules from the Mac only; docs/vm-ground-truth.md
    - [x] 7.2.2 pxrec: log Winsock calls (PXNETLOG: socket, bind, setsockopt, sendto / recvfrom with payloads and QPC times, gethostbyname) and record what the links hand the game per frame (as R_MCI), so each side replays alone; the "net:" report line — 0aa2c42, 476ca91: net1 (discovery works, join fails without name lookup: junk host text); each side replays alone (client pxlink identical; host sends equal but 6 stack-leftover bytes)
    - [x] 7.2.3 Two-VM sessions (driven live over VNC, every key recorded): net1 (join fails without name lookup), hosts files on both VMs, net2/net4: join, chat, ready, a Delivery Express race (AI pickups and deliveries), client leave and rejoin, host leave; pxrec now records WM_CHAR (typed text) and keeps the links' clock reads out; net4 replays exactly on each side alone (steps, forces, rand, clocks; sends equal but stack leftovers) — 53d1824
    - [x] 7.2.4 Thunder Race (Hotgoods: the bomb) and Formula Express (Stunt: laps) sessions on VM1 + VM2: unlocked by typing GUGUGAMES on the host's main menu inside the recording (decided 2026-12-03); each side replayed alone. 2c82ebf: net5b + net6 exact; net5 host replay off (engine voice a frame late in the recording, open point)
    - [x] 7.2.5 (User) VMs 3-7 cloned from VM2 (2 GB, 2 cores each; vm-xp3..7, VNC 5903-5907, SSH 2224-2228): then hosts files on all 7, pxrec, vnc3-vnc7 entries. 2026-12-03: all 7 up (ARP from VM1: own MACs), VNC 5901-5907 open; SSH 2224-2228 open after the Windows 11 laptop firewall rules; hosts files (7 names, backup hosts.before-7.2.5), pxrec checked, vnc3-vnc7 added (session restart needed)
    - [x] 7.2.6 Seven-VM session: host + 5 clients (the game's 6 humans) and a 7th joining ("Server FULL"), the host relaying between clients, and PXNETDROP (pxrec: drop a share of one VM's datagrams, recorded) for the host's per-peer ack quirk bdd6a69, cc0df63: peer limit 5 in the lobby (7th gets 0x35, 0x33 unreachable over UDP); PXNETDROP=10 on VM6: every lost reliable resent ~1 s, ack quirk latent (per-client seq offsets); 5/7 sides replay exactly, VM4/VM7 differ only in the attract trailer
  - [x] 7.3 Port the links (UDP and IPX, ~60 functions), 0x41e030, 0x429750 and what is left of the message send path behind a sys:: sockets layer (sockets, threads, critical sections); substitution build: our links in one original against an unsubstituted original on the other VM: the same datagrams as 7.2, replays exact — 0a2e549, aeebfb2, e198786
    - [x] 7.3.1 The sys:: network layer (Winsock 1.1, threads, critical sections: the exe's import slots in the substitution build, a machine without TCP/IP in our exe and natively until 7.4 / 7.5), crt::strtol, src/game/net.h (layouts, the links' ms clock, the message and packet helpers 0x401000-0x401060, 0x4010f0, 0x4011c0, 0x402da0, the vtables) — 0a2e549
    - [x] 7.3.2 NetHost + UdpHost (0x401040, 0x4010d0, 0x401320, 0x402e70-0x403f80): net_host.h — aeebfb2
    - [x] 7.3.3 NetClient + UdpClient (0x401d80, 0x4040e0-0x405200): net_client.h — aeebfb2
    - [x] 7.3.4 IpxHost + IpxClient (0x401240-0x402d10): net_ipx.h — aeebfb2
    - [x] 7.3.5 The network input 0x41e030: net_input.h — aeebfb2
    - [x] 7.3.6 Integration (platform.def, platform_stubs, the menu's connect, subst tables) and the check: PXGAME with the network substituted on one VM against the original on another (host and client), the 7.2 datagrams, replays exact; race7 regression — aeebfb2 (net8: our host vs the original client; net9: our client vs the original host; same datagrams; substituted replays exact)
    - [x] 7.3.7 Docs: network-protocol.md (the port), game-port.md, pickup-exe.md — e198786
  - [x] 7.4 Our standalone exe on real Winsock (wsock32 imported by name, pxrec hooks it): original <-> ours, both as host and as client: the 7.2 calls and datagrams — dc22d41, 4e2a8aa (spawn state broadcast, horns), 6422065 (net10: our host; net11: our client; replays exact)
  - [x] 7.5 Native backend: BSD sockets + std::thread (IPX unavailable); two pux-game on the Mac (discovery by broadcast, a race); pux-game on the Mac <-> the XP VM (NAT: needs 7.6, or bridged networking) — 8dd0de7, 13a6d4e (two hidden pux-game on the Mac: discovery, a race, leaving both ways; the Mac <-> VM part goes with 7.6)
    - Found in 7.3, done in 7.5: UuidCreate natively (a random UUID); msg_detail::packet copies a stack message into the image natively; gethostbyaddr falls back to the dotted address
  - [x] 7.6 Join by address: PUX_CONNECT=host[:port] adds the server to the list as if found (0x429750's entry), in pux-game and our exe; menus unchanged; then pux-game on the Mac <-> an original on the XP VM (from 7.5) — 48dfe68, cd21817 (the query also goes to the address and the host's answer makes the entry; one-Mac check through a relay on 19901; net12: our exe on VM1 joined pux-game on the Mac across VMware's NAT, a race, every datagram both ways, exact replay). net13: the original hosting on VM1, pux-game on the Mac joined by PUX_CONNECT=<laptop-ip> through the Windows 11 laptop's UDP 19900 forward (VM1's XP firewall scope widened to the Mac), a race, same results, every datagram both ways, the original's replay exact)
  - [x] 7.7 Internet delay: PUX_NET_DELAY / PUX_NET_LOSS in the sys:: layer; the original's resend and timeout constants against 50-200 ms and some loss; faithful by default, change only if races break (decide then) — a3a3208, 65dbe4a (net14 native runs: races hold at 200 ms each way + ~10% loss and with jitter; native thread fixes; lobby ping timeout at the edge: kept faithful)
    - [x] 7.7.1 The original on VM1 against the simulator (net15: Mac pux-game joining by PUX_CONNECT with 100 ms + 5%): whole session, same results; replay: steps, forces, rand values, link reads exact; the sound-buffer open point again
    - [x] 7.7.2 Decide: the lobby ping timeout (one lost ping = 10.0 s of silence vs > 10,000 ms): kept as the original (2026-12-04); look again with real Internet sessions in 7.8
  - [x] 7.8 pux-relay (the program, run locally): the host registers, clients join by a code, NAT passed by outbound UDP flows kept open; room for a WebSocket front later (8.3); checked Mac <-> VM with no port forward — 9f497b8, a630185, cf7e558 (net16: two pux-game through the relay; our exe on VM2, which has no forward, hosting and joining pux-game on the Mac; replays exact; docs/relay.md)
  - [x] 7.9 Docs: network-protocol.md, game-port.md options, pickup-standalone.md, the platform_stubs table, README, re-feasibility.md — a9d7835

- [~] Milestone 8 — Native builds and release (the last milestone)
  Renumbered 2026-12-05 (the user): 8.3 (web build) and 8.4 (the other releases) moved to
  section 11, the rest in order of work; then the pre-public scrub (8.5) to section 12, and the final goal (8.8)
  removed as reached. Commit messages and "was" notes keep the old numbers:

  | Old | New | | Old | New |
  |---|---|---|---|---|
  | 8.2 | 8.1 native builds | | 8.8 | 8.6 viewer (optional) |
  | 8.5 | 8.2 one-script install | | 8.9 | 8.7 gtModern scaling (optional) |
  | 8.6 | 8.3 test machines, first tester | | 8.1 | removed: reached (8.2) |
  | 8.10 | 8.4 packages that carry the game | | 8.3 | 11.7 web build |
  | 8.7 | 12.1 pre-public scrub | | 8.4 | 11.6 the other releases |
  - [x] 8.1 Remove Windows shims; native builds for macOS (arm64/x64), Linux, Windows (open: a run on a real Windows machine)
    - [x] 8.1.1 Platform layer so a `CC_PORTABLE` build links (native: src/cc/native, milestone 4; what wasm32 needs moves to 11.7): the Win32 imports behind `CC_IMPORT` (plugin loader `GtEnumDevices`/`GtOpenDevice`, `MessageBoxA`, `OutputDebugStringA`), the C library (`sprintf`, `vsprintf`, `fopen`… on wasm32)
    - [x] 8.1.2 Portable compile check: `src/cc/portable-check.sh` (wasm32 by default): all 33 sources compile — bc47ca6
    - [x] 8.1.3 Linux (arm64, x86_64) in Docker: build, a scripted race without a screen (Xvfb, Mesa) — 54f76b3 (stacks moved into the arena: ucontext main stack, pthread arena stacks; hidden window size synced; a race to its results on both; AI results differ run to run on every platform, so the check is a whole session)
    - [x] 8.1.4 SDL3 from a pinned source release (PUX_BUNDLED_SDL=ON, 3.4.22 by SHA-256), linked in statically — 54f76b3
    - [x] 8.1.5 Windows x64 (llvm-mingw in Docker): the arena (VirtualAlloc, __ImageBase, image at 0x10000 without ASLR, 8 MB stack), Winsock 2 for sys_net, run under Wine in an amd64 container (wine64, not wine, under Rosetta) — 022a517 (null this kept null in the Ptr32 decode), 54f76b3. Not yet on a real Windows machine
    - [x] 8.1.6 macOS x86_64 (universal binary, bundled SDL), run under Rosetta: a race to its results — 54f76b3
    - [x] 8.1.7 Cross-platform network: Mac host, Linux client through the relay; Mac host, Windows (Wine) client by PUX_CONNECT; whole sessions, every datagram, same bonus
    - [x] 8.1.8 Docs: docs/native-builds.md, README, docs/README, dev-environment, re-feasibility — 6b24167 (fix 2d2271d: hidden window size synced)
  - [x] 8.2 Packaging and the one-script install (decided 2026-12-04: the script builds from source on the player's machine; order: 8.2 + 8.8 for the PT-BR disc, then 8.3, then 11.6, then 11.7; a real Windows run waits for 8.3) **The final goal is reached (2026-12-05, the user)**: one script (install.sh / install.cmd) takes the player's own copy and an output folder and gives a playable game, checked on the Mac, Debian amd64/arm64, Windows 11 x64/arm64 and by the friend; only the public repository is left, and that is 12.1 (the goal's own step, 8.8 after the renumbering, removed)
    - [x] 8.2.1 pux-game finds its game folder beside itself when given none (`<program dir>/game`; in the macOS bundle Contents/Resources/game); Windows: no console window (GUI subsystem, SDL_main), the parent console's output when started from one (only without an output of its own: reopening CONOUT$ crashed it under Wine) — 007d2e7
    - [x] 8.2.2 pux-install (C++, built with the game): the player's copy (a disc folder or installed copy, .iso, .cue + .bin, CloneCD .ccd + .img) -> <out>/game: the files the game reads (not DirectX, the setup, the DLLs), Pickup.exe as data; the CD audio as game/Music/TrackNN.wav from an image with audio; checks the PT-BR disc (Pickup.exe's SHA-256) — 007d2e7 (byte-identical to the extracted disc and cdtracks.py; UTF-8 names fix 8a044e6; Windows UTF-8 manifest)
    - [x] 8.2.3 install.sh (macOS, Linux) and install.ps1 (Windows): check the tools (CMake, Ninja, a C++20 compiler; on Windows fetch llvm-mingw, CMake and Ninja when missing), build with PUX_BUNDLED_SDL=ON (Linux: the system's SDL3 when present), run pux-install, lay out the output (macOS: Pickup Express.app; Linux: a folder, a launcher, a .desktop file; Windows: a folder with a shortcut) — 007d2e7 (no Python needed: cmake/game_lists.cmake; Linux requires clang)
    - [x] 8.2.4 Checks: the Mac install.sh from the BIN/CUE (app plays, music); pux-install from CloneCD, .iso, folder; Debian container install.sh with clang + bundled SDL, a race; Wine: pux-install.exe identical, a race. Windows install.cmd at 8.3
    - [x] 8.2.5 Docs: docs/install.md, README's first steps — 007d2e7
  - [x] 8.3 Private test link for a friend (decided 2026-12-04: a Linux AppImage of our programs; he has his own image)
    - [x] 8.3.1 The AppImage: tools/appimage/build.sh -> dist/PickUp_Express-x86_64.AppImage (Ubuntu 22.04, glibc 2.35, SDL + libstdc++ static, --install/--relay launcher) — e734aec (Fedora 45 .cue, Ubuntu 24.04 .iso: install + a race)
    - [x] 8.3.2 The friend's run (user's report, 2026-12-05): the AppImage that carries the game, on Linux Mint (Cinnamon): played with no problem, everything as intended; he was impressed by the fidelity to the original
    - [x] 8.3.3 Windows on the Windows 11 laptop over OpenSSH (user's admin account `<user>`, key .vm/test_ed25519, tools/vm/win.sh; D:\PickupExpressTest) — 597208b, 486491e, + this: install.cmd works after the CMake path fix (1:29 with tools; game folder = Mac's); hidden race over SSH on the NVIDIA's GL 4.6; the user played it (sound, music, picture right); network: Mac hosts, the Windows 11 laptop joins by LAN broadcast, every datagram both ways (captures/m8/laptop-net1). Not done: the Windows 11 laptop hosting (vmnat holds UDP 19900 for VM1's forward)
    - [x] 8.3.4 Test machines (2026-12-05): x64debian (Debian 13 amd64 on the Windows 11 laptop, bridged <x64debian-ip>, tools/vm/lin.sh) done: the AppImage (install 1.9 s, folder = Mac's; hidden + visible Wayland/XWayland/Xorg races, sound) and install.sh (cmake -P policy fix for CMake 3.31; Debian SDL 3.2.10; visible race). arm64debian done 2026-12-05 (install.sh 10 s, folder = Mac's, hidden + visible Wayland races; a transient sound-tied slowdown blamed on Fusion's arm64 HD Audio, docs/native-builds.md). arm64win11 done 2026-12-05 (install.cmd under x64 emulation 5:21, folder = others, visible race in the desktop session via a scheduled task: whole, SVGA3D GL 4.3, sound; from SSH llvmpipe fails under emulation). 8.3.4 complete; maybe later a native arm64 Windows build (the arm64 VM at <arm64win11-ip>; x64 emulation and maybe a native arm64 build). Pointer hidden with focus (user's choice; SDL relative mode, X11 hide+recentre without a grab) and app name + Pickup.exe's icon (window, pux-icon.png, desktop entry, macOS AppIcon.icns): done 2026-12-05 (docs/game-port.md); to check on the Windows 11 laptop: Alt+Tab with the pointer held
    - [x] 8.3.5 The Windows 11 laptop with the pointer change (2026-12-05, D:\PickupExpressTest\out2): Alt+Tab ok, the parcel in Alt+Tab and the taskbar thumbnail; the taskbar button and the .exe file showed the blank program icon -> pux-install writes pux-icon.ico (the original group, lossless) and the Windows build links it into pux-game.exe — 4abe5be (out3: the parcel on the .exe and the taskbar, user checked); the installed game renamed PickUpExpress.exe (user 2026-12-05: a name apart from the original's Pickup.exe), out4; Linux and the macOS bundle's program too: PickUpExpress (user: CamelCase where the system keeps case); the packages (8.4) use the same name
    - [x] 8.3.6 The macOS app windowed at 1x for the user (dist/macos, `PUX_WINDOWED=1 GTGL_SCALE=1`); the user's feedback: the held pointer gets in the way in a window -> windowed, the pointer is only hidden over the window and free to leave it (no relative mode, grab or warp); fullscreen keeps it held — 50e539e (the app updated; the user to check)
  - [x] 8.4 Packages that carry the game (decided 2026-12-05, user: a build script instead of an install; changes the 2026-12-04 programs-only decision for test packages): `build.sh` / `build.cmd --target=<t> --source=<the player's copy> --output=<dir>`, the game folder inside, no music for now (11.4); install.sh/install.cmd become `--target=folder`. Order (user): appimage, windows, then dmg, deb, rpm
    - [x] 8.4.1 The game writes nothing into its own folder (read-only inside packages): screenshots (`ScreenShots\`, input.h 0x41f565) to the user's folder (crt::user_dir = the settings folder) — 11ddfae (checked on a read-only folder, Mac; and from the AppImage on x64debian)
    - [x] 8.4.2 --target=appimage (the game inside; the friend's package, replaces 8.3.2's): build.sh + tools/appimage (pux-install --no-music ff957c4) — 2eadb7f. dist/PickUp_Express-x86_64.AppImage 40,323,576 bytes (38.5 MB; game 149.4 MB), sha256 e052978513897509…, fullscreen by default (-windowed / PUX_WINDOWED=1). x64debian: --help, hidden race + Print Screen (192 s, screenshot right, in ~/.local/share/pux/PickupExpress), a -windowed start ran 90 s (VNC to the VM timed out: not seen)
    - [x] 8.4.3 --target=windows (folder + zip; the .exe with the game's icon): build.cmd/build.ps1 on Windows (the Mac's antivirus rules out building it here), install.ps1 -NoMusic -NoShortcut, the zip entry by entry ('/' names, UTF-8 flag for the 13 Swedish names) — fd75720. The Windows 11 laptop: D:\PickupExpressTest\pkg\PickUp_Express-windows-x64.zip 50.4 MB, 998 files; unzipped by tar.exe identical; a hidden race from it 196 s, 59-60 fps, screenshot in the settings folder, icon group in the exe
    - [x] 8.4.4 --target=dmg: tools/dmg/build.sh (install.sh PUX_NO_MUSIC=1 PUX_UNIVERSAL=1 in build-universal; pux-relay in the bundle; ad-hoc signed; APFS image, as HFS+ broke the signature on the Swedish names) — 8857118. dist/PickUp_Express-macOS.dmg 64,540,720 bytes (62 MB), sha256 45ced5d97e79f8b5…; races from the mounted image arm64 158 s and Rosetta x86_64 201 s. Gatekeeper rejects ad hoc: the friend needs Open Anyway once (a Developer ID + notarization would avoid it: the user's call)
    - [x] 8.4.5 --target=deb, --target=rpm: scripts/linux (one Docker build for appimage/deb/rpm; build.sh outside, pack.sh inside; volume pux-linux-packages) — 714239c. /opt/pickup-express + /usr/bin links + menu entry + icon. dist/pickup-express_1.0-202612051852_amd64.deb 29.5 MB, pickup-express-1.0-202612051852.x86_64.rpm 28.8 MB. Containers: Ubuntu 22.04, Debian 13 (deb), Fedora 45 (rpm): install + race from /usr/bin 193-197 s, screenshot in ~/.local/share. x64debian (2026-12-05): apt install + upgrade, desktop-file-validate, race 192 s, gtk-launch -> main menu; found and fixed the icon bug (fallback icon in all three Linux packages: game/ moved before the copy) — f512732. Menu not seen (VNC timeout). (Helpers moved to scripts/ first, user's choice: 5670a02)
  - [x] 8.6 (optional) Viewer: Windows/Linux builds (from milestone 1) — built and checked 2026-12-05 (docs/viewer.md): Linux arm64/amd64 and Windows x64 in Docker, the Windows 11 laptop (NVIDIA), the Debian VM (Wayland); fixes: -static + UTF-8 manifest on Windows (no libc++/libunwind DLLs), the HUD released before the GL context (Mesa crashed on exit); the same in pux-drive
  - [x] 8.7 (optional) gtModern with display scaling >100%: `__COMPAT_LAYER=HighDpiAware` in the test package's gtModern .bat files; the plugin logs a "DPI:" line (window awareness, DPI, monitor size). The Windows 11 laptop at 125% on the RTX 3060 (2026-12-06; NVIDIA chosen by Windows' per-app graphics setting, which OpenGL follows): unaware 1536x864 before, per-monitor-aware 1920x1080 with it; windowed x2 1280x960 instead of x1; 165 fps, GL 4.6, no errors (docs/gtmodern.md round 3) — d00b0b1

- [ ] 9 Open research (low priority)
  - [ ] 9.1 Championship winner's name
  - [ ] 9.2 MobyGames "official extras" (Celica, Land Cruiser, Up-N-Downtown add-on)
  - [ ] 9.3 The fan sites, via Wayback
  - [ ] 9.4 Sibling game "Movie Express" (same engine?)
  - [ ] 9.5 Soundtrack composer
  - [ ] 9.6 Verify `toyota` cheat on SV/PUE2 executables

- [ ] 10 Checks left from earlier milestones (noted 2026-12-03)
  - [x] 10.1 Listen to the native sound and CD music — 2026-12-05: the user played the install.cmd build on the Windows 11 laptop with sound: effects and music right, no distortion, smooth, no tearing, Alt+Tab better than the original; car-shadow artefacts as in the original (not looked into). (Was: checked only by measurement; 3D fade/pan/Doppler follow DirectSound's docs; music volume linear, 6.8 inferred)
  - [ ] 10.2 `pux-game-clock-check` crashes (segfault in the game's clock log, clock.h:105 -> sys::log at sys.cpp:47: the test does not load the exe's strings); seen 2026-12-02, before the sound work


---

- [ ] 11 Improvements & refactors (decided 2026-12-05): everything that makes the port behave differently from the original goes here, never into the milestones, and (user 2026-12-05) the optional work too. All are for after the port, optional, maybe never done. Until then the port stays the original (menus unchanged; new abilities only as environment variables)
  - [ ] 11.1 More resolutions in Configurações: the original offers three, 320x240, 640x480 and 800x600 (the table at 0x43d8a8, `%dx%d` 0x442fb0; the resolution item is `menu.cpp` case 35, settings index 0-2 via config_get_24_0x40f330); let the player pick others (the display's modes, or common ones)
  - [ ] 11.2 Widescreen: today the 4:3 picture is pillarboxed (gtgl's SetupViewport); a wider view (the camera's field of view, the HUD and menus laid out for 16:9 and wider)
  - [ ] 11.3 The window at 2x (1280 x 960) looks aliased (user 2026-12-05): the 640 x 480 picture scaled up (4x in pixels on a HiDPI display). Draw the 3D at the window's resolution (gtgl's hires path, `GTGL_HIRES`?) or change the scaling filter; until then the user's macOS app is windowed at 1x (`PUX_WINDOWED=1 GTGL_SCALE=1 ./install.sh`). (Was 8.11)
  - [ ] 11.4 The CD music in the packages (user 2026-12-05: later, other priorities first), maybe as OGG at 256-320 kbps instead of the WAVs (300 MB). Today the packages (8.10) carry no music; install.sh/install.cmd write Music/TrackNN.wav from an image with audio. (Was 8.10.6)
  - [ ] 11.5 A GCC build: GCC 14 compiles the tree but pux-game crashes at start in CcChunkReadStream::ChunksLeft (LoadScene, bus.ccf); not strict aliasing / lifetime DSE / null checks. Linux builds use clang meanwhile. (Was 8.5.6)
  - [ ] 11.6 Faithful ports of the other releases, PUE1 (Swedish, PickUp.exe 2000) and PUE2 (English/Swedish, Pickup2.exe 2001), each with its own program's behaviour (user 2026-12-05; was 8.4). Found (docs/variants.md, 38d6e76): the port's code already plays both discs' data (with the PT-BR exe's data area and Menu/Help.txt added: a whole race each); the programs share 23% (PUE2) / 9% (PUE1) of the PT-BR code byte for byte (undercount: shifted offsets), so about 190-285 functions each to re-derive; the port's exe:: addresses become per release. The cheaper option (their data on the PT-BR engine) was declined
  - [ ] 11.7 Web build (Emscripten), the network through the relay (WebSocket/WebRTC). (Was 8.3; moved 2026-12-05, the user)

- Notes
  - XP without POSReady updates has no TLS 1.2, so IE can't reach most HTTPS sites. Tools are downloaded on the Mac and served to XP over HTTP (`python3 -m http.server 8000 --bind <mac-ip>`, `c:\tools\get.vbs`) or copied with `tools/vm/xp.sh put`. Details: `docs/dev-environment.md`

- [ ] 12 For later / not planned (2026-12-05, the user): work kept in view, with no time set
  - [ ] 12.1 Pre-public scrub: history audit (personal data, game files, secrets), then create the public repo. The user's plan (2026-12-05): a new public repository whose history agents rewrite, leaving out what must not be public (personal data, machine details, game-derived material: analysis/, captures/pxrec). (Was 8.5, before that 8.7; moved 2026-12-05.) It is the last part of the final goal: the public repository

# RE / port feasibility

Goal: a native port playable on macOS, Linux and Windows (and maybe the web), with
working internet multiplayer, in the style of the SkiFree port
(`../skifree`: Rust + miniquad, REA + Ghidra, the player supplies the original files).

Target build: the **PT-BR disc** (`Pickup.exe`, 2002-10-15), the most complete
version (PUE2 engine, 5 towns, all cheats). Later: SV PUE1 and PUE2 as data variants.

## What the binaries look like

All built with **MSVC 6.0** (linker 6.0), C++, 32-bit x86, no packer.

| Module | Size (.text) | Role |
|---|---|---|
| `Pickup.exe` | ~245 KB | Game logic: modes, AI, deliveries, menus, network, sound |
| `Cc.dll` | ~297 KB | UDS engine ("Cc"): scene/BSP/portals, camera, rigid-body physics, collision, images/fonts |
| `gtDirect3D8.dll` / `gtDirect3D.dll` / `gtSoftware.dll` / `gt3DFX.dll` | 12–40 KB each | Renderer plugins (D3D8 / D3D / DirectDraw software / Glide) |

### Why this is favourable

- **`Cc.dll` exports 1,125 C++ symbols with full mangled names**: classes, methods
  and argument types for free (`CcRigidBody::ApplyImpulse`, `CcCamera::SetPosAndTracePortals`,
  `PhSphere::GetBspCollision`, `GtImage::Convert(GT_FMT)`, `CcLoadedScene::GetNullByName`…).
  `Pickup.exe` imports 153 of them, so every engine call site in the game is labelled.
  This is far better than SkiFree, where every name had to be invented.
- **Renderers are thin plugins** behind a `GtDevice` interface (`dllCreate/dllName/dllVer`
  exports; `ProcessPoly`, `Blit*`, `Fill`, `Fog*`, clip window). One new backend
  (miniquad/wgpu) replaces all four; no need to understand D3D8 itself.
- Small code size overall (~550 KB of x86 across exe + engine).
- Assets are on disc in UDS formats (`.gti` chunked container `GtIm`, `.ccf`, `.vcfg`,
  `.spn`, `.lang`), with no archive or encryption. Music is plain CD-audio (already ripped).

### Platform surface to replace (`Pickup.exe` imports)

| API | Use | Port replacement |
|---|---|---|
| DINPUT (`DirectInputCreateA`) | Keyboard/joystick | miniquad / gilrs |
| DSOUND | Sound effects | any audio crate |
| WINMM `mciSendCommandA` + mixer | **CD-audio music** + volume | play WAV track files written from the player's image (decided 2026-12-03; [cd-music.md](../game/cd-music.md)) |
| AVIFIL32 | AVI video playback (intros) | decode once at extract time, or skip |
| WSOCK32 (socket, bind, sendto, recvfrom, setsockopt, gethostbyname…) | **LAN multiplayer** over UDP | see below |
| SHELL32 `ShellExecuteA` | "Patrocinadores" opens sponsor URLs | open URL / no-op |
| RPCRT4 `UuidCreate` | Player/session ID | uuid crate |

## Multiplayer

The original only speaks **UDP on a LAN** (sendto/recvfrom + setsockopt, which probably
means broadcast discovery; "Conectar" lists the servers found). The official FAQ
says internet play was never supported. Options, increasing in effort:

1. **Wire-compatible LAN**: reimplement the same UDP protocol, so a port can play
   against the original exe on a LAN. This is also how the port's netcode gets validated.
2. **Internet play**: same protocol, plus direct IP join and a tiny relay/lobby
   server instead of broadcast discovery. NAT traversal comes through the relay.
3. Modern rollback/lockstep would mean redesigning the sim. Not needed for a
   faithful port.

Decided 2026-12-03 (milestone 7 plan): options 1 and 2. Reference captures come from two
copies of the original on two XP VMs. The IPX links are ported but unavailable natively, as on
a PC without IPX. A server is joined by address through an option only (`PUX_CONNECT`), so the
menus stay the original's. The relay is written and tested locally in milestone 7; public
hosting belongs to milestone 8. Internet play is for the port; the original stays on the LAN,
where it can play against the port.

Done as planned (2026-12-04): the port plays the original on a LAN in every build, and over
the Internet through `pux-relay` with a code (checked between the Mac and a VM with no port
forward). The original's timings were kept: races hold at 200 ms each way and 10% loss,
though one lost ping in a lobby can time a player out, as in the original.

## Main risks

- **Physics fidelity**: the game uses the engine's rigid-body ODE solver (`CcODE::EulerODE`)
  and BSP collision in floating point. Bit-exact replays like SkiFree's are harder:
  x87 80-bit precision vs SSE/wasm f32/f64. Decided: "faithful" (IEEE `float`, measured
  at 97-100% of calls identical to the original), with our bit-exact x87 `Cc.dll` as the
  reference ([cc-replacement.md](../port/cc-replacement.md#decision-2026-11-29-faithful-with-the-x87-build-as-the-oracle)).
- **Scope**: this is a 3D engine (BSP, portals, lighting, projectors) and several game
  modes with AI drivers, roughly **10–20×** SkiFree's logic. It's doable in stages.
- **Ground truth**: a Windows XP VM (or Wine with a dgVoodoo-like wrapper) is needed
  to capture reference behaviour, as `vm-ground-truth.md` does in the SkiFree repo.
- **Legal**: same model as SkiFree, with no game files in the repo and the user supplying
  their disc. Unlike SkiFree, there's **no official free download**; see
  [distribution.md](distribution.md).

## Suggested milestones

1. **Asset tools**: decode `.gti` (images/meshes?), the scene/town format, `.ccf`/`.vcfg`,
   `.lang`. Build a viewer that renders a town with a free camera. *(Proves the engine
   data model; no game logic yet.)*
2. **Engine core**: port `Cc` scene + BSP/portal culling + renderer backend.
3. **Driving**: port `CcRigidBody` / collision + vehicle model. Drive a car in a town.
4. **Game logic**: Delivery Express (packages, fuel, money, environmental bonus, AI rivals),
   then Thunder Race / Formula Express, menus, championship, cheats.
5. **Sound**: SFX (the DirectSound layer replaced). *Milestone 4 is silent and
   single-player (decided 2026-11-30); sound, CD music and network are milestones of
   their own.*
6. **CD music**: the CD-audio tracks from the player's disc (done 2026-12-03:
   [cd-music.md](../game/cd-music.md)).
7. **Multiplayer**: LAN protocol compatible with the original, then internet relay (done
   2026-12-04: [network-protocol.md](../game/network-protocol.md), [relay.md](../port/relay.md)).
8. **Native builds and release**: native builds for macOS (arm64, x86_64), Linux (arm64,
   x86_64) and Windows x64 done 2026-12-04, each playing a whole race and a network
   session against the Mac ([native-builds.md](../port/native-builds.md)); the install script and
   the packages that carry the game ([install.md](../port/install.md)). Done 2026-12-06; the
   public release waits for the history scrub (ROADMAP 12.1). The other releases (PUE1, PUE2) and the web build left this milestone on 2026-12-05:
   [improvements.md](improvements.md) 10.4, 10.5 and 10.7.

## Final goal (2026-11-29; the last milestone's deliverable)

**Reached on 2026-12-05 but for the public repository:** `install.sh` / `install.cmd`
take the player's own copy and an output folder and build a playable game, checked on
macOS, Debian (amd64, arm64) and Windows 11 (x64, arm64) ([install.md](../port/install.md)); the
packages of `build.sh` / `build.cmd` carry the game to other computers. The public
repository waits for the history scrub (ROADMAP 12.1, for later).

The repository is public (our code only). A player clones it, has their own copy of the
game (ISO, CD or a folder), and runs one script that takes that copy and an output folder
and produces a playable game for their platform: it builds our programs and copies the
files it needs from the player's copy (the assets, and the original `Pickup.exe` only as
a data file for its strings and tables). Nothing from the game is in the repository.

Decided 2026-12-04: the script **builds our programs from source** on the player's machine
(no prebuilt binaries are shipped), with as little to install first as can be (SDL built
from its source; on Windows the compiler fetched by the script). The release path comes
first (packaging and the script for the PT-BR disc, then a test by a friend), then the other
disc versions, then the web build.

## Verdict

**Plausible**, and better positioned than SkiFree in one key way: the engine's symbol
names are exported. The hard parts are scope (a full 3D engine plus physics) and
floating-point fidelity, not obfuscation or missing information. A town viewer
(milestone 1) is a few sessions of work. A playable single-player Delivery Express
is a substantial but realistic project.

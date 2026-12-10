# Stack research

Goal: pick a language and libraries for a faithful, reverse-engineered port of
PickUp Express (PT-BR build) to macOS, Linux and Windows (web optional), with
working LAN and internet multiplayer.

## What this game needs (and how it differs from SkiFree)

| Need | SkiFree | PickUp Express |
|---|---|---|
| Rendering | 2D sprites | **3D**: textured polys, BSP/portal culling, fog, lighting, 2D blits for HUD |
| Logic | ~small C | **C++ classes** (MSVC 6, vtables), ~550 KB x86 across exe + engine |
| Physics | integer-ish | **float rigid bodies** (ODE Euler solver), BSP collision |
| Audio | 9 SFX | SFX + CD music tracks |
| Network | none | **UDP** LAN protocol, to extend to internet |
| Original modularity | one exe | exe + `Cc.dll` (1,125 exported C++ symbols) + renderer plugins (`gt*.dll`) |

The last row matters most for the choice below.

## The key strategic choice: incremental replacement vs. clean port

1. **Clean port** (the SkiFree way): RE everything, then write the new program. You
   see nothing running until a large part of the engine is done. Validating
   against the original means comparing two separate programs.
2. **Incremental replacement** (the re3/reVC, OpenRCT2 and Arx-era decomp way): the
   original exe keeps running while its parts are swapped one by one for
   our code, so the game stays playable at every step and every replaced function
   can be checked against the original.

PickUp Express is unusually well suited to (2) because of its seams:

- **Renderer plugins:** write `gtModern.dll` implementing the `GtDevice`
  interface (`dllCreate/dllName/dllVer`, `ProcessPoly`, `Blit*`, `Fill`,
  `Fog*`). This is **the first deliverable**: the original game running in
  a window on modern Windows with no XP VM or dgVoodoo, and it teaches the
  whole render data path. (Wine was dropped as a target on 2026-11-25; see
  [gtmodern.md](../port/gtmodern.md).)
- **`Cc.dll`:** a drop-in replacement that exports the same mangled names,
  reimplemented class by class and tested against the original exe. Started: exports
  not implemented yet forward to the original ([cc-replacement.md](../port/cc-replacement.md)).
- **`Pickup.exe`:** hooked or recompiled function by function last. Then everything
  is ours and builds natively for every platform.

Option (2) requires producing **32-bit x86 Windows binaries with the MSVC C++ ABI**
(thiscall, MSVC name mangling, vtable and class layout compatible with MSVC 6). That
narrows the language choice sharply.

## Language options

| Language | MSVC-6-ABI drop-in DLLs | Mapping from decompiled code | Cross-platform/web | Verdict |
|---|---|---|---|---|
| **C++ (C++20, clang/clang-cl)** | **Yes**: `clang-cl --target=i686-pc-windows-msvc` emits matching mangling and thiscall from macOS/Linux; `.def` files for exact exports | 1:1: classes, vtables, struct layouts, float code come out of Ghidra as C/C++ | Excellent (SDL3/sokol/bgfx; Emscripten for web) | **Recommended** |
| C (C17) | Partly: can fake thiscall/vtables by hand, but it's painful with 1,125 C++ exports | Good for functions, poor for the class hierarchy | Excellent | Second choice |
| Rust | **No practical way** to export MSVC C++ classes/thiscall; only a clean port | Needs re-modelling of classes and unsafe aliasing everywhere | Excellent (wgpu/miniquad) | Good for a clean port only |
| Zig | Can target i686-windows and call C ABIs, but no MSVC C++ class ABI | Like C | Very good | Niche |
| C# (FNA/MonoGame), Odin, Go | No | Re-modelling | Good | No |
| Godot / Unity / Bevy (engines) | No | Would reimplement on top of a foreign engine (fidelity loss) | Good | No: this is a port of an engine, not a game on an engine |

**Why not Rust again:** Rust won for SkiFree because it was a clean port of a small C
program. Here, the drop-in path is the best way to validate a float-heavy 3D
physics engine and to stay playable early, and Rust can't do it. A Rust clean
port stays possible later, using the C++ version as the reference.

## Platform layer options (for the native build)

| Library | Window/input | 3D graphics | Audio | Network | Web | Notes |
|---|---|---|---|---|---|---|
| **SDL3** (+ SDL_GPU) | ✅ incl. gamepads | SDL_GPU: Vulkan/Metal/D3D12. Or plain OpenGL 3.3 / GLES3 | ✅ | SDL_net 3 (UDP), or plain BSD sockets | ✅ Emscripten (WebGL2 via the GL path) | Most mature; huge user base; ports like OpenRCT2 and re3 forks use SDL |
| sokol (sokol_app/gfx/audio) | ✅ (gamepads weaker) | GL/GLES3/Metal/D3D11/WebGPU | ✅ | none (use sockets) | ✅ | Tiny single-header C. Great for wasm. Less input/gamepad polish |
| bgfx | via SDL/GLFW | All backends | — | — | ✅ | Powerful but heavier build; overkill for 2000-era geometry |
| raylib | ✅ | GL only (fixed-function-like API) | ✅ | — | ✅ | Easy, but its own math/model conventions get in the way of a faithful renderer |
| GLFW + OpenGL | ✅ (no audio) | GL 3.3 (deprecated on macOS, still works) | — | — | partial | Needs more glue |

The geometry is year-2000 (few thousand polys per frame, fixed-function style).
Any backend works, and the deciding factors are portability, input, audio
and web support. **SDL3** covers all of them in one dependency. Render with
**SDL_GPU** (Metal on macOS, Vulkan/D3D12 elsewhere) or with **OpenGL 3.3/GLES3**
if the web build matters early (WebGL2). The renderer sits behind the game's own
`GtDevice` interface, so this can change later without touching game code.

## Networking

- Keep the **original UDP protocol** (Winsock 1.1: `sendto/recvfrom`, likely
  broadcast discovery) so the port interoperates with original exes on a LAN.
- Internet: direct IP join plus a small **relay/lobby server** (same language, or
  anything; it only forwards UDP datagrams) for NAT traversal. Browser builds
  would need WebSocket/WebRTC through that relay.
- Library: plain BSD sockets behind a tiny wrapper (Winsock/POSIX differ
  very little), or SDL_net 3. ENet only if we drop wire compatibility.

## Tooling

- **RE:** Ghidra (C++ class recovery helped by the exported mangled names; import
  `Cc.dll` exports first). REA as used in SkiFree.
- **Build:** CMake + clang for the native port. The Windows-x86 drop-in DLLs are
  cross-compiled from macOS with `clang-cl` + `lld-link` and **no** Windows SDK or MSVC
  CRT (hand-written declarations, import libraries from `.def` files, msvcrt.dll as the
  runtime, as `Cc.dll` uses); the xwin CRT/SDK first planned here turned out
  unnecessary. See [gtmodern.md](../port/gtmodern.md#build).
- **Run the original on macOS/Linux:** not a goal. Wine was tried (Apple Silicon,
  Rosetta, WoW64) and dropped on 2026-11-25: the game crashes while loading with every
  renderer, and Wine would only show how the game behaves in Wine. macOS/Linux get the
  native port ([gtmodern.md](../port/gtmodern.md#wine-on-macos-apple-silicon)).
- **Verification:** per-function differential tests (call the original and ours
  with the same inputs inside the process), replay capture of inputs and positions.
- **Float fidelity:** decided after measuring (2026-11-29): faithful. The original's x87
  ran at 24-bit precision under Direct3D (not the 53-bit Windows default); IEEE `float`
  intermediates reproduce it almost exactly, and the x87 build of our `Cc.dll` stays as
  the reference. See [cc-replacement.md](../port/cc-replacement.md#decision-2026-11-29-faithful-with-the-x87-build-as-the-oracle).

## Recommendation

**C++20 + SDL3** (OpenGL 3.3/GLES3 or SDL_GPU behind the game's `GtDevice`
interface), CMake + clang/clang-cl, plain UDP sockets with a small relay for internet
play. Use the **incremental drop-in strategy**:

1. `gtModern.dll`: the original game runs natively-windowed on modern Windows.
2. `Cc.dll` replacement, class by class, diff-tested against the original.
3. `Pickup.exe` logic, function by function.
4. Remove the Windows shims and build natively for macOS/Linux/Windows (+ Emscripten).
5. Internet multiplayer via relay.

Alternatives, if you prefer:
- **C + sokol**: smaller and leaner, very web-friendly, but you lose the C++
  ABI drop-in path for `Cc.dll`.
- **Rust + wgpu/miniquad clean port**: same as SkiFree. Nothing is playable until
  late, and validation is harder.

## Decisions for milestone 4 (2026-11-29)

Taken by the project owner when milestone 4 (game logic) started:

| Question | Decision | Consequence |
|---|---|---|
| How the rest of `Pickup.exe` (modes, packages, money, fuel, AI drivers, championship, menus, HUD; about 200 KB of x87, seven times the vehicle) is ported | **Faithfully, from the assembly**, as the vehicle was: each function ported from the disassembly (templated on the value type where it computes in floating point), checked against recordings and snapshots of the original | Replays of the original are the acceptance test; every function needs its disassembly read, not only Ghidra's pseudo-code |
| How the game draws (towns, cars, menus, HUD) | **The game's own path**: `src/cc`'s renderer (cameras, render lists, fonts, sprites) into a native `GtDevice` on OpenGL (from `gtModern`), registered with `native::add_device` | The viewer's renderer stays for the viewer tools; `pux-drive`'s drawing is replaced once the game draws itself |
| Native program only, or also a drop-in `Pickup.exe` | **Also a 32-bit drop-in `Pickup.exe`** that runs with the original data, `Cc.dll` and renderer plugins on the XP VM | The game code builds for the 32-bit MSVC ABI too (as `src/cc` does), so it can be checked inside the original environment |
| How ported game code reaches the VM before the port is complete (an exe cannot forward to another; `Pickup.exe` has no relocations) | **Substitution inside the original.** The game code builds into a 32-bit DLL loaded by the `dinput.dll` proxy, which patches the original's functions one at a time to jump to ours. In that build the game's globals are the original's, at their fixed addresses; natively they are our own storage, behind one accessor. The standalone exe comes when nothing original is left | Every ported function runs in the real game as soon as it is written; the globals and the original's functions not yet ported are reached through a table of addresses |
| Where the native game gets `Pickup.exe`'s initialized data (`.rdata`/`.data`: tables, strings, file-name formats, initial values) | First *transcribed into the source*; **revised the same day: read from the player's `Pickup.exe`** on the CD, as a data file (its code is never used). Ported code reads it by address (`src/game/exe.h`): the live image in the substitution build, a copy of the two sections loaded at start-up natively (since 10.6 from `pux-exe.dat`, which `pux-install` writes from the player's exe: the installed game keeps no exe, [pux-exe-dat.md](../formats/pux-exe-dat.md)). Single numeric constants the instructions load (a `1.0f`, `1e-5`) may stay in the code with their address | Nothing from the exe in the repository; the native game, and our own `Pickup.exe` in the end, need the PT-BR `Pickup.exe` from the disc beside the other assets |
| How complete Milestone 4's game is in sound and multiplayer (2026-11-30) | **Silent and single-player.** The game-side code that calls sound, CD music and the network is ported; the layers themselves (DirectSound, MCI, UDP/IPX) are stubs natively and in our standalone `Pickup.exe` until their own milestones: 5 Sound, 6 CD music, 7 Network | The native game and our `Pickup.exe` run every mode and menu without sound; the Multiplayer menu finds no game |

## Decisions for milestone 3 (2026-11-29)

Taken by the project owner when milestone 3 (driving) started:

| Question | Decision | Consequence |
|---|---|---|
| How the vehicle code (`Pickup.exe`, about 28 KB of x87: the 100 Hz vehicle body, wheel forces, steering) is ported and verified | **Shared templated code, tested inside the real game, then by replays.** Same pattern as the collision code (`ph_impl.h`): an x87 instance checked against the original, a `float` instance for the port. `Pickup.exe` cannot be loaded into a test process (relocations stripped, fixed at 0x400000), so the function-level test runs inside the game on the XP VM. Our `Cc.dll`, which `Pickup.exe` loads, starts it when an environment variable is set, and calls the original vehicle functions and ours on the same states. Whole races are then compared through the replay harness. | A test entry point in our `Cc.dll`; the vehicle's functions need decompiling first (Ghidra never analysed the vtable-only methods) |
| How the native engine gets physics, collision and the vehicle | **It links all of `src/cc`** (built with `CC_PORTABLE`) as its core: `CcWorld`, `CcRoom`, `CcObject`, the clip chain and the rest, replacing `src/engine`'s own loader and line test. | Every class must work with compiler-chosen layouts before the engine runs natively on 64-bit (the arm64 Mac): all 1,282 layout checks ([cc-replacement.md](../port/cc-replacement.md#portable-build-check-2026-11-29)). wasm32 already compiles |
| How the engine runs `src/cc` on 64-bit (2026-11-29, asked after the arm64 check failed on 1,282 layout checks) | **32-bit pointers in an arena.** Every pointer field becomes a `Ptr32<T>`: a plain pointer on 32-bit builds (the drop-in DLL, wasm32), a 32-bit offset into one 4 GB region on 64-bit, where all game objects are allocated. Offsets, sizes and dword copies stay as in the original. | An arena allocator; the pointer fields typed; the few objects that live on the stack moved into the arena. Classes with virtual functions get an 8-byte vtable pointer on 64-bit: with 4-byte packing their fields move by 4 bytes, a fixed shift that the offset helpers and layout checks account for. *Refined in the implementation:* the arena's base is the program's own image, so statics need no change, and the heap is reserved just above it ([cc-replacement.md](../port/cc-replacement.md#64-bit-native-build-2026-11-29)) |
| How the vehicle port is verified (2026-11-29, after `src/cc` ran natively and matched the original's `PhLine` and rigid bodies; the game crashes under Wine on the Mac) | **Offline snapshots.** One VM session records, in a scripted race, each car object before and after every vehicle update plus the `Cc.dll` calls it makes (`pxrec`); the port is then built and checked on the Mac against those snapshots, with the town loaded natively. A final in-game substitution replay on the VM confirms it. | No VM round trip per iteration; the recording must capture everything the update reads outside the car object (the vehicle's configuration, the rooms, the game's constants), which the RE of the update lists first |
| How recording and replay hook into the original game | **A `dinput.dll` proxy** in `C:\PickupProxy` beside `Pickup.exe`. It records or replays DirectInput device state, and patches `Pickup.exe`'s imports of `Cc.dll`'s integrator to log every body's state per 100 Hz step. | The reference runs on the original `Cc.dll`, so it is fully original; nothing is installed or modified |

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
  [gtmodern.md](gtmodern.md).)
- **`Cc.dll`:** a drop-in replacement that exports the same mangled names,
  reimplemented class by class and tested against the original exe. Started: exports
  not implemented yet forward to the original ([cc-replacement.md](cc-replacement.md)).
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
  unnecessary. See [gtmodern.md](gtmodern.md#build).
- **Run the original on macOS/Linux:** not a goal. Wine was tried (Apple Silicon,
  Rosetta, WoW64) and dropped on 2026-11-25: the game crashes while loading with every
  renderer, and Wine would only show how the game behaves in Wine. macOS/Linux get the
  native port ([gtmodern.md](gtmodern.md#wine-on-macos-apple-silicon)).
- **Verification:** per-function differential tests (call the original and ours
  with the same inputs inside the process), replay capture of inputs and positions.
- **Float fidelity:** decided after measuring (2026-11-29): faithful. The original's x87
  ran at 24-bit precision under Direct3D (not the 53-bit Windows default); IEEE `float`
  intermediates reproduce it almost exactly, and the x87 build of our `Cc.dll` stays as
  the reference. See [cc-replacement.md](cc-replacement.md#decision-2026-11-29-faithful-with-the-x87-build-as-the-oracle).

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

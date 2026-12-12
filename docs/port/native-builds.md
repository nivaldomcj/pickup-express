# Native builds: macOS, Linux, Windows (milestone 8.1)

The native programs (`pux-game`, `pux-relay`, the viewer and the checks) build from one
CMake tree for macOS (arm64, x86_64, or both in one universal binary), Linux (arm64,
x86_64) and Windows (x64). Every build is 64-bit with the port's `float` arithmetic
([game-port.md](game-port.md#one-source-three-builds)). The 32-bit Windows programs for
the XP VMs (our `Pickup.exe`, `Cc.dll`, `pxgame.dll`, `pxrec`) are another matter:
[dev-environment.md](../dev/dev-environment.md#windows-builds-through-docker-and-the-hex-transfer).

## Building

| Target | How | SDL3 |
|---|---|---|
| macOS, this Mac's architecture | `cmake -S . -B build -G Ninja && cmake --build build` | Homebrew's (`brew install cmake ninja sdl3`) |
| macOS universal (arm64 + x86_64) | `cmake -S . -B build-universal -G Ninja -DPUX_BUNDLED_SDL=ON "-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0`, then `ninja -C build-universal pux-game pux-relay` | built from source, linked in |
| Linux arm64 / x86_64 | `tools/docker/linux.sh [-a arm64\|amd64] build` (Debian trixie, clang 19), into the Docker volume `pux-linux-<arch>` | Debian's (3.2.10) |
| Windows x64 | `tools/docker/windows.sh build` (llvm-mingw 20261202, clang 23, UCRT), into the Docker volume `pux-windows-x64` | built from source, linked in |

`PUX_BUNDLED_SDL=ON` downloads SDL 3.4.22's source release (pinned by its SHA-256 in
`CMakeLists.txt`) and links it in statically, so a program needs no SDL installed: the
universal macOS build (Homebrew's SDL is arm64 only), Windows, and the packages of 8.2.

On Linux, `-a amd64` runs emulated on an arm64 Mac (Docker Desktop's Rosetta) and takes
about as long as arm64: 2.5 minutes for the whole build.

The Windows build stays in its Docker volume: the Mac's antivirus blocks reading Windows
binaries on the Mac's disk ([dev-environment.md](../dev/dev-environment.md)). It is linked
statically (no libc++ or SDL DLL); `pux-game.exe` imports only system DLLs (the UCRT,
`USER32`, `WS2_32`, `WINMM` and the like).

The player's install (`install.sh`, `install.cmd`) builds the same tree:
[install.md](install.md). No Python is needed to build: the list of pending callees comes
from `cmake/game_lists.cmake` (the same file `tools/re/game_lists.py` writes). GCC builds
and plays it too since 10.11 ([10.11-gcc.md](../project/roadmap/10.11-gcc.md)): `install.sh`
takes GCC when there is one; `tools/docker/linux.sh -c gcc` builds with Debian's GCC (its own
volume, `pux-linux-<arch>-gcc`); the packages stay on clang. The whole project is compiled
without strict aliasing (`-fno-strict-aliasing`: the game reads one word as an integer and
as a float, as the original's machine code does).

## Running without a screen

Both Docker scripts run `pux-game` hidden (`PUX_HIDDEN=1`) on the player's game folder,
for scripted checks:

```sh
tools/docker/linux.sh run <game folder> <out> PUX_SCRIPT=/repo/tools/native/express-end.txt PUX_SHOT=4000:/out/race.ppm
tools/docker/windows.sh run <game folder> <out> 'PUX_SCRIPT=Z:\repo\tools\native\express-end.txt' 'PUX_SHOT=4000:Z:\out\race.ppm'
```

Linux runs under Xvfb with Mesa's software OpenGL (llvmpipe); Windows runs under Wine 10
in an amd64 container, also on Xvfb and llvmpipe. Under Docker's Rosetta, Wine has to be
started as `/usr/lib/wine/wine64`: the `wine` launcher fails there. Any fault in the
program (an access violation, an `abort`) shows only as `rosetta error: invalid gdt
selector index 5`, since Wine's signal handling does not run under Rosetta, so a crash
is found with prints (below).

## What had to change

### The stacks inside the arena

Natively, a pointer the original keeps in a 32-bit field is an offset from the arena's
base, the start of the program's image (`src/cc/ptr32.h`,
[stack-research.md](../project/stack-research.md)). The original's code also keeps pointers to its
own stack objects in such fields: a list built on the stack and handed to the scene, a
message built in a local. On macOS arm64 the stacks happen to lie within 4 GB above the
image (the image at `0x100000000`, the main stack near `0x16f000000`). Elsewhere they do
not, and the first such pointer stops the program (`Ptr32: 0xffffd2392330 is outside
the arena`, Linux arm64, just after the main menu was drawn).

| Platform | Main thread | Link threads (`sys_net.cpp`) |
|---|---|---|
| macOS arm64 | as it is (inside already) | an arena stack each |
| macOS x86_64, Linux | switched to an 8 MB arena stack (`ucontext`, `src/cc/native/stack.cpp`): the same thread, so still SDL's main thread | an arena stack each (`pthread_attr_setstack`), 1 MB, Windows' default for the original's `CreateThread` |
| Windows | as it is: the program loads at `0x10000` with no ASLR, and Windows puts every thread's stack above it; the main stack is reserved at 8 MB, as on the others | as they are |

A link thread's stack belongs to its slot and is used again only after its thread has
been joined: a thread whose handle is closed is no longer detached, the next
`create_thread` joins it (it has ended by then).

### Windows

- **The arena:** its base is `__ImageBase`; the heap is reserved and committed with
  `VirtualAlloc` at a fixed address within 4 GB above it (pages come on first touch).
- **Sockets:** the native socket layer (`src/game/sys_net.cpp`) has a small `os` section,
  BSD sockets or Winsock 2. On Windows every socket is non-blocking and a read waits in
  `WSAPoll` first (what `MSG_DONTWAIT` gives elsewhere); a datagram larger than the buffer
  fails with `WSAEMSGSIZE` (`MSG_TRUNC` elsewhere); the simulator's copy of a closing
  socket is made with `WSADuplicateSocket`. `pux-relay` builds there too.
- **LLP64:** `long` is 32-bit on Windows; four casts of a pointer to `unsigned long` in
  `src/cc/gtfile.cpp` became `uintptr_t` (the bits the original reads past a file's end).

### A null object kept null

The game's shutdown, also run once at start-up, calls `device(g)->Release()` on a null
device, as the original does: `GtDevice::Release` tests `this` for 0. The Windows build
crashed there at its first start: the compiler took the call as proof that the device's
32-bit word was not 0, dropped the word's test in the decode, and passed the arena's base
as `this` (`movl 0x12e8(%rsi),%ecx; addq (%r14),%rcx; callq GtDevice::Release`). The
other builds compiled the same source with the test kept, by chance. The decode of a
32-bit word (`pux::cc::decode`) now ends in a compiler barrier, so a null stays null on
every build. Found by bisecting with prints under Wine.

### A hidden window's size, synced

A hidden window is sized to the game's mode (640 x 480) when the renderer sets it. X11
applies a new size later, and until then the renderer drew at the window's first size:
under Xvfb the menus came out at 512 x 384 in a corner of the 640 x 480 picture, while
the race and the results, drawn later, were whole. The hidden path now waits for the
size (`SDL_SyncWindow`), as the visible one already did.

## Checked (2026-12-04)

Each build played `tools/native/express-end.txt` hidden: the menus, a 1:30 Delivery
Express against two computer drivers, Bonus, Resultados, back to the setup and out. The
AI's results differ from run to run on every platform (the race runs on the real clock),
so the check is that the session runs whole and draws right, not equal numbers.

| Build | Where | Result |
|---|---|---|
| macOS arm64 | the Mac | whole session; also a two-player session (`net-session.sh`) with the link threads on arena stacks: every datagram both ways |
| macOS x86_64 (universal binary) | the Mac, `arch -x86_64` (Rosetta) | whole session, 3 min 21 s |
| Linux arm64 | Docker, Xvfb, llvmpipe | whole session, 3 min 13 s |
| Linux x86_64 | Docker (Rosetta), Xvfb, llvmpipe | whole session |
| Windows x64 | Docker (Rosetta), Wine 10, Xvfb, llvmpipe | whole session, 3 min 21 s |
| Windows x64, built by `install.cmd` (2026-12-05) | the Windows 11 laptop (NVIDIA RTX 3060, OpenGL 4.6), hidden, started over SSH | whole session, 3 min 15 s ([install.md](install.md#checked-2026-12-04-2026-12-05)) |
| Linux x86_64, the AppImage (2026-12-05) | Debian 13 in a VMware VM on the Windows 11 laptop (VMware SVGA3D, OpenGL 4.3; PipeWire): hidden, and visible on Wayland, XWayland and Xorg | each whole, 192-214 s, 59-60 fps visible ([install.md](install.md#a-test-package-for-linux-the-appimage-86)) |
| Linux x86_64, built by `install.sh` with Debian's SDL 3.2.10, clang 19, CMake 3.31 (2026-12-05) | the same VM, visible on Xorg | whole, 212 s (after the `cmake -P` policy fix: [install.md](install.md#checked-2026-12-04-2026-12-05)) |
| Linux arm64, built by `install.sh` (Debian 13, SDL 3.2.10, clang 19; 2026-12-05) | Debian 13 arm64 in VMware Fusion on the Mac (SVGA3D, OpenGL 4.3): hidden, and visible on GNOME Wayland with sound | whole; see the note below on the visible run's frame rate |
| Windows x64 under emulation on Windows 11 arm64, built by `install.cmd` (2026-12-05) | a VMware Fusion VM on the Mac (SVGA3D, OpenGL 4.3), visible in the desktop session with sound | whole, 200 s, 56-62 fps; from SSH only llvmpipe, which fails under the emulator ([install.md](install.md#checked-2026-12-04-2026-12-05)) |

Network play across platforms (8.1.7): the Mac's `pux-game` hosting
(`tools/native/net-host-remote.txt`), a Docker container's joining 10 s later
(`net-client-remote.txt`): the server list, the lobby, chat, Pronto, the race, Bonus,
Resultados and the client leaving. Docker Desktop passes the container's UDP to the Mac
through its own NAT (the host sees the client at `127.0.0.1`, the client the host at
`host.docker.internal`, `192.168.65.254`), much as a home router would.

| Client | Joined by | Result |
|---|---|---|
| Linux arm64 | the relay on the Mac (`pux-relay 19951`, code `XPLAT`) | every datagram both ways (7,022 to the client, plus 5 server list answers; 5,676 from it); the server list showed "Host: 10.89.0.1"; the same bonus on both screens |
| Windows x64 under Wine | `PUX_CONNECT=host.docker.internal` | every datagram both ways (7,007 and 5 answers to the client; 5,647 of its 5,648 at the host, the last its leave, sent 2 ms after the host's script had quit); the same bonus on both screens |
| Windows x64 on the Windows 11 laptop (2026-12-05, 8.3.3), built by `install.cmd`, hidden, started over SSH | **the server list's LAN broadcast** (no `PUX_CONNECT`): the Windows 11 laptop's `0x21` reached the Mac from `<laptop-ip>` through the real Ethernet adapter, not VMware's VMnet1/VMnet8 | every datagram both ways while both ran (7,104 to the Windows 11 laptop, all received; 5,742 from it, plus the first 5 broadcasts); the Windows 11 laptop's leave and its later broadcasts were sent after the host had closed its socket (clocks lined up on the first broadcast). Four in the lobby (two humans, two computer drivers), the same results on both screens. Windows' first `gethostbyaddr` of the Mac took about 3.6 s (the answer came at 0.08 s, the name at 3.7 s), so the list still said "Servidor não disponível" at frame 450 (the original makes the same call; inferred cause) |

Captures in `captures/m8/` (the Windows 11 laptop: `captures/m8/laptop-net1/`) and `captures/linux1/` (git-ignored).

**The arm64 VM's visible run with sound** (2026-12-05) first ran at 19-20 fps (568 s), and short menu runs at 35-40 fps with sound against 60 without, with every real SDL audio driver (PipeWire, PulseAudio, ALSA) and 60 with `dummy`. Timed with a temporary patch: the mix took 0.015 ms a call on average (the lock is not the cost), while PipeWire pulled only about 22,000 frames a second of the 44,100 Hz stream (24 calls of 940 frames; the `dummy` driver pulled 44,000) and its output logged 1,978 underruns: Fusion's emulated HD Audio on arm64 does not take sound in real time. Later the same runs held 57-60 fps with sound, and the slowdown did not come back; another program playing sound at the same time had not slowed the game. Taken as the VM's (unexplained); the other machines never lost frames to sound. The VM's screen blanks after a few idle minutes, and Fusion's VNC sends nothing then (the MCP times out).

Windows on a real Windows machine ran on 2026-12-05 (the row above: the Windows 11 laptop's link threads,
on Windows' own stacks, worked). A Linux desktop with a GPU driver and sound ran on 2026-12-05 too (Debian 13 in a VM, the rows
above). Not run yet: the Windows 11 laptop hosting: VMware's NAT service (`vmnat`) holds UDP 19900 there for the forward to
XP VM1 even with the VMs off, so a game on the Windows 11 laptop cannot bind the host's port while that
forward exists ([vm-ground-truth.md](../dev/vm-ground-truth.md#network)).

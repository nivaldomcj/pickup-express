# `gtModern.dll`: an OpenGL renderer plugin for the original game

Milestone 2's first deliverable: a drop-in renderer plugin, like `gtDirect3D.dll`, so
the **original** `Pickup.exe` + `Cc.dll` can run windowed on modern Windows without
DirectX 7. Wine is not a target (decided 2026-11-25: it would only show how the game
behaves in Wine, and the end goal is a native port). Interface: [renderer-plugin.md](../engine/renderer-plugin.md). Code:
`src/gtmodern/`.

Status (2026-11-26): builds, matches the original plugin's ABI slot for slot, and
**runs the game on Windows XP** (the ground-truth VM, VMware's OpenGL driver) and on
**Windows 11 with a real GPU** (Intel UHD, 165 Hz; the NVIDIA RTX 3060 and display scaling at 125% on 2026-12-06, [round 3](#round-3-display-scaling-and-the-nvidia-gpu-2026-12-06)): menus, races, pause, Alt+Enter,
quitting, fullscreen and windowed. The main menu is pixel-identical to `gtDirect3D` on
XP and differs in 34 pixels by 1 level on the Intel GPU (see
[Windows XP VM](#windows-xp-vm-ground-truth) and
[Testing on a real Windows PC](#testing-on-a-real-windows-pc)). Under Wine on this
Mac the game crashes while loading, with the original renderers too (see
[Wine on macOS](#wine-on-macos-apple-silicon)); not pursued, since the end goal is a
native port.

## Build

```sh
brew install llvm lld                                   # once (clang-cl, llvm-dlltool, lld-link)
src/gtmodern/build.sh extracted/Pickup-Express_Win_PT-BR_CD/disc
# -> build-gtmodern/gtModern.dll (+ .map); "49 slots, 0 mismatches"
```

Cross-compiled from macOS with `clang-cl --target=i686-pc-windows-msvc` and
`lld-link`, with **no Windows SDK and no MSVC runtime**:

- `win32.h` declares the ~60 Win32 / WGL / OpenGL 1.x / msvcrt functions used;
  `defs/*.def` turn into import libraries with `llvm-dlltool -k` (stdcall
  `Name@N` symbols, undecorated import names).
- `/NODEFAULTLIB`, own entry point, `operator new/delete` on **msvcrt.dll's**
  `malloc/free`: the heap `Cc.dll` uses, which matters because `Cc.dll` frees the
  texture name strings the plugin allocates and the plugin deletes objects `Cc.dll`
  built. No exceptions, no RTTI, no static constructors.
- `defs/Cc.def` lists the `Cc.dll` exports used, by their MSVC-mangled names (copied
  from Cc.dll's export table; interface names only).
- Size: about 17 KB.

## Matching the MSVC 6 ABI

`cc_abi.h` declares `CcPolyProcess`, `GtImage`, `GtTexture` and `GtDevice` as
`__declspec(dllimport)` classes, so clang emits exactly the mangled names Cc.dll
exports and MSVC-compatible vtables. Two things decide the vtable order:

- new virtuals in declaration order;
- **overloads of one name grouped at the first one's slot, in reverse declaration
  order** (MSVC rule, reproduced by clang). So `Blit`, `BlitRotate`, `BlitStretch`,
  `BlitStretchRotate` (×4 each) and `Fill` (×2) are declared in the opposite order of
  their slots.

Checks:
- `static_assert`s on the class sizes (`GtImage` 0x50, `GtTexture` 0x84, `GtDevice`
  0x58) and key offsets.
- Linking itself: every imported Cc.dll method must resolve by mangled name.
- `tools/re/gtmodern_check.py`: reads our vtable from the built DLL (through the
  link map) and compares the 49 slots with `gtDirect3D.dll`'s: inherited slots
  must import the same Cc.dll function, local slots must pop the same argument bytes
  (`ret N`). Result: 49/49. The `GlTexture` vtable (5 slots) was checked against the
  object file's relocations.

Exports: `dllCreate(HINSTANCE, HWND)` (cdecl), `dllName` (char array), `dllVer`
(int). **`dllVer` must be `0x10b`**: `GtOpenDevice` (`Cc.dll` `0x1003a580`) refuses
any other value with "There was an error loading the …".

## What Cc.dll gives the plugin

Read from `Cc.dll` (decompiled with REA/Ghidra) to write the declarations:

| Class | Fields used (ours) | Source |
|---|---|---|
| `GtDevice` (0x58) | `+0x0c/+0x10` width/height (int), `+0x14/+0x18` the same as float, `+0x1c/+0x20` z near/far (0.01, 200), `+0x24…+0x30` clip window, `+0x34` module (`Release` FreeLibrary's it), `+0x38` HWND, `+0x3c` texture list, `+0x40` a second list, `+0x44/+0x48` blit depth, `+0x4c…+0x54` fog | ctor `0x1003d250`, `SetClipWindow`, `FogEnable`, `Release` |
| `GtImage` (0x50) | `+4` format, `+8` mip levels, `+0xc/+0x10` palette, `+0x14/+0x18` size, `+0x1c` merged flag, `+0x1d` mapped, `+0x24` level pointers ×9 | ctor `0x10040670`, `Create`, `Map`, `Convert` |
| `GtTexture` (0x84) | `+0x50/+0x54` list links, `+0x58` device, `+0x68/+0x6c` original (unpadded) size, `+0x70/+0x74` name and file (`_strdup`, freed by its destructor) | ctor `0x100455a0`, dtor, `Blit` |

The texture vtable is `Save`, `Resize`, `Scale`, `NotifyUpdate` (re-upload after the
pixels change), deleting destructor. `~GtDevice` deletes every texture in its list
through slot 4.

**`GtImage::Convert(fmt, bool)`**: the bool allows a conversion that adds or drops
alpha; with `false`, RGB888 → ARGB8888 fails. `gtDirect3D` never needs it because it
converts to a surface format with the same alpha-ness.

## How it renders

Fixed-function OpenGL 1.x on a legacy context created with WGL on the game's own
window. It maps one to one onto the D3D7 pipeline `gtDirect3D` drives (vertices
already transformed by `Cc.dll`, texture × diffuse, four blend modes) and runs on any
Windows driver.

| Item | gtModern | from gtDirect3D |
|---|---|---|
| Vertices | `(x, y, 1 − rhw, 1)·w`, `w = 1/rhw`, so GL interpolates colour and uv perspective-correctly | `XYZRHW`, z = 1 − rhw (`0x10004800`) |
| Projection | `glOrtho(−0.5, W−0.5, H−0.5, −0.5, 0, −1)`: pixel → NDC; the half-pixel shift puts pixel centres on integers like D3D | |
| Corrections | X/Y 0, U/V 0.5 | same |
| Colour | bytes = trunc(c × 255) (wraps like `ftol`), alpha 255 in blend modes 0–1, pre-multiplied values divided by rhw when the vertex is "projected" | same |
| Z modes 1–4, blend modes 0–3 | same table | `Begin` `0x100030f0` |
| Textures | ARGB8888 if the `.gti` has it (alpha), else RGB888, else P8; reduced to 16-bit **ARGB4444** (alpha) / **RGB565** (opaque) with Cc.dll's `Convert`, as gtDirect3D does on any card without palettized textures (below); flip/rotate; padded (not scaled) to a power of two, min 8; uv × original/padded size; uploaded as 16-bit on first use; RGB internal format when there is no alpha (alpha from the vertex, like `ALPHAOP = DISABLE`) | `0x10005960` |
| Filtering | trilinear, repeat | same |
| Clear | colour 0, z 1 | same |
| Full-screen images (`WriteScreen`) | uploaded to a texture and drawn 1:1 | `SetSurfaceDesc` + `Blt` |
| Output | drawn at the game's resolution, then scaled to the window (below) | flips a 640×480 fullscreen surface |
| Screenshots (`ReadScreen`) | the last presented frame (kept in a texture) | locks the primary surface (= the last presented frame) |
| `Activate` / `Deactivate` | nothing to do (GL keeps its resources) | rebuild / free the surfaces |

**Window.** The game asks for fullscreen unless started with `-windowed`. Windowed:
the client area becomes mode size × the largest whole number up to `GTMODERN_SCALE`
(default 2) whose window fits the monitor's work area, centred. "Fullscreen": a
borderless window over the monitor, no display mode change. The picture is scaled to
the window, keeping its aspect.

### Texture formats

`gtDirect3D` (`0x10005960`) keeps a list of the card's texture formats, each tagged
with has-alpha and a colour bit count (`0x100040d0` maps the DirectDraw pixel format
masks to a `GT_FMT` and the bits: 12 for 4444, 15 for 555/1555, 16 for 565, 24 for
888/8888, 8 for 332/8332), and takes the first match of:

| `.gti` has | Tried in order (has-alpha, colour bits) |
|---|---|
| `P8` | `P8`, if the card has palettized textures |
| `ARGB8888` | (alpha, 12) = ARGB4444, (alpha, 24) = ARGB8888, (alpha, 10) = none exists, (alpha, 8) = ARGB8332 |
| `RGB888` | (opaque, 16) = RGB565, (opaque, 15) = RGB555, (opaque, 24) = RGB888/XRGB8888, (opaque, 8) = RGB332 |

then `GtImage::Convert(format, false)`. No card since about 2001 has palettized
textures (VMware's doesn't), and every D3D7 card offers ARGB4444 and RGB565, so the
game's textures are 16-bit: 16 levels per channel for alpha textures, 32/64/32 for
opaque ones. That is the original look, not a limitation of one card. `gtModern` does
the same reduction with the same `Convert` call and uploads the 16-bit data
(`GL_UNSIGNED_SHORT_4_4_4_4_REV` / `GL_UNSIGNED_SHORT_5_6_5`); the GPU expands the
channels to 8 bits as D3D does (x · 255 / max, e.g. 4-bit × 17).
`GTMODERN_TEXTURES=32` keeps full 8-bit textures (not the original look).

**x87 precision, as Direct3D leaves it.** The game's arithmetic (Cc.dll's maths and
physics, `Pickup.exe`) runs on the x87 FPU, and its precision control depends on the
renderer: Direct3D switches the FPU to single precision when the device is created,
unless asked not to, and `gtDirect3D` doesn't ask (`SetCooperativeLevel` flags 0x13
fullscreen, 0xA windowed: no `DDSCL_FPUPRESERVE`). Measured with our Cc.dll's probe
([cc-replacement.md](cc-replacement.md#probe-what-the-game-calls-and-at-which-fpu-precision)):
the game runs at control word `007f` (24-bit) with gtDirect3D and gtDirect3D2, `027f`
(53-bit, the Windows default) with gtSoftware. `gtModern` sets `007f`'s precision bits
in every `SetMode`, the point where gtDirect3D creates its device, so the game computes
as it does with gtDirect3D (verified: `007f` on every call, race and menus). `GTMODERN_FPU=53`
(gtSoftware's arithmetic), `64` or `keep` change that; the log shows
`x87 control word 027f -> 007f`.

**Native resolution, then scale.** Each frame is drawn at the game's resolution
(640×480) in the bottom-left corner of the back buffer, so every pixel is the one
`gtDirect3D` draws; `Present` copies it to a texture (`glCopyTexSubImage2D`, plain
GL 1.1) and draws it scaled to the window, nearest-pixel at whole-number scales,
bilinear otherwise. Drawing straight at window size (`GTMODERN_HIRES=1`) gives sharper
3D but is not faithful in 2D: the menus are built from 256-texel tiles and font
glyphs packed in textures, and bilinear filtering at a non-1:1 scale pulls in texels
across tile and glyph edges (seen on XP: a dark seam at x = 256 in the menu banner,
specks after "Iniciar" and "Voltar"). At 1:1 with the U/V 0.5 correction, sampling
hits texel centres and nothing bleeds, as in the original.

**Frame pacing.** The original presents with `Flip(DDFLIP_WAIT)`, i.e. once per
vsync. The plugin asks for `wglSwapIntervalEXT(1)` and measures the frame rate every
120 frames; if it is clearly above the display's refresh rate (`GetDeviceCaps(VREFRESH)`;
more than refresh × 1.25 + 5), the driver ignores the swap interval (VMware's does) and
the plugin caps at the refresh rate with `Sleep` and a short spin. (The first version
capped at 60 above a fixed 90 fps, which wrongly capped a 165 Hz laptop screen where
vsync worked.) Physics is a fixed 100 Hz step ([engine-timing.md](../engine/engine-timing.md)),
so the frame rate does not change gameplay; uncapped, the menu ran at ~450–750 fps in
the VM.

**Previous frame kept.** After a swap the back buffer is undefined (and the scaling
step clears it), but DirectDraw surfaces keep their pixels, and the game sometimes
presents without redrawing everything: at the start of a race it presents one frame
with nothing drawn (no `Clear`, no `WriteScreen`, 0 batches) and then loads the town
for seconds. So after each swap the plugin draws the frame just shown back into the
corner where the game draws (1:1 from the texture used for scaling). Before this, the
screen went black for the town load. `gtModern.log` lists small frames drawn without
a `Clear` or `WriteScreen` (up to 20). Race frames don't clear either; their 3D scene
covers the whole screen.

**Focus.** The game acquires its keyboard and other input devices in its
`WM_ACTIVATE` handler (`Pickup.exe` `0x414090`, which also resets the key state, and
handles Alt+Enter as a fullscreen/windowed toggle). `gtDirect3D`'s exclusive fullscreen
makes the window the foreground window; our window calls `SetForegroundWindow` after
placing itself and logs whether it is in front (at `SetMode` and in frames 1–3).

## Running

Put `gtModern.dll` next to `Pickup.exe` and start `Pickup.exe -driver gtModern`
(`-driver` skips the renderer dialog; `GtOpenDevice` loads `<name>.dll`).

| Variable | Effect |
|---|---|
| `GTMODERN_SCALE=n` | largest window scale in windowed mode (default 2; smaller if it doesn't fit) |
| `GTMODERN_HIRES=1` | draw at window size instead of game resolution + scale |
| `GTMODERN_FILTER=nearest\|linear` | scaling filter (default: nearest at whole-number scales) |
| `GTMODERN_TEXTURES=32` | full 8-bit textures instead of gtDirect3D's 16-bit ones |
| `GTMODERN_VSYNC=0` | no vsync (default on) |
| `GTMODERN_FPS=n` | frame cap, 0 = none (default: the display refresh rate, only if vsync has no effect) |
| `GTMODERN_LOG=0` | no `gtModern.log` (written next to the game) |
| `GTMODERN_TRACE=n` | log the first n plugin calls (not per vertex) |
| `GTMODERN_SHOT=30,200` | write those frames as `gtModern-NNNN.tga` (game resolution) |
| `GTMODERN_CRASHLOG=1` | log faults (code, address, registers, x87 state, stack) |
| `GTMODERN_FPU=24\|53\|64\|keep` | x87 precision for the game (default 24, as with gtDirect3D; `keep`: leave the control word) |

The log always records, once per texture, the blend mode a texture with an alpha
channel is first drawn with (`alpha texture <name> drawn with blend mode <n>`), and the
first small frames drawn over the previous one.

## Windows XP VM (ground truth)

Run on 2026-11-25 in the XP VM ([vm-ground-truth.md](../dev/vm-ground-truth.md)): VMware SVGA
II with 3D on; its OpenGL driver is `vmwogl32.dll` (VMware Tools, 2016), registered under
`HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\OpenGLDrivers\vmx_fb`, reporting
"VMware, Inc. | Gallium 0.4 on SVGA3D | 2.1 Mesa 10.0". `gtModern.dll` copied next to
the installed game; started from the desktop (not over SSH) with a batch file:

```bat
cd /d "C:\Program Files\Addgames\Pickup Express"
set GTMODERN_CRASHLOG=1
set GTMODERN_SHOT=1,60,300,900,1500,2500
start "" Pickup.exe -driver gtModern
```

Results:

- Main menu → Um Jogador → Delivery Express → Corrida Express → Iniciar: the race runs
  (town, road, trees and portraits with alpha, HUD dials, timer); Esc shows the pause
  menu blended over the scene; "Abortar o game" back to the menus; "Finalizar Game" →
  Gugu Games screen → Sair. `Shutdown` logged, process gone, no exceptions, `glGetError`
  0 throughout. Race: ~250–270 batches, ~800–1170 triangles per frame.
- The game asks for `SetMode(640, 480, fullscreen)`; the plugin covers the 1024×768
  desktop with a borderless window (×1.6).
- First version (drawing at window size) showed the tile seam and glyph specks
  described above; fixed by drawing at game resolution.
- vsync: `wglSwapIntervalEXT(1)` returns success but has no effect (453 fps measured);
  the 60 fps cap engages and holds 56–60 fps in menus and race.
- First comparison with `gtDirect3D` (main menu): our frame dump against a VNC capture
  (JPEG): offset (0, 0), mean difference 3.8/255.
- **Lossless comparison** (2026-11-26): both renderers saved the main menu through the
  game's own screenshot (Print Screen → `ReadScreen` → `ScreenShots\image000.tga`),
  triggered by `tools/xp/printkey.exe` 20 s after launch (the VNC Print key doesn't
  reach the game). Compared with `tools/tga_diff.py`:
  - with 8-bit textures: 62.3% of pixels identical, up to 16 levels off, all in textured
    areas (banner, menu font); the full-screen `WriteScreen` picture was identical. The
    `gtDirect3D` banner has exactly 16 levels per channel (multiples of 17): ARGB4444
    textures, which led to [Texture formats](#texture-formats);
  - with 16-bit textures like `gtDirect3D`: **307,200 of 307,200 pixels identical**,
    fullscreen and `-windowed`.
- `-windowed` at the default ×2 made a 1280×960 window on the 1024×768 desktop; the
  scale now drops to what fits (×1 here) and the window is centred.

Launchers in `c:\tools` (desktop session, Run box): `gtmodern.bat` (frame dumps and
crash log on), `gtd3d.bat`, and `shot.bat <driver> <seconds> [game options]`, which
starts `printkey.exe <seconds>` and then `Pickup.exe -driver <driver>`.

## Testing on a real Windows PC

`src/gtmodern/package.sh <disc>` builds `build-gtmodern/PickupExpress-gtModern-test.zip`
(about 51 MB, git-ignored because it holds game files: never commit or share it): the
disc tree without the DirectX redistributable and installer, plus `gtModern.dll`,
`printkey.exe`, numbered batch files and a README. Nothing is installed; the game
writes only its settings file `%LOCALAPPDATA%\PickupExpress.cfg` outside the folder.

Batch files (round 3; each waits for the game to close and keeps that run's log in
`results\`):

| Batch file | What it does |
|---|---|
| `1 gtModern fullscreen.bat` | `__COMPAT_LAYER=HighDpiAware` (round 3), crash log on, frame dumps at frames 1, 60, 300, 900, 1500, 3000, 6000 |
| `2 gtModern windowed.bat` | `-windowed`, `HighDpiAware` (round 3) |
| `3 gtDirect3D windowed.bat` | the original renderer in a window, to see whether the first key press is lost with it too |
| `4 collect results.bat` | `results.zip` with `results\` and `game\ScreenShots\` (Windows' built-in `tar`) |

Round 1 also had two screenshot steps (`printkey.exe` + Print Screen, gtModern and
gtDirect3D). Results go to `captures/win11/` (git-ignored) and are compared with
`tools/tga_diff.py` against the XP references.

### Round 1 results (2026-11-26)

Laptop: Windows 11, 1920×1080 at **165 Hz**, Intel UHD Graphics + NVIDIA RTX 3060
Laptop GPU (Optimus); the game ran on the Intel GPU ("Intel(R) UHD Graphics", OpenGL
4.6, driver 32.0.101.7088).

- Fullscreen and windowed both ran menus and races. Race frames look right.
- Main menu through the game's own screenshot (`ReadScreen`): 307,166 of 307,200
  pixels identical to the XP `gtDirect3D` reference; the 34 others are in the
  highlighted "Um Jogador" text, 1 level off in red (blending rounding on Intel). The
  same against our XP frame.
- Print Screen on Windows 11 also opens the Snipping Tool, but the game still received
  the key and saved its screenshot.
- `gtDirect3D` fullscreen on Windows 11 minimized itself when the Print Screen key
  arrived (no screenshot, no crash).
- Problems, addressed in round 2: the 60 fps cap engaged at 165 fps (vsync was
  working); the first key press after start was ignored (fullscreen and windowed);
  in fullscreen, a brief flicker showing only "the loading bar and text". In the VM
  the start-up loading screen is drawn once (one `WriteScreen` + text, then 189
  textures load with no further frames), and the race start presents an empty frame
  before loading the town, which showed black before the previous-frame change. Where
  exactly the flicker happens is still to be confirmed in round 2.

### Round 2 results (2026-11-26)

- First key press works in fullscreen (a barely noticeable delay) and windowed; the log
  shows the window in the foreground at `SetMode` and in frames 1–3.
- No loading flicker. The log shows the empty frame at each race start
  (`frame 4555 draws over the previous frame: 0 batches`), now showing the previous
  picture instead of black.
- vsync works at 165 Hz; no cap engaged.
- Alt+Enter toggles fullscreen ↔ windowed in both gtModern runs (`SetMode … windowed`,
  then `fullscreen`, window back in front each time).
- `gtDirect3D -windowed`: first key press also fine, Alt+Enter works.

**Display scaling.** The laptop runs at 125% (120 DPI). `Pickup.exe` is not DPI-aware,
so Windows gives it a 1536×864 virtual desktop and stretches its window: windowed mode
chose ×1 (×2 = 1280×960 does not fit 864 lines) and is shown at about 800×600; the
fullscreen picture is drawn at 1536×864 and stretched to 1920×1080 by the compositor.
Correct but softer than it could be. The fix, without registry changes: start the
game with `set __COMPAT_LAYER=HighDpiAware` (the per-launch form of the "high DPI
scaling override" compatibility setting), so the window is created DPI-aware and the
plugin scales to the real resolution itself. (The plugin can't change it: the game
creates its window before loading the plugin, and a window's DPI awareness is fixed
when it is created.) Tested in round 3, below.

### Round 3: display scaling and the NVIDIA GPU (2026-12-06)

Milestone step 8.7. The test package's gtModern batch files now set
`__COMPAT_LAYER=HighDpiAware`, and the plugin logs a `DPI:` line when it creates its
context: the window's DPI awareness (`GetWindowDpiAwarenessContext`, looked up at run
time because it only exists from Windows 10 1607, so the plugin still loads on XP),
the DPI the process sees (`GetDeviceCaps(LOGPIXELSX)`) and the monitor size.

The Windows 11 laptop at 125% (120 DPI, 1920×1080, 165 Hz), with the NVIDIA GPU chosen for
this `Pickup.exe` in Windows' per-app graphics setting (`HKCU\Software\Microsoft\DirectX\UserGpuPreferences`,
`GpuPreference=2;`, the same as Settings > System > Display > Graphics > High
performance). Each run started in the desktop session by a scheduled task, 25 s on the
main menu, then closed:

| Run | `DPI:` line | Window |
|---|---|---|
| fullscreen, as before | unaware, 96 DPI, monitor 1536×864 | over the 1536×864 virtual desktop, stretched by Windows |
| fullscreen, `HighDpiAware` | per-monitor-aware, 120 DPI, monitor 1920×1080 | over the real 1920×1080 |
| `-windowed`, as before | unaware, 96 DPI, monitor 1536×864 | 640×480 client (×1), shown at about 800×600 |
| `-windowed`, `HighDpiAware` | per-monitor-aware, 120 DPI, monitor 1920×1080 | 1280×960 client (×2) |

- Every run: "NVIDIA GeForce RTX 3060 Laptop GPU/PCIe/SSE2, 4.6.0 NVIDIA 621.47",
  165 fps with vsync, no GL error, the window in the foreground. So Windows' per-app
  GPU choice applies to this OpenGL program too; round 1 had run on the Intel GPU.
- On Windows 11 the compatibility layer makes the window **per-monitor** aware, not
  just system-aware (as reported by `GetAwarenessFromDpiAwarenessContext`). The plugin
  only reads the monitor at `SetMode`, so a window dragged to a monitor with another
  scale keeps its size (not tried: one monitor).
- For a player who starts `Pickup.exe` without the batch files, the same is
  Properties > Compatibility > Change high DPI settings > "Override high DPI scaling
  behavior", scaled by "Application" (a registry entry Windows writes).

## Wine on macOS (Apple Silicon)

Setup: Homebrew `wine-stable` 11.0 (new WoW64 mode, 32-bit code through Rosetta 2),
macOS 27.2, M3 Max. A project-local prefix `.wine/` (git-ignored) with a copy of the
PT-BR disc in `C:\PickupExpress`; the game needs no installer, registry keys or CD
([game-install-and-first-run.md](../original/game-install-and-first-run.md)).

```sh
export WINEPREFIX=$PWD/.wine WINEDEBUG=-all MVK_CONFIG_LOG_LEVEL=0
wineboot -i && cp -R extracted/Pickup-Express_Win_PT-BR_CD/disc .wine/drive_c/PickupExpress
cp build-gtmodern/gtModern.dll .wine/drive_c/PickupExpress/
cd .wine/drive_c/PickupExpress && wine Pickup.exe -driver gtModern
wine reg add 'HKCU\Software\Wine\WineDbg' /v ShowCrashDialog /t REG_DWORD /d 0 /f   # crashes to the terminal
```

What happens:

1. `dllCreate` → `Init` → `SetMode(640, 480, fullscreen)`; OpenGL context "Apple M3
   Max, 2.1 Metal".
2. Frame 1 (the loading picture) is drawn: 18 batches, 36 triangles, 1 `WriteScreen`,
   no GL error.
3. While the game loads characters, vehicles and town icons (dozens of
   `LoadTexture`), its main thread dies: "Unhandled page fault on read access to
   00004ECD at address 7BF21139", or Wine's "nested exception on signal stack". The
   address is in `wow64cpu.dll` (64-bit, loaded at `0x7bf20000`) at
   `mov edx, [rip+0x4ecd]`: **64-bit code executed in 32-bit mode**, so a 32 → 64-bit
   switch on a system call did not happen. Where it happens varies with timing.

Ruled out:
- **Our plugin**: the original `gtSoftware.dll` dies the same way (fault in
  `wow64cpu` +0x123d), and `gtDirect3D.dll` crashes too (null read, probably D3D7
  device creation).
- `OutputDebugString` (raised as an exception under Wine): removed, no change.
- x87 state: empty stack, control word `027f` at the fault.
- 32-bit system calls in general: a minimal 32-bit program made 600,000 calls
  (`GetFileAttributes`, `VirtualAlloc/Free`) in this prefix without a problem.
- Writable code sections: the game's `.text` sections are normal.
- `GtImage::Convert` itself: converting fresh 16–64 px RGB888 images in `Init` works.

So something the game does breaks Rosetta's / Wine's mode switch. Not investigated
further: Wine is not a target, and the plugin is tested on Windows instead (the XP VM
above). Kept as a record of what was tried.

## The native port's device (`src/render/gtgl`, 2026-11-29)

`src/render/gtgl.{h,cpp}` (CMake `pux_render_gl`) is this plugin's drawing as a
native 64-bit `GtDevice` of `src/cc` (`CC_PORTABLE`), on SDL3 + OpenGL instead of
Win32 + WGL ([stack-research.md](../project/stack-research.md), "Decisions for milestone 4").
`pux::render::register_gl_device(window[, context])` registers it with
`native::add_device` as `gtgl.dll` (`dllName` "OpenGL", `dllVer` 0x10b); the
program opens it with `GtOpenDevice("gtgl.dll", nullptr)`. The window argument
stays null because `GtDevice` keeps it in a `Ptr32` field and an SDL window is not
in the arena; the device takes the window from the registration.
`gl_window_attributes()` sets the GL attributes before the window (created with
`SDL_WINDOW_OPENGL`) exists; the first `SetMode` creates a legacy 2.1 context
(fixed function; on an M3 Max: "2.1 Metal - 91.7") or makes the given one current.
GL functions are loaded through `SDL_GL_GetProcAddress`, as the viewer does.

Kept as in `gtModern`: vertex conversion, `Begin`'s z, blend and texture-alpha
modes, the 16-bit texture reduction and upload, the U/V corrections, `Clear`,
`WriteScreen`, `ReadScreen`, drawing at game resolution then `Upscale`,
`RestoreFrame` after the swap, and vsync with the fallback frame cap. Options are
the same with a `GTGL_` prefix: `SCALE`, `HIRES`, `FILTER`, `TEXTURES`, `VSYNC`,
`FPS`, `TRACE`, `SHOT` (`gtgl-NNNN.tga` in the current directory), and `LOG=1`
(stderr; failures are always printed). Left out: the x87 precision control (the
port computes in SSE floats), the crash log, the Win32 window placement and focus
(SDL sizes and centres the window; showing and focusing it is the program's).
Texture names come from `cc_strdup` (the arena), since `~GtTexture` frees them.

`pux-gtgl-check` (no disc) opens a hidden window, draws two `Fill`s, a
half-transparent `Fill` over them, a `BlitStretch` of a generated 16x16 texture and
a `WriteScreen`, presents twice, and compares eleven `ReadScreen` pixels: exact on
macOS (arm64), also with `GTGL_HIRES=1`, `GTGL_SCALE=1`, `GTGL_TEXTURES=32`. Not yet
built on Linux.

## Open

- A race frame can't be compared pixel by pixel (opponents and start positions are
  random); compared by eye only.
- The Wine/Rosetta crash above: not pursued (a Wine/Rosetta matter, and the end goal
  is a native port).
- `CreateTexture` (`$Internal` textures): written from the D3D code, never seen called.
- Fog (inherited from `Cc.dll`, which only stores the values; the game seems not to use fog).
- `GT_FMT` of `GetScreenFormat`: ARGB8888 here; `gtDirect3D` returns the primary
  surface format (16-bit on many cards), which can change how menu images are converted.

# `gtModern.dll`: an OpenGL renderer plugin for the original game

Milestone 2's first deliverable: a drop-in renderer plugin, like `gtDirect3D.dll`, so
the **original** `Pickup.exe` + `Cc.dll` can run windowed on modern Windows and in
Wine without DirectX 7. Interface: [renderer-plugin.md](renderer-plugin.md). Code:
`src/gtmodern/`.

Status (2026-11-25): builds, matches the original plugin's ABI slot for slot, loads
in the real game under Wine and draws the first frame; the game then crashes under
Wine on this Mac for a reason that also hits the original renderers (see
[Wine on macOS](#wine-on-macos-apple-silicon)). Not yet run on Windows.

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
Windows driver and in Wine.

| Item | gtModern | from gtDirect3D |
|---|---|---|
| Vertices | `(x, y, 1 − rhw, 1)·w`, `w = 1/rhw`, so GL interpolates colour and uv perspective-correctly | `XYZRHW`, z = 1 − rhw (`0x10004800`) |
| Projection | `glOrtho(−0.5, W−0.5, H−0.5, −0.5, 0, −1)`: pixel → NDC; the half-pixel shift puts pixel centres on integers like D3D | |
| Corrections | X/Y 0, U/V 0.5 | same |
| Colour | bytes = trunc(c × 255) (wraps like `ftol`), alpha 255 in blend modes 0–1, pre-multiplied values divided by rhw when the vertex is "projected" | same |
| Z modes 1–4, blend modes 0–3 | same table | `Begin` `0x100030f0` |
| Textures | ARGB8888 if the `.gti` has it (alpha), else RGB888, else P8 → converted to ARGB8888; flip/rotate; padded (not scaled) to a power of two, min 8; uv × original/padded size; uploaded on first use; RGB internal format when there is no alpha (alpha from the vertex, like `ALPHAOP = DISABLE`) | `0x10005960` (which prefers P8 on cards with palettized textures) |
| Filtering | trilinear, repeat | same |
| Clear | colour 0, z 1 | same |
| Full-screen images (`WriteScreen`) | uploaded to a texture and drawn 1:1 | `SetSurfaceDesc` + `Blt` |
| Screenshots (`ReadScreen`) | reads the back buffer at game resolution | locks the primary surface |
| `Activate` / `Deactivate` | nothing to do (GL keeps its resources) | rebuild / free the surfaces |

**Window.** Windowed: the client area becomes mode size × `GTMODERN_SCALE` (default 2).
"Fullscreen": a borderless window over the monitor, no display mode change. The
picture is scaled to the window, keeping its aspect.

## Running

Put `gtModern.dll` next to `Pickup.exe` and start `Pickup.exe -driver gtModern`
(`-driver` skips the renderer dialog; `GtOpenDevice` loads `<name>.dll`).

| Variable | Effect |
|---|---|
| `GTMODERN_SCALE=n` | window scale in windowed mode (default 2) |
| `GTMODERN_VSYNC=0` | no vsync (default on) |
| `GTMODERN_LOG=0` | no `gtModern.log` (written next to the game) |
| `GTMODERN_TRACE=n` | log the first n plugin calls (not per vertex) |
| `GTMODERN_SHOT=30,200` | write those frames as `gtModern-NNNN.tga` |
| `GTMODERN_CRASHLOG=1` | log faults (code, address, registers, x87 state, stack) |

## Wine on macOS (Apple Silicon)

Setup: Homebrew `wine-stable` 11.0 (new WoW64 mode, 32-bit code through Rosetta 2),
macOS 27.2, M3 Max. A project-local prefix `.wine/` (git-ignored) with a copy of the
PT-BR disc in `C:\PickupExpress`; the game needs no installer, registry keys or CD
([game-install-and-first-run.md](game-install-and-first-run.md)).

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

So something the game does breaks Rosetta's / Wine's mode switch. Next ideas:
another Wine build (`wine@devel`, CrossOver) or a narrower reproduction. Windows (or the
XP VM, if its virtual GPU has OpenGL) is the other way to test the plugin itself.

## Open

- Run on Windows; compare frames with `gtDirect3D` (`GTMODERN_SHOT` vs. screenshots).
- The Wine/Rosetta crash above.
- `CreateTexture` (`$Internal` textures): written from the D3D code, never seen called.
- Fog (inherited from `Cc.dll`, which only stores the values; the game seems not to use fog).
- `GT_FMT` of `GetScreenFormat`: ARGB8888 here; `gtDirect3D` returns the primary
  surface format (16-bit on many cards), which can change how menu images are converted.

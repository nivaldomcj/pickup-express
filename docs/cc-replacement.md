# Replacing `Cc.dll`, class by class

Milestone 2's second deliverable: our own `Cc.dll` that the **original** `Pickup.exe` and
renderer plugins load instead of the engine, reimplemented class by class and compared
with the original. Plan in [stack-research.md](stack-research.md); the engine itself in
[engine-cc.md](engine-cc.md) and [engine-scene.md](engine-scene.md). Code: `src/cc/`.

## How it works: forward what isn't ours yet

`Cc.dll` exports **1,125 names** (ordinals 1–1125, all named; 115 classes). `Pickup.exe`
imports 153 of them, the plugins 46–55 each (`gtDirect3D` 52, `gtDirect3D2` 52,
`gtDirect3D8` 46, `gtSoftware` 46, `gt3DFX` 55), **all by name**. Nothing looks the DLL up
by name at run time: its own `LoadLibraryA`/`GetProcAddress` imports are for the renderer
plugins (`GtOpenDevice`), and it has no `GetModuleHandle`.

So our `Cc.dll` exports exactly the same names with the same ordinals, and every export
we don't implement yet is a **PE forwarder** to the original renamed `CcOrig.dll`
(`name=CcOrig.name` in the module-definition file). The Windows loader resolves each
import of `Pickup.exe` or a plugin straight to `CcOrig.dll`'s code or data (vftables and
statics included), and loads `CcOrig.dll`, running its own initialisation, the first time
it resolves one. Our DLL adds no code on those paths.

When we implement a function or a whole class, its exports come from our code instead,
and the rest keep forwarding. The game stays runnable after every step.

## Build

```sh
src/cc/build.sh extracted/Pickup-Express_Win_PT-BR_CD/disc
# -> build-cc/Cc.dll (+ Cc.def, implemented.txt, Cc.map)
# "1125 exports: 0 ours, 1125 forwarded, 0 mismatches"
```

- Same toolchain as [gtModern.dll](gtmodern.md#build): `clang-cl --target=i686-pc-windows-msvc`
  + `lld-link`, no Windows SDK, no MSVC runtime, own entry point.
- `tools/re/cc_def.py def` writes `Cc.def` from the **player's own** `Cc.dll` (the export
  list is not in the repo): every export as `name=CcOrig.name @ordinal`, except the names
  our objects define (`llvm-nm --defined-only --extern-only` → `implemented.txt`), which are
  exported from our code (`DATA` for non-code exports such as vftables).
- `tools/re/cc_def.py check` compares the built DLL's export table with the original:
  same names and ordinals, forwarders pointing to `CcOrig.<same name>`, implemented names
  not forwarded. Exit status 1 on any mismatch.

## Install and test (XP VM)

A separate copy of the installed game, so the installation stays original:

```bat
xcopy "C:\Program Files\Addgames\Pickup Express" C:\PickupProxy /e /i /q /y
cd /d C:\PickupProxy
ren Cc.dll CcOrig.dll
rem copy build-cc\Cc.dll here (tools/vm/xp.sh put build-cc/Cc.dll /C/PickupProxy/)
```

`c:\tools\proxy.bat <driver> [options]` starts `C:\PickupProxy\Pickup.exe -driver <driver>`
(crash log on for gtModern).

### Step 1 result (2026-11-26): pass-through

`build-cc/Cc.dll`: 103 KB, 1,125 forwarders, 0 implemented, check 0 mismatches.
In `C:\PickupProxy`:

- with `gtModern`: menus, a race (Downtown), pause, "Abortar o game", "Finalizar Game" →
  Sair; `Shutdown` logged, no exceptions, no GL errors. `tasklist /m` shows `Cc.dll` and
  `CcOrig.dll` loaded, and `gtmodern.dll` (loaded by `CcOrig`'s `GtOpenDevice`, whose own
  `Cc.dll` imports resolve through our forwarders).
- with `gtDirect3D`: menus run; `Cc.dll`, `CcOrig.dll`, `gtdirect3d.dll` loaded.

## Next steps

1. **Differential test harness** (XP VM, console program over SSH): loads `CcOrig.dll` and
   our `Cc.dll` side by side, calls the same export in both with the same inputs and
   compares results bit for bit. Starting with the maths classes (`CcMatrixRot`,
   `Cc3Matrix`, `CcQuaternion`, `CcAxisRot`, `CcCoord3d`, `CcSRT`): pure functions, no
   state, easy to feed random inputs.
2. **x87 vs. SSE.** The original is MSVC 6 code on the x87 FPU; the harness shows whether
   our versions can be bit-exact (`clang-cl /arch:IA32`, matching precision control) or
   only close, which decides "bit-exact vs. faithful" for the port (TODO, Milestone 3).
3. Then physics (`CcRigidBody`, `CcODE`, `Ph*`), then the scene, camera and rendering
   classes mapped in [engine-scene.md](engine-scene.md). Classes that `Pickup.exe`
   allocates or subclasses (e.g. `CcCamera`, `new(0x9e4)`) must keep the original's sizes
   and field offsets.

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
# -> build-cc/Cc.dll (+ Cc.def, implemented.txt, Cc.map) and build-cc/ccdiff.exe
# "1125 exports: 59 ours, 1066 forwarded, 0 mismatches"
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

## Step 2: the maths classes, and a differential test

### What is ours

All **59** exports of the maths classes (58 functions; `CcAxisRot::operator=` and
`CcQuaternion::operator=` are one shared copy routine in the original):

| Class | Exports | Notes |
|---|---|---|
| `Cc3Matrix` (36 bytes) | 12 | `operator*` (matrix, vector), Gauss-Jordan `operator!`/`Invert`, rows/columns, `OrthoNormalize` |
| `CcCoord3d` (12 bytes) | 3 | `ChangeBase` (SRT, MatrixRot), `RotateByVector` |
| `CcMatrixRot` (44 bytes) | 23 | 3x3 rotation times `scale` (+0x24), `1/scale^2` (+0x28) |
| `CcSRT` (56 bytes) | 5 | a `CcMatrixRot` plus translation (+0x2c) |
| `CcQuaternion` (16 bytes) | 11 | `q[0]` is w; `Mix` is a normalised lerp, not a slerp |
| `CcAxisRot` (16 bytes) | 5 | x, y, z angles, `order` (+0xc: 0 = Z, X, Y; else Y, X, Z) |

Layouts and declarations: `src/cc/ccmath.h`. The arithmetic is in
`src/cc/ccmath_impl.h`, written from the original's x87 code operation by operation
(addresses in the comments), as a template over the type of the values the original
keeps on the x87 stack:

- **our Cc.dll** (`ccmath.cpp`) uses `long double` with clang's `-mlong-double-80`,
  i.e. real 80-bit x87 code built `/arch:IA32` (no SSE, like the original). Every
  operation is then rounded by the FPU's own precision control, as in the original,
  whatever precision the game runs at;
- the test program also builds it with SSE `double` and `float`, which is what a
  portable port would do (see "x87 vs SSE" below).

Two functions return a `float` that the original leaves **unrounded in ST(0)**:
`CcQuaternion::operator*(CcQuaternion&)` (dot product) and
`CcMatrixRot::GetAxisRotation`, which ends by calling MSVCRT's `_CIasin`. A C++
function declared `float` would round it, so these two exports are small assembly
stubs around helpers that return `long double` (and the second calls `_CIasin` from
msvcrt.dll, as the original does).

Pitfalls the differential test caught (all fixed):

| Symptom | Cause | Fix |
|---|---|---|
| 7 functions differ, mostly at pc53 | LLVM treats a float rounding of a value kept in an x87 register as a no-op (it relies on the precision control); the original rounds temporaries by storing them (`fstp dword`) | `F()` rounds through a `volatile float` in the x87 build |
| `Cc3Matrix::operator!` differs only in the **sign of NaN** results | LLVM folds `a + (-b)*c` into `a - b*c`; same value, but a NaN keeps a different sign. The original negates with `fchs` | explicit `fchs` (`Fpu<X>::neg`) wherever the original has one |

### Differential test: `ccdiff.exe`

`src/cc/test/ccdiff.cpp`, built by `src/cc/build.sh` into `build-cc/ccdiff.exe` (a
console program, no CRT library, imports from kernel32 and msvcrt only). Run it in a
folder with `CcOrig.dll` (the original) and our `Cc.dll`:

```bat
cd /d C:\PickupProxy
ccdiff [calls per function and mode, default 20000] [label filter] [-v]
```

For every implemented export it generates random inputs (uniform values, small
exact values, unit vectors, rotation matrices with and without scale, quaternions,
specials: ±0, ±1, ±inf, quiet NaN, denormals, ±1e30) and, for each x87 precision
control (53-, 24- and 64-bit), calls the original export (`GetProcAddress` on
`CcOrig.dll`) and ours with the same bytes, plus the SSE variants. It compares the
object, the arguments, the returned object, ST(0) (all 80 bits), `bool` and
`this`/sret results, and checks that each call leaves the x87 stack empty. A few
tests pass the object itself as an argument (`RotateByMatrixRot(self)`, ...) to check
the original's read/write order. `-v` prints the first mismatches with their inputs.
Signalling NaNs are not generated (`fld` quietens them; inputs only).

Two Windows notes for programs built with this toolchain: lld marks EXEs as needing
Windows 6.0 unless linked `/subsystem:console,5.01` (XP refuses them), and with no
CRT there are no static constructors, so tables must be constant-initialised
(`constexpr`). `SetErrorMode` keeps a crash from leaving an invisible error dialog in
the SSH session.

### Step 2 result (2026-11-26)

`ccdiff 20000` in the XP VM (`C:\PickupProxy`): **59 of 59 exports bit-identical to
the original** in all three precision modes (20,000 calls each, 3.5 million
comparisons), no x87 stack leaks.

The game in `C:\PickupProxy` with our maths: menus, a Delivery Express race in
Downtown with gtDirect3D and in the suburbs with gtModern, pause, abort,
"Finalizar Game" → Sair; clean exits, no exceptions in `gtModern.log`.

### Probe: what the game calls, and at which FPU precision

Our Cc.dll counts calls per export and per x87 precision control
(`src/cc/probe.h`); with `CC_PROBE=<file>` set it writes the counts at exit.
`c:\tools\proxy.bat` sets `CC_PROBE=C:\PickupProxy\cc_probe_<driver>.txt`. One short
session each (menus, a race start of about 40 s, quit):

| Export | gtDirect3D | gtModern |
|---|---:|---:|
| `CcMatrixRot::operator=(Cc3Matrix&)` | 272,569 | 234,484 |
| `CcCoord3d::RotateByVector` | 76,254 | 51,972 |
| `CcMatrixRot::RotateByYAxis` | 15,859 | 15,805 |
| `CcMatrixRot::operator==` | 10,763 | 8,621 |
| `CcMatrixRot::FromAxisRot` | 7,491 | 8,721 |
| `CcMatrixRot::FastNormalize` | 5,075 | 3,437 |
| `CcMatrixRot::Transpose` | 5,074 | 3,436 |
| `Cc3Matrix::operator=` | 4,860 | 3,307 |
| `CcMatrixRot::Reset` | 2,509 | 2,919 |
| `CcAxisRot::FromDirection` | 1,183 | 1,424 |
| `CcMatrixRot::Invert` | 67 | 39 |
| `Cc3Matrix::Invert`, `CcQuaternion::FromMatrix` | 3 each | 3 each |
| **x87 precision control** | **24-bit, every call** | **53-bit, every call** |

13 of the 59 maths exports are used in this session; the other 46 are exact too, but
nothing in a short race calls them.

**The original game's x87 precision depends on the renderer.** The probe also logs
the full control words seen. Menus alone call the maths (`CcMatrixRot::operator==`,
`Reset`), so a menu-only session is enough to measure a renderer:

| Renderer | Control word | Precision | How |
|---|---|---|---|
| gtDirect3D | `007f` | 24-bit | measured; `SetCooperativeLevel` 0x13/0xA without `DDSCL_FPUPRESERVE`, so creating the Direct3D device switches the FPU to single precision; no `fldcw` in the plugin |
| gtDirect3D2 | `007f` | 24-bit | measured |
| gtSoftware | `027f` | 53-bit | measured: DirectDraw only, no Direct3D device; its own `fldcw`s are restored |
| gtDirect3D8 | `007f` (inferred) | 24-bit | not installed in the VM; `IDirect3D8::CreateDevice` with BehaviorFlags 0x80 (mixed vertex processing), no `D3DCREATE_FPU_PRESERVE` (0x2); its `fldcw`s are truncating conversions that restore the control word |
| gt3DFX | ? | ? | needs Glide; not measured |
| gtModern before `GTMODERN_FPU` | `027f` | 53-bit | measured |
| gtModern now | `007f` | 24-bit | measured (race and menus); set in `SetMode`, see [gtmodern.md](gtmodern.md) |

So the same game computed at different precisions on the same PC depending on the
renderer chosen; with the Direct3D plugins (the usual choice) it is 24-bit. gtModern now
reproduces that.

### x87 vs SSE: can a portable port be bit-exact?

The same `ccmath_impl.h` built with SSE `double` and SSE `float` intermediates,
compared with the original (share of calls with every output bit-identical; the
13 functions the game uses):

| Export | pc53: double | pc53: float | pc24: double | pc24: float |
|---|---:|---:|---:|---:|
| `CcMatrixRot::operator=(Cc3Matrix&)` | 100% | 8.2% | 8.2% | 98.1% |
| `CcCoord3d::RotateByVector` | 99.99% | 19.1% | 20.7% | 62.1% |
| `CcMatrixRot::RotateByYAxis` | 99.67% | 17.2% | 20.9% | 33.0% |
| `CcMatrixRot::FromAxisRot` | 99.82% | 44.0% | 76.4% | 45.3% |
| `CcMatrixRot::FastNormalize` | 100% | 19.1% | 19.3% | 97.7% |
| `CcMatrixRot::Invert` | 100% | 66.8% | 67.1% | 99.94% |
| `CcAxisRot::FromDirection` | 100% | 80.1% | 81.5% | 99.1% |
| `CcQuaternion::FromMatrix` | 100% | 25.0% | 25.4% | 100% |
| `Cc3Matrix::Invert` | 97.2% | 3.6% | 3.6% | 97.3% |
| copies, `Reset`, `Transpose`, `operator==` | 100% | 100% | 100% | 100% |

Full table: run `ccdiff`. Findings:

- **The intermediate type must match the precision control.** SSE `double` reproduces
  pc53 and SSE `float` reproduces pc24 almost exactly; the wrong one matches in
  4-80% of calls only. For a port faithful to the original with gtDirect3D, the
  maths runs on `float` intermediates.
- **What is left is trig.** `fsin`, `fcos` and `fpatan` return 64-bit results
  whatever the precision control, and the next multiplication rounds that product
  once. The SSE variants round the sine to `double`/`float` first, so the product is
  rounded twice: up to 0.3% of calls differ at pc53 (`double`) but 38-67% at pc24
  (`float`), since a float-rounded sine loses much more. Computing the trig products
  in `double` and rounding once to float should close most of that gap (not
  measured yet). Bit-exactness then also needs trig functions that return the same
  values as the x87 instructions (inferred: for the angles a game uses, a correctly
  rounded `double` sine almost always rounds to the same float product).
- The remaining `float` differences at pc24 in the non-trig functions (e.g.
  `FastNormalize` 97.7%, `Cc3Matrix::Invert` 97.3%) are, as far as the examples show,
  the extreme special inputs (±1e30, denormals): the x87 keeps its 15-bit exponent at
  every precision, SSE `float` overflows or flushes (inferred from the inputs; not
  separated in the statistics).

This is input for the Milestone 3 decision "bit-exact vs. faithful" (TODO).

## Next steps

1. Physics (`CcRigidBody`, `CcODE`, `Ph*`), with the same harness: these keep state,
   so the test needs object snapshots rather than pure functions.
2. Then the scene, camera and rendering classes mapped in
   [engine-scene.md](engine-scene.md). Classes that `Pickup.exe` allocates or
   subclasses (e.g. `CcCamera`, `new(0x9e4)`) must keep the original's sizes and
   field offsets.

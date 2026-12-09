# Replacing `Cc.dll`, class by class

Milestone 2's second deliverable: our own `Cc.dll` that the **original** `Pickup.exe` and
renderer plugins load instead of the engine, reimplemented class by class and compared
with the original. Plan in [stack-research.md](../project/stack-research.md); the engine itself in
[engine-cc.md](../engine/engine-cc.md) and [engine-scene.md](../engine/engine-scene.md). Code: `src/cc/`.

Steps are numbered as a ladder: 4, 4.4, 4.4.5, 4.4.5.1, each level a part of the one above.
Files from before 2026-11-28 use letters for the levels below the first (3c = 3.3, 4d = 4.4,
4d4 = 4.4.4).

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
  + `lld-link`, no Windows SDK, no MSVC runtime, own entry point. Linked with `/OPT:NOICF`
  since step 4.5.6: identical functions and read-only data (vftables) stay apart, as in the
  original.
- `tools/re/cc_def.py def` writes `Cc.def` from the **player's own** `Cc.dll` (the export
  list is not in the repo): every export as `name=CcOrig.name @ordinal`, except the names
  our objects define (`llvm-nm --defined-only --extern-only` → `implemented.txt`), which are
  exported from our code (`DATA` for non-code exports such as vftables).
- `tools/re/cc_def.py check` compares the built DLL's export table with the original:
  same names and ordinals, forwarders pointing to `CcOrig.<same name>`, implemented names
  not forwarded. Exit status 1 on any mismatch.
- Imports: msvcrt.dll, kernel32.dll and user32.dll (`src/cc/defs/*.def`). From step 3.3
  to 4.6, `src/cc/defs/ccorig.def` also imported functions of classes not ported yet
  straight from `CcOrig.dll`; with every export ours it was removed.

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
| `PhPoly::Initialize` differs only in the sign of NaN results | the reverse: LLVM rewrites `a - (b/c)*d` as `a + ((-b)/c)*d`, adding an `fchs` the original doesn't have | `Fpu<X>::keep` (empty asm on the x87 value) on the quotient |
| `CcPosNode::RetNodeRelation` off by a few ulps | its inlined transform groups the sums differently from the look-alike in `GetNodeRelation` | read the x87 order of every inlined copy; never share a helper on the assumption that two copies match |

### Differential test: `ccdiff.exe`

`src/cc/test/ccdiff.cpp`, built by `src/cc/build.sh` into `build-cc/ccdiff.exe` (a
console program, no CRT library, imports from kernel32 and msvcrt only). Run it in a
folder with `CcOrig.dll` (the original) and our `Cc.dll`:

```bat
cd /d C:\PickupProxy
ccdiff [calls per function and mode, default 20000] [label filter] [-v] [-nospecial]
```

`-nospecial` leaves the special values (±1e30, denormals, infinities, NaNs) out of the
generated maths inputs, to separate what the portable `float` and `double` variants miss
on ordinary inputs from what only the x87's wider exponent explains.

The filter matches labels by substring; `"a|b"` (quoted) runs the labels matching
either, which helps to pair a test with one that runs before it in the full run.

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

Run it in the game's folder (`cd /d <game> & <folder>\ccdiff.exe`, the DLLs beside
`ccdiff.exe` load first): its scene tests read `Towns\Country\country-express.ccf` from
the current folder. Without it they are skipped and the run ends in "FAIL" with no test
differing (seen 2026-12-07). `tools/docker/winbuild.sh <disc> ccdiff` builds our
`Cc.dll` and `ccdiff.exe` and sends them to `XPDIR`. On 2026-12-07 (10.4.2): against
PT-BR's `Cc.dll`, in `C:\PickupRec`, every test bit-identical; against PUE1's, not
([pue1-exe.md](../original/pue1-exe.md#ccdll)). On 2026-12-09 (10.5.3, VM1): our `Cc.dll` built
from the EN/SV disc against PUE2's `Cc.dll` (`C:\PickupCcEn`) and, as the control, the same
build against PT-BR's (`C:\PickupCcEnPt`): `ccdiff 2000` bit-identical in pc53, pc24 and pc64
both times, the 7,894 lines of output the same (but a trailing space on the shell's "exit"
line), as 10.5.1 expected from PUE2's `Cc.dll` being PT-BR's code byte for byte ([pue2-exe.md](../original/pue2-exe.md)).
10.5.5 (2026-12-09) ran the full `ccdiff` against PUE2's `Cc.dll` too, bit for bit in the three
precisions, and PUE1's and PT-BR's controls again ([pue2.md](pue2.md#the-engine-1055-2026-12-09)). The original PUE2 on our `Cc.dll` replays
`race1` and `race2` exactly ([replay.md](../dev/replay.md)).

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

**Trig products fixed (2026-11-29).** The `float` variant now keeps each sine and cosine
in `double` and rounds each product with one to `float` once (`Fpu<X>::Trig`, `sin_t`,
`cos_t`, `trig_mul` in `ccmath_impl.h`; the x87 build compiles to the same arithmetic).
At pc24, `CcCoord3d::RotateByVector` went from 62.1% to 99.985%, `RotateByYAxis` from 33.0%
to 99.99%, `FromAxisRot` from 45.3% to 99.88%, and the other rotations from 2-21% to
99.97% or more. What is left is the special inputs: with `ccdiff -nospecial` (no ±1e30,
denormals, infinities or NaNs among the generated values), **every maths function of the
`float` variant is bit-identical to the original at pc24** (20,000 calls each).

**Portable sine and cosine (2026-11-29).** The `float` variant no longer borrows the x87's
`fsin`/`fcos`: `src/cc/ptrig.h` computes them in plain `double` arithmetic (fdlibm's
Cody-Waite reduction by pi/2 in three parts and its polynomial kernels, nothing from the
platform's libm), so x86, ARM and WebAssembly get the same values, provided fused
multiply-adds stay off (`-ffp-contract=off`, now set for the test build). For 2^63 and
above it follows the x87's rule (the argument back unchanged). The results are the same
as with the x87's trig: without special inputs every maths function is still 100%
identical at pc24, angles up to ±10,000 rad included; with them, the rotations stay at
99.97-99.995%. The flag is not set for the x87 `Cc.dll`: there it changes the
code layout (clang's multiply-add pairs are lowered differently) but not the rounding,
since the x87 has no fused multiply-add.

**Portable atan2 and asin (2026-11-29).** `ptrig.h` also has fdlibm's `atan2` (for
`fpatan`), now used by the `float` variant: `CcAxisRot::FromDirection` and `FromMatrixRot`
stay 100% identical at pc24 on ordinary inputs. `asin` needed more: with an accurate
`asin`, `GetAxisRotation` fell to 93.8% at pc24 (1 ulp off), because msvcrt's `asin`
is not accurate to the last bit at that precision. Its code (`_CIasin` and `asin` in
the XP VM's `msvcrt.dll`, 0x77c4cb30) keeps the caller's precision control (it only
forces round-to-nearest: `(cw & 0x300) | 0x7f`) and computes
`fpatan(x, sqrt((1 + x) * (1 - x)))`, so at pc24 the sum, the difference, the product
and the square root are rounded to float and only `fpatan` is full; ±1 gives π/2 from an
80-bit constant, beyond ±1 NaN. `ptrig::asin_pc24` does the same (float steps, then the
portable `atan2`), and `GetAxisRotation` is back to 100% at pc24 without special inputs
(98.9% with them, the same as through msvcrt). The function is msvcrt's on the reference
system (XP); other Windows versions' msvcrt may differ (not checked).

**Collision (2026-11-29).** With `-nospecial` (which now also covers the special values
the tests inject directly with `special()`), the `float` variant of every collision query
is 100% identical at pc24 except three, and those three were traced too. Every miss
examined comes from a value beyond `float`'s range, never from the port's arithmetic:

| Query | `float`, pc24 | Misses come from |
|---|---:|---|
| `PhLine::GetBspCollision` | 99.99% → 100% | the two misses had ±1e30 in the segment |
| `PhCollidedPolyList::GetCollisionAndBestFree` | 98.3% → 100% | a polygon whose area normal the test set to a special value: its squared length overflows, `1/sqrt` gives 0, and the plane wins with distance 0 and direction (0, 0, -0) |
| `PhSphere::GetCollisionAndFree` | 92.8% (no specials) | a zero movement: no axis sets the direction, and the function normalises the field's random bits (e.g. -1.3e35); the x87 squares them, `float` overflows to (-0, -0, -0) |
| `PhOBB::GetCollisionAndFree` | 93.9% (no specials) | the same, for the box |
| `PhOBB::GetBspCollision` | 99.86% (no specials) | the box's `scale` and `inv_scale2` holding random bits (6.4e27, -9.6e36): the products overflow, more polygons pass |

In the game none of these happen: normals, scales and the direction field hold real
values. The x87 keeps its 15-bit exponent at every precision, so it never overflows
where `float` does. A port that wanted to match even these could test for the overflow
and fall back to `double` there; not planned. The tests' `-v` now also prints the
`float` variant's misses at pc24 (line, sphere, box and poly-list tests).

**Scene arithmetic (2026-11-29).** Outside the maths, physics and collision code, the
arithmetic that can change the game's state is small. The probe of a race (step 4.6.5)
shows which scene functions run, and the in-game ones are:
- `CcSrtNode::GetWorldRelation` (2.9 million calls) and `GetNodeRelation` (1.1 million);
- `CcPosition::SetPosAndTracePortals` (79,000);
- `CcRoom::ClearPosFromPortals` (10,000);
- `CalcBox`, and the mesh radius and vertex normals at load.

That arithmetic is now in `src/cc/scene_impl.h` (`SceneMath<X>`), used by `srtnode.cpp`,
`object.cpp`, `room.cpp` and `mesh.cpp`; the hierarchy walks and hashes around it do not
depend on the value type. `bsp.cpp` was left out: the game never builds a BSP tree (it
uses the trees stored in the `.ccf`, and no dynamic BSP; see
[Loading a town in the test](#loading-a-town-in-the-test)), so its arithmetic only runs
in tools. These functions have no portable twin in the class tests, so `ccdiff`'s
scene-maths test (`test/scenemath.inc`, labels `Scene:`) compares the `float` and `double`
instances with the x87 instance at each precision. The x87 instance is the oracle of the
decision below; the class tests compare the same code, in our `Cc.dll`, with the
original. At pc24, 20,000 calls each:

| Scene function | `float` | `float`, `-nospecial` |
|---|---:|---:|
| world to node, node to world, node to node, `RetNodeRelation` (both forms) | 99.97-100% | 100% |
| `CcSrtNode::CalcBox(half)`, `CcObject::CalcBox` | 100% | 100% |
| `CcRoom::ClearPosFromPortals` | 98.6% | 99.98% (NaN signs) |
| `CcMesh` vertex length (radius), face normal, vertex normal | 83-100% | 100% |

The misses with special values are, again, `float` overflowing or underflowing where the
x87's wider exponent does not:
- a scale of 1e30, whose `inv_scale2` underflows to 0: the x87 gives 0, `float` gives inf × 0, a NaN;
- vertex coordinates of 1e30, whose squares overflow;
- denormal edges, whose cross product underflows to 0. One such face normal changes a vertex normal entirely.

The four misses left without special values come from a scale of exactly 0, which the
generator can pick. That gives an infinite `inv_scale2` and NaN positions, and the NaN's
sign then differs: when an operation meets two NaNs, the x87 and SSE keep different
ones, and ARM differs again. **NaN signs and payloads are not portable**, and they never
arise from the game's real values.

#### Decision (2026-11-29): faithful, with the x87 build as the oracle

The native port (Windows, macOS on ARM, Linux, browsers through WebAssembly) computes
with IEEE `float` intermediates, which reproduce the reference precision (gtDirect3D,
24-bit). It does not keep the x87 arithmetic, for three reasons:

- Only x86 has an x87; Apple Silicon, ARM Linux and WebAssembly have none, so a
  bit-exact build would run natively on none of the main targets.
- The original is not one exact target either: its precision depended on the renderer
  (24-bit under Direct3D, 53-bit under gtSoftware, measured above), and `fsin`/`fcos`
  are not guaranteed to give the same last bits on every x86 CPU.
- The matching type already gets very close: 97-100% of the maths calls identical
  outside the trig products, 99.9-100% of the collision calls (98.3% for
  `GetCollisionAndBestFree` at pc24), the integrator 14 of 20 runs exact over 200
  steps with 0.011 mm at worst. (Since then: on ordinary inputs, 100%; see below.)

How:

1. One source. Where the arithmetic can change the game's state, it is templated on
   the value type and measured against the x87 instance: the maths and physics
   (`ccmath_impl.h`, `ccphys_impl.h`), the collision (`ph_impl.h`, `phmesh_impl.h`) and
   the scene classes (`scene_impl.h`, refined 2026-11-29 after counting what the game
   calls). The display side (render path and `Gt*` code, about 650 sites in 20 files)
   still uses x87 directly (`long double`, `fsin`/`fcos`, `x87mem.h`). It gets its value
   type at build time and loses its inline x87 assembly, without per-function `float`
   tests: it needs no bit parity, since a last-bit difference moves a vertex by a fraction
   of a pixel and the GPU rasterises differently anyway.
2. The port's type is `float`, with each product of a sine or cosine computed in
   `double` and rounded once, and its own sine and cosine so that every platform gets
   the same values. No fused multiply-add contraction, so all our builds compute
   identically (multiplayer).
3. The x87 build stays: the drop-in `Cc.dll` for the original game, and the oracle the
   differential tests compare the portable type against, function by function (target:
   99.9% or more of calls identical), with the input-replay harness checking whole
   races.

Simulation (physics, collision, AI, scoring) is where parity is worth the effort;
rendering only has to look the same.

#### Portable build check (2026-11-29)

`src/cc/portable-check.sh [target]` compiles every `src/cc` source with `CC_PORTABLE`
for a target without an x87 (default `wasm32-unknown-unknown`, the browser build;
`arm64-apple-macos` for the native port), objects only; the native link is the CMake
library ([64-bit native build](#64-bit-native-build-2026-11-29)). Since
2026-11-29 **all 33 sources compile for wasm32**, with no x87 code and no `long double`
arithmetic left: no 128-bit soft-float helper (`__multf3` and the like) among the
objects' undefined symbols. The drop-in `Cc.dll` stayed byte-identical apart from its
timestamp through every change, so its regressions still hold.

What `CC_PORTABLE` changes:

| What | Drop-in `Cc.dll` | `CC_PORTABLE` |
|---|---|---|
| value type `pux::cc::Real` (the `X` of every source, the templates' instances, `ST(0)` returns) | `long double` (x87) | `float` |
| `Fpu<long double>` (`fsqrt`, `fchs`, `fsin`, `fcos`, `fpatan`) | inline asm | not defined |
| `x87mem.h` operand-form helpers | `flds`/`fadds`/... | plain `float` steps |
| float copies through the FPU (`fpu()` in 4 files, `CcChunkRead/WriteStream` floats) | `flds`/`fstps` | `x87::quiet`: the copy, a signalling NaN made quiet |
| msvcrt `_ftol` (5 files) | call | `x87::ftol_portable`: truncation to 64 bits, low half; NaN or beyond the range gives 0 |
| `fptan` (`CcCamera`) | inline asm | `x87::tan_portable` (`ptrig` sine / cosine) |
| msvcrt `_CIacos` (`CcLensEffect`) | call | `ptrig::acos_pc24`: msvcrt's algorithm (0x77c4ca60 in the XP VM's `msvcrt.dll`), float steps, then `fpatan` |
| `GetAxisRotation`, `CcQuaternion::operator*`, `CcLight::GetAttenuationAtDist` | asm stubs returning `ST(0)` | C++ functions returning `float` |
| the probe's control word (`fnstcw`) | read | 0x007f |
| Win32 imports (`CC_IMPORT`: plugin loader, `MessageBoxA`, `OutputDebugStringA`) | `__declspec(dllimport)` | plain declarations (the platform layer's) |
| class `operator new` | `operator new(decltype(sizeof 0))`: `unsigned int` on i686, so the same mangled names | the target's `size_t` |

`ccdiff` tests the new helpers against the x87 code they replace (labels `Portable:`,
20,000 calls per mode):

| Helper | pc24 | Notes |
|---|---:|---|
| `ftol_portable` vs `_ftol` | 100% | 100% at every precision |
| `quiet` vs `fld`/`fstp` | 100% | random bit patterns, every kind of NaN |
| `acos_pc24` vs `_CIacos` | 100% | 93% at pc53/pc64: msvcrt's result depends on the caller's precision, and the port copies pc24 |
| `tan_portable` vs `fptan` | 99.9% | 100% with `-nospecial`: an out-of-range `fptan` (|x| ≥ 2^63, inf, NaN) leaves its operand, and the original then pops it, so its result is whatever was below on the stack |

#### 64-bit native build (2026-11-29)

**All of `src/cc` builds and runs natively on arm64 (Apple Silicon)** as the CMake
library `pux_cc`, with the decision "32-bit pointers in an arena"
([stack-research.md](../project/stack-research.md#decisions-for-milestone-3-2026-11-29)). The
classes keep the original's layout: pointers stay 4-byte fields, so raw offsets,
dword copies and pointer words still work. The arm64 check first failed on 1,282 layout
`static_assert`s; now `portable-check.sh arm64-apple-macos` compiles all 33 sources,
and through every change the drop-in `Cc.dll` stayed byte-identical apart from its
timestamp (compared after each batch).

| Piece | What it does |
|---|---|
| `Ptr32<T>` (`ptr32.h`) | every pointer field. `T*` on 32-bit targets; on 64-bit a 32-bit offset from `arena::g_base`, and storing a pointer from outside the 4 GB window is a fatal error (`arena::outside`) |
| 4-byte packing (`CC_LAYOUT_BEGIN`/`END`) | on 64-bit only: the 8-byte vtable pointer shifts the fields of a class with virtual functions by 4 bytes (`kVptrExtra`), without padding; `CcCustomObject`'s second vtable pointer (at 0xf8) shifts what follows by 4 more |
| `field<T>(obj, off)`, `at`, `byte_of` | the original's byte offsets, typed on the object's class: past a vtable pointer they add the shift. On 64-bit an offset into `void*`/`char*` is a compile error, which listed every site to type; `raw_field` is for raw storage, `vfield` for a class with one vtable pointer known only by a forward declaration (the collision views) |
| `ptr_as`, `ptr_bits`, `ptr_from_bits`, `load_volatile`, `store_volatile`, `set_vptr`, `vslot` | casts of pointer fields, pointers kept in 32-bit words, the destructors' kept stores, objects built word by word |
| sizes | allocations and pool slots of classes with a vtable add `kVptrExtra` (`CcBlueprint`, the polygon paints, `CcProjectorPoly`, `CcTexLayerPoly`, `CcClippingShape`, `CcObjPolygon`, `CcLight`), as do copy constructors' literal word ranges |
| `ccsyms.h` | the calls between our own classes made through export names (the drop-in keeps the original's calls): `__asm__` labels on the MSVC target, plain C functions defined on the classes elsewhere (`native/syms.cpp`); the six vftables built by hand are the Itanium ones there (`native/vtables.cpp`, two entries past `_ZTV…`) |
| `vdelete_at` (`ccabi.h`) | deletes through the vftable: MSVC's scalar deleting destructor with flag 1, or Itanium's deleting destructor, the slot after the complete one |
| `native/crt_names.h` | forced into each source on native builds: the C runtime and Win32 functions the sources declare with the original's 32-bit signatures get the platform layer's names (`native/platform.cpp`). Memory comes from the arena, a `FILE` is an arena handle around the host's (`CcFileT` in the class headers), and the renderer plugins (`gt*.dll`) are built into the program (`native/platform.h`: `add_device`) |
| `native/arena.cpp` | `g_base` is the first byte of the program's image (a link-time constant), so statics, the original's pools and string literals are inside the window as they are. The heap is reserved above the image at a fixed address (the largest of 1.5 GB to 512 MB that fits: on macOS arm64 the dyld shared cache starts at 0x180000000), with size-class free lists; it serves `src/cc`'s `malloc` family and the global `operator new` |

`tests/cc_native_check.cpp` (`pux-cc-native-check <disc>`) loads every town scene the
way `src/cc/test/line.inc` loads Country with the original `Cc.dll`, counts rooms and
BSPs, and deletes each world. On the Mac (arm64, 2026-11-29) all 11 scenes load and
are destroyed, and **Country's counts equal the Windows test's with the original**: 15
rooms, 13 with BSPs, 17,750 BSP nodes, 27,234 node polygons.

| Scene | Rooms | With BSPs | BSP nodes | Node polygons |
|---|---:|---:|---:|---:|
| chinatown-express | 33 | 31 | 10,313 | 18,687 |
| chinatown-bomb | 33 | 31 | 10,352 | 18,732 |
| country-express | 15 | 13 | 17,750 | 27,234 |
| country-bomb | 15 | 13 | 16,256 | 25,326 |
| docks-express | 49 | 46 | 13,405 | 25,232 |
| docks-bomb | 49 | 46 | 13,405 | 25,232 |
| downtown-express | 47 | 43 | 14,311 | 22,055 |
| downtown-bomb | 47 | 43 | 14,229 | 21,926 |
| downtown-stunt | 47 | 43 | 14,185 | 21,557 |
| UpnDownTown-express | 41 | 40 | 5,272 | 12,895 |
| UpnDownTown-bomb | 41 | 40 | 5,314 | 13,006 |

The check takes the Swedish (PUE1) and English/Swedish (PUE2) discs too (ROADMAP 10.5.5,
2026-12-09): its list holds every release's towns, and a town whose folder is not on the
disc is skipped (a scene missing from a town that is there still fails, and a disc with
none ends with exit 2). PUE1 has Chinatown, Docks, Downtown and Suburb (9 scenes), PUE2
those and UpnDown (11). Their Chinatown, Docks and Downtown counts are PT-BR's; Suburb's
are Country's (15 rooms, 13 with BSPs, 17,750 and 16,256 BSP nodes), and PUE2's
`UpnDown-express`/`-bomb` UpnDownTown's (*inferred*: the same towns under the earlier names).
All three discs pass on the Mac, and PUE2's output on Linux arm64 (Docker) is the Mac's line
for line. On Windows x64 (Docker, Wine) PUE2's and PT-BR's discs pass with the same PhLine
segments and hits; only the information line on `src/engine`'s `LineTest` differs, for
both docks scenes on both discs (2 segments disagree with PhLine against the Mac's 5: that
older code's arithmetic per platform, not src/cc's). The reference comparison (`--reference`, the original's `linedump.exe`) has only
been run on PT-BR's disc.

`GtDevice` calls its own slots by MSVC byte offset with floats passed as 32-bit words
(the blits, `GtFont`, `GtTextureGroup`), which only works on the x86 stack: arm64 passes
floats in FP registers, and MSVC orders each group of overloaded virtual functions in
reverse (`Blit`, `BlitRotate`, `BlitStretch`, `BlitStretchRotate`, `Fill`). `gtvcall.h`
keeps the raw slot call on the MSVC target and elsewhere maps each offset to the member
function, converting each argument to the parameter's type (a word to `float` or
`CcColorInt`, an int to `bool`). In `gtfont.cpp` and `gttexture.cpp` the MSVC branch keeps
the original call expressions: going through the helper changed the drop-in's register
allocation in `GtFont::PutChar` and `GtTextureGroup::LoadTexture`. The check registers a
recording renderer, finds it with `GtEnumDevices`, opens it with `GtOpenDevice`, and
`Fill(c, 10, 20, 30, 40)` reaches it as one batch of the two expected triangles (slot 40,
then 39 by offset, `Begin`, `DrawTriangle` twice, `End`); `Release` deletes it.

**Collision against the original.** The check builds `src/engine`'s AI graph for each
scene and tests every pair of its points with `PhLine::GetBspCollision` (portals
followed, no dynamic objects, the way `Pickup.exe` tests the graph): 446,042 segments over
the 11 scenes. `--inputs <dir>` writes them; `build-cc/linedump.exe` (`src/cc/test/linedump.cpp`),
run in the game folder so that `Cc.dll` is the original, loads the scene, runs the
original's `PhLine` on each one at an x87 precision and writes the results; `--reference
<dir>` compares them. On the Mac the original runs under Wine (32-bit code through
Rosetta 2; `WINEPREFIX=.wine`):

```sh
build/pux-cc-native-check <disc> --inputs <dir>
cd <disc> && wine 'Z:\…\build-cc\linedump.exe' 'Towns\Country\country-express.ccf' 'Z:\<dir>\country-express.seg' 'Z:\<dir>\country-express.res' pc24
build/pux-cc-native-check <disc> --reference <dir>
```

Results (2026-11-29):

| Original at | Result differs | `t` or normal differs |
|---|---:|---:|
| pc24 (the game's precision under gtDirect3D) | **0** of 446,042 | **0** |
| pc53, pc64 (Country and UpnDownTown-express only) | 0 of 117,248 | 28,595 (last bits) |

So the native 64-bit `PhLine` (float arithmetic, `Ptr32` offsets) returns exactly what the
original returns in the game, field for field. `src/engine`'s `LineTest`, the engine's
own reimplementation, disagrees with both on 43 of the 446,042 segments (0.01%, segments
that touch portal planes or polygon edges exactly): another reason to replace it with
`src/cc`, as planned.

**Rigid bodies against the original.** `--inputs` also writes 20 simulations of the kind
`ccdiff`'s `sim.inc` runs (a car-sized body, 200 steps of `ResetForceAndTorque`, gravity, a
thrust at a body point, `EulerODE` or `RungeODE`, `CalcAuxiliary`, a `StaticCollision`
every third step on average, `GetPointVel`); `build-cc/simdump.exe <dir>\sims.sim
<dir>\sims.res pc24` runs them through the original, and `--reference` compares every
step. The native build computes in float (decision B), so it is held to the float
variant's behaviour, not to bit-exactness:

| Method | Bit-exact over all 200 steps | Largest position error |
|---|---:|---:|
| `EulerODE` | 9 of 20 | 1.1e-5 m |
| `RungeODE` | 11 of 20 | 1.7e-5 m |

`ccdiff` found 14/20 and 9/20, within 1.1e-5 m, for the float variant on its own scenarios
(step 3.1), so the 64-bit build behaves like the portable code on 32-bit. The first run
found a 64-bit bug the layout checks could not: `CcODE` keeps the state array's position
as a byte offset from `this` (+8), and the `CcRigidBody` constructor stored the original's
0x40 instead of `pos`'s 64-bit offset (0x44), so the integrator ran one float early
(150 m off after 200 steps, NaNs with `RungeODE`). The check fails beyond a millimetre.

Bugs the first runs found: `owner_of` subtracted an offset as a 32-bit `0u - off`, which
no longer wraps on a 64-bit pointer; the mesh's vertex and polygon pointer arrays (4-byte
words, `n << 2`) were read as `T**`; the camera data's device pointer was read as a full
pointer. Word-indexed copies in classes with a vtable (`GtDevice`'s copy constructor and
assignment, `CcBlueprint`'s assignment) skip the extra word too.

Not done yet:

- A window handle (`GtDevice`'s `Ptr32<HWND__>`) from SDL is outside the arena: the
  engine will pass an arena-side stand-in.
- On macOS the main thread's stack (about 0x16b000000) lies within the window too, so a
  stack object stored in a `Ptr32` round-trips there instead of failing; on Linux it
  would stop at `outside`.

## Step 3.1: the rigid-body integrator (`CcODE`, `CcRigidBody`)

### What is ours

All **22** exports of `CcODE` (6) and `CcRigidBody` (16), vftables included.
Declarations: `src/cc/ccphys.h`; arithmetic: `src/cc/ccphys_impl.h` (the same template
over the x87 value type as the maths); members: `src/cc/ccphys.cpp`.

| Class | Layout |
|---|---|
| `CcODE` (12 bytes) | vftable {`Derive`, `PostODE`} (pure in `CcODE`), `count` of state floats (+4), byte offset of the state array from `this` (+8). The constructor sets only `count = 0` |
| `CcRigidBody` (0xf0 bytes) | +0x0c padding (never copied), +0x10 **mass (double)**, +0x18 inertia (`Cc3Matrix`; accumulated by `AddMassive*`), +0x3c angular damping k, +0x40 the 13 state floats: position, orientation quaternion (w first), momentum P, angular momentum L; +0x74 R (from the quaternion), +0x98 R·inertia·Rᵀ, +0xbc velocity, +0xc8 angular velocity, +0xd4 force, +0xe0 torque, +0xec (copied, not used by these functions) |

The constructor sets count 13, offset 0x40, mass, inertia, damping, position,
momenta to 0 and R to identity; it leaves the quaternion and the auxiliaries unset.
`Pickup.exe` constructs it itself (`??0CcRigidBody@@QAE@XZ`) and imports `EulerODE`
(not `RungeODE`), `CalcAuxiliary`, `ApplyForce`, `ApplyImpulse`, `AddMassiveBlock`,
`ResetForceAndTorque`, `GetPointVel` and `StaticCollision`.

What the functions compute (in the original's operation order, see the source):

| Function | Computes |
|---|---|
| `EulerODE(dt)` | k = `Derive`(y) into a scratch array from operator new (msvcrt), y += dt·k, `PostODE` |
| `RungeODE(dt)` | 4 `Derive` calls: k1..k3 stored as dt·f (rounded), each next stage from the unrounded product; **stage 3 is y + k3·dt, not y + k3**; y += (k1 + dt·f4)/6 + (k2 + k3)/3. Not used by the game |
| `Derive(y, ydot)` (virtual) | reads the state at y − offset + field offset; R = q's matrix, v = P/m, R·inertia·Rᵀ, ω (all stored in the body); ydot = (v, ½·(0, ω)·q, force, torque − k·L) |
| `PostODE` (virtual) | renormalise q |
| `CalcAuxiliary` | R, v, R·inertia·Rᵀ, ω from the current state |
| `ApplyForce(f, p, local)` | force += f, torque += p × f; with `local`, p and f are first rotated by R **in place** (the caller's vectors change) |
| `ApplyForceOnly`, `ApplyTorqueOnly` | force += f (rotated in place if local), torque += t |
| `ApplyImpulse(j, p, local)` | P += j, L += p × j. With `local` the original rotates p, then **overwrites j with R·force** (the accumulated force, not R·j): looks like a bug, reproduced as is; the game passes 0 |
| `GetPointVel(r)` | v + ω × r |
| `StaticCollision(p, n, e)` | recomputes R, v, R·inertia·Rᵀ, ω; if the contact point's velocity along n is < 0 (or NaN): impulse j·n at p with j = −(1+e)·(v·n) / (1/m + n·((I⁻¹(p×n))×p)) |
| `AddMassiveBlock(size, m)` | mass += m, diagonal += m(b² + c²)/12 (solid box) |
| `AddMassiveParticle(x, y, z, m)` | mass += m, point-mass inertia terms |

The mass is a `double`: `mass += m` is computed at the FPU's precision and stored
as a double (`D()` in the code). The "inertia" the integrator multiplies by is used
as an inverse inertia (R·I·Rᵀ times L gives ω); `Pickup.exe` presumably inverts the
accumulated tensor (it calls `Cc3Matrix::Invert`) before integrating (not traced yet).

### Test

`ccdiff` now also handles objects with a vftable: each DLL's object gets that DLL's
vftable before the call (looked up by name, `??_7CcRigidBody@@6B@`), and the two are
replaced by a token before comparing. Rigid bodies are generated with count 13 and
offset 0x40 always (EulerODE and Derive locate the state with them), plausible
masses, inverse inertias, unit quaternions, momenta, forces; plus random and
special values. `Derive` is called both on the body's own state and on a separate
array (as RungeODE does).

**Simulations** (`src/cc/test/sim.inc`): 20 car-sized bodies × 200 steps, each step
`ResetForceAndTorque`, gravity, a thrust at a body point (`ApplyForce`, local),
`EulerODE` or `RungeODE` (dt 0.01-0.03 s), `CalcAuxiliary`, every third step a
`StaticCollision` at a wheel-like contact point, and `GetPointVel`; the final body
and point velocity are compared.

### Step 3.1 result (2026-11-26)

All 22 exports and both simulation kinds **bit-identical to the original** in all
three precision modes (20,000 calls per export and mode). With the maths, 81 of
1,125 exports are ours.

In the game (gtDirect3D, `C:\PickupProxy`, menus and a 45-second race, clean exit),
our physics ran the three cars; the probe counted (all at `007f`): 3
`CcRigidBody` constructors and 3 `AddMassiveBlock`, 15,153 `EulerODE` (about 5,000
per car: a fixed step of roughly 100 Hz, inferred), 15,156 `ResetForceAndTorque`,
189,184 `ApplyForce` (about 12 per car and step: wheels, suspension; inferred),
57,862 `GetPointVel` (about 4 per car and step), 167 `StaticCollision` and 177
`ApplyImpulse`. No `RungeODE`.

x87 vs SSE for the integrator (no trig involved):

| Simulation, 20 × 200 steps | pc53: SSE double | pc24: SSE float |
|---|---|---|
| EulerODE | 20/20 bit-exact | 14/20 bit-exact, position error ≤ 1.1e-5 m |
| RungeODE | 20/20 bit-exact | 9/20 bit-exact, position error ≤ 7.8e-6 m |

So without trig the right SSE type reproduces the original almost exactly; the
remaining pc24 differences come from the double mass (the float variant does that
sum in double) and the x87's wider exponent (inferred).

## Step 3.2: movement constraints (`CcConstraint`, `CcConstraintPlane`)

All **10** exports. Code: `src/cc/ccphys.h` and `ccphys_impl.h` (`con_*`, `plane_*`).

| Class | Layout |
|---|---|
| `CcConstraint` (4 bytes) | head of a list of planes; the constructor sets it to 0 |
| `CcConstraintPlane` (0x1c) | normal (+0), owner `CcConstraint*` (+0xc), next (+0x10), prev (+0x14), and +0x18, a second link `AttemptMove` chains the planes a move goes into through (left as is otherwise) |

| Function | Does |
|---|---|
| `AddPlane(n)` | nothing if a plane with normal·n > 0.999 (double) is already in the list; else a new plane from operator new (msvcrt) at the head |
| `ClearPlanes`, `~CcConstraint` (one function) | unlink (through each plane's owner) and delete every plane |
| `AttemptMove(v)` | the planes with v·n < 0 are chained (last one first). One plane: v − (v·n)n. Several: walks them keeping a "base" plane and a second plane that the base's projection still goes into and that blocks back; two such planes: v is moved along their crease, c (c·v) with c = n₁×n₂ normalised (zero if \|c\|² < 0.0001); three mutually blocking planes: zero. Every projection step is rounded to float, as in the original |
| `CcConstraintPlane(owner)`, `~CcConstraintPlane` | link at the owner's head / unlink |
| `Overrides(other, v)` | v projected onto `other`'s plane, then: does it still go into this plane? (not called by the game's imports) |

Test (`src/cc/test/constraint.inc`): plane lists of 0-7 planes (random unit
normals, some nearly parallel; garbage in +0x18), built separately for each variant
and compared by structure (normals in list order, owner, prev and +0x18 as list
indices), plus the returned vector or bool. **All 10 exports bit-identical** in all
three precision modes (20,000 cases each). For the SSE variants: `AttemptMove`
matches 100% with `double` at pc53 and 99.9% with `float` at pc24; the rest is
exact (integer list work, or a single comparison).

In the game (gtModern at `007f`, a race, clean exit): 146 `CcConstraint`
constructions and destructions, 163 `AddPlane` and 163 `AttemptMove`, the same
count as `StaticCollision` (163): `Pickup.exe` apparently builds a short-lived
constraint per collision to clip a movement against the contact plane (inferred
from the counts; not traced in `Pickup.exe` yet).

## Step 3.3: collision (`Ph*`)

104 exports in 12 classes, about 8,000 lines of x87 code. They query the scene
(rooms, BSP trees, objects), which stays the original's for now, so they are ported
class by class against a real town loaded in the test. Code: `src/cc/ph.h`,
`ph_impl.h` (`Coll<X, Env>`), `ph.cpp`; `PhMesh` and its classes in `phmesh_impl.h` and
`phmesh.cpp`.

**Calling the original from ours.** The collision code calls a few functions of
classes we haven't ported (`CcObjPolygon::GetPortalType`, `GetPortalRoom`,
`GetObjectVisible`, `CcObject::GetCurrentRadius`, `CcSrtNode::GetWorldRelation`).
Our `Cc.dll` imports them from `CcOrig.dll` (`src/cc/defs/ccorig.def`), declared as
free `__thiscall` functions under their mangled names, so that `GetCurrentRadius`
can return its unrounded ST(0) as `long double` (it returns `mesh radius × scale`
unrounded and stores the rounded value in `obj+0x138`). `ph_impl.h` takes them as an
`Env` parameter; the test passes the original's exports through `GetProcAddress`.

### Loading a town in the test

`src/cc/test/line.inc` loads `Towns\Country\country-express.ccf` once, with the
original `Cc.dll`, the way `Pickup.exe` does (`0x42d500`: `CcRoom::LoadScene(path,
textures, 0, callback)` on its `CcWorld`; path format `Towns\%s\%s-%s.ccf`):

- `CcWorld::CcWorld` on a 0x100-byte block (the constructor writes up to `+0x78`).
- No renderer: a `GtTextureGroup` built with a null `GtDevice` has no search path,
  so `GtTextureGroup::LoadTexture` returns null at once and
  `GtTextureReference::GetTexture(null)` returns null; materials load untextured.
- Rooms: the world itself (not in its own room list) plus `GetFirstRoom` /
  `GetNextRoom`. Country: 15 rooms (13 with BSPs), 17,750 BSP nodes, 27,234 node
  polygons.
- **No `.ccf` on the disc has a dynamic BSP** (`0x4101`; checked with
  `tools/ccf.py` on every scene), and **the game builds none at run time** (traced
  2026-11-29). `Pickup.exe` imports `CreateDynamicBsp`, `EnableDynamicBsp` and
  `DisableDynamicBsp`, but only as inherited entries of its own camera class's vftable
  (`0x43d8d8`, slots 4-6). That class is `new(0x9e4)` plus `CcCamera`'s constructor at
  `0x412a8e`; its slot 0 is the game's (`0x413480`), and slots 1-8 are `CcSrtNode`'s
  imported as they are. Nothing else references the three import thunks
  (`0x43c980`-`0x43c98c`). The probe agrees: in the races of step 4.6.5 (Country on
  gtDirect3D, Downtown on gtModern) no dynamic-BSP function of any class was called,
  and the 26 BSP trees built were the scene files' static and portal trees. (Thunder
  Race and Formula Express were not run.) The test still builds them, with the original's code
  on 64 town objects (meshes of 4-300 polygons): `CreateDynamicBsp(false)` (vftable
  slot 4: builds the tree from the mesh's vertices, in mesh space, into `obj+0x144`),
  `SetRoom(world)` then `SetRoom(room)` (slot 1, as `LoadScene` does: relinking puts
  the object on its room's dynamic list `room+4`) and `EnableDynamicBsp(false)` (slot
  5: `obj+0x164 = 1`).

Segments are built from the rooms' polygons so that most of them hit or graze
something: through a polygon along its normal (half the time from its back side),
through it at an angle, from one polygon to another, long segments across rooms,
around objects with a dynamic BSP, degenerate ones (zero length, starting on a
polygon's corner) and random floats. The whole `PhLine` (garbage in the fields the
call doesn't set) and the result are compared.

### `PhLine` (5 exports)

| Offset | Field |
|---|---|
| +0x00 | `dir` = end − start (set by the queries) |
| +0x0c | never written |
| +0x10 | rotation of the object whose dynamic BSP is being traced, else 0 |
| +0x14, +0x20 | start, end |
| +0x2c | room (`CcRoom*`) |
| +0x30 | follow room portals (u8, constructor: 1) |
| +0x31 | also test the objects' dynamic BSPs (u8, constructor: 1) |
| +0x34 | hit parameter t along start → end (starts at `FLT_MAX`) |
| +0x38 | never written |
| +0x3c | hit normal: the hit node's plane normal, world space |
| +0x48 | hit polygon (`CcObjPolygon*`, the node polygon's `+0x44`) |

The constructor sets only the room (0) and the two flags; `operator=` copies 0x13
dwords.

| Function | Does |
|---|---|
| `TraceBspNode(node, ta, tb)` | as in [engine-scene.md](../engine/engine-scene.md#bsp). Precisely: start and end relative to the node point, rounded; their plane distances d0, d1 rounded; tm = d0 / (d0 − d1) rounded. Near child (`d0 ≥ 0` → `+8`, else `+4`) over [ta, min(tm, tb)] if tm ≥ ta. The node's polygons if the segment crosses the plane (signs of d0, d1 differ, or \|d0\| or \|d1\| < 1e-6) and tm < best t: a polygon is hit if n·dir ≥ 0 (NaN passes), −(start − node point)·n ≥ −1e-6 and −(end − node point)·n ≤ 1e-6 (the node point, not the polygon's), and the three edge tests pass (each the sign of f = (e × dir)·(v0 − start) against the rounded f plus the edge's term). The first such polygon sets t = tm, the normal (node normal; with a rotation at +0x10, Rᵀn normalised unless its squared length is exactly 1) and the polygon. Then the far child (`d1 ≥ 0` → `+8`) over [max(tm, ta), tb] if tm < tb. Returns whether anything in the subtree was hit |
| `GetBspCollision()` | room null: false. dir, t = `FLT_MAX`, +0x10 = 0; trace every static BSP tree of the room (`room+0x3c` chain). With +0x31, every object on the room's dynamic list (`room+4`, link `obj+0x10c`) with `obj+0x164` set and a tree at `obj+0x144`: `GetWorldRelation`, then a sphere test (radius `GetCurrentRadius` + half the segment length, around the object's world position `obj+0x84`, against the segment's midpoint); if it passes, start and end go into the object's space through its world `CcSRT` at `obj+0x58` (m (p − t) / scale², m the rows: rotation × scale), +0x10 = that `CcSRT`, trace the object's tree, restore start, end and dir (+0x10 stays set). If something was hit, +0x30 is set and the hit polygon's object is a visible type-0 portal: continue from start + t·dir to the same end in the portal's room (recursively, keeping +0x31); if that hits, take its polygon and normal and t = t + (1 − t)·t′, return true; **if nothing is hit behind the portal, return false** |
| `GetPortalBspCollision()` | room null: 0. dir; a zero dir returns the room. t = `FLT_MAX`, +0x10 = 0; trace the room's portal BSPs (`room+0x40`). No hit: the room. +0x30 clear: the hit portal's room (one hop). Else, if the portal is a visible type 0: recurse from the crossing point in its room (flags 1, 1) and return that; otherwise the room |

As compiled, the continuation point start + t·dir keeps the x product unrounded but
stores the y and z products to float first.

### Step 3.3 result so far (2026-11-26): `PhLine`

All 5 `PhLine` exports **bit-identical to the original** in all three precision modes
(20,000 cases each, Country with 64 dynamic BSPs; per mode about 3,900 hits for
`TraceBspNode`, 11,000 hits for `GetBspCollision`, of which 8,400 traced a dynamic BSP,
and 1,160 room changes for `GetPortalBspCollision`). The full regression stays exact:
96 of 1,125 exports are ours.

SSE variants (share of calls with the whole `PhLine` and the result identical):

| | `TraceBspNode` | `GetBspCollision` | `GetPortalBspCollision` |
|---|---|---|---|
| pc53, SSE `double` | 100% | 100% | 100% |
| pc24, SSE `float` | 100% | 99.99% (2 of 20,000; both with ±1e30 inputs) | 100% |
| pc64, SSE `double` | 99.95% | 99.75% | 100% |
| pc53, SSE `float` | 91% | 80% | 99% |

At the matching precision the port is exact apart from 2 calls in 20,000 at pc24
*(what differs in those two: not examined yet)*. With the wrong type, 1-20% of the
calls differ, some of them in the result itself (hit or no hit, or another room).

In the game (gtDirect3D at `007f`, a short Delivery Express race, clean exit; 4,698
`EulerODE`, i.e. about 1,566 steps for three cars): 47,357 `PhLine` constructions,
46,854 `GetBspCollision` (about 10 per car and step) and 4,698
`GetPortalBspCollision`, exactly one per car and physics step *(inferred: room
tracking of each car)*. `TraceBspNode` and `operator=` are not called from outside.

### `PhSphere` (13 exports)

| Offset | Field |
|---|---|
| +0x00 | vftable (one slot: the deleting destructor; exported, `Pickup.exe` imports it) |
| +0x04 | `PhCollidedPolyList*`: the polygons the last `GetBspCollision` touched |
| +0x08 | `PhCollidedRoom*`: room work list during `GetBspCollision` |
| +0x0c | `CcSRT*` of the object whose dynamic BSP is being traced, else 0 |
| +0x10 | penetration: overlap / radius (`GetCollision(PhSphere&)`), distance to free (`GetCollisionAndFree`) |
| +0x14 | direction: to the other sphere, or the box face normal to free along |
| +0x20, +0x2c | centre, radius |
| +0x30 | room |
| +0x34, +0x35 | follow portals, test dynamic BSPs (u8, constructor: 1) |

Size 0x38. The constructor sets the vftable, both lists, the room and the flags; the
copy constructor copies everything (the list pointers too); `operator=` zeroes both
list pointers *without deleting them* and copies centre, radius, room and flags; the
destructor deletes both lists.

| Function | Does |
|---|---|
| `GetCollision(v0, v1, v2, n)` | sphere vs. triangle with plane normal n, by separating axes: n (\|(v0 − c)·n\| > r), the directions from the centre to each vertex (all three vertices tested), and the perpendicular from the centre to each edge (tested with that edge's vertex and the opposite one). An axis separates if all its vertices lie beyond +r or all beyond −r |
| `GetCollision(PhLine&)` | segment vs. sphere: quadratic in t with 1e-6 added to its denominator; the nearer root goes to the line's t (+0x34) if it is in [0, 1]. Writes line +0x34 = 0 and **+0x38 = 1.0** first |
| `GetCollision(PhSphere&)` | overlap = r₁ + r₂ − distance; if ≥ 0, each sphere gets the direction to the other (+0x14, unnormalised) and overlap / own radius (+0x10, clamped at 0). The other's +0x10 is cleared first |
| `GetCollision(PhOBB&)` | true if the sphere **crosses the box's surface**: false when apart (distance > box diagonal + r, or outside the slab of one box axis) and also when the sphere is entirely inside the box |
| `GetCollisionAndFree(PhOBB&, v)` | the same test, and, for each box axis that the movement v is not parallel to (\|v·axis\| > 1e-5), the distance along v that frees the sphere from that slab; the smallest goes to +0x10 (from `FLT_MAX`), its face normal (the axis or its negative, by the side of the centre) to +0x14, normalised at the end |
| `TraceBspNode(node)` | down every side of the node plane the sphere reaches; each node polygon the sphere touches (`GetCollision(v0, v1, v2, node normal)`) becomes a `PhCollidedPoly` in the list at +4: object polygon, v0, e1, e1 + e2, area normal and the negated unit normal, moved to world space through +0xc (Mᵀv + t) and renormalised. A visible room portal adds its room to the work list instead (with +0x34, if not already listed); a portal to no room is recorded like a wall |
| `GetBspCollision()` | deletes the old lists; with a room, a new poly list and a work list holding the room; for each room not yet processed: its static BSP trees, and with +0x35 every enabled dynamic BSP whose object's bounding sphere it touches (the centre moved to object space, the radius × the object's scale +0x7c). Deletes the work list; the poly list stays for the caller (`GetPolyList`) |
| `GetPolyList()` | +4 (the same code as `PhOBB::GetPolyList` and `CcName::GetPrefix`) |

**The collision lists come from fixed pools.** `PhCollidedPolyList` (0x48),
`PhCollidedRoom` (0x10) and `PhCollidedPoly` (0x8c) have class `operator new`/`delete`
over static arrays of 32, 32 and 2,048 entries, used as stacks (delete pops only the
top entry; the pool resets when its live count reaches 0) with no bounds check. Since
those classes are ours too (below), our `PhSphere` and `PhOBB` allocate from our pools;
before that they called the original's exported operators and constructors in
`CcOrig.dll`.

Two compiler traps the test caught: a float field copied with a C++ assignment goes
through the x87 and turns a signalling-NaN bit pattern into a quiet one (the original
moves such fields as integers; ours now too, `mov32`), and clang drops stores to the
object at the end of a destructor (the original's `~PhSphere` does clear both
pointers; ours writes them through a volatile pointer).

Test (`src/cc/test/sphere.inc`): random spheres with triangles, segments, spheres and
boxes around them; for the BSP walks, spheres near the town's polygons (on either side,
or near a dynamic-BSP object), sized so that the polygons in reach stay under 1,500 (the
pool has no bounds check). Each variant's lists are snapshot (every polygon's address
and fields) and freed before the next variant runs, so every variant gets the same pool
slots. Addresses are compared as pool and offset, since our DLL has its own pools, and
the lists and rooms a case starts with come from the pools of the DLL under test.

**Result: all 13 `PhSphere` exports bit-identical** in all three precision modes
(2,000 cases per shape test and 500 per BSP walk in each mode; BSP walks collected up to
about 250 polygons).

### `PhOBB` (13 exports)

| Offset | Field |
|---|---|
| +0x00 | vftable (one slot, deleting destructor; exported, `Pickup.exe` imports it) |
| +0x04, +0x08, +0x0c | poly list, room work list, `CcSRT*` of a dynamic BSP's object (as `PhSphere`) |
| +0x10, +0x14 | distance to free and its direction (`GetCollisionAndFree`) |
| +0x20 | the axes: a `CcMatrixRot` (rows = axis × scale, then scale and 1/scale²) |
| +0x4c | half extents |
| +0x58 | a `CcPosition`: centre, room at +0x64 |
| +0x68, +0x69 | follow portals, test dynamic BSPs (u8, constructor: 1) |

Size 0x6c. Constructor: vftable, both lists, room, flags. Copy constructor: everything.
`operator=`: zeroes both list pointers (not deleted), copies flags, centre and room, axes
and extents. Destructor: deletes the poly list, then the room list; `ClearPolyList`
deletes only the poly list; `GetPolyList` returns it.

| Function | Does |
|---|---|
| `GetRoughCollision(b)` | half diagonals: true unless \|ext_b\| + \|ext_a\| < centre distance |
| `GetCollision(PhLine&, clip)` | segment vs. box: each axis's slab must hold part of the segment, then the three (segment × axis) separating axes. With `clip`, the entry and exit parameters are kept in the line's +0x34 and +0x38 (0 and 1 to start; set first thing whatever `clip`) |
| `GetCollision(PhOBB&)` | box vs. box, the 15 separating axes (3 + 3 faces, 9 edge crosses), each reach summed in its own compiled order |
| `GetCollisionAndFree(PhOBB&, v)` | the same 15 axes, each also giving the distance along the movement v that separates the boxes on it: −s / \|v·n\| if v already moves them apart on that axis, (2R + s) / \|v·n\| otherwise (s = overlap, R = combined reach); the smallest goes to +0x10 (from `FLT_MAX`) with its axis (face axis or edge cross, signed by side) to +0x14, normalised at the end. **One axis (A₂ × B₁) is compiled differently**: it tests \|pT · v·n\| > 1e-5 instead of \|v·n\| and picks the formula by the sign of v·n alone, unrounded (a slip in the original source, *inferred*); reproduced as is |
| `TraceBspNode(node)` | as `PhSphere`'s, with a box-triangle separating-axis test (3 box axes, the triangle normal, 9 edge crosses); the polygon world-space transform uses three different summation orders (point, edges, normals) |
| `GetBspCollision()` | as `PhSphere`'s (deletes the room list first, then the poly list). For a dynamic BSP the box goes into object space with `CcMatrixRot::ConvertToBase` and `ScaleBy(1/scale² × scale)` (our own maths), its extents × the object's +0x7c; the bounding test uses the box's half diagonal |

Test (`src/cc/test/obb.inc`): random boxes (axes from random rotations, scale 0.5-2,
sometimes parallel to the other box), segments through them, moving pairs, and the town
BSP walks with the pool guard of `sphere.inc`. **Result: all 13 `PhOBB` exports
bit-identical** in all three precision modes (20,000 cases per shape test, 5,000 per BSP
walk; up to about 270 polygons per walk). With PhLine and PhSphere, **122 of 1,125
exports are ours**, and the full regression is exact.

### In the game: `PhSphere` and `PhOBB` (2026-11-26)

gtDirect3D at `007f`, a short Delivery Express race (5,013 `EulerODE`, three cars),
clean exit:

| Export | Calls |
|---|---|
| `PhSphere::PhSphere` / `~PhSphere` | 37,367 / 74,734 |
| `PhSphere::GetCollision(PhSphere&)` | 32,354 |
| `PhSphere::GetBspCollision` | 5,013 (one per car and physics step) |
| `PhSphere::GetPolyList` | 4,976 |
| `PhOBB::PhOBB` / `~PhOBB` | 11,196 / 22,383 |

Twice as many destructor as constructor calls: `Pickup.exe` also destroys objects it built
without our constructor *(inferred: copies made with the inlined copy constructor, which
it does not import)*. `PhOBB::GetCollisionAndFree` (imported) was not called in this race;
the boxes feed `PhCollidedPolyList`'s queries, which are still the original's. A later
race (below, with the `PhCollided*` pools ours) called it 25 times, on our code.

### `PhCollidedPolyList`, `PhCollidedPoly`, `PhCollidedRoom`: pools and links

The three classes hold the results of the BSP walks. 30 of their exports are plain
bookkeeping and are ours now (with `GetAvgNormal`); the five queries of
`PhCollidedPolyList` (`GetCollision` ×2, `GetPlaneCollisionAndFree`,
`GetCollisionAndFree`, `GetCollisionAndBestFree`) follow below. `Pickup.exe` imports
only those queries and `GetNextPoly`: it never allocates these objects; `Cc.dll` does
(`PhSphere`, `PhOBB`, and `PhMesh` / `PhWorld::GetCollisionList`, which inline the
pool code; all ours now).

| Class | Size | Fields |
|---|---|---|
| `PhCollidedPolyList` | 0x48 | vftable, head (+4), count (+8); +0x0c..+0x44 written by the queries (+0x10 hit normal, +0x1c hit t: `GetCollision(CcCoord3d&, CcCoord3d&)`) |
| `PhCollidedPoly` | 0x8c | vftable, next (+4), prev (+8), list (+0xc), `CcObjPolygon*` (+0x10), v0, e1, e1 + e2, area normal, negated unit normal (+0x14..+0x4c, filled by the BSP walks), +0x50..+0x87 used by the queries (+0x80: a "hit" byte), +0x88 (0 when created) |
| `PhCollidedRoom` | 0x10 | vftable, next (+4), `CcRoom*` (+8), processed (u8, +0xc) |

All three vftables have one slot, the deleting destructor; they are exported data.

**The pools are static arrays of constructed objects.** The original's CRT runs three
static constructors at load (`.CRT$XCU` entries at `0x10058018`, `1c`, `20`:
`0x1002c8e0` lists, `0x1002ca20` polys, `0x10034b80` rooms), each building every slot
with the default constructor and registering an `atexit` destructor for the array
(`0x1002c910`, `0x1002ca60`, `0x10034bb0`; they run in reverse order at unload and
destroy every slot from the last: a live list deletes its polys, a linked poly
unlinks, a room deletes the rest of its chain). In `.bss`: polys at `0x10120698`,
lists at `0x10166698`, rooms at `0x10166f98`, then per pool three counters at
`0x10167198` (live objects, slots in use below the top, high-water mark, which nothing
reads); the tops are in `.data` (`0x100583dc` lists, `e0` polys, `e4` rooms).
`operator new` returns the top slot and advances it; `operator delete` decrements the
live count and resets the pool when it reaches 0, else pops the slot only if it is the
top one. No bounds check: an overflow of the poly pool runs into the list pool.

Ours (`src/cc/ph.cpp`) keeps the same layout in one struct (same order, so an overflow
hits the same neighbour). Our DLL has no CRT, so `DllMainCRTStartup` runs the three
constructors at `DLL_PROCESS_ATTACH` and the three destructors in reverse at
`DLL_PROCESS_DETACH`. While `PhMesh` and `PhWorld` were still the original's, both
pools were in use: the original's code allocated from its own, ours from ours. That is
safe because every delete goes through the object's vftable (slot 0), which leads back
to the pool the object came from, and lists can hold polys from either. Since `PhMesh`
and `PhWorld` are ours too (below), only our pools are used.

| Function | Does |
|---|---|
| `PhCollidedPoly(list)` | pushes at the head of the list (prev = 0, next = old head, its prev = this), count + 1, poly = 0, +0x88 = 0 |
| `~PhCollidedPoly`, `Unlink` | if in a list: next's prev = prev; prev's next (or the list's head) = next; count − 1; list, next, prev = 0 |
| `SetPolyList(list)` | unlink, then push as above (+0x88 is left alone) |
| `~PhCollidedPolyList` | deletes the head through its vftable until the list is empty |
| `PhCollidedRoom(room, head&)` | pushed at `*head` (next = old head), processed = 0 |
| `~PhCollidedRoom` | deletes `next` (so the rest of the chain), next = 0 |
| `GetRoomFromList(room)`, `GetUnprocessedRoom()` | this or a later entry with that room / not processed, else 0 |
| `GetNextPoly(p)`, `GetNext()` | head when p = 0, else `p->next` |
| copy constructors, `operator=` | dword copies: lists +4..+0x44 (the links too); polys everything (copy constructor) or +0x10..+0x88 (`operator=`, links kept), the byte at +0x80 alone, so +0x81..+0x83 are not copied; rooms next, room, processed |
| `GetAvgNormal()` | sum of the polys' normals (+0x44) on the x87 stack, then normalised: squared length (z² + y²) + x² of the unrounded sums; returned as is (the stored sums) when exactly 1, else x from the unrounded 1/√ and sum, y and z from the stored float 1/√ and sums. An empty list gives NaN (0 × ∞) |

Test (`src/cc/test/collided.inc`): both DLLs run the same random scripts (300 steps,
up to 160 polys, 12 lists and 24 rooms in 8 chains): objects created with each
constructor, polys moved between lists and unlinked, deleted through the vftable or
through the exported destructor and `operator delete`, copied and assigned, and every
query in between. Both DLLs' pools are filled with the same pattern before a script;
after each step the used part of each pool, the copy target and the chain heads are
hashed (pool pointers as pool and offset, vftables as tokens). Each script ends by
deleting everything and checking that the next object of each class is the first slot
again. The last slot of each pool, never used, is compared once for the static
constructors.

**Result: the 30 exports bit-identical** in all three precision modes (100 scripts of
300 steps per mode; every step, pool slot and query result matches), and the
static-constructor check passes. `GetAvgNormal` through SSE: `double` 79-96% exact,
`float` 79-89%. With them **152 of 1,125 exports are ours**; the full regression stays
exact.

In the game (gtDirect3D at `007f`, a Delivery Express race of 16,410 `EulerODE`, an AI
car bumping ours, clean exit), every allocation came from our pools and was given back:

| Export | Calls |
|---|---|
| `PhCollidedPoly` `operator new` / `delete` (constructor with list / destructor) | 75,660 / 75,660 |
| `PhCollidedPolyList` `operator new` / `delete` | 16,410 / 16,410 (one per `PhSphere::GetBspCollision`) |
| `PhCollidedRoom` `operator new` / `delete` | 17,187 / 17,187 |
| `PhCollidedPolyList::GetNextPoly` (from `Pickup.exe`) | 339,506 |
| `PhOBB::GetCollisionAndFree` | 25 (first seen in game; during the bump *(inferred)*) |

### `PhCollidedPolyList` queries

The list fields they write (+0x0c..+0x44) and the poly's +0x80 / +0x84:

| Offset | List field |
|---|---|
| +0x0c | `GetPlaneCollisionAndFree`: polys in reach |
| +0x10 | hit normal (`GetCollision(a, b)`), last free direction (`GetPlaneCollisionAndFree`) |
| +0x1c | `GetCollision(a, b)`: hit parameter t |
| +0x20, +0x28, +0x40 | `GetPlaneCollisionAndFree`: largest distance (from 0), its direction, its poly |
| +0x24, +0x34, +0x44 | smallest distance (from `FLT_MAX`), its direction, its poly |

| Function | Does |
|---|---|
| `GetCollision(a, b)` (`0x10032bb0`) | the nearest poly the segment a → b enters from its front side. d = b − a and, per poly, w = a − v0 are rounded to float. A poly counts if w·n ≥ 0 (n: the poly's +0x44; NaN passes), the segment crosses its plane (\|d·n\| × 0.5 > \|0.5 × d·n + w·n\|, w·n stored to float first), t = −(w·n / d·n) is below the best so far (from 1.0, strictly) and three edge tests pass: for m = e1 × d against e1 + e2, m = (e1 + e2) × d against e1, and m = e2 × d (as (e1 + e2) − e1, each component rounded) against e1: with q = m·w (unrounded) and s = m·edge (rounded), the poly is rejected if q > 0 and q > s, or q < 0 and q < s (NaN passes). The third uses the helper at `0x10005230` (dot product of two `CcCoord3d`). Each poly that becomes the nearest gets +0x80 = 1 (all are cleared first); the list gets its normal (+0x10) and, at the end, t (+0x1c). Returns whether anything was hit |
| `GetCollision(box, all)` (`0x1002cdd0`) | box against every poly by separating axes, compiled differently from `PhOBB::TraceBspNode`'s: the poly's plane first (area normal n through v0; d = v0 − centre rounded; reach (\|n·A₀\|e_x + \|n·A₁\|e_y) + \|n·A₂\|e_z + 1e-6 with n·A₀ unrounded and the other two rounded), then the three box axes (same min/max code as `TraceBspNode`), then the nine crosses Aⱼ × edge (edges e1, e1 + e2, and e2 = (e1 + e2) − e1 rounded), whose box reaches use the edges' dot products with the axes as stored floats (one, \|e2·A₀\|, unrounded) and whose offset is the rounded n·Aⱼ (added for e1, subtracted for the others). Without `all`, returns 1 at the first poly that collides. With it, every colliding poly gets +0x80 and counts in +0x0c, and if any did, the others are deleted from the list; returns +0x0c > 0 |
| `GetCollisionAndFree(box, all, v)` (`0x1002daf0`) | the same 13 axes as `GetCollision(box, all)` (with d rounded and the plane's reach rounded too), and on each axis the distance along v that separates box and poly, as in `GetPlaneCollisionAndFree`: (reach − min) / vn towards the axis, (−reach − max) / vn away from it, if \|vn\| > 1e-5. The smallest over the axes (from `FLT_MAX`) goes to the poly's +0x84 and its direction (axis × side, or whatever the list's +0x10 last held: it is not cleared between polys) to the list's +0x10 and the poly's +0x68; largest and smallest over the polys as `GetPlaneCollisionAndFree`. Rounding differs per axis: on a box axis v·axis is rounded and the projections' minimum can stay unrounded; on a cross, v·axis and the cross's z component (for the offset) stay unrounded, except A₀ × e2 whose z is rounded, and A₀ × e1 sums v·axis in its own order. With `all` and any poly colliding, the others are deleted; there is no early return. Returns +0x0c > 0 |
| `GetCollisionAndBestFree(box)` (`0x1002f840`, 13 KB, imported by `Pickup.exe`) | for each poly the box overlaps (the same 13 separating axes, each block with its own rounding: products with the axes stored as floats and summed in four different orders), the shortest way out: the plane gives (reach − dist) / \|n\| along n; each box axis the overlap E − min (towards the axis) or max + E (away), the smaller of the two; each cross Aⱼ × edge the same with the cross's reach, divided by the cross's length. The smallest over the axes becomes the poly's direction (+0x68) and the list's largest / smallest records (smallest first, the reverse of the other queries); the poly also gets a contact point (+0x74), +0x80 and counts in +0x0c. The contact point depends on the winning axis: the plane, the box corner deepest along n (signs of n·Aⱼ); a box axis, the triangle vertex with the smallest projection (largest when the way out is along −axis); a cross, the point of the triangle edge (from v0) nearest the box edge along Aⱼ through the corner picked by the other two axes. Nothing is deleted and there is no "all" flag. Returns +0x0c > 0 |
| `GetPlaneCollisionAndFree(box, v)` (`0x1002f560`) | for each poly whose plane (area normal +0x38 through v0) is within the box's reach (\|n·A₂\|e_z + \|n·A₁\|e_y + \|n·A₀\|e_x + 1e-6, rounded, as in `PhOBB::TraceBspNode`) on either side: with vn = −(n·v) and \|vn\| > 1e-5, the distance along v that puts the box past the plane, (reach − dist) / vn (vn > 0, direction n) or (−reach − dist) / vn (direction −n), if below `FLT_MAX`; else `FLT_MAX`. The distance goes to the poly's +0x84 and +0x80 = 1; the direction to the list's +0x10 only when computed, so a poly without one leaves the previous poly's (or the previous call's) there, and that is what the largest / smallest records copy. Returns +0x0c > 0 |

Test (`src/cc/test/polylist.inc`): lists of up to 47 random triangles (with the fields
the BSP walks give them; one in eight with the normal not negated, some degenerate or
with special values) around a random segment or a random box (`gen_obb`), the rest of
every poly and of the list random. Each variant builds the list in its own DLL's pools,
and the result, every list word and every poly word +0x10..+0x88 are compared.

For the box queries, three in four triangles graze the box: small ones around a face
centre pushed slightly in or out. For `GetCollisionAndBestFree` the test also counts which
axis wins (through a hook that is a no-op in the DLL): per mode, the plane about 3,300
times, each box axis about 26,000 times per side and each cross 2,700-4,300 times per side,
so every contact-point case runs.

**Result: all five bit-identical** in all three precision modes (20,000 cases each;
about 14,000 segments hit something, 18,500 lists had polys in reach, 18,000 box cases
touched a poly, for each of the three box queries). The SSE port is exact at the matching precision (`double` at pc53 and
pc64, `float` at pc24), except `GetCollisionAndBestFree` at pc24, where the SSE `float`
port matches 98.3% (with polygons whose area normal the test set to a special value, whose
square overflows `float`; 100% without them, see "Collision" under
[x87 vs SSE](#x87-vs-sse-can-a-portable-port-be-bit-exact)); with the other type only 17-50% of the segment
and free-distance calls match.

In the game (gtDirect3D at `007f`, a Delivery Express race of 15,843 `EulerODE`, clean
exit; allocations and deletes equal in all three pools), all on our code:

| Export | Calls |
|---|---|
| `PhCollidedPolyList::GetNextPoly` | 281,637 |
| `PhCollidedPolyList::GetCollision(a, b)` | 63,212 |
| `PhCollidedPolyList::GetCollision(PhOBB&, bool)` | 16,051 |
| `PhOBB::GetCollisionAndFree` | 283 |
| `PhCollidedPolyList::GetCollisionAndBestFree` | 257 |

`GetPlaneCollisionAndFree` and `GetCollisionAndFree` are not imported by `Pickup.exe` and
nothing called them.

A trap in the test program, not in the DLL: the long double port compiled into ccdiff
(SSE2) crashed on a `movaps` to a misaligned stack slot right after a call to a lambda that
took an 80-bit `long double` by value *(mechanism inferred: caller and callee disagree on
the argument bytes popped)*. In our DLL the same lambdas get an internal calling
convention and run fine. The helpers now take `long double` by const reference, which
fixed it. ccdiff also prints the exception code and address if it crashes. The box query's ports match everywhere, even at the wrong precision: its results
are yes/no per poly, and random geometry almost never lands within rounding of a
separating plane (`PhOBB::GetCollision(PhOBB&)` behaves the same).

### `PhPoint`, `PhEdge`, `PhPoly`, `PhMesh`, `PhWorld`

A second, simpler collision system: a triangle mesh in its own space (`PhMesh`, made
of `PhPoly`, `PhEdge` and `PhPoint` objects) placed by a `CcSRT`, and a list of
meshes (`PhWorld`), with sphere, segment and box queries. **Nothing uses it.**
`Pickup.exe` and the gt\*.dll import none of its 39 exports, and inside Cc.dll
nothing calls the two builders (`CcObject::CreatePhysMesh`, `CcMesh::CreatePhysMesh`),
`PhWorld`'s constructor or `PhWorld::GetCollisionList` (Ghidra finds no callers; no
decompiled function names them). It is ported for completeness and tested with ccdiff
only: there is nothing to see in the game. Code: `src/cc/phmesh_impl.h`
(`MeshColl<X, Env>`), `src/cc/phmesh.cpp`.

Unlike the `PhCollided*` objects, these live on the msvcrt heap (global `operator
new` / `delete`, which our DLL imports from msvcrt.dll as the original does).

| Class | Size | Fields |
|---|---|---|
| `PhPoint` | 0x14 | vftable, x y z (+0x04), next (+0x10) |
| `PhEdge` | 0x24 | vftable, points a, b (+0x04, +0x08), dir (+0x0c) = (b − a) / \|b − a\|² (no square root), len (+0x18) = \|dir\|, active (byte +0x1c, not set when created), next (+0x20) |
| `PhPoly` | 0x44 | vftable, unit normal (+0x04), u (+0x10), v (+0x1c), edges p0-p1, p1-p2, p2-p0 (+0x28), points p0..p2 (+0x34), next (+0x40) |
| `PhMesh` | 0x68 | vftable, `CcSrtNode*` (+0x04), a `CcSRT` (+0x08: rotation × scale, scale, 1/scale², translation), radius (+0x40), depth (+0x44) and direction (+0x48) found by the sphere query, polys (+0x54), edges (+0x58), points (+0x5c), next mesh (+0x60), poly count (+0x64) |
| `PhWorld` | 0x20 | vftable, meshes (+0x04), normal (+0x08), t or depth (+0x14), deepest mesh (+0x18), +0x1c (0 when created, never read) |

With e1 = p1 − p0 and e2 = p2 − p0, u is e2 minus its projection on e1 and v is e1
minus its projection on e2, each divided by its squared length: w·u and w·v are then
the barycentric coordinates of w = p − p0 along e2 and e1, and p projects inside the
triangle when both are in [0, 1] and w·u ≤ 1 − w·v.

| Function | Does |
|---|---|
| `PhPoint`, `PhEdge`, `PhPoly` constructors | vftable, next = 0, nothing else |
| `~PhPoint`, `~PhEdge`, `~PhPoly` | delete `next` through its vftable (so the rest of the list, recursively) |
| copy constructors, `operator=` (all five) | dword copies of everything after the vftable, links included; `PhEdge` copies the byte at +0x1c alone, so +0x1d..+0x1f are not copied |
| `PhPoly::Initialize(a, b, c)` | u, v (scaled by 1/len², no square root) and the unit normal e2 × e1 / \|e2 × e1\|; e1 and e2.z stay unrounded, e2.x and e2.y are stored |
| `PhMesh()` | node = 0, `CcMatrixRot::Reset` on +0x08 (identity, scale 1), translation 0, radius 0, no lists, count 0; +0x44..+0x50 are left as they are |
| `~PhMesh` | deletes the next mesh, then the poly, edge and point lists |
| `PhMesh::AddPoly(a, b, c)` | each vertex reuses the last point of the list that compares equal (float `==`: −0 matches +0, NaN matches nothing), else a new point is pushed. The radius grows to the farthest of the three (the √ unrounded, compared with the stored radius). Each edge reuses the last edge joining its two points either way round, else a new one is pushed. The new poly gets `Initialize` with the arguments (not the reused points' coordinates) and is pushed; count + 1 |
| `RefreshSrt` | with a node: `CcSrtNode::GetWorldRelation`, then the node's world `CcSRT` (+0x58, 14 dwords) is copied |
| `CcObject::CreatePhysMesh(follow)` | a mesh from the object's `CcMesh` (+0x118; 0 without one): the object's world SRT (after `GetWorldRelation`), node = the object if `follow`, and every poly of the `CcMesh` (list at +0x11c; vertex indices at +0x08, +0x0c, +0x10 into the vertex pointers at +0x128) added as (v[+0x08], v[+0x10], v[+0x0c]) |
| `CcMesh::CreatePhysMesh()` | 0 if the byte at +0x108 is set; else the same with the mesh's own SRT (rotation and scale from +0xa0, translation from +0x94) and no node |
| `PhWorld()`, `~PhWorld`, `AddMesh(m)` | meshes = 0 and +0x1c = 0; deletes the first mesh (each deletes the next); pushes m at the head |
| `PhMesh::GetCollision(a, d, world)` (`0x10029910`) | the segment a + t·d (mesh space) against every poly. With w = a − p0 (rounded) and n the normal, the plane must lie between the ends, \|w·n + d·n / 2\| < \|d·n\| / 2 (strictly); t = −(w·n / d·n) (rounded) must be below the world's t, strictly; the hit h = w + t·d (x rounded, y and z not) must project inside: \|0.5 − h·u\| ≤ 0.5, \|0.5 − h·v\| ≤ 0.5 and h·u (rounded) ≤ 1 − h·v (NaN passes all three). Each nearer hit writes t and the poly's normal to the world; at the end, if anything was hit, the world's normal is rotated by the mesh's matrix (Mᵀn, as `0x1001bda0`). Returns 1 if hit |
| `PhMesh::GetCollision(p, r)` (`0x10029b20`) | the sphere at p (mesh space), radius r: `RefreshSrt`, depth = −`FLT_MAX`, every edge active. Faces: with w = p − p0 and d = w·n (w.z unrounded in this product only), if r < \|d\| or either is NaN the poly's three edges become inactive and it is skipped; else with s = w·u, t = w·v: s in [0, 1] deactivates edge p0-p1, t in [0, 1] edge p2-p0, s ≤ 1 − t edge p1-p2 (NaN counts as inside), and inside all three the poly gives depth r − d along n (d ≥ 0) or r + d along −n (d < 0, or NaN), kept if deeper (strictly). Then the active edges whose closest point to p lies within them (\|0.5 − w·dir\| ≤ 0.5): o = w minus its projection on the edge, kept if \|o\|² < r² (r² rounded) and r − \|o\| is deeper, direction o / \|o\|. Then every point, the same with o = p − point. The winning direction is rotated to world space (Mᵀ, its sums grouped differently from the segment query's). Returns 1 if anything was found |
| `PhWorld::GetCollision(p, r)` (`0x1002a200`) | depth = −`FLT_MAX`. For each mesh, p into mesh space with the SRT the mesh holds (as last refreshed: the mesh refreshes it only inside its own query), l = M(p − pos) / scale²; if \|l\|² < (r + radius)² (strictly), the mesh's sphere query at l with the same r (not scaled); a mesh deeper than the best (strictly) gives the world its depth (+0x14), direction (+0x08) and itself (+0x18). Returns whether a mesh won |
| `PhWorld::GetCollision(a, d)` (`0x1002a020`, both by value) | t = `FLT_MAX`, \|d\| rounded. For each mesh: `RefreshSrt`, a into mesh space as above and d with the same M / scale² (no translation; sums grouped (d.y·m₁ + d.z·m₂) + d.x·m₀); if \|l\|² < (\|d\| + radius)² (strictly), the mesh's segment query with the world. Returns whether any mesh hit |
| `PhMesh::GetCollision(CcSRT& box)` (`0x1002a350`) | the box whose centre is the SRT's translation and whose half axes are its three rows (world space). `RefreshSrt`; centre and rows into mesh space (M·r / scale², no translation), the rows' lengths L and unit axes U (the first two rows' z unrounded until divided); 0 if the bounding spheres miss (\|c\| > \|rows\| + radius, NaN goes on). Then per poly, with D = p0 − c, E1, E2 and N = E1 × E2 rounded, the 13 separating axes: the plane (N·D against (\|N·U₂\|L₂ + \|N·U₁\|L₁) + \|N·U₀\|L₀), the three box axes (the three vertices all beyond +L or all beyond −L), the nine crosses Uᵢ × E1, E2, E3 = E2 − E1 (two projections, as N·Uᵢ relates them, against the box's reach on that axis). Every block rounds differently: U₀'s crosses are inline and unrounded, U₁ × E1 has stored components, the other five go through the helpers `0x100200e0` (cross) and `0x10005230` (dot), and their reaches round one of the two terms first. Returns 1 at the first poly no axis separates |
| `PhMesh::GetCollisionList(box, list)` (`0x1002b410`) | the same test compiled again, with other sum orders in the setup and plane, the box axes' products with E1 and E2 stored (E1·U summed (x + y) + z, E2·U (x + z) + y), the U₀ and U₁ crosses inline (U₁ × E3 through the helpers). Every overlapping poly is added to the list (`PhCollidedPoly(list)`, from the pool) as the BSP walks fill them, in world space: v0 (`0x1002c7e0`: Mᵀv + translation), e1, e2, e1 × e2, the poly's normal rotated (Mᵀ) and normalised (`0x1002c760`, whose returned copy is discarded: it normalises in place), and u, v rotated into +0x50 and +0x5c. The `CcObjPolygon*` (+0x10) stays 0 |
| `PhWorld::GetCollision(CcSRT&)` (`0x1002b3d0`) | 1 at the first mesh whose box query returns 1, else 0 |
| `PhWorld::GetCollisionList(CcSRT&)` (`0x1002c840`) | a new list (the pool's `new` and the constructor, inlined) filled by every mesh's `GetCollisionList`; if it stays empty it is deleted through its vftable and 0 is returned |

The deleting destructors (vftable slot 0) differ in one respect, here and for every
`Ph*` class before: the original's are MSVC's *vector* deleting destructors, which also
handle flag 2 (`delete[]` of an array, element count before the first object); clang
emits scalar ones. That path is unreachable: neither `Pickup.exe` nor `Cc.dll` contains
an `eh vector constructor iterator`, so nothing builds arrays of these classes with
`new[]`.

**Test** (`src/cc/test/mesh.inc`). The test redirects both DLLs' imports of msvcrt's
`operator new` / `delete` (their IAT slots, patched with `VirtualProtect`) to an arena
that is filled with a pattern and reset before every run. Each variant then builds at the
same addresses, so the whole used arena is compared word for word (uninitialised fields
too, vftables replaced by tokens), and every delete is logged in order. Cases:

- the four per-class functions on random words, destructors on lists of up to four
  objects (meshes with up to four triangles each, worlds with up to three meshes);
- `Initialize` and `AddPoly` (up to 48 triangles) on random triangles over 3 to 12
  shared vertices, with ±0, special values and repeated vertices now and then;
- both `CreatePhysMesh` on the town's 561 objects with a mesh (1-400 polys; 12,546 polys
  in all, up to 253 in one);
- the queries on 24 worlds of one to three of those meshes (built once with the port,
  copied into the arena before each run): points and segments near a random poly
  (inside it, on an edge, at a vertex, or anywhere around it), half the segments along
  the normal, radii up to half the poly's size, and special values now and then;
- for the box queries, boxes of random orientation with half axes of 3-63% of the
  poly's size, three in four placed so that they reach the poly's plane within ±5% of
  their reach along the normal (grazing); the lists' polys (every field the call
  writes) are compared and the lists deleted, so the pools end empty.

For the sphere query the test counts which kind of contact wins (a hook that is a
no-op in the DLL): per mode and 20,000 cases, front face, back face and edge 3,800-5,700
times each, a point 800-1,600 times. For the box queries it counts which axis separates:
per mode and 4,000 cases every one of the 13 does, the rarest cross about 60 times
(`GetCollision`) or 100 times (`GetCollisionList`), and 1,700-7,800 polys overlap.

Two traps the test caught (both fixed):

- `Initialize` and `AddPoly` differed in the sign of NaN results. LLVM rewrites
  `a − (b / c) · d` as `a + ((−b) / c) · d`, which flips a NaN's sign. `Fpu<X>::keep`
  (an empty asm on the x87 value) stops it.
- The sphere query's two tests compiled as `fcomp; fnstsw; and ah, 1` look at C0
  alone, which an unordered compare also sets: for a NaN radius (or an infinite point)
  the original takes the "out of reach" and "behind" branches. My first reading had them
  as plain `<`.

**Result: all 39 exports bit-identical** in all three precision modes (20,000 cases for
each query, of which 7,100-8,400 segments, 11,400-11,800 spheres and 8,500-8,800 boxes
hit; 2,000 for each of the other functions; 400 for each builder on the town's meshes).
The SSE port matches at the matching precision (`double` at pc53, `float` at pc24:
99.9-100%; `double` at pc64: 99.6-100%) and 0-100% at the other (the yes/no box tests
match almost everywhere); for `Initialize` and `AddPoly`, where one stray bit anywhere
in the mesh counts, it is 0-96%. With them **196 of 1,125 exports are ours**, and the
full regression stays exact.

Every function of the original that touches the `PhCollided*` pools (their `new` and
`delete`, the `PhSphere` and `PhOBB` BSP walks and the two `GetCollisionList`) is now
replaced, so the original's pools are used only by its own load and unload code.

## Step 4: the scene classes

929 exports in about 100 classes remain: strings and names, the chunk streams the
loader reads with, the node hierarchy (`CcSrtNode` and its subclasses), objects, meshes,
rooms, the world and BSP classes, the camera and the render path (clipping, polygon
painting, sorting, projectors, lights, sprites, lens flares) and the `Gt*` classes the
renderer plugins build on. `Pickup.exe` imports only 153 of Cc.dll's exports (24 of
`CcSrtNode`, 14 of `CcCamera`, 9 of `CcProjector`, 9 of `GtImage`, 9 of `GtFont`, ...);
the plugins import 46-55 each, nearly all `GtDevice`, `GtImage` and `GtTexture`. Most of
the rest is only called inside Cc.dll, where the original keeps calling its own copies
until the callers are ours too.

Order, bottom-up, each class with a differential test as before:

| Step | Classes | Why there |
|---|---|---|
| 4.1 | `CcString`, `CcName` | leaves; every named object uses them |
| 4.2 | `CcChunkReadStream`, `CcChunkWriteStream` | the `.ccf` reader the loader uses |
| 4.3 | `CcPosition`, `CcOrientation`, `CcPosNode`, `CcSrtNode`, `CcNamedSrtNode`, `CcNull` | the transform hierarchy everything hangs from; the game's most used class |
| 4.4 | objects, meshes, materials, rooms, world, BSP, blueprints, loading (`CcLoaded*`) | the scene graph |
| 4.5 | camera and render path, then lights, projectors, sprites, lens flares | needs the rest |
| 4.6 | `Gt*` (images, fonts, textures, device base) | the plugin interface |

Objects the original creates keep the original's vftables, so their virtual calls go to
the original's code even after a class is ours; that is fine as long as both agree on
layouts, which the tests check. Classes with static state (pools, lists, caches) have to
move together with every function that touches it, as the `PhCollided*` pools did.

### Step 4.1: `CcString` and `CcName` (33 exports)

| Class | Size | Fields |
|---|---|---|
| `CcString` | 0x10 | hash valid (u8, +0x00), hash (+0x04), length (+0x08), `char*` (+0x0c; global `operator new` / `delete`) |
| `CcName` | 8 | name (+0x00), prefix (+0x04): `_strdup` copies, freed with `free` (both msvcrt) |

| Function | Does |
|---|---|
| `CcString` constructors, `operator=(const char*)`, `Clear` / destructor | Clear deletes the buffer and zeroes all four fields; the others then copy strlen + 1 bytes. The constructors (and the `const char*` one, inlined) call `operator delete(0)` first |
| `operator=(const CcString&)` | the same with the source's stored length (not strlen) |
| `operator+(const char*)` | with no argument, a copy of this; else a buffer of strlen(s) + 1 + the stored length gets strcpy(this) and strcat(s), and the result is a copy of it. **The buffer is never freed** (a leak in the original) |
| `operator+(const CcString& b)` | **assigns b to this** (b's pointer read before this's buffer is freed) and returns a copy of it: as compiled, `a + b` turns a into b |
| `operator==(const char*)`, `operator==(const CcString&)` | the same pointer is equal, a null on either side is not, else strcmp |
| `GetHashValue`, `operator int`, `operator==(int)` | cached (+0x00) until `NotifyChange`: from the end of the string, the terminating 0 and up to 15 more characters (indices length down to max(length − 16, 0) + 1, so at most 16), each as a signed char times the next of 3, 5, 7, ..., 59 (the exported `iPrimes`) |
| `Format(fmt, ...)` | `vsprintf` into a 1,024-byte stack buffer, then as `operator=` |
| `CcName::SetName`, `SetPrefix` | free the old copy, `_strdup` the new (null: none) |
| `CcName::operator=` | frees both, then copies the source's name and prefix |
| `Cmp`, `operator==` | names and prefixes all present, each pair the same pointer or equal by `_stricmp`; a missing prefix makes them unequal |
| `CmpName`, `CmpPrefix`, `GetName`, `GetPrefix`, `IsVoid`, `Clear`, `Free` / destructor | as named; `Clear` forgets both pointers without freeing them |

Several exports share one body in the original (the destructor and `Clear`,
`GetString` and `operator const char*`, `GetHashValue` and `operator int`, `Cmp` and
`operator==`); ours are separate functions with the same behaviour.

Test (`src/cc/test/strings.inc`): the mesh test's arena, with `_strdup` and `free` also
redirected for both DLLs, so every allocation, copy, leak, free and delete is compared
byte for byte and in order. Strings from a pool with case variants, characters above
0x7f (negative in the hash), strings longer than 16 and an empty one; objects with null
strings, a stored length above strlen, valid, stale and missing hash caches, the same
pointer on both sides; `Format` with four formats. Self-assignment of a `CcName` and
`operator+` on a null string with an argument (both crash or read freed memory in the
original) are left out.

**Result: all 33 bit-identical** (2,000 cases per function and mode; there is no float
arithmetic, so no SSE variants). With them **229 of 1,125 exports are ours**; the full
regression stays exact. Of these, `Pickup.exe` imports only `CcName::GetName`; the rest
is used inside Cc.dll, which still calls its own copies *(not run in the game yet)*.

### Step 4.2: the chunk streams (30 exports)

The `.ccf` reader and writer ([formats/ccf.md](../formats/ccf.md)): a chunk is a u16 id, a
u32 length that counts the id and length too, then data and sub-chunks.

| Class | Size | Fields |
|---|---|---|
| `CcChunkReadStream` | 0x1c | open-chunk stack (+0x00), buffer (+0x04, the whole file, `operator new`), bytes read so far (+0x08), position (+0x0c), `FILE*` (+0x10), byte-swap flag (+0x14), file size (+0x18) |
| `CcReadHeaderData` | 0xc | chunk start (offset of its id), length, next (inner) chunk |
| `CcChunkWriteStream` | 0x18 | open-chunk stack (+0x00), buffer (+0x04, `realloc`), position (+0x08), bytes to write (+0x0c), capacity (+0x10), `FILE*` (+0x14) |
| `CcWriteHeaderData` | 8 | chunk start, next |

| Function | Does |
|---|---|
| `CcChunkReadStream(path)` | `fopen(path, "rb")`; if the file opens and is not empty, a buffer of its size (nothing read yet), position 0; an empty file is closed again (`FILE*` 0). Swap flag 0 |
| `CcChunkReadStream(path, int)` | the same, but the int is ignored and **the swap flag is left as it was** (whatever the memory held) |
| reads (`ReadChar`, `ReadShort`, `ReadInt`, `ReadFloat`, `ReadBlock`, and `OpenChunk`) | first read the file in 64 KB blocks until position + n bytes are in (reading past the end never returns); shorts and ints swapped if the flag is set; `ReadFloat` loads the int's bits with `fld` (a signalling NaN comes back quiet); `ReadBlock` copies byte by byte |
| `OpenChunk` | 0 without a file; else pushes a header {start = position}, reads the id and the length into it, returns the id |
| `ChunkLen`, `ChunksLeft`, `CloseChunk` | on the innermost header (0 / nothing without a file or headers): length − 6; position < start + length; position = start + length and the header deleted |
| `Skip`, `SeekPos`, `GetOffset` | position += n, = n, returned |
| `~CcChunkReadStream` | closes the file and deletes the buffer; **the header stack is not freed** |
| `CcChunkWriteStream(path)` | fields 0, `fopen(path, "wb")` |
| writes | if position + n is over the capacity, it grows once by 64 KB (`WriteBlock`: by n rounded down to 64 KB, plus 64 KB) with `realloc`; bytes to write = max(itself, position + n). They write even without a file. `WriteFloat` goes through `fld`/`fstp` (signalling NaNs written quiet). No byte swapping |
| `OpenHeader(id)`, `CloseHeader` | with a file: push {start}, write the id and a 0 length; then at close, the length (position − start) after the id, position unchanged, header deleted |
| `~CcChunkWriteStream` | with a file: writes the bytes and frees the buffer, closes the file; **without one the buffer leaks** |
| `operator=` (all four) | dword copies of the whole object |

Test (`src/cc/test/streams.inc`): per case a random file of nested chunks (up to five
levels; chars, shorts, ints, floats with signalling NaNs and other specials, blocks of up
to 80,000 bytes, so files up to about 250 KB cross the 64 KB read steps), written
big-endian when the reader's swap flag will be set. Both DLLs read it following the same
plan, through either constructor (the second with a swap flag of 0, 1 or random garbage
already in the object), sometimes closing a chunk early, skipping a block instead of
reading it, and asking positions and lengths; then both write the same plan to their own
file. A missing file (for both streams) and an empty one now and then. Compared: every
returned value (`ReadFloat`'s whole ST(0)), the objects, the arena (the read buffer and
the header records) with the deletes in order, the write buffers and the written files.

**Result: all 30 bit-identical** (1,200 cases per precision mode, about 9-11 MB of files,
every function called hundreds to thousands of times). With them **259 of 1,125 exports
are ours**. `Pickup.exe` imports none of them; Cc.dll's loader still uses its own copies.

### Step 4.3: the transform hierarchy (82 exports)

`src/cc/srtnode.h`, `srtnode.cpp`. Layouts as in
[engine-scene.md](../engine/engine-scene.md#ccsrtnode-0xf8); the classes:

| Class | Size | Exports | Notes |
|---|---|---|---|
| `CcPosition` | 0x10 | 4 | point + room; the constructor sets only the room |
| `CcOrientation` | 0x3c | 6 | point + room + `CcMatrixRot`; five `operator=` |
| `CcPosNode` | 0x24 | 8 | a point attached to a node (sprites embed one); not a `CcSrtNode` |
| `CcSrtNode` | 0xf8 | 38 + vftable | links, hashes, local and world SRT; 18 virtual functions |
| `CcNamedSrtNode` | 0x100 | 7 + vftable | + `CcName`; slot 18 `GetBlueprint` |
| `CcNull` | 0x118 | 17 + vftable | + loaded entity, room list links, blueprint, user data |

The vftables are declared in the original's slot order and checked against it (all 18 / 19
slots of the three tables match). MSVC groups overloaded virtual functions and lays them
out in reverse declaration order, so `CalcBox(half, bool)` is declared before
`CalcBox(max, min, bool)` to land in slots 10 and 9. Our vftable symbols are exported in
place of the original's; nothing imports them.

What the code does, where it is not obvious from the names:

| Function | Does |
|---|---|
| `GetWorldRelation` (0x1000ef20) | the world SRT, recomputed when the parent's world hash changed or this one is 0 (as in engine-scene.md); then `CalcHashValue` (the world matrix and translation bits times 11, 13, 17, 19, 23, 29, 31, 37, 43 and 3, 5, 7; scale left out), and `+0x14` cleared when the hash changed. A rotation mode other than 0-2 uses an uninitialised matrix |
| `SetParent(p)` (0x1000e9c0) | world transform first, then `LinkAsChildOf(p)`, then the local rotation matrix and translation become the world ones expressed in p's space (`ConvertToBase`, then the translation minus p's, times p's rows, divided by p's scale squared). The rotation mode is kept: in modes 1 and 2 the new matrix is ignored |
| `LinkAsChildOf(p)` (0x1000feb0) | calls `NewParent(current parent)`, not `NewParent(p)`, then `UnlinkFromParent` (which calls `NewParent(0)`), then inserts the node at the head of p's children unless p is the node itself |
| `UnlinkFromHierarchy` (0x1000ff50) = the body of every destructor | each child is `SetParent` to this node's parent (keeping its world transform), then the node leaves its parent |
| `UnlinkFromChildren` (0x10010140) | `SetParent(0)` on each child |
| `DeleteHierarchy` (0x1000e410) | children first, then the node through vftable slot 0 with flag 1 |
| `TraceRoomFromRoot` (0x1000e7b0) | the root's room, then from each parent's world position to its child's a `PhLine::GetPortalBspCollision`, keeping the room it ends in |
| `Hide`, `Unhide`, `SetVampireMode` | recurse only when asked **and** the `+0xf0` byte is clear (the constructor sets it); the other virtual functions of `CcSrtNode` only pass the call on to the children when asked |
| `CalcBox(half, recurse)` (0x1000f990) | `CalcBox(max, min)` (slot 9) from ∓FLT_MAX, then per axis the larger of \|max − pos\| and \|min − pos\|. The x distance to the max corner is compared before rounding, the others after |
| `CcNamedSrtNode::GetByName`, `ClearNames` | depth first; **every child is taken for a named node** (a plain `CcSrtNode` child would be read past its end). `ClearNames` runs `~CcName` on each name |
| `CcNull` constructor, `ResetMembers` | links, hashes, room, name pointers (`CcName::Clear`, not freed), blueprint and user data forgotten; rotation mode 1 |
| `~CcNull` (0x10010570) | leaves the room's list, deletes the blueprint (slot 0), the user data and the loaded entity (unlinked from its scene's list, inlined), then the name and the hierarchy |
| `AttachToRoom`, `SetRoom` (`CcNull`) | head of the room's list (`room + 0x1c`); refused with a blueprint |
| `CreateLoadedEntity` (`CcNull`) | an inlined `CcLoadedNull` (0x18) at the head of the scene's list (`scene + 0x1c`), replacing and deleting the null's previous one. `+0x100` is a 4-byte `CcLoadableEntity` base (the null-checked base conversion shows in the code) |
| `AddToRoom(r)` (0x100107f0) | with a blueprint, `Clone(r)`; else a new `CcNull` gets this one's node fields, name and `+0x100`-`+0x114` (room links included), is attached to r, and this one is reset |
| `Clone(r)` (0x10010c10) | a temporary null on the stack gets this one's world transform as its local one, its rotation settings, name and a copy of the user data; a new null is assigned from it and attached to r. **The temporary's relative and world SRTs are never set, so the new null gets uninitialised stack words there** (its world hash is 0, so they are recomputed before use) |
| `Duplicate(parent, recurse, suffix)` (0x10010fd0) | a new null with this one's transforms and name (`sprintf("%s%s", name, suffix)` when both are set), a copy of the user data and **always a new blueprint** in this null's room's world (reading `room + 0x2c`: the room must be set); with a parent, `SetParent(parent)` and then this null's local transform again; children duplicated under it (slot 8) |

Several exports share one body in the original (`IsObject` / `IsNull` / `IsLight`, `Hide`
and `Unhide` of both classes, the `CcCoord3d` assignments of `CcPosition` and
`CcOrientation`); ours are separate functions. Our deleting destructors are scalar
(`??_G`) where the original's are vector ones (`??_E`); they are only called with flag 1,
which both treat the same. The functions the original inlines (`SetParent` into the
destructors and `Duplicate`, `UnlinkFromParent`, `DetachFromRoom`, `~CcLoadedEntity`)
are calls in ours. Our `UnlinkFromHierarchy` is not inlined into the destructors, so its
stores can't be dropped as dead before the memory is freed.

`CcPosNode` transforms with three different inlined copies of "parent SRT times point":
`SetParent` and `GetWorldRelation` round each coordinate; `GetNodeRelation` and
`RetNodeRelation` group the products differently from them **and from each other**, and
`RetNodeRelation` keeps the world z unrounded before taking it into the other node's space.

`GetWorldRelation@CcSrtNode` was the one export `ph.cpp` and `phmesh.cpp` imported from
the original (`RefreshSrt`, dynamic BSP traces); they now call ours.

Test (`src/cc/test/srtnode.inc`): each case builds a random hierarchy of up to 12 nodes in
the arena, each node made by the original's constructor or (in our DLL's run, at random)
by ours, as the game mixes them. The nodes get random transforms in all three rotation
modes (special floats too), names, fake rooms with their lists of nulls, user data, the
original's blueprints in a fake world, loaded entities in a fake loaded scene; some world
transforms are brought up to date by the original's `GetWorldRelation` and others made
stale, and relative-transform caches are set valid, stale or empty. Then the function
under test runs on one node (`SetParent` and `LinkAsChildOf` never get a node of their
own subtree: that makes a loop the original never leaves). For `CalcBox`, some plain nodes
get a copy of the original's vftable whose slot 9 grows the box like the game's objects.
The portal traces run in the town's real rooms with points inside their bounding boxes.
The stack below the caller is filled with a pattern first, for `Clone`'s uninitialised
words. Compared: the whole used arena with vftables as tokens, the deletes and frees in
order, the result.

The first runs failed in the test itself (scenes for `GetByName` with plain children,
`Duplicate` on a null without a room: both crash the original too; a scene array one too
short) and once in our code: `RetNodeRelation` off by a few ulps, from assuming it groups
like `GetNodeRelation` (fixed).

**Result: all 79 functions bit-identical** at pc24, pc53 and pc64 (2,000 cases per
function and mode; the full regression, 936 lines, stays exact). With them **341 of 1,125
exports are ours**.

In the game (2026-11-28, gtDirect3D at `007f`, a short Delivery Express quick race,
paused, aborted, back through the menus, clean exit with "Sair"): no visible difference,
and the probe counted:

| Export | Calls |
|---|---|
| `CcPosition::operator=(CcCoord3d&)` | 100,393 |
| `CcSrtNode::NotifyChange` | 84,232 |
| `CcSrtNode::GetRoom` | 83,656 |
| `CcPosition::CcPosition` | 83,498 |
| `CcSrtNode::GetWorldRelation` | 54,747 (with its recursion) |
| `CcPosition::SetPosAndTracePortals` | 18,233 |
| `CcSrtNode::CalcHashValue` | 16,845 |
| `CcSrtNode::SetAxisRotation` / `SetMatrixRotation` | 7,714 / 1,281 |
| `CcNamedSrtNode::GetByName` | 189 |
| `CcSrtNode::DeleteHierarchy` | 85 (unloading the race) |
| `CcSrtNode::GetNodeRelation` | 12 |

None of the destructors or virtual functions was counted: the nodes the game deletes
were made by the original's loader, so `DeleteHierarchy` reaches the original's
destructors through their vftables; and `Pickup.exe` does not import `SetParent`.

### Step 4.4: the scene graph, in five parts

About 280 exports. The functions that feed the renderer (`CcObject::AddAffectingLights`,
`AddAffectingProjectors`, `CcRoom::InitializeForRendering`, `AddVisible*`) share global
pools and lists with the render path and move with it in step 4.5; so do `CcObjPolygon`,
`CcObjVertex`, `CcLight` and `CcSprite`. The rest, bottom-up:

| Part | Classes | Exports |
|---|---|---|
| 4.4.1 | BSP: `CcBspTree`, `CcBspNode`, `CcBspNodePoly`, `CcBspPoly`, `CcBspPolyList` | 32 |
| 4.4.2 | loaded entities and blueprints: `CcLoadableEntity`, `CcLoadedEntity`, the `CcLoaded*` records, `CcLoadedScene`, `CcBlueprint`, `CcObjectContainer` | about 80 |
| 4.4.3 | geometry: `CcMaterial`, `CcPolygon`, `CcVertex`, `CcMesh` | about 50 |
| 4.4.4 | `CcObject`, `CcCustomObject`, `CcSortObject` (without the render functions and `ListVertices`) | 50 |
| 4.4.5 | `CcRoom`, `CcWorld`, with `LoadScene` and the vertex smoothing (without the render functions) | about 65 |
| 4.4.5.1 | room and world structure, lists and lookups, BSP creation, `Freeze`, `TracePortals`, `ClearPosFromPortals`, `CreateBox` | |
| 4.4.5.2 | vertex smoothing and painting: `SmoothAll`, `ListVertices`, `CcListVertex`, `VertexPaint`, `ClearPaint` | |
| 4.4.5.3 | `LoadScene` and `SaveScene`, then the in-game run | 2 |

`Pickup.exe` creates the world and the rooms itself (`CcWorld`, `CcRoom(CcWorld*)`,
`LoadScene`), so after 4.4.5 the whole scene is built by our code.

### Step 4.4.1: the BSP classes (32 exports)

`src/cc/bsp.h`, `bsp.cpp`; layouts in [engine-scene.md](../engine/engine-scene.md#bsp). Each class
has a one-slot vftable (the deleting destructor), through which the destructors delete
their subtrees, node polygons and list polygons.

| Function | Does |
|---|---|
| `CcBspPoly(poly, a, b, c)` (both) | v0 = a, e1 = b − a, e2 = c − b (rounded), normal = e1 × e2 normalised unless its length² is exactly 1 (`(x² + y²) + z²`, then `1/√` times each), a copy of the three vertices (`operator new(0x24)`) |
| `GetSplitSide(normal, point)` | per vertex `(dx·nx + dz·nz) + dy·ny`: 2 when every vertex is within 1e-6 (or there are none), −1 / 1 when all are on one side, 0 when on both |
| `Split(normal, point, &neg, &pos)` | distances `(dz·nz + dy·ny) + dx·nx`; false when every vertex is within 1e-6. A vertex goes to `pos` when its distance is ≥ 0 (a NaN counts as negative), else to `neg`; a polygon wholly on one side is copied there. Each edge that changes sides adds the crossing point to both pieces, **computed twice with different roundings**: t = −d₁ / (d₂ − d₁) with both distances rounded; the `pos` point uses t unrounded, the `neg` point t rounded (and e.g. `pos.z = v.z + Δz·t` unrounded where `neg.z = v.z + t·round(Δz)`). A piece whose fan area (Σ ½√(…) of the triangles from its first vertex, with some products rounded) is below 0.0001 is deleted and its pointer set to 0 |
| `CreateBspTree(callback)` | for every candidate (the callback, if given, gets "Creating BSP: Finding best split" each time), the other polygons are classified with 1e-6 margins (differences to the candidate's v0 rounded first): the best (2 − \|back − front\| / n) · (2 − (back + front) / n) wins (polygons on both sides count in both; a strictly greater score replaces). The node takes the winner's plane; the winner and every polygon in its plane become node polygons (area normal e1 × (e1 + e2) with the sums rounded); the others are split into a negative and a positive list, built recursively (negative first), then both lists are deleted. **Without a winner (one polygon, or n = 0 makes the score NaN), the node holds only the list's first polygon** |
| `AddToNode` | a node polygon at the head of the node's list; here the sums e1 + e2 stay unrounded |
| `AddToList` | at the head of the list, count + 1 |

Nothing in `Pickup.exe` calls them, and inside Cc.dll only the BSP builders of objects and
rooms (`CreateDynamicBsp`, `CreateStaticBsp`, `CreatePortalBsp`), which stay the
original's until 4.4.4-4.4.5. The game does build dynamic BSPs at run time, so these become
used in the game then.

Test (`src/cc/test/bspbuild.inc`): triangles from a coarse half-unit grid (lots of
coplanar polygons and vertices exactly on the splitting planes), from random floats
(special values now and then) and from the town's BSP node polygons. Polygons are made by
the original's constructor or, in our DLL's run, at random by ours; `Split` and
`GetSplitSide` also get polygons with 0-7 arbitrary vertices, planes from other polygons,
through a vertex or the polygon's own; `CreateBspTree` gets lists of 0-24 polygons and now
and then a progress callback (vftable slot 0 of a test object, through the original's
`Callbackf`); the destructors get trees built by either DLL's `CreateBspTree`. Compared:
the whole used arena (vftables as tokens), the deletes in order, the result and the
callback's calls.

**Result: all 27 functions bit-identical** at pc24, pc53 and pc64 on the first run (2,000
cases per function and mode). `Split` outcomes per 2,000 cases: about 270 in the plane,
1,000 on one side (copies, or a split with one piece too small), 700 real splits and 25
with both pieces too small. The full regression (1,017 lines) stays exact. With them
**373 of 1,125 exports are ours**.

### Step 4.4.2: loaded scenes and blueprints (88 exports)

`src/cc/loaded.h`, `loaded.cpp`.

| Class | Size | Fields |
|---|---|---|
| `CcLoadableEntity` | 4 | the entity's record, or 0. A base of every loadable entity, at +0x100 in nodes, meshes, objects and lights, +0x20 in rooms, +0x10 in materials, +4 in blueprints |
| `CcLoadedEntity` (and `CcLoadedMaterial`, `Mesh`, `Object`, `Room`, `Null`, `Light`, `Blueprint`) | 0x18 | previous (+0), the list head it is in (+4), the entity's `CcLoadableEntity` (+8), the entity's name (+0xc: +0xf8 of nodes, +0x48 of rooms, +0x2c of materials, the node's for blueprints), the `.ccf` reference (+0x10), next (+0x14) |
| `CcLoadedScene` | 0x2c | next / previous in the world's list (head at world + 0x78), the world, one record list per kind (meshes +0xc, objects +0x10, materials +0x14, rooms +0x18, nulls +0x1c, lights +0x20, blueprints +0x24), its name (`_strdup`) |
| `CcBlueprint` | 0x20 | vftable (one slot), `CcLoadableEntity` (+4), next / previous in the world's list (+8 / +0xc, head at world + 0x5c), world (+0x10), template mesh (+0x14), null (+0x18) or light (+0x1c) |
| `CcObjectContainer` | 0x1c | seven object lists (it sits at room + 4: dynamic objects, objects, ..., sprites at +0x10, nulls at +0x18) |

| Function | Does |
|---|---|
| record constructors | the entity's previous record is unlinked and deleted (**not for materials**), the new one is put in its place and at the head of its scene's list. `CcLoadedMaterial` computes the name address even for a null material; `CcLoadedBlueprint` asks `CcBlueprint::GetName` after deleting the old record |
| record destructors, `~CcLoadedEntity` | unlink from the list (if in one) and clear the entity's pointer; `~CcLoadableEntity` does the same and deletes the record |
| `GetNext*` | the entity after p through p's own record (p's `CcLoadableEntity` must have one), or the list's first |
| `Get*ByName`, `ByReference`, `GetEntityBy*` | the first record whose name matches (`CcName::CmpName`, and `CmpPrefix` for the two-string forms; a record without a name crashes) or whose reference is equal; 0 if its entity pointer is 0 |
| `GetSrtNodeBy*` | nulls, then objects, lights and meshes: the first list with a match decides (a match without an entity gives 0, the other lists are not searched) |
| `~CcLoadedScene` | out of the world's list, the name freed, then the records of objects, meshes, lights, nulls, materials, rooms and blueprints deleted (the entities stay) |
| `OptimizeMaterials` | **frees every material's name** (`CcName::Free`), then for each material deletes every later one that is `operator==` to it, after pointing the meshes' polygons (`mesh + 0x11c` list, polygon + 0x14) and the lights (+0x130) at the kept one. Two walks over the list do nothing (a leftover loop and a `GetNextMaterial` loop) |
| `CcBlueprint` constructors / destructor | head of the world's list / out of it, then the record deleted (`~CcLoadableEntity`) |
| `CcBlueprint::Delete` | deletes the template node through its vftable (not the blueprint) |
| `MakeInstance(room, recurse)` | a mesh: a temporary `CcObject` on the stack (the original's) gets the mesh and `AddToRoom(room)` (the export the original calls is also `AddToWorld`: one body), then is destroyed; a null or light: `Clone(room)`. With recurse, for each child of the template: the instance's +0xf0 byte is cleared, and a child with a blueprint (slot 18) is instanced and `SetParent` under the instance |
| `~CcObjectContainer` | deletes the objects of six lists through their vftables (each removes itself), the sprites with the original's `~CcSprite` inlined (out of the room's sprite list unless flagged, fields reset, freed); list 0 is left alone |

Our `CcBlueprint` constructor replaces the original's in `CcNull::Duplicate` and
`MakeBlueprint` (srtnode.cpp called the original's before).

Test (`src/cc/test/loadscene.inc`): per case a fake world and a loaded scene (either DLL's
constructor) with 0-4 entities of each kind: the original's `CcMaterial`s (some equal to
others in every field `operator==` compares), rooms, meshes with polygon lists pointing at
the materials, objects, nulls (real `CcNull`s of either DLL in fake rooms for `Delete` and
`MakeInstance`), lights pointing at a material, and blueprints of either DLL; names from
the string pool; records from either DLL's constructors, some entities with a second
record that replaces the first. Lookups use names and references that exist about two
thirds of the time. `MakeInstance` runs on null blueprints whose template has child nulls,
some with blueprints of their own; the mesh and light paths need the original's `CcObject`
and `CcLight` machinery with a real room and are left to the in-game run.
`~CcObjectContainer` runs on a fake room's lists with test objects that unlink themselves
and fake sprites. The mesh and node tests now also treat the `CcBlueprint` vftables as
tokens.

**Result: all 85 functions bit-identical** at pc24, pc53 and pc64 (2,000 cases per
function and mode; `OptimizeMaterials` merges materials in about 700 of them,
`MakeInstance` returns an instance with instanced children in about 210). The full
regression (1,278 lines) stays exact. With them **461 of 1,125 exports are ours**.
`Pickup.exe` imports `MakeInstance`, `CcLoadedScene`'s destructor and its `GetNext*` and
`Get*ByName` lookups for nulls, objects, rooms and blueprints; the loader that fills the
scenes is still the original's (`CcRoom::LoadScene`, 4.4.5).

### Step 4.4.3: materials, vertices, polygons and meshes (50 exports)

`src/cc/mesh.h`, `mesh.cpp`.

| Class | Size | Fields |
|---|---|---|
| `CcMaterial` | 0x60 | flag (u8, +0), +4, +8, +0xc, `CcLoadableEntity` (+0x10, a member: no vftable), next / previous in the world's list (+0x14 / +0x18, head at world + 0x60), world (+0x1c), `CcName` (+0x2c), seven colour floats (+0x34), +0x50 (1: smooth), +0x54, +0x58, +0x5c (0.9) |
| `CcVertex` | 0x18 | x, y, z, next (+0xc), normal (+0x10, 3 floats, `operator new`), +0x14 (3 floats) |
| `CcPolygon` | 0x20 | next, `CcMappingCoords*` (+4, three u/v pairs), vertex indices (+8, +0xc, +0x10), material (+0x14), paint object (+0x18, a `CcPolyPaint*`), index (+0x1c) |
| `CcMesh` | 0x144 | a `CcNamedSrtNode`, a `CcLoadableEntity` base at +0x100 (MSVC puts the base with a vftable first), the objects using it (+0x104), build state (u8, +0x108), backdrop (+0x109), portal (+0x10a), vertex count (+0x10c), next vertex number (+0x110), radius (+0x114), polygon count (+0x118), polygon list (+0x11c), vertex list (+0x120), polygon / vertex tail or index array (+0x124 / +0x128), blueprint (+0x12c), vampire mode (+0x130), +0x134 (u8), LOD distances FLT_MIN / FLT_MAX (+0x138 / +0x13c), +0x140 (u8) |

The `CcMesh` vftable (19 slots) matches the original's: slot 14 `SetVampireMode` and
slot 18 `GetBlueprint` are overridden.

| Function | Does |
|---|---|
| `AddVertex`, `AddPolygon` (and `AddToMesh`) | only in build state (else 0): a new node at the tail of the list takes the vertex's or polygon's fields; the source's pointers (normal, extra / mapping, paint) and indices are cleared. A vertex makes the radius grow to √((z² + y²) + x²) when larger (rounded when stored); `AddVertex` returns the next vertex number, `AddPolygon` the polygon count before it |
| `SetBuildState(false)` | the tails become index arrays (`operator new`) of the vertices and polygons; nodes past the counts are deleted (and the walk then reads the deleted node's link, as the original does); then `RecalcVertexNormals` |
| `RecalcVertexNormals` | deletes every vertex normal, updates the world transform (not used), then for each vertex sums the unit normals of the polygons using it whose material is smooth (+0x50 = 1 and flag set): face normal (b − a... from rounded and unrounded differences, `(z² + y²) + x²` normalised unless exactly 1), sums rounded per component; the sum is normalised with `(x² + y²) + z²` |
| `CalcSphere` | the largest vertex distance: compared unrounded, kept rounded; returned in ST(0) as a float |
| `Clone` | a new mesh with the transforms, name, flags, radius and LOD fields, then copies of the vertices (normal and extra data reallocated: extra first) and polygons (mapping copied; paint objects rebuilt by the type their slot 2 gives: flat 1, Gouraud 3, textured 4, anything else dropped), then out of build state. Not the record, the instances or the blueprint |
| `AddToWorld(w)` | a new mesh takes this one's record pointer, node, name and geometry; **this one is reset**; the new one leaves build state and gets a blueprint in w |
| `DestroyMembers` / destructor | detaches the instances (`CcObject::DetachFromMesh`, the original's), frees the index arrays outside build state but **clears only +0x124 (twice)**, deletes the polygon and vertex lists and the blueprint, destroys the name, resets |
| `CcMaterial::AddToWorld(w)` | a copy (record pointer, links and world included) at the head of w's list unless it already has a world; this one is reset (its record pointer kept) |
| `CcMaterial::operator==` | the colours, +0x50, +0x54, +0x58, +0x5c, +0xc, +8, +4 and the flag in that order; floats with `!=` (a NaN differs) |
| `~CcMaterial` | out of the world's list, **the name destroyed twice**, the record deleted |

Test (`src/cc/test/geometry.inc`): meshes from either DLL's constructor (mixed in our
run), filled through the original's `AddVertex` / `AddPolygon` with 0-12 vertices (a
half-unit grid or random floats, special values now and then, some with normal and extra
data) and 0-16 triangles with the original's materials (smooth or not), mapping
coordinates and test paint objects whose slot 2 answers types 0-7; two thirds leave build
state through the original's `SetBuildState`, some get a blueprint. `Clone`, `CalcSphere`
and the getters also run on the town's meshes (read only). Meshes with instances are not
built (detaching needs the original's `CcObject`).

**Result: all 49 functions bit-identical** at pc24, pc53 and pc64 on the first full run
(2,000 cases per function and mode); the full regression (1,422 lines) stays exact. With
them **510 of 1,125 exports are ours**; the loader that builds meshes is still the original's (4.4.5).

### Step 4.4.4: objects and custom objects (50 exports)

`src/cc/object.h`, `object.cpp`; field meanings in [engine-scene.md](../engine/engine-scene.md#objects).

| Class | Size | Layout |
|---|---|---|
| `CcSortObject` | 0xc | vftable (one pure slot, `PostSort(void*)`), next (+4), radix key (+8, copied as a dword and then again as four bytes) |
| `CcCustomObject` | 0x114 | `CcSrtNode`, `CcSortObject` at +0xf8, next / previous in the room's custom objects (+0x104 / +0x108, head room + 0x18), room (+0x10c), +0x110 (u8). Its `CcSrtNode` vftable has a 19th slot, `_purecall` (`RenderRoom`'s visibility test) |
| `CcObject` | 0x16c | `CcNamedSrtNode`, a `CcLoadableEntity` base at +0x100 (as `CcMesh`), the room list for the mesh's type (+0x104 / +0x108, head room + 8 plain, + 0xc backdrop, + 0x10 portal), the room's dynamic-BSP objects (+0x10c, singly linked, head room + 4), the mesh's instances (+0x110 / +0x114, head mesh + 0x104), mesh (+0x118), then the fields in engine-scene.md up to the object ID (+0x168) |

`ListVertices` (used only by `CcWorld::SmoothAll`, with the original's `CcListVertex`) moves
to 4.4.5 with them; the render functions (`AddVisiblePolygonsToRenderList`,
`AddAffectingLights`, `AddAffectingProjectors`) stay for 4.5. `AddToRoom` / `AddToWorld`
and `AttachToRoom` / `AttachToWorld` are one function each in the original (two export
names); `GetMesh` shares its code with `CcMesh::GetNbPolygons`.

| Function | Does |
|---|---|
| `SetMesh(m)` | only for a mesh out of build state, on an object without one: takes the mesh's world transform as its local one (after `m->GetWorldRelation()`), its name, vampire mode, LOD fields and visible flag; one `CcObjVertex` (0x1c: index, u8 0, normal 0) per vertex and one `CcObjPolygon` (0x1c, the original's vftable, owner 0, mesh polygon, normal 0, layers 0) per polygon. A polygon whose material has +0x50 set gets a normal buffer (`new 0xc`, not filled): on the polygon for a flat material, on each of its three vertices (once) for a smooth one |
| `Link(r)` / `Unlink` | at the head of r's list for the mesh's type and, with a tree, of r's dynamic-BSP list / out of both (walking the singly linked one); `Unlink` keeps the room pointer and reads the mesh only when the object is a list head |
| `AttachToRoom(r)` | `Link`, then at the head of the mesh's instances; every object polygon gets the object as owner |
| `AddToRoom(r)` | a new object takes this one's record pointer, node, name and fields, **this one is reset**, the new one is attached to r |
| `DetachFromMesh` | frees the object vertices (with their normals) and polygons (normal; each texture-layer node is unlinked from its owner's list and deleted when its count is below 1), then leaves the mesh's instances |
| destructor | `Unlink`, `DetachFromMesh`, the name, the dynamic BSP (deleting destructor), then `~CcNamedSrtNode` (the name again), `~CcSrtNode`, the record |
| `Duplicate(p, recurse, suffix)` | a new object with this one's transforms and flags, the portal fields and radius; a **clone of the mesh** (out of build state, with a blueprint in this object's room's world), `SetMesh`, attached to this object's room; the suffix is appended to the object's and the mesh's names (no check for a null name: msvcrt prints `(null)`); with a parent, this object's local transform under it; children duplicated under the copy. The copy's `CreateDynamicBsp(false)` is called before it has a mesh, so it never gets a tree. With p inside this object's subtree the recursion never ends (both DLLs) |
| `CreateDynamicBsp` | once, for an object with a mesh: a `CcBspPolyList` of the mesh's triangles in mesh space, `new CcBspTree(0)`, then the tree's root from `CreateBspTree(0)`. The polygon list is never freed |
| `AddToBspList(l)` | the triangles in world space; the third vertex is grouped `(x·m0 + y·m3) + z·m6`, the first two `(y·m3 + z·m6) + x·m0` (likewise for y and z) |
| `CalcBox(max, min, recurse)` | each vertex in world space; **x is compared unrounded**, y and z after rounding; a value above max replaces it, otherwise one below min |
| `GetCurrentRadius` | mesh radius × world scale, stored rounded at +0x138 and returned unrounded in ST(0) (an `extern "C"` long double function under the export's name) |
| `SetAmbience(c)` | each byte times 1/255 (float 0x3b808081): alpha to +0x160, red, green, blue to +0x154… |

Test (`src/cc/test/objects.inc`): each case builds a world with the original's functions
(the same in both runs): 1-3 rooms, 1-4 smooth or flat materials, 1-3 meshes out of build
state (portal, backdrop or plain), 2-6 attached objects (half of them children of an
earlier one, a third with a dynamic BSP, a third with a record, texture-layer nodes on a
third of their polygons, moved and some with axis-angle rotations and a scale), 1-2 loose
objects (a mesh, no room), a bare one and 0-3 custom objects; objects and custom objects
come from either DLL's constructor in our run. `CalcBox`, `AddToBspList`,
`GetCurrentRadius` and the getters also run on the town's objects. Vftables (objects,
meshes, blueprints, the BSP classes) are tokens; our two `CcSortObject` vftables are folded
into one by the linker, so the test treats them as one token.

**Result: all 46 functions bit-identical** at pc24, pc53 and pc64 (2,000 cases per
function and mode; `Duplicate` recursing into children in about 80, `CreateDynamicBsp`
building a tree in about 95, the destructor and `DetachFromMesh` freeing texture-layer
nodes in about 105); the full regression (1,560 lines) stays exact. The two test failures on the first run were in the test (the folded
vftables, and `GetPolygon(0)` on a mesh without polygons, which reads past the empty array
into the next object in both DLLs). With them **560 of 1,125 exports are ours**.

### Step 4.4.5.1: rooms and worlds (53 exports)

`src/cc/room.h`, `room.cpp`; layouts in [engine-scene.md](../engine/engine-scene.md) (`CcRoom`,
`CcObjectContainer`, `CcWorld`). `CcRoom` (0x50) is its own vftable (one slot,
`CreateStaticBsp`), a `CcObjectContainer` base at +4 and a `CcLoadableEntity` base at
+0x20; its destructor is protected and not virtual. `CcWorld` (0x7c) derives from it and
overrides `CreateStaticBsp`. `CcListVertex` (five functions, the world's two smoothing
lists) comes along because the world's destructor needs it.

| Function | Does |
|---|---|
| `CcRoom(w)` | at the head of w's rooms, id = w's next id (the world is id 0, rooms from 1) |
| `~CcRoom` | lights (their deleting destructors), projectors (`~CcProjector`, the original's, inlined there), the static and portal BSPs, out of the world's rooms unless it is the world, the name, the record, then `~CcObjectContainer` (the objects) |
| `CcWorld()` / `~CcWorld` | at the head of / out of a global list of worlds in the DLL (only these two read it, so ours can keep its own); the destructor deletes lights, projectors, BSPs, rooms, loaded scenes, blueprints, lens flares (`~CcLensFlare`, the original's), the material links with their materials, the materials, both list-vertex lists, then the room part |
| `CreateStaticBsp(cb)` | room: the static (+0x166) and collidable (+0x167) objects and portals in world space, one tree; world: the static, collidable objects (not portals) of the world and every room. The callback gets `"Building Polygon List for Object '%s'"` (or `Portal`) with the progress `(i × 100) / count` (i counts every object, count all objects), then `"Building BSP Tree"` at 100. The polygon list is never freed |
| `CreatePortalBsp` | the static, collidable portals of type 0 |
| `Freeze` / `FreezeAll` | every object loses its dynamic BSP and becomes static, the room's dynamic-BSP list is cleared, then the static tree is rebuilt through the vftable (for the world: the world's tree of everything) |
| `RemoveAllStaticBsp` | the rooms' trees only, not the world's |
| `ClearPosFromPortals(p, r)` | for each portal of the room: p in the portal's space (`to_local`); when not in front of the plane (z ≤ 0) and not deeper than r / scale, and inside one of its triangles in x, y (three cross-product tests, NaNs pass), p is pushed out along the portal's z axis: `k = −(z + r/scale)` (an `fchs`: a NaN's sign flips), `p.x += k·m6` (unrounded product), `p.y += F(k·m7)`, `p.z += F(k·m8)`, and the next portal is tested with the moved point |
| `TracePortals(a, b)` | a `PhLine` from a to b in this room: the room `GetPortalBspCollision` ends in, 0 if it is this one. Portals that lead back (a cycle) make the original recurse until the stack overflows; the test builds acyclic portal graphs |
| `GetNextGlobalNull/Object(n)` | the world's list, then each room's. After an element of a room, the loop keeps asking for that element's successor in every following room, so the walk ends with that room (as the original) |
| `GetRoomByName(n)` | the world if `CcName::Cmp` matches, else the first room whose name matches n's name |
| `GetLightByName` | the rooms' lights only, not the world's |
| `CreateBox(x, y, z)` | a material (flag 1, smooth, grey 0.1216 / 0.498) added to the world; a stack mesh of 8 vertices (±x/2, ±y/2, ±z/2, each `F(x · ∓0.5)`) and 12 triangles, out of build state and added to the world (with a blueprint); returns a **second** blueprint of that mesh |

Test (`src/cc/test/rooms.inc`): each case builds, with the original's functions, a world
(from either DLL's constructor in our run) with 1-3 named rooms, materials, meshes (flat
portal quads among them), objects in the rooms and the world (static or not, collidable
or not, some with a dynamic BSP, portals with acyclic portal rooms and types 0/1), nulls,
lights, a projector, a lens flare, blueprints, material links, list vertices, a loaded
scene with records, and sometimes the portal and static trees. `ClearPosFromPortals` gets
points just behind a portal of the room, `TracePortals` segments through one, the name
lookups names that exist half the time; a fake callback hashes its messages. The test
finds both DLLs' world-list globals once (by constructing a world outside the arena and
looking for its address in the writable sections) and points both at the case's world
around each call.

Two first-run mismatches were in the test (the setup copies stack padding, so the stack is
now painted before it too, and the two DLLs' world lists had different heads). One was
ours: `ClearPosFromPortals` folded the `fchs` of `−(z + r)` into the products, so a NaN
came out positive where the original's is negative; it now uses the `fchs` helper.

**Result: all 51 functions bit-identical** at pc24, pc53 and pc64 (2,000 cases per
function and mode; `ClearPosFromPortals` moving the point in about 45, `TracePortals`
reaching another room in about 27, the BSP builders reporting through the callback in
about 70); the full regression (1,713 lines) stays exact. With them **613 of 1,125 exports
are ours**.

### Step 4.4.5.2: vertex smoothing and painting (5 exports)

`src/cc/paint.cpp`. These run when a scene is lit at load time: `VertexPaint` has the
lights paint the static objects (the paint objects are the render path's `CcPolyPaint*`;
`CcLight::PaintRoom` stays the original's until 4.5), `SmoothAll` averages the colours of
coincident corners.

| Function | Does |
|---|---|
| `CcObject::ListVertices(w)` | for each polygon with a smooth material (flag set, +0x50 = 1), three `CcListVertex` in w's general list at the corners in world space, pointing at the corner's colour in the polygon's paint: rgb floats at paint + 4 / + 0x14 / + 0x24 for a textured paint (type 4, vftable slot 2), a packed colour at paint + 4 / + 8 / + 0xc for a Gouraud one (type 3); other paints are skipped. A smooth polygon without a paint crashes the original. The corners use two groupings: textured first corner and Gouraud second and third `(m6·z + m3·y) + x·m0`, the others `(m3·y + m6·z) + m0·x` (and likewise for y and z) |
| `CcRoom::ListVertices(w)` | prints `Room: <name>` (msvcrt `printf`), then the static objects' `ListVertices` |
| `CcRoom::ClearPaint` | the static objects' polygons with a smooth (+0x50) material lose their paints (deleted) |
| `CcWorld::SmoothAll(cb)` | deletes both list-vertex lists, lists the static objects of the world and every room (printing each room's name), then welds: the head of the general list and every vertex within 0.01 of it (`sqrt((dz² + dy²) + dx²) < 0.01`, unrounded) move to the temporary list, all get the average colour, and are deleted. The red and green sums stay in x87 registers (unrounded) through the loop, blue is rounded when it ends; the average is the sum times `F(1 / count)`. Packed colours are summed as `byte × 1/255` (red unrounded, green and blue rounded) and written back as `ftol(b·255) − ((ftol(r·−255) << 8) + ftol(g·−255)) << 8` with msvcrt's `_ftol` (the original's negative constants). Progress: `"Welding vertices"` at `100 − ((n − done) × 100) / n` |
| `CcWorld::VertexPaint(rebuild, cb)` | the static objects' smooth polygons lose their paints (world, then each room: `"Clearing Room '%s'"` at `((k + 1) × 100) / (rooms + 1)`, k from 1), the world's static tree is rebuilt through the vftable when `rebuild` is set, every light (the world's, then each room's) paints the world, then each room in turn is painted by every light (progress over lights × (rooms + 1)); the rebuilt tree is deleted at the end |

`_ftol` is called through msvcrt's import from inline assembly that pops ST(0) (`"t"` input,
`"st"` clobber); the compiled code keeps the x87 stack straight.

Test: the room test's scenes get paint objects on every polygon of a smooth material
(textured, Gouraud or another type, colours random with special values now and then),
built before the lights so that `VertexPaint`'s clearing removes them all. `SmoothAll`
changes colours in about 45 of 200 cases (the others have no static smooth objects or only
other paint types). **All 5 functions bit-identical** at pc24, pc53 and pc64 on the first
run; the full regression (1,734 lines) stays exact. With them **618 of 1,125 exports are
ours**.

### Step 4.4.5.3: the scene loader and writer (2 exports)

`src/cc/loadscene.cpp` (`CcRoom::LoadScene`, 0x10021d20, about 1,700 decompiled lines, and its
helpers 0x10024b00 rotation, 0x10024ed0 / 0x10024fe0 BSP nodes and node polygons, 0x10024a00
fix-up list), `src/cc/savescene.cpp` (`CcRoom::SaveScene`, 0x10020760, and its helpers). The
chunk format is in [engine-scene.md](../engine/engine-scene.md); the lights, lens flares, polygon paints
and textures the loader creates are still the original's classes (`CcLight` ctor, dtor,
`AddToRoom`, `MakeBlueprint`, `SetLightMap`; `CcLensFlare::Create`; `CcPolyPaint*` ctors;
`GtTextureGroup::LoadTexture`, which takes the texture name as a printf format).

Loader details worth knowing:

| Part | Does |
|---|---|
| sections | `0x3000` blueprints (meshes `0x3100`, nulls `0x4200`, lights `0x4300`), `0x1000` rooms (the world's part first, then the rooms, found by name or created, each with static `0x1200` and portal `0x1201` trees), `0x2000` materials, `0x4000` instances (objects, nulls, lights); anything else is skipped |
| flags | `0x40` no blueprints or objects; `0x20` no rooms; `0x80` no plain meshes, `0x100` no portal meshes, `0x200` no backdrop meshes; `0x2400` no objects, `0x3000` no nulls, `0x2800` no lights; `0x4000` the world takes the file's world name; `0x8000` the meshes of non-static objects get `CreateDynamicBsp(true)` (on the **mesh**, through its vftable: the base class's, which only recurses); `8` `OptimizeMaterials` at the end |
| fix-ups | two global lists: parents by reference (per section: blueprint nodes, then instances; `SetParent`, and the parent's +0xf0 cleared), freed last node first; node polygons' object polygons by (object reference, polygon index), resolved after the last section |
| temporaries | one stack `CcMesh`, `CcPolygon` and `CcVertex` per mesh blueprint (a vertex without a position chunk keeps the previous one's), one `CcMaterial`, `CcObject`, `CcNull`, `CcLight` and room `CcName` per entity, and the paint colours for the whole call. The objects added to the world are copies of them, **fields they never set included** (padding after a material's flag byte, a mesh's transform caches): our port keeps all of them in one function-wide struct so that, as in the original, each starts with whatever the stack held and nothing else shares its storage |
| objects | the instance name is replaced by the mesh's (`SetMesh` copies it); a `0x4101` chunk adds dynamic trees and moves the object out of and back into its room (`SetRoom` through the vftable) to link it on the room's dynamic-BSP list |
| progress | `F(pos × 100 / size)` of the stream for each entity ("Processing Blueprints, Mesh: %s", ...); "Loading %s" at 0, "Post Processing BSP-Tree" and "Done" at 100 |

The rotation reader (0x10024b00) shows a third `CloseChunk` in the matrix branch in the
decompiler; the code has two (a tail jump).

The writer saves the world (with every room) or one room: rooms and trees, the world's
materials, blueprints and instances, with references written as the objects' addresses. The
original's quirks are kept: a textured paint (type 4) is written with type 3; a mesh blueprint
with instances is written only when its **first** instance is in the room being saved (or in
one of the world's rooms when saving the world). `Pickup.exe` does not call it.

Test (`src/cc/test/loadtest.inc`): every `.ccf` under the game folder (60 files, found at run
time: General, Packages, Towns, Vehicles) is loaded by both DLLs into a fresh world in a 448 MB
arena (`malloc`, `calloc` and `realloc` go to the arena too, for the texture code), with six
flag sets for files under 1 MB and two for the towns, and the arenas, the deletes, the result
and the callback's messages are compared word by word (vftables as tokens). Then the world and
its first room are saved by both DLLs and the files compared byte for byte.

The first run differed in every file: the padding of the stack material and the transform
caches of the stack mesh, copied into the world's objects, were the painted stack bytes in the
original and zeros in ours, because our compiler had overlapped the temporaries' stack slots
(the frame was 0x2a0 bytes). With the temporaries in one struct (and the test painting 33 KB of
stack), **all 316 loads and all 71 saves are bit-identical**; the full regression (1,734 lines)
stays exact. With them **620 of 1,125 exports
are ours**, and the whole scene graph is built by our code.

### In the game (2026-11-28): the scene graph ours

A Delivery Express race in Country on gtDirect3D (`c:\tools\proxy.bat gtdirect3d`), three
minutes with the computer players, the results and record screens, back through the menus and
out with "Sair": no crash, a clean exit. The probe shows the loader and the scene classes doing
the work: `CcRoom::LoadScene` 46 calls (the town, the cars, the packages and the other scene
files), `CcObject` constructor 1,444, `CcMesh::AddToWorld` 771, `CcMaterial::AddToWorld` 340,
`CcWorld::CreateRoom` 14, `CcBlueprint::MakeInstance` 97, `CcMesh::AddVertex` 17,540, all at pc24
(the game's precision).

### Step 4.5: the render path, in seven parts

305 exports outside `Gt*` remain. The split follows the static state, since every function
that touches a pool has to move with it (writable globals found by grepping the decompiled
functions for addresses in `.data`/`.bss`, 0x10058000-0x10170000):

| Pool (pointer) | Functions that touch it |
|---|---|
| clipping shapes, edges, vertices, points (0x1005923c-0x10059248) | `CcClippingShape` (`Finish`, `GetEdge`, `GetVertex`, dtor), `CcCS*`, `CcShapeBuilder` |
| projector polygons, texture-layer polygons (0x10058088, 0x1005808c) | `CcObjPolygon::Render`, `CcProjectorPoly::AddToRenderer`, both classes' `new`/`delete` |
| affecting lights and projectors (0x1005810c, 0x10058110) | `CcObject::AddAffectingLights` / `AddAffectingProjectors`, `CcRoom::InitializeForRendering`, `~CcRenderList`, both classes |
| lens effects (0x10058090) | `CcCamera::Render`, `CcRoom::AddVisibleLights`, `CcLensEffect` |

| Part | Classes | Exports |
|---|---|---|
| 4.5.1 | the clipping chain: `CcPolyProcess`, `CcPolyVertex`, `CcPolyVertexClipD`, `CcDistClip`, `CcClippingRect`, `CcScreenClip`, `CcClipWnd`, `CcPolyCounter`, `CcRectBuilder`; leftovers `CcCameraStat`, `CcCallback`, `PhPhysEntity::operator=` | 53 |
| 4.5.2 | clipping shapes: `CcClippingShape`, `CcCSEdge`, `CcCSPoint`, `CcCSVertex`, `CcShapeBuilder` | 43 |
| 4.5.3 | polygon paints: `CcPolyPaint`, `CcPolyPaintFlat`, `CcPolyPaintTri`, `CcPolyPaintTriF` | 30 |
| 4.5.4 | render lists and polygons: `CcRenderList`, `CcLinkSort`, `CcAffectingLight`, `CcAffectingProjector`, `CcObjVertex`, `CcObjPolygon`, `CcProjectorPoly`, `CcTexLayer`, `CcTexLayerPoly`, `CcTexLayerReference`, the render functions of `CcObject` and `CcRoom` | 70 |
| 4.5.4.1 | polygons and decals: `CcObjVertex`, `CcObjPolygon` (`Render`, `RenderToShape`), `CcProjectorPoly`, `CcTexLayer`, `CcTexLayerPoly`, `CcTexLayerReference` (the projector and texture-layer polygon pools) | 46 |
| 4.5.4.2 | the render list: `CcRenderList`, `CcLinkSort`, `CcAffectingLight`, `CcAffectingProjector`, the render functions of `CcObject` and `CcRoom` (the affecting-light and -projector pools) | 24 |
| 4.5.5 | lights and projectors: `CcLight`, `CcProjector`, `CcLensFlare` | 48 |
| 4.5.5.1 | projectors and lens flares: `CcProjector`, `CcLensFlare` | 24 |
| 4.5.5.2 | lights: `CcLight` | 24 |
| 4.5.6 | sprites: `CcSprite`, `CcSpriteTemplate`, `CcTempSprite`, `CcRoom::AddVisibleSpritesToRenderList` | 27 |
| 4.5.7 | the camera: `CcCamera` (with `RenderLayerPolys` and the two `CreateTempSprite`, which take the render list), `CcCameraData`, `CcSplineData`, `CcLensEffect`, `CcRoom::AddVisibleLights`; then the in-game run | 40 |
| 4.5.7.1 | lens effects, splines, camera data: `CcLensEffect` (the lens-effect pool), `CcSplineData`, `CcCameraData`, `CcRoom::AddVisibleLights` | 15 |
| 4.5.7.2 | the camera: `CcCamera` | 25 |
| 4.5.7.3 | the in-game run | |

The chain ends in the device (`GtDevice` derives from `CcPolyProcess`): the tests put a
recording fake at the end of each chain and compare what reaches it.

### Step 4.5.1: the clipping chain (53 exports)

`src/cc/clip.h`, `clip.cpp`; how the chain works is in
[engine-scene.md](../engine/engine-scene.md#clipping). Both clippers share one split routine
(`clip_split`): the original's two `ProcessPoly` make the same cuts and the same
sub-triangles in the same order, only the plane tests differ. `GtVertex` (its constructor
and `ClipFrom`) stays CcOrig.dll's until step 4.6. `CcCallback` moved here from `bsp.h`
with its vftable (one pure slot, the message sink).

| Class | Exports | Notes |
|---|---|---|
| `CcPolyVertex`, `CcPolyVertexClipD` | 6 | `Project`: rhw = near / z unless `z <= near` (then 1; NaN divides) |
| `CcPolyProcess`, `CcScreenClip` | 9 | abstract bases (`_purecall` slots) |
| `CcDistClip` | 7 | far (state 0, only with a next), near (1), project and pass on (2) |
| `CcClippingRect` | 11 | x0, x1, y0, y1 (states 0-3), then next; `SetRect` builds the four side planes |
| `CcClipWnd`, `CcPolyCounter`, `CcRectBuilder` | 13 | the builder `new`s its box and its rect |
| `CcCameraStat`, `CcCallback`, `PhPhysEntity` | 7 | copies; `Callbackf` = `vsprintf` into 256 bytes, then slot 0 |

Plain float copies (`CcClipWnd::operator=`, the box updates, the plane values written to
cut corners) move the bits as the original does: the first run had `CcClipWnd::operator=`
copy through `fld`/`fstp`, which quietened a signalling NaN (0x7f96… became 0x7fd6…).

Test (`src/cc/test/clip.inc`): a camera, a window and triangles in the arena; the chain
objects come from the constructors of the DLL under test (`CcDistClip → [CcClippingRect →
[CcPolyCounter →]] sink`, or `→ CcRectBuilder`), with no discard, a pure one of the test's
or a `CcClippingRect` as the discard process. The sink records each triangle with the
fields the device reads (flags, screen position, z, rhw, colour; the rhw-scaled set and
uv when their flags are set). Corners straddle the planes and window edges, lie on them,
or are NaN or infinite. Two inputs are kept out because the original reads stack garbage
there (see [Clipping](../engine/engine-scene.md#clipping)): corners of one triangle with different
material flags, and stage-0 triangles that cross both the far and the near plane (the
stale-corner bug). **All 53 functions are bit-identical at the three precisions**: in the
full run, per precision, some 12,000 `CcDistClip` and 18,400 `CcClippingRect` cases (of
20,000 each) reach the sink, with 28,000 and 32,000 triangles and 59,000 and 48,000 cut
corners; the full regression (1,872 lines) stays exact. With them **673 of 1,125 exports
are ours**.

### Step 4.5.2: clipping shapes (43 exports)

`src/cc/shape.cpp` (declarations in `clip.h`). The split routine of 4.5.1 moved to
`clip_impl.h` with a cut callback: the shape clipper makes the same sub-triangles, but its
stage is a pointer to the next outline point (0 = the plane), and it computes the cut
parameter itself, `t = d_out / (d_out − d_in)` from the stored distances.

| Part | Notes |
|---|---|
| pools | four bump pools (corners 256 × 0x10, edges 256 × 0x10, points 512 × 0x28, shapes 32 × 0x44) with live, top and high-water counters; one static struct in the original's `.bss` order (edges, points, corners, shapes, counters), so an overflow (no bounds check) lands in the same neighbour; the original constructs the edge, corner and point slots at load (next 0) and destroys them at exit, ours do neither (nothing reads a slot before its `operator new` and constructor) |
| `AddTri`, `CcShapeBuilder::ProcessPoly` | corners welded within 1e-5 (squared distance): `AddTri`'s first corner with unrounded differences (as `GetVertex`), the other two and all the builder's with differences rounded to floats; the builder takes the corners in the order v1, v3, v2 and makes the edges the other way round |
| `Finish` | normalises the camera plane (skipped when its squared length is exactly 1), walks the outline over the edges used once (at most `nverts + 1` steps), frees the corners and edges, gives each point its 2D edge line and its camera-space plane, picks the (sx, sy, rhw) plane as the largest cross product from the first point, and drops the points if the outline does not close or its area (an unrounded sum of rounded terms) is below 100 |
| `ProcessPoly` | the plane first (unless `no_plane` and there are points), then one edge per stage; the first corner's distance is tested unrounded, the others rounded |

Two original quirks the test keeps clear of: a shape with no points recurses for ever at
stage 0 (its plane test passes the inside part on with stage 0 again), and the stage
pointer must be one of the shape's own points.

Test (`src/cc/test/shape.inc`): before each case both DLLs' pools are filled with a pattern
and emptied (the test finds them: the bases are the slots `operator new` gives from an empty
pool, the next-slot pointers by scanning the writable sections for those bases). A case
builds a shape with the functions of the DLL under test (a builder fed screen triangles or
`AddTri`: convex fans either way round, odd triangles, repeated ones, welded and almost
welded corners; small, normal and large outlines), maybe closes it with `Finish`, then runs
one function. Compared: the arena and the used part of every pool (vftables and pool
addresses as tokens), the counters and next slots, the result, the sink's triangles. The
first runs differed only by the harness: a random arena word falling inside one DLL's pool
range was tokenised for that DLL only, the arena had not been filled with its pattern when
the filter skipped the earlier tests, and the test's discard process hashed the
camera-space position, which screen-space cuts leave unset (it now uses screen values behind
a rectangle or a shape and camera-space ones behind `CcDistClip`). **All 43 functions are
bit-identical at the three precisions.** With them **716 of 1,125 exports are ours**.

### Step 4.5.3: polygon paints (30 exports)

`src/cc/polypaint.h`, `polypaint.cpp`: the baked corner colours of `.ccf` chunk `0xF090`
(layouts in [engine-scene.md](../engine/engine-scene.md)). `CcPolyPaint` is abstract (three
`_purecall` slots: `PaintPoly`, `PaintPolyA`, `GetPaintType`); `CcPolyPaintFlat` (8 bytes,
type 1) and `CcPolyPaintTri` (0x10, type 3) keep b, g, r, a bytes, `CcPolyPaintTriF` (0x34,
type 4) r, g, b, a floats. From float colours the bytes are `_ftol(c × 255)` (truncated;
alpha 0 from a `CcColorFlt`, alpha first from a `CcColorFltA`); back to floats a byte is
`byte × (float)(1/255)` rounded to float. `PaintPoly` writes r, g, b of the three device
vertices, `PaintPolyA` alpha too; the float paint copies its floats as integers.

`LoadScene` now builds our paints (its constructor calls bind to ours) and `CcMesh::Clone`
gives its copies our vftables; the geometry and scene-file tests tokenise the paint
vftables.

Test (`src/cc/test/polypaint.inc`): colours as bytes and as floats (in and around [0, 1],
on byte steps, NaN, infinities, huge values that `_ftol` turns into 0x80000000), paints and
device vertices in the arena; one function per case, the arena and the result compared.
**All 30 functions are bit-identical at the three precisions**; the full regression (2,073
lines, the 316 scene loads included) stays exact. With them **746 of 1,125
exports are ours**.

### Step 4.5.4.1: polygons and decals (46 exports)

`src/cc/objpoly.h`, `objpoly.cpp`: an object's vertices and polygons, the projector
polygons (dynamic projectors such as the car shadow) and the texture layers (painted
marks), with the two pools; what they do is in
[engine-scene.md](../engine/engine-scene.md#projectors) ("Projectors", "Texture layers",
"Clipping"). `src/cc/pool.h` now holds the pool helpers (shared with the clipping shapes)
and the render path's pools in the original's `.bss` order: projector polygons, then the
slots of step 4.5.4.2 (affecting lights and projectors) and 4.5.7 (lens effects), then the
texture-layer polygons and the counters. The original constructs every projector and
texture-layer slot at load; nothing reads a slot before its `operator new` and constructor,
so ours are not.

| Class | Exports | Notes |
|---|---|---|
| `CcObjVertex` | 5 | `GetOow`: rhw = near / z unless `z <= near` (1); `PrepAsVisible` copies the mesh vertex's colour (or white) |
| `CcObjPolygon` | 13 | `Render`, `RenderToShape`, `PostSort` (device `Begin` / `End` around `Render`), the owner's mesh type and portal fields |
| `CcProjectorPoly` | 11 | pool, `ClipPolygon` (six states), `ClipLine`, `Render`, `AddToRenderer`, `DeleteAll` |
| `CcTexLayerPoly` | 8 | pool, `Render`, `AddToRenderList`; its destructor is the base's code |
| `CcTexLayer`, `CcTexLayerReference` | 9 | a polygon's layer list with reference counts; the reference list |

Details the port keeps:

- `CcObjPolygon::Render` moves floats as integers except where the original goes through
  the x87: the projector's intensity, the material's alpha and the second corner's v
  (`fld` early, `fstp` after the layers, 0x10017bfd / 0x10017d64), all of which quieten a
  signalling NaN. The face normal keeps e1 and e2.z unrounded and e2.x, e2.y as floats, and
  the facing test lets a NaN normal through (`and 0x4100`). The z bias is added to the
  device z the corners do not have yet: the stack's contents.
- `ClipLine` keeps the original's slip (u or v offset by the start corner's x; masked by
  `ClipFrom`) and leaves w unset after the u and v cuts.
- `GetMeshType` and `GetPortalType` test the mesh's portal and backdrop bytes whole (our
  `CcMesh` declares them `bool`, which the compiler tests by its low bit; caught by the
  test).
- `DeleteAll` keeps the original's test of `this` for 0; the deleting destructors free into
  the right pool (clang's ignore the array flag, which nothing passes).
- `CcObject` (step 4.4.4) builds and destroys its polygons inline, as the original does: it
  now uses our vftable, so the object, room, geometry, mesh and scene-file tests tokenise
  it. Until step 4.5.4.2 the original's render list calls its own `Render` directly, so
  both DLLs fill the projector and render lists from their own pools; each polygon is
  freed through its own vftable into its own pool.

Test (`src/cc/test/objpoly.inc`): each case builds what the function reads: an object with
camera-space vertices (around the near and far planes, special values now and then), the
mesh polygon with its uv, material and maybe a paint (the test's, which records the slot and
writes colours), projectors framing the polygon (facing it or not), texture layers, a
camera whose chain is the test's sink and whose device is the test's (it records `Begin`
and `End`), a render list. Both DLLs' pools are emptied first. Compared: the arena, the
first 24 slots of each pool, the counters and next slots (pool addresses as offsets), the
deletes, the result, and what the sink, the device and the paint got. The sink records
only fields that are set: a corner cut on the stack has no screen position, device z or
rhw, and the stack below the first frame holds each DLL's own leftovers. About 90 % of
the clip and render cases reach the sink (thousands of cut corners), and 41 % of the
`CcObjPolygon::Render` cases make projector polygons. **All 46 functions are bit-identical
at the three precisions**; the full regression (2,214 lines, not counting
`CcRoom::ListVertices`' own printouts; the 316 scene loads and 71 saves included) stays
exact.

`ccdiff` had been ending with an access violation at exit since step 4.5.2 (exit code 5,
after the OK; the reports were not affected): the original constructs the slots of its
clipping-shape and `PhCollided*` pools at load and destroys them at exit, and the tests
left their pattern (shapes) or the scripts' leftovers (collided) there for it to follow.
Both tests now put the pools back as the static constructors left them, and the run exits
with 0. With them **795 of 1,125 exports are ours**.

### Step 4.5.4.2: the render list (24 exports)

`src/cc/renderlist.h`, `renderlist.cpp`: the render list, the transparent-polygon sort,
an object's lights and projectors for the frame, and the functions of `CcObject` and
`CcRoom` that fill them (how they fit in the frame:
[engine-scene.md](../engine/engine-scene.md#per-frame-flow), "Per-frame flow" and "Sorting"). The
affecting-light and -projector pools join the render pools in `pool.h` (their counters
after the lens effects', their next slots a pair of their own, as in the original's
`.data`). `CcLight`, `CcProjector` and `CcCamera` are read by offset; the projectors' camera
relation (`CcProjector::GetCameraRelation`) and the temporary sprites' destructor stay
CcOrig.dll's until steps 4.5.5 and 4.5.6.

| Class | Exports | Notes |
|---|---|---|
| `CcAffectingLight`, `CcAffectingProjector` | 12 | pooled nodes {next, light or projector}; the destructor deletes the rest of the list first |
| `CcRenderList` | 3 | the destructor frees the rendered rooms' affecting lists, projector polygons (`DeleteAll`), the layer polygons and the temporary sprites |
| `CcLinkSort` | 3 | four-pass radix sort on the key's bytes, `PostSort` |
| `CcObject` | 3 | `AddVisiblePolygonsToRenderList`, `AddAffectingLights`, `AddAffectingProjectors` |
| `CcRoom` | 3 | `AddVisibleObjectsToRenderList`, `AddVisibleCusObjectsToRenderList`, `InitializeForRendering` |

Details the port keeps:

- The camera relations the original inlines (objects, custom objects, lights) are the
  same code as `CcSrtNode::GetNodeRelation` (same groupings), which ours calls.
- The face test: e1 = b − a with only x rounded, e2 = c − a with x and y rounded,
  n = e2 × e1 with x and y rounded and z not; kept when n · a ≤ 0 (a NaN culls). The
  culling's sphere test lets a NaN through, the lights' and projectors' range tests do
  not.
- Flag bytes (the object's visibility, the mesh's portal and backdrop flags) are tested
  whole, and the custom objects' visibility slot (18) on the whole of `eax`.

Test (`src/cc/test/renderlist.inc`): the camera, objects, lights and custom objects are
scene nodes without a parent and with a world transform (random rotations, scales and
positions in front of or behind the camera, their camera relation cached now and then),
so each DLL's `GetNodeRelation` makes their camera relations; meshes with vertex lists and
polygons, materials and textures (stamped this frame or not), projectors, rooms (the world
or another), affecting lists out of the DLL's own pools; the clip, the custom objects, the
sort objects and the polygon lists the render list frees are the test's (they record their
calls). Both DLLs' pools are emptied before each case and zeroed after the test (the
original destroys their slots at exit). Compared: the arena, the first 48 slots of each
pool, the counters and next slots, the deletes, the result and the records. In 2,000
cases each: 3,583 sorted and 840 batched polygons, 3,171 light and 2,066 projector nodes,
998 objects listed (1,225 clip calls), 4,826 custom objects sorted. **All 24 functions are
bit-identical at the three precisions**; the full regression (2,286 lines, the 316
scene loads and 71 saves included) stays exact and exits with 0. With them **819 of 1,125
exports are ours**.

### Step 4.5.5.1: projectors and lens flares (24 exports)

`src/cc/light.h`, `projector.cpp`: `CcProjector` (the car shadow and the skid marks) and
`CcLensFlare` (the materials a light's flare and star share); what they do is in
[engine-scene.md](../engine/engine-scene.md#projectors). Step 4.5.5 has 48 exports, not 41, and is
split in two: `CcLight` (24) is step 4.5.5.2. With these, `CcObject::AddAffectingProjectors`
calls our `GetCameraRelation`, and the world's and rooms' destructors (step 4.4) our
`~CcLensFlare` and `~CcProjector`.

| Class | Exports | Notes |
|---|---|---|
| `CcProjector` | 16 | the destructor is `DetachFromRoom`'s code; `AttachToRoom` builds the material "Projector"; `GetCameraRelation`, `PaintProjection` (a `PhOBB` on the BSPs), `PaintObject` (one object, no caller) |
| `CcLensFlare` | 8 | the constructor builds the materials "LightStar" and "LightFlare"; `Create` finds or makes the world's flare for a texture pair |

Details the port keeps:

- The materials are built the original's way: a material on the stack, its colours from
  `CcColorFlt(CcColorInt 0xffffff)` (bytes × the float 1/255), a name, then a new material
  gets a copy (padding bytes included), the stack one is reset (its name string leaks) and
  the new one is attached to the world.
- `AddToRoom` copies all 200 bytes into a new projector, so the copy briefly holds the old
  material pointer; `AttachToRoom` replaces it and the template is reset (its material is
  forgotten, not freed). `SetRoom` moves the links only.
- `PaintProjection`'s axes keep their scale until normalised (the box centre uses the
  scaled direction), the half depth times the direction's x stays unrounded while y and z
  are rounded, and the box's half sizes go through the x87 (`fld`/`fstp`). In `PaintObject`
  the transformed axes' z stays unrounded until normalised, and the third corner's w is a
  dot product of its own grouping.
- Two compiler effects had to be kept out: our call-counting probe's `fnstcw` scratch
  shares the stack material's slot (its padding then held 0x03 where the original's has
  stack garbage), so in `AttachToRoom` and the flare's constructor the probe comes last;
  and clang dropped the destructor's `room = material = 0` as dead stores (the object's
  life ends), so `DetachFromRoom` stays out of line.

Test (`src/cc/test/projector.inc`): fake rooms and worlds (projector, material and flare
lists, empty or with entries), projectors and flares made by the original's own functions
for both runs (real materials and names, sometimes a loaded-entity record, other projectors
around the one under test), the setters on projectors with or without a material, cameras
and objects as parentless nodes with a world transform; `PaintProjection` in the town
(line.inc), its box on a node polygon or anywhere in a room and small enough for the
collided-polygon pools, the layers it puts on the town's polygons compared and taken off
after each run; `PaintObject` on random meshes near the box. The stack is painted before
every call, the setup's too. Compared: the arena, the deletes and frees, the town polygons'
new layer heads, the result. A setup with a flare material and no star material is left
out: the original's `Create` crashes on it. In 2,000 cases each, `PaintProjection` put
14,500 layers on 1,520 boxes' polygons and `PaintObject` 3,400 on 880 objects; `Create` found
an existing flare 150 times. **All 24 functions are bit-identical at the three
precisions**; the full regression (2,358 lines, the 316 scene loads and 71 saves
included) stays exact and exits with 0. With them **843 of 1,125 exports are ours**.

### Step 4.5.5.2: lights (24 exports)

`src/cc/light.cpp` (the class in `light.h`): `CcLight`, a named node in its room's list of
lights, with its vftable (CcNull's slots plus 19, `GetAttenuationAtDist`), and the baking of
the vertex colours (`PaintRoom` → `PaintObject` → `LitPoint`; the formula is in
[engine-scene.md](../engine/engine-scene.md#lights)). The materials are built the projectors' way
(`matbuild.h`, shared with `projector.cpp`). With these, our loader (step 4.4) makes the
scene's lights with our code, and `CcLoadedScene` clones them with ours.

| Group | Exports | Notes |
|---|---|---|
| node | 14 | constructors, destructor, `operator=`, the vftable, `SetRoom`, `Hide`, `Unhide` (the enabled byte, then the children), `CreateLoadedEntity` (scene list `+0x20`), `Duplicate`, `IsLight`, `GetBlueprint`, `ResetMembers` |
| room and blueprint | 6 | `AddToRoom`, `AttachToRoom`, `DetachFromRoom`, `Clone`, `MakeBlueprint`, `SetLightMap` (the "LightMap" material) |
| lighting | 4 | `GetAttenuationAtDist` (assembly: the result stays unrounded in ST(0)), `GetCameraRelation`, `LitPoint`, `PaintRoom`/`PaintObject` |

Details the port keeps:

- `PaintObject` rounds where the original stores: the face normal from (c − a) with x and
  y rounded and b − a unrounded; the flat centroid's three sums each rounded differently;
  in the blend, every corner's channels round at their own points (the original keeps some
  values on the x87 stack between corners), written out one by one.
- `LitPoint` divides the rounded n · d by the rounded distance; LLVM turned
  `1 − f·colour` into `1 + (−f)·colour`, whose `fchs` flipped the sign of a NaN (an
  intensity of NaN gave 0xffc00000 instead of 0x7fc00000): `f` goes through
  `Fpu::keep`.
- `DetachFromRoom` (the destructor's) and `AttachToRoom` stay out of line, as in the
  original: inlined, the destructor's stores were dropped as dead and the stack material
  took a slot an inlined probe had written.
- Flag bytes and `bool` arguments are tested whole (`Hide(2)` recurses).

Test: the lights join the node test (`src/cc/test/srtnode.inc`), whose random hierarchies
(built with either DLL's constructors) now also hold lights, in fake rooms (list `+0x30`),
with light maps and so the original's "LightMap" materials, blueprints, loaded entities and
random light fields. The paint tests build a light in a town room (line.inc) and objects
near it with meshes, vertex normals, flat and Gouraud materials of kinds 0 to 3 and old
paints made by the original's constructors; their shadow rays go through a town room's BSP
(the town's `CcWorld` has none of its own). The vftables (nodes, blueprints, paints) are
compared as tokens. The new materials' padding bytes (1 to 3 of the first dword) are left
out: they copy a stack material's padding, which inside a recursive `SetRoom` or after
`Duplicate`'s `sprintf` holds the original's own earlier calls (return addresses into
Cc.dll and msvcrt). `GetAttenuationAtDist`'s ST(0) is compared in full; the scene-load test
now takes the light vftable as a token too (our loader makes the lights). In the full run
(5,000 cases per precision), `PaintObject` painted about 19,700 polygons per precision and
about 515 rays of the shadowed cases hit the BSP. **All 24 exports are bit-identical at the three precisions**; the full
regression (2,427 lines, the 316 scene loads and 71 saves included) stays exact and exits
with 0. With them **867 of 1,125 exports are ours**; what is left outside `Gt*` is the
sprites (4.5.6) and the camera (4.5.7).

### Step 4.5.6: sprites (27 exports)

`src/cc/sprite.h`, `sprite.cpp`: `CcSprite` (a sort object and a position node), `CcTempSprite`
(a sprite of one frame, on the render list's list) and `CcSpriteTemplate` (the sprite's
material, in the world's list at `+0x68`, which `room.h` now names); what they do is in
[engine-scene.md](../engine/engine-scene.md#sprites). `CcRoom::AddVisibleSpritesToRenderList` joins
its sibling functions in `renderlist.cpp`. With these, `~CcRenderList` frees the temporary
sprites with our code and the object container's inlined `~CcSprite` (step 4.4) writes our
vftable. The game itself makes no sprites.

| Class | Exports | Notes |
|---|---|---|
| `CcSprite` | 15 | the vftable (`PostSort`), constructors, destructor (`DestroyMembers` then `ResetMembers`, both out of line), the room links, `SetSize` (the radius from the unrounded halves), `AddToRoom` (a copy, only of a detached sprite), `PostSort` |
| `CcSpriteTemplate` | 6 | the material "SpriteTemplate" built as the projectors' (`matbuild.h`) |
| `CcTempSprite` | 5 | the vftable, the constructor pushes on a list and attaches, the destructor deletes the rest of the list |
| `CcRoom` | 1 | `AddVisibleSpritesToRenderList` |

Details the port keeps:

- `PostSort` rounds where the original stores: the screen centre, the half sizes kept
  unrounded through the one-pixel clamp, `sin` unrounded and `cos` and `−sin` rounded (the
  negation with `fchs`), each corner's sums in the original's order; the colours go
  through the x87.
- **Our Cc.dll is now linked with `/OPT:NOICF`**: lld folded `CcSprite`'s and
  `CcTempSprite`'s vftables (one identical slot each) into one, which the original keeps
  apart (a temporary sprite read back as a plain one). The original's compiler folds
  nothing of the kind, so neither does ours now.

Test (`src/cc/test/sprite.inc`): fake rooms and worlds; sprites and templates made by the
original's constructors for both runs (in a room or detached, their fields random); the
temporary sprites in lists of one to four; `PostSort` with a recording device and polygon
chain (the corners' screen position, uv × rhw, rhw, colour and flags); the render pass with
a camera node and a recording clip. Compared: the arena (the vftables as tokens), the
deletes and frees, the records, the result; the object-container and render-list tests take
the sprite vftables as tokens too (those destructors now write ours). In the full run
(20,000 cases per precision), `PostSort` drew about 33,400 triangles and the render pass
sorted about 31,800 sprites (27,200 clip calls). **All 27 exports
are bit-identical at the three precisions**; the full regression (2,502 lines, the 316 scene
loads and 71 saves included) stays exact and exits with 0. With them **894 of 1,125 exports
are ours**; what is left outside `Gt*` is the camera (step 4.5.7).

### Step 4.5.7.1: lens effects, splines, camera data (15 exports)

`src/cc/camera.h`, `lens.cpp`: `CcLensEffect` (a light's flare and star on screen for one
frame, from the lens-effect pool that `pool.h` already laid out), `CcSplineData` (a Hermite
curve for the temporary sprites), `CcCameraData` (the camera's render state at camera +
0xf8, 0x870 bytes, copied whole) and `CcRoom::AddVisibleLights`; what they do is in
[engine-scene.md](../engine/engine-scene.md#lens-flares). Step 4.5.7 is 40 exports, not 43, split
into these, the camera (4.5.7.2) and the game run (4.5.7.3).

| Class | Exports | Notes |
|---|---|---|
| `CcLensEffect` | 9 | pool `new`/`delete`, the constructors (the light's flare list), the destructor (the rest of the list back to the pool), `GetWBufferValue` (the stub), `RenderLensFlare` (15 atlas quads), `RenderLensStar` (two quads) |
| `CcSplineData` | 3 | the coefficients from (p0, p1, t0, t1), `GetPos` (returned in memory) |
| `CcCameraData` | 2 | an empty constructor, `operator=` |
| `CcRoom` | 1 | `AddVisibleLights` (the arc cosine through msvcrt's `_CIacos`, now imported) |

Details the port keeps: the quads' corners, colours and uv × rhw round where the original
stores (the flare's and star's sizes and the spline's coefficients each with their own
mix of rounded and unrounded terms); the clips' point test is read as a whole byte; the
0.001 thresholds are a float in `RenderLensFlare` and a double elsewhere; the destructor's
stores into the freed slot stay.

Test (`src/cc/test/lens.inc`): lights by offset (parentless nodes with world transforms,
spot cones or not, flares or not), effects from each DLL's own pool, a camera with a
recording main screen clip (it takes the quads and answers the point tests), splines with
special values. Both DLLs' lens pools are emptied before each case and zeroed after the
test. Compared: the arena (pool addresses as offsets), the first 48 slots, the counter and
next slot, the deletes, the records, the result. In 2,000 cases each, the flares drew about
10,700 triangles, the stars about 1,950, and `AddVisibleLights` made about 1,700 effects
(2,700 point tests). **All 15 exports are bit-identical at the three precisions**; the full
regression (2,547 lines, the 316 scene loads and 71 saves included) stays exact and exits
with 0. With them **909 of 1,125 exports are ours**.

### Step 4.5.7.2: the camera (25 exports)

`src/cc/camera.h`, `camera.cpp`: `CcCamera`, a `CcSrtNode` of 0x9e4 bytes whose
`+0xf8…+0x967` are the `CcCameraData` the sort objects get; what it does is in
[engine-scene.md](../engine/engine-scene.md#per-frame-flow). With it, every export outside `Gt*` is
ours.

| Group | Exports | Notes |
|---|---|---|
| construction | 5 | the vftable (`CcSrtNode`'s 18 slots, only the destructor its own), constructors, destructor (`operator delete` of both clips), `operator=` |
| settings | 10 | `Reset`, `SetRoom` = `SetWorld` (only a room of a world), `SetClippingDist`, `SetFov`, `SetCentre`, `SetWindow`, `SetAmbient`, `PointAt`, `SetPosAndTracePortals` (a `PhLine` through the portals), `GetCameraData` |
| points and lines | 4 | `ScalePoint`, `ClipLineToRect`, `RenderLine`, `RenderPointMB` |
| temporary sprites | 2 | both `CreateTempSprite` overloads (the halving recursion) |
| rendering | 4 | `Render`, `RenderRoom` (backdrops, portals and mirrors, the opaque batches, the sorted pass), `RenderLayerPolys` |

Details the port keeps:

- `RenderRoom` inlines a node's camera relation, the custom-object pass and
  `CcLinkSort::PostSort`; ours calls `GetNodeRelation`, `AddVisibleCusObjectsToRenderList`
  and `PostSort`, which do the same. The mirror reflection rounds where the original
  stores (each row's `k·n` products, the position's offset from the plane).
- `Render`'s far corner takes both offsets from the centre's x, as the original
  (engine-scene.md).
- The setters copy their floats as integers: a signalling NaN given to `SetCentre` stays
  signalling (a first version stored it through the x87 and quietened it).
- `GetCameraData` keeps the original's test for a null `this` (read through a volatile, so
  that the compiler cannot assume `this` is never null).
- Our `Cc.dll` has a probe in the mirror branch (`CcCamera::RenderRoom (a mirror)`) to
  show that the test reaches it.

Test (`src/cc/test/camera.inc`; `RenderLayerPolys` in `objpoly.inc`, with that test's pooled
layer and projector polygons):

- **Arena:** cameras made by the original's constructor, given random node, projection,
  window and SRT blocks, and a recording device (slots 0, 15, 16, 17 and 19; a material
  on the stack is logged by its contents). For the temporary sprites, render lists, rooms
  and splines, with the sizes kept above a 40th of the step and the camera at modest
  coordinates. The original recurses without end when the size reaches 0, the distance is
  quantised away (a huge camera position), or (the spline overload) for any NaN.
- **Scene** (the town of line.inc): `SetPosAndTracePortals` between points of the rooms;
  `Render` and `RenderRoom` from a camera in a room, looking anywhere. RenderRoom first runs
  a frame through the original's `Render`, at the precision of the call, on a scene cleared
  as below. Two harness faults showed up as differences before that. With the frame at
  pc53, the pc24 runs differed in the portals' screen boxes (inferred: a cache in the
  shared scene, left at one precision by the first run and read by the second). Without the
  clearing, the second run's frame met material stamps left by the first, skipped those
  batches, and the camera's polygon counter (`+0x968`) differed in 1 to 2 cases of 500; the
  device records were the same. The
  town has neither lens flares nor mirrors, so for these tests one lens flare goes on half
  of the lights, a third of the portals with a target room become mirrors, and both are
  undone afterwards. Before each run the nodes' relation hashes and the material and
  texture stamps are cleared. RenderRoom's lens effects go back to the running DLL's pool.
- **Compared:** the arena (vftables as tokens, words pointing into the thread's stack as
  one token), the deletes, the result, the device record (its first 2,048 words, its
  length and a hash of all of it) and a hash of the scene's nodes, lights and materials.

In the full run (per precision): 20,000 cases for most functions, about 46,500 sprites by
the straight overload and 44,000 by the spline one, about 1,800 portals crossed, and 500 frames each
of `Render` (about 330,000 device triangles) and `RenderRoom` (about 570,000); the mirror
branch ran about 1,300 times. **All 25 exports are bit-identical at the three precisions**;
the full regression (2,619 lines, the 316 scene loads and 71 saves included) is exact and
exits with 0. With them **934 of 1,125 exports are ours: every export outside `Gt*`**.

### Step 4.5.7.3: in the game (2026-11-28), the render path ours

A Delivery Express quick race in Country on gtDirect3D (`c:\tools\proxy.bat gtdirect3d`):
the menus (their spinning 3D car is a camera too), three minutes with the two computer
players, the bonus, results and record screens, back through the menus and out with
"Sair": no crash, a clean exit, the town drawn as before. With step 4.5.7.2 every export
outside `Gt*` is ours, so every frame went through our camera, render list, clipping chain
and polygons. The probe, all at pc24 (2,112 calls at `027f` are the loader's, as before):

| Function | Calls |
|---|---:|
| `CcCamera::Render` | 7,762 |
| `CcCamera::RenderRoom` | 8,077 (315 through portals) |
| `CcCamera::RenderLayerPolys` | 16,154 |
| `CcCamera::SetPosAndTracePortals` | 18,132 |
| `CcRoom::AddVisibleObjectsToRenderList` | 29,057 |
| `CcRoom::AddVisibleLights`, `AddVisibleSpritesToRenderList` | 11,958 each |
| `CcObject::AddVisiblePolygonsToRenderList` | 211,391 |
| `CcObjPolygon::Render` | 3,257,056 |
| `CcObjPolygon::RenderToShape` | 9,400 |
| `CcLinkSort::Sort`, `~CcRenderList` | 8,077 each |

No mirror (as no disc has one), no lens effect (the game makes no lens flare in this
session) and no sprite: what the scene test adds for those has no counterpart in the game.
**Step 4.5 is done.**

### Step 4.6: the `Gt*` side, in five parts

191 exports are left, all `Gt*` but `CcCamera::SetDevice` (missed in step 4.5.7.2):

| Part | Classes | Exports |
|---|---|---|
| 4.6.1 | pixel formats and leaves: `GtConvert`, `GtGetPixelSize`, `GtGetFormatName`, `GtVertex`, `GtMaterial`, `GtMappingCoord`, `GtFontChar`, `CcCamera::SetDevice` | 11 |
| 4.6.2 | images: `GtImage`, `GtTga`, `GtPict` | 81 |
| 4.6.2.1 | the image core: memory, pixels, conversions (the palette quantiser), `Resize`, `Flip`, `Rotate`, mip levels | 42 |
| 4.6.2.2 | the image files: `.gti` load and save, checksums, the stream helpers, `GtTga`, `GtPict` | 39 |
| 4.6.3 | textures and fonts: `GtTexture`, `GtTextureGroup`, `GtTexturePath`, `GtTextureReference`, `GtFont` | 53 |
| 4.6.4 | the device base: `GtDevice`, `GtOpenDevice`, `GtEnumDevices` | 46 |
| 4.6.5 | the game runs, on gtDirect3D and gtModern | |

### Step 4.6.1: pixel formats and leaves (11 exports)

`src/cc/gt.h`, `gtformat.cpp`: the `GT_FMT` enum and table (one copy), `GtConvert` (what
it does is in [engine-cc.md](../engine/engine-cc.md#pixel-formats-gt_fmt)), `GtGetPixelSize`,
`GtGetFormatName`, `GtVertex` (the constructor, the copy and `ClipFrom`, which the clipping
chain had imported from `CcOrig.dll` since step 4.5.1), `GtMaterial::operator=` and
`GtMappingCoord::operator=` (the same code), `GtFontChar`'s constructor and copy, and
`CcCamera::SetDevice`.

- `GtConvert` is plain C: no self-modifying code and no `VirtualProtect`. The kernels' loops
  stay do-while.
- `ClipFrom` interpolates uv, colour (from the copy of `a`'s colour it writes first, so a
  `this` that is `b` reads `a`'s) and the rhw-scaled set, never the screen position, z or rhw;
  each value is one x87 expression rounded at its store.
- `GtGetFormatName` returns our own copy of the name (the test compares the strings).

Test (`src/cc/test/gtformat.inc`): `GtConvert` between random formats with a pixel size
(about a fifth the same format, a straight copy), sizes 1-12, padded pitches; `ClipFrom`
with special values, flags 0, 1 or 2 and `this` aliasing `a` or `b`. Compared: the arena
(the destination, an unchanged source), the result (the name as a string). Two first runs
differed: `GT_FMT_P4`'s bits copied wrong into our table, and the test's arena not
patterned (no `hook_heap`), so the first cases saw different slack bytes. **All 11 exports
are bit-identical at the three precisions**; the full regression (2,652 lines, the 316 scene loads and 71 saves included) is exact and exits with 0. With them **945
of 1,125 exports are ours**.

### Step 4.6.2.1: the image core (42 exports)

`src/cc/gtimage.h`, `gtimage.cpp`: `GtImage` but its file functions; what it does is in
[engine-cc.md](../engine/engine-cc.md#images-gtimage). The vftable is ours; its slot 0, `Save`, is
`CcOrig.dll`'s until step 4.6.2.2 (imported through `defs/ccorig.def`). `GtImage::operator=`
shares its code with `GtTga`'s and `GtPict`'s, which stay forwarded until then. msvcrt's
`calloc`, `malloc` and `qsort` are imported now (the quantiser and `Optimize`).

Details the port keeps:

- The quantiser's statics (bins, the square table, the palette arrays) are ours, with the
  same reuse across calls.
- The box sampler and the filtered `Resize` keep the original's x87 order: box edges
  rounded where stored, the weights and sums unrounded, the count stored as a float before
  the divisions, `_ftol` for every truncation; the PNN cost the same.
- The original's slips (`Rotate`'s writes out of bounds, `Flip`'s 4-bit pass, no AP44 in
  `ConvertTo`) are kept.

Test (`src/cc/test/gtimage.inc`): images made in the arena by the original's constructor
and `Create`, random formats (P4 and AP44 left out: no pixel size, and no way back to AP44),
8-32 pixels a side, pixels often from a few colours (so that the quantiser stays quick),
random palettes, mip levels as separate blocks or merged by the original's `Merge`, a
checksum or not. Compared: the arena (the vftables as tokens), the deletes, the result
(`GetPixel`'s colour through its hidden pointer). Both DLLs run the same sequence of
conversions, so the quantiser's leftovers agree. One harness fault showed: `Rotate`'s
writes past the used arena survived `arena_reset` (which restores only the used part) and
came back in the next run's buffers; the test now clears a margin past the used part after
each run.

The full regression found one more, at the second and third precision only, after the
scene-loading test. That test routes both DLLs' `malloc`, `calloc` and `realloc` into the
arena and leaves the hooks in place, so from then on the quantiser's 768 KB of bins (freed
scratch memory) were part of what is compared. One bin field differed: the original keeps
the partner found by its merge loop's recomputes in a stack slot of its own, never
initialised and shared by every recompute. The last bin, which has no partner after it,
gets whatever that slot holds. Its cost stays 0xffffffff, so the value is never read back
and no result changes. The port now keeps a variable of its own for it, starting at 0,
which is what the slot held in these cases (it is really whatever the stack had). Also, the
scene-loading tests load textures with both DLLs, but ours are still `CcOrig.dll`'s, whose
quantiser has its own leftover palette entries. So each precision's image tests now start
by quantising a 256-colour image (256 bins, no merges) in both DLLs, which sets every
entry the same.

ccdiff's filter now also takes alternatives, `a|b` (quoted on the command line). Pairing
the scene loading with the failing ops is how this one was found. **All 42 exports are bit-identical at the three precisions**; the full regression
(2,776 lines, the 316 scene loads and 71 saves included) is exact and exits with 0. With them **987 of 1,125 exports are ours**.

### Step 4.6.2.2: the image files (39 exports)

`src/cc/gtfile.cpp`: `GtImage`'s `.gti` functions and file helpers, `GtTga` and `GtPict`;
the formats are in [engine-cc.md](../engine/engine-cc.md#image-files-gti-tga-softimage-pic). The
`GtImage` vftable's slot 0 (`Save`) is now ours, so `defs/ccorig.def` no longer imports it.
`GtTga`'s and `GtPict`'s `operator=` and destructors share the original's code with
`GtImage`'s; ours are separate functions that do the same. New imports: msvcrt's `rename`
and kernel32's `OutputDebugStringA` (`LoadAs`'s message), so `Cc.dll` now links
`kernel32.lib` too.

Details the port keeps:

- The helpers' read-past-the-end value (the bytes of `this`).
- `GtTga::ReadPacked` reading no bytes for raw packets (`GetPixelSize() >> 8`), and its
  writes past the pixels.
- `Save` dropping the checksum and unknown chunks.
- `GtPict` leaking its channel list, and taking the stream's byte swap from the stack.

Test (`src/cc/test/gtfile.inc`): each case writes its input file from the seed. `.gti`
files have 0-4 chunks (checksums, images in random formats with mip levels and palettes,
unknown chunks), and the header is now and then wrong or the file missing. TGAs cover every
image type, with random header fields and data, padded so that `ReadPacked`'s misreading
stays inside the file. `.pic` files have 1-3 channel packets with raw or mixed run-length
rows; one is always written, since a missing one crashes the original. The images come from
gtimage.inc's generator, and the helpers get `FILE`s opened by the test (or none).
Compared: the arena (the three vftables and the test's `FILE`s as tokens), the deletes,
the result, the file positions, and the files afterwards (the input, the helpers' output,
and that no `.$$$` file is left). **All 39 exports are bit-identical at the three
precisions**; the full regression (2,887 lines, the 316 scene
loads and 71 saves included) is exact and exits with 0. With them **1,026 of 1,125 exports are ours**.

### Step 4.6.3: textures and fonts (53 exports)

`src/cc/gttexture.h`, `gttexture.cpp` (`GtTexture`, `GtTextureReference`,
`GtTexturePath`, `GtTextureGroup`) and `gtfont.cpp` (`GtFont`); what they do is in
[engine-cc.md](../engine/engine-cc.md#textures-gttexturegroup) and
[engine-cc.md](../engine/engine-cc.md#fonts-gtfont). The part has 53 exports, not 52: the count
missed `GtTexture`'s vftable. Our code had imported `GtTextureGroup::LoadTexture`,
`GtTextureReference::GetTexture` and `GtTexture::GetName` from `CcOrig.dll` since the
scene loader and writer (step 4.4.5.3); they are ours now, so `defs/ccorig.def` keeps only
`CcObject::GetCurrentRadius`. msvcrt's `floor` is imported now (`Print`'s whole pixels).

Details the port keeps:

- The four measures (`GetStringWidth`, `GetStringHeight`, `GetLineWidth`,
  `GetLineHeight`) return ST(0) unrounded: they are cdecl functions returning `long
  double` under the mangled names, like `GetCurrentRadius`. `PutChar` rounds its result
  (it goes through a float).
- `Print` passes the text to the measures as their format, and measures each next line's
  height from the previous line's start + 1.
- `Read` keeps its frame's layout where it shows: tokens past the 16th land on the line's
  first bytes, and an unterminated last line keeps the rest of the line before.
- Both `GetNextReference`s read address 0xc or 0 for a null argument (a crash) and return
  the first reference for any other.
- `GtTextureReference`'s destructor reads the texture's reference list before checking
  the texture for null; the `GetName`, `GetFilename` and `GetTexture` null checks of
  `this` are kept by hiding `this` from the compiler.
- `GtTexture`'s deleting destructor comes from clang (the vector deleting form, as in the
  original's vftable); only flag 1 is used, by `GtTextureReference`.
- The device's `LoadTexture` gets the flip and rotate flags as bytes; the original pushes
  them with the device pointer's upper bytes above, ours with whatever the register held.
  Only the low byte is a `bool`.

Test (`src/cc/test/gttexture.inc`): the device is the test's own, an arena block whose
static vftable logs every call (floats bit for bit, strings by content). Its
`LoadTexture` and `CreateTexture` make the original's textures, sometimes none. The
textures, references and groups a case starts with are the original's; the `GtTexture`
members run on textures each DLL constructs itself, so that `Scale` goes through that DLL's
vftable. Each case writes its files: `ccdiff_t0-3.gti` (a checksum chunk with a value from
a small pool that the device textures share, a random `.gti`, junk, or none) and
`ccdiff_font.txt` (up to 24 lines before and after `[Font]`: `HSpace` in five spellings,
glyph lines with good and wrong counts, quoted spaces and `=`, missing textures, section
ends, 0-23 tokens, mixed line ends, sometimes no last line end). The drawing cases use
fonts with random glyph tables, scales (often exactly 1), alignments 0-3, subpixel or
not, a colour or none, texts with codes 1-10 and high codes, and formats with `%d` and
`%s`. Compared: the arena (the `GtImage` and `GtTexture` vftables as tokens), the
deletes and frees, the device log, the result (all 80 bits of ST(0) for the measures and
`PutChar`). The positions and depths are sometimes special values (signalling and quiet NaNs,
infinities, -0, a denormal), passed as bits so that the test's own float returns don't
change them.

The first full regression found one difference, in `GtFont::Scale`, at pc53 only, which the
shorter runs had missed. The original stores the float with integer moves; ours had gone
through `fld`/`fstp`, which turns a signalling NaN (one of the random patterns) into a quiet
one. The setter now copies the bits, and so do the font's other pass-through floats, which
clang had also loaded onto the x87 stack. These are `PutChar`'s x and y to the device,
`PrintDepth`'s depth pair, and the y that `Print` hands to `PutChar`. Each is read with a
volatile 32-bit load: through `memcpy`, clang still loads the value as a float. At 20,000
calls `LoadTexture` made 412 references through 303 device loads, and `Load` loaded
glyphs in 546 cases. **All 53 exports are bit-identical at the three precisions**; the full
regression (3,045 lines, the 316 scene loads
and 71 saves included) is exact and exits with 0. With them **1,079 of 1,125 exports are
ours**; the 46 left are `GtDevice`'s.

### Step 4.6.4: the device base (46 exports)

`src/cc/gtdevice.h`, `gtdevice.cpp`: `GtDevice`, `GtEnumDevices`, `GtOpenDevice`; what they
do is in [engine-cc.md](../engine/engine-cc.md#gtdevice-base-how-2d-drawing-reaches-the-plugin). With
them **all 1,125 exports are ours**, and our `Cc.dll` imports nothing from `CcOrig.dll`
(only msvcrt, kernel32 and user32): `defs/ccorig.def` still lists
`CcObject::GetCurrentRadius`, but the linker resolves it to our own (`object.cpp`, since
step 4.4.4). `CcOrig.dll` is now needed only by the differential test. New
imports: kernel32's `FreeLibrary`, msvcrt's `_strlwr`, and user32's `MessageBoxA`
(`defs/user32.def`; `Cc.dll` now links `user32.lib`). `GT_ALPHA` moved to `gt.h` with names of
ours.

Details the port keeps:

- The vftable is the original's 49 slots. clang-cl puts overloads in reverse declaration
  order, as MSVC does, so the four `Blit`s (and the other overload groups) land in the
  original's slots. The pure slots are stubs calling msvcrt's `_purecall`, not pure
  declarations: an abstract `GtDevice` gets a deleting destructor that is a bare `ud2` from
  clang (it can never be called on an abstract class), while the original's slot 46 is a
  real one. Ours is the scalar form behind the vector deleting destructor's name; only
  flag 1 is used (`Release`, the test).
- The blits' slips: the X/Y corrections added to w and h, `BlitRotate`'s U correction on y
  and X correction on u0, the dropped U/V corrections of the `BlitStretchRotate`s without a
  rectangle, `Fill` passing 0 as the flag, the rounded and unrounded texel scales.
- `GtOpenDevice`'s create-failure message has a second `%s` the original gives no argument
  (it prints whatever is on the stack); ours prints the file name there.
- **NaN results depend on the operand form.** The original reads raw inputs (arguments,
  vertex fields, the device's fields) as memory operands of `fadd`/`fsub`/`fmul`, or loads
  them with `fld` first. A signalling NaN read from memory meets the other operand still
  signalling, and the x87 returns the other (quiet) NaN. Loaded first, it is already quiet,
  and the NaN with the larger significand wins. clang picks either form, so the port spells
  these steps out (`src/cc/x87mem.h`: `ld`, `add`, `sub`, `mul`, `lerp`, one instruction each)
  where the original computes with raw inputs, and copies pass-through floats as bits.
  `GtVertex::ClipFrom` (step 4.6.1) had the same fault: it loaded `a`'s value once for both
  uses. Its own test never fed signalling NaNs; the clipping here does.

Test (`src/cc/test/gtdevice.inc`): each case builds a device with the DLL's own constructor
and gives it a vftable of the test's. That table keeps the DLL's own slots but replaces the
pure ones (Begin, End, DrawPoint, DrawLine, DrawTriangle, ...) and the X/Y/U/V corrections
with functions that log each call. A triangle is logged by the fields its vertices define:
uv when `has_uv`, the rhw-scaled set when projected; the rest is stack garbage in the
original too. The corrections are 0, the Direct3D plugins' 0.5 for U and V, small values or
special ones. Positions, sizes, uv and angles include signalling NaNs, infinities and -0,
and the clip window, the screen size and the blit depth vary. `GtEnumDevices` lists the
plugins in the test folder (gt3dfx, gtDirect3D, gtDirect3D2, gtModern, gtSoftware).
`GtOpenDevice` is left to the game (step 4.6.5): it shows message boxes and makes a real
device. Compared: the arena (the vftables as tokens), the deletes, the log, the result (80
bits of ST(0) for the corrections). The first run at 400 calls crashed on the `ud2`. Once
that was fixed it was exact, but at 20,000 calls 15 ops differed now and then in the NaN
payloads of clipped vertices, which is how the operand-form rule was found. **All 45 tested
exports are bit-identical at the three precisions**; the full regression (3,183 lines,
the 316 scene loads and 71 saves included) is exact and exits with 0.

### Step 4.6.5: in the game (2026-11-29), every export ours

`build-cc/Cc.dll` of step 4.6.4 in `C:\PickupProxy` (`c:\tools\proxy.bat <driver>`), a Delivery
Express quick race each: on gtDirect3D in Country, on gtModern in Downtown. Both runs covered
the menus, three minutes with the two computer players, the bonus and results screens, back
through the menus and out with "Finalizar Game" → "Sair". There was no crash, the exits were
clean, the HUD, the fonts and the menus were drawn as before, and gtModern logged
`Shutdown` with no GL error. Nothing of the game's runs in `CcOrig.dll` any more. The probe, all at pc24 but
`GtOpenDevice`, which runs before the plugin sets the precision:

| Function | gtDirect3D | gtModern |
|---|---:|---:|
| `GtOpenDevice` | 1 (pc53) | 1 (pc53) |
| `GtImage::LoadAs` | 331 | 331 |
| `GtTextureGroup::LoadTexture` | 3,016 | 3,016 |
| `GtTextureReference::~GtTextureReference` | 2,969 | 2,969 |
| `GtFont::Read` | 20 | 20 |
| `GtFont::Print` | 123,777 | 189,606 |
| `GtFont::PutChar` | 827,038 | 1,078,090 |
| `GtDevice::BlitStretch` (the quad) | 919,130 | 1,242,509 |
| `GtDevice::Fill` (the quad) | 1,602 | 1,758 |
| `GtDevice::ProcessPoly` | 3,587,700 | 8,869,419 |
| `GtDevice::ClipPoly` | 9,218,659 | 12,120,026 |
| `GtDevice::SetClipWindow` | 406 | 332 |

Neither plugin overrides the blits: every 2D quad of the game went through our
`BlitStretch` and `ClipPoly`. The rotated blit (`BlitStretchRotate`'s quad), `GtTga::Load`
and `GtEnumDevices` were not called in these sessions; the launcher, not the game, lists the
plugins. **Step 4.6 is done: our `Cc.dll` implements all 1,125 exports.**

## Next steps

`Cc.dll` is done: all 1,125 exports ours, `defs/ccorig.def` removed (2026-11-29; the
built DLL was byte-identical apart from its timestamp), and the dynamic-BSP question of
step 3.3 answered (none; see [Loading a town in the test](#loading-a-town-in-the-test)).
Classes that `Pickup.exe` allocates or subclasses (e.g. `CcCamera`, `new(0x9e4)`) must
keep the original's sizes and field offsets.

What is left belongs to the native port (milestone 3 and later): the sources now compile
without the x87 ([Portable build check](#portable-build-check-2026-11-29)); next come a
platform layer to link them, and for 64-bit targets the layout work described there.

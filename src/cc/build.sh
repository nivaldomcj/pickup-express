#!/bin/sh
# Build our Cc.dll (32-bit Windows, MSVC C++ ABI) from macOS or Linux.
#
#   src/cc/build.sh <disc>
#
# <disc> is the player's own disc tree; its Cc.dll supplies the export list.
# An export we don't implement would be forwarded to the original, renamed
# CcOrig.dll next to ours (docs/port/cc-replacement.md); all 1,125 are ours now, so
# only the differential test needs CcOrig.dll. Output:
# build-cc/Cc.dll (+ .map, Cc.def, implemented.txt), build-cc/ccdiff.exe, the
# differential test against the original, and build-cc/linedump.exe and
# simdump.exe, references for the native build's check. Same toolchain as
# src/gtmodern/build.sh: clang-cl + lld-link, no Windows SDK, no MSVC runtime.
set -eu
[ $# -eq 1 ] || { echo "usage: $0 <disc>" >&2; exit 2; }

ROOT=$(cd "$(dirname "$0")/../.." && pwd)
SRC=$ROOT/src/cc
OUT=$ROOT/build-cc
ORIG=$(cd "$1" && pwd)/Cc.dll
LLVM=${LLVM:-$(brew --prefix llvm 2>/dev/null || echo /usr)/bin}
LLD=${LLD:-$(brew --prefix lld 2>/dev/null || echo /usr)/bin}
[ -f "$ORIG" ] || { echo "no Cc.dll in $1" >&2; exit 1; }
# The release, from the disc's exe (PE time stamp): PUE1's engine computes and compares
# at its own points (src/cc/release.h, ROADMAP 10.4.9). PUE2's Cc.dll is PT-BR's code
# (docs/original/pue2-exe.md): the engine is PT-BR's, PUX_PUE2 only picks a town on
# its disc for ccdiff's scene tests (src/cc/test/line.inc).
EXE=$(find "$(cd "$1" && pwd)" -maxdepth 1 \( -iname pickup.exe -o -iname pickup2.exe \) | head -1)
[ -n "$EXE" ] || { echo "$0: no Pickup.exe or Pickup2.exe in $1" >&2; exit 2; }
STAMP=$(python3 -I -c 'import struct,sys; d=open(sys.argv[1],"rb").read(512); print("%08x" % struct.unpack_from("<I", d, struct.unpack_from("<I", d, 0x3c)[0] + 8)[0])' "$EXE")
case $STAMP in
  3dac4dcb) REL="" ;;
  38ec94f9) REL="/DPUX_PUE1" ;;
  3bd68527) REL="/DPUX_PUE2" ;;
  *) echo "$0: $EXE is no release this port knows (PE time stamp $STAMP)" >&2; exit 2 ;;
esac

mkdir -p "$OUT/lib"
for def in "$SRC"/defs/*.def; do
  "$LLVM/llvm-dlltool" -m i386 -k -d "$def" -l "$OUT/lib/$(basename "$def" .def).lib"
done

# x87 only (/arch:IA32: runs on the original's minimum CPUs too), with 80-bit
# long double: ccmath_impl.h computes in long double so the FPU's precision
# control rounds like the original (docs/port/cc-replacement.md).
COMMON="--target=i686-pc-windows-msvc /nologo /O2 /GS- /GR- /EHs-c- /Zl /X /std:c++20
  /clang:-ffreestanding /clang:-fno-math-errno /clang:-mlong-double-80 /W4
  /clang:-Wno-deprecated-copy-with-user-provided-copy /clang:-fno-sized-deallocation /clang:-Wno-invalid-offsetof $REL"
CFLAGS="$COMMON /arch:IA32"
OBJS=""
for f in "$SRC"/*.cpp; do
  o="$OUT/$(basename "$f" .cpp).obj"
  # shellcheck disable=SC2086
  "$LLVM/clang-cl" $CFLAGS /c "/Fo$o" -- "$f"
  OBJS="$OBJS $o"
done

# Names our objects define; the ones that are Cc.dll exports become ours.
# shellcheck disable=SC2086
"$LLVM/llvm-nm" --defined-only --extern-only -j $OBJS | grep -v ":$" | sort -u > "$OUT/implemented.txt"
python3 -I "$ROOT/tools/re/cc_def.py" def "$ORIG" "$OUT/Cc.def" "$OUT/implemented.txt"

# /OPT:NOICF: identical read-only data stays apart, as in the original (lld
# would fold CcSprite's and CcTempSprite's one-slot vftables into one).
# shellcheck disable=SC2086
"$LLD/lld-link" /nologo /dll /nodefaultlib /entry:DllMainCRTStartup /machine:x86 /OPT:NOICF \
  /subsystem:windows "/def:$OUT/Cc.def" "/out:$OUT/Cc.dll" "/map:$OUT/Cc.map" $OBJS \
  "$OUT/lib/msvcrt.lib" "$OUT/lib/kernel32.lib" "$OUT/lib/user32.lib"
python3 -I "$ROOT/tools/re/cc_def.py" check "$ORIG" "$OUT/Cc.dll" "$OUT/implemented.txt"
echo "built $OUT/Cc.dll"

# The differential test (src/cc/test/ccdiff.cpp): SSE2 here, for the
# double/float variants it measures against the original, without fused
# multiply-adds (the native port's rule: the same results on every platform).
# shellcheck disable=SC2086
"$LLVM/clang-cl" $COMMON /arch:SSE2 /clang:-ffp-contract=off /c "/Fo$OUT/ccdiff.obj" -- "$SRC/test/ccdiff.cpp"
"$LLD/lld-link" /nologo /nodefaultlib /entry:mainCRTStartup /machine:x86 /subsystem:console,5.01 \
  "/out:$OUT/ccdiff.exe" "$OUT/ccdiff.obj" "$OUT/lib/msvcrt.lib" "$OUT/lib/kernel32.lib"
echo "built $OUT/ccdiff.exe"
# linedump.exe (src/cc/test/linedump.cpp): the original's PhLine results on a
# segment list, the reference for the native build's check.
# shellcheck disable=SC2086
"$LLVM/clang-cl" $COMMON /arch:IA32 /c "/Fo$OUT/linedump.obj" -- "$SRC/test/linedump.cpp"
"$LLD/lld-link" /nologo /nodefaultlib /entry:mainCRTStartup /machine:x86 /subsystem:console,5.01 \
  "/out:$OUT/linedump.exe" "$OUT/linedump.obj" "$OUT/lib/msvcrt.lib" "$OUT/lib/kernel32.lib"
echo "built $OUT/linedump.exe"
# simdump.exe (src/cc/test/simdump.cpp): the original's rigid-body steps on
# generated simulations, the same reference for the physics.
# shellcheck disable=SC2086
"$LLVM/clang-cl" $COMMON /arch:IA32 /c "/Fo$OUT/simdump.obj" -- "$SRC/test/simdump.cpp"
"$LLD/lld-link" /nologo /nodefaultlib /entry:mainCRTStartup /machine:x86 /subsystem:console,5.01 \
  "/out:$OUT/simdump.exe" "$OUT/simdump.obj" "$OUT/lib/msvcrt.lib" "$OUT/lib/kernel32.lib"
echo "built $OUT/simdump.exe"

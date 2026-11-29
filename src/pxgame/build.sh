#!/bin/sh
# Build pxgame.dll (32-bit Windows, MSVC ABI): the ported game code (src/game)
# substituted into the original Pickup.exe by the pxrec dinput proxy
# (PXGAME=all or a list of addresses; docs/game-port.md). x87 with 80-bit
# long double, as our Cc.dll, so the arithmetic is the original's.
#
#   src/pxgame/build.sh        -> build-pxgame/pxgame.dll
set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
SRC=$ROOT/src/pxgame
OUT=$ROOT/build-pxgame
LLVM=${LLVM:-$(brew --prefix llvm 2>/dev/null || echo /usr)/bin}
LLD=${LLD:-$(brew --prefix lld 2>/dev/null || echo /usr)/bin}
mkdir -p "$OUT/lib"
for def in "$SRC"/*.def; do
  "$LLVM/llvm-dlltool" -m i386 -k -d "$def" -l "$OUT/lib/$(basename "$def" .def).lib"
done
CFLAGS="--target=i686-pc-windows-msvc /nologo /O2 /GS- /GR- /EHs-c- /Zl /X /std:c++20 /arch:IA32
  /clang:-ffreestanding /clang:-fno-math-errno /clang:-mlong-double-80 /W4 /DPUX_SUBST
  /clang:-Wno-invalid-offsetof /clang:-Wno-deprecated-copy-with-user-provided-copy -I$ROOT/src -I$ROOT/src/cc"
OBJS=""
for f in "$SRC/pxgame.cpp" "$ROOT/src/game/sys.cpp" "$ROOT/src/game/pending.cpp"; do
  o="$OUT/$(basename "$f" .cpp).obj"
  # shellcheck disable=SC2086
  "$LLVM/clang-cl" $CFLAGS /c "/Fo$o" -- "$f"
  OBJS="$OBJS $o"
done
# shellcheck disable=SC2086
"$LLD/lld-link" /nologo /dll /nodefaultlib /entry:DllMainCRTStartup /machine:x86 /subsystem:windows \
  "/out:$OUT/pxgame.dll" "/map:$OUT/pxgame.map" $OBJS "$OUT"/lib/*.lib
echo "built $OUT/pxgame.dll"

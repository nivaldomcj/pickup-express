#!/bin/sh
# Build pxgame.dll (32-bit Windows, MSVC ABI): the ported game code (src/game)
# substituted into the original Pickup.exe by the pxrec dinput proxy
# (PXGAME=all or a list of addresses; docs/port/game-port.md). x87 with 80-bit
# long double, as our Cc.dll, so the arithmetic is the original's.
#
#   src/pxgame/build.sh <disc>        -> build-pxgame/pxgame.dll
#
# <disc> is the player's disc tree: its Pickup.exe gives the import slots our
# calls into Cc.dll and msvcrt.dll go through (tools/re/exe_imports.py), so
# they reach the same slots as the original's (and pxrec's hooks on them).
set -eu
[ $# -eq 1 ] || { echo "usage: $0 <disc>" >&2; exit 2; }
EXE=$(cd "$1" && pwd)/Pickup.exe
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
SRC=$ROOT/src/pxgame
OUT=${OUT:-$ROOT/build-pxgame}
LLVM=${LLVM:-$(brew --prefix llvm 2>/dev/null || echo /usr)/bin}
LLD=${LLD:-$(brew --prefix lld 2>/dev/null || echo /usr)/bin}
mkdir -p "$OUT/lib"
python3 -I "$ROOT/tools/re/game_lists.py"
python3 -I "$ROOT/tools/re/exe_imports.py" "$EXE" "$OUT/imports.s"
"$LLVM/llvm-mc" -triple i686-pc-windows-msvc -filetype=obj -o "$OUT/imports.obj" "$OUT/imports.s"
for def in "$SRC"/*.def; do
  "$LLVM/llvm-dlltool" -m i386 -k -d "$def" -l "$OUT/lib/$(basename "$def" .def).lib"
done
CFLAGS="--target=i686-pc-windows-msvc /nologo /O2 /GS- /GR- /EHs-c- /Zl /X /std:c++20 /arch:IA32
  /clang:-ffreestanding /clang:-fno-math-errno /clang:-mlong-double-80 /W4 /DPUX_SUBST
  /clang:-Wno-invalid-offsetof /clang:-Wno-deprecated-copy-with-user-provided-copy -I$ROOT/src -I$ROOT/src/cc"
OBJS=""
for f in "$SRC/pxgame.cpp" "$ROOT"/src/game/*.cpp; do
  o="$OUT/$(basename "$f" .cpp).obj"
  # shellcheck disable=SC2086
  "$LLVM/clang-cl" $CFLAGS /c "/Fo$o" -- "$f"
  OBJS="$OBJS $o"
done
# shellcheck disable=SC2086
"$LLD/lld-link" /nologo /dll /nodefaultlib /entry:DllMainCRTStartup /machine:x86 /subsystem:windows \
  "/out:$OUT/pxgame.dll" "/map:$OUT/pxgame.map" $OBJS "$OUT/imports.obj" "$OUT"/lib/*.lib
echo "built $OUT/pxgame.dll"

#!/bin/sh
# Build pxgame.dll (32-bit Windows, MSVC ABI): the ported game code (src/game)
# substituted into the original Pickup.exe by the pxrec dinput proxy
# (PXGAME=all or a list of addresses; docs/port/game-port.md). x87 with 80-bit
# long double, as our Cc.dll, so the arithmetic is the original's.
#
#   src/pxgame/build.sh <disc>        -> build-pxgame/pxgame.dll
#
# <disc> is the player's disc tree: its Pickup.exe (PUE2's Pickup2.exe) gives the import slots our
# calls into Cc.dll and msvcrt.dll go through (tools/re/exe_imports.py), so
# they reach the same slots as the original's (and pxrec's hooks on them).
# A function the exe does not import (PUE1's lacks some PT-BR's code calls:
# fscanf, strncmp, CcLoadedScene::GetNextRoom) comes straight from its DLL
# instead (msvcrt.def, cc.def: an import library member is linked only when no
# thunk defines the name). The exe also says which release's game code to
# build (10.4.2), by its PE time stamp: PT-BR src/game, PUE1 (Swedish,
# PickUp.exe) its copy src/pue1/game (10.4.4), PUE2 (English/Swedish,
# Pickup2.exe) its copy src/pue2/game (10.5.4); the DLL refuses to patch any
# other program.
set -eu
[ $# -eq 1 ] || { echo "usage: $0 <disc>" >&2; exit 2; }
EXE=$(find "$(cd "$1" && pwd)" -maxdepth 1 \( -iname pickup.exe -o -iname pickup2.exe \) | head -1)
[ -n "$EXE" ] || { echo "$0: no Pickup.exe or Pickup2.exe in $1" >&2; exit 2; }
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
STAMP=$(python3 -I -c 'import struct,sys; d=open(sys.argv[1],"rb").read(512); print("%08x" % struct.unpack_from("<I", d, struct.unpack_from("<I", d, 0x3c)[0] + 8)[0])' "$EXE")
# The release's game code: PT-BR's src/game, or PUE1's copy src/pue1/game (10.4.4) or
# PUE2's src/pue2/game (10.5.4), compiled with that tree first on the include path and
# its own substitutes.
case $STAMP in
  3dac4dcb) GAME=src/game SUBST=src/pxgame/subst REL="" STEP="" ;;
  38ec94f9) GAME=src/pue1/game SUBST=src/pxgame/subst-pue1 REL="/DPUX_PUE1 -I$ROOT/src/pue1" STEP=10.4.4 ;;
  3bd68527) GAME=src/pue2/game SUBST=src/pxgame/subst-pue2 REL="/DPUX_PUE2 -I$ROOT/src/pue2" STEP=10.5.4 ;;
  *) echo "$0: $EXE is no release this port knows (PE time stamp $STAMP)" >&2; exit 2 ;;
esac
[ -d "$ROOT/$GAME" ] || { echo "$0: $EXE's game code ($GAME) is not there yet (ROADMAP $STEP)" >&2; exit 2; }
SRC=$ROOT/src/pxgame
OUT=${OUT:-$ROOT/build-pxgame}
LLVM=${LLVM:-$(brew --prefix llvm 2>/dev/null || echo /usr)/bin}
LLD=${LLD:-$(brew --prefix lld 2>/dev/null || echo /usr)/bin}
mkdir -p "$OUT/lib"
python3 -I "$ROOT/tools/re/game_lists.py" "$GAME" "$SUBST"
python3 -I "$ROOT/tools/re/exe_imports.py" "$EXE" "$OUT/imports.s"
"$LLVM/llvm-mc" -triple i686-pc-windows-msvc -filetype=obj -o "$OUT/imports.obj" "$OUT/imports.s"
for def in "$SRC"/*.def; do
  "$LLVM/llvm-dlltool" -m i386 -k -d "$def" -l "$OUT/lib/$(basename "$def" .def).lib"
done
CFLAGS="--target=i686-pc-windows-msvc /nologo /O2 /GS- /GR- /EHs-c- /Zl /X /std:c++20 /arch:IA32
  /clang:-ffreestanding /clang:-fno-math-errno /clang:-mlong-double-80 /W4 /DPUX_SUBST
  /clang:-Wno-invalid-offsetof /clang:-Wno-deprecated-copy-with-user-provided-copy $REL -I$ROOT/src -I$ROOT/src/cc
  /DPUX_EXE_STAMP=0x$STAMP"
OBJS=""
for f in "$SRC/pxgame.cpp" "$ROOT/$GAME"/*.cpp; do
  o="$OUT/$(basename "$f" .cpp).obj"
  # shellcheck disable=SC2086
  "$LLVM/clang-cl" $CFLAGS /c "/Fo$o" -- "$f"
  OBJS="$OBJS $o"
done
# shellcheck disable=SC2086
"$LLD/lld-link" /nologo /dll /nodefaultlib /entry:DllMainCRTStartup /machine:x86 /subsystem:windows \
  "/out:$OUT/pxgame.dll" "/map:$OUT/pxgame.map" $OBJS "$OUT/imports.obj" "$OUT"/lib/*.lib
echo "built $OUT/pxgame.dll"

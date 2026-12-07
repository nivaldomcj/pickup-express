#!/bin/sh
# Build our own Pickup.exe (32-bit Windows, MSVC ABI): the standalone drop-in
# that replaces the original's executable (docs/port/pickup-standalone.md). The game
# logic of src/game built with PUX_STANDALONE: x87 with 80-bit long double (the
# substitution build's arithmetic), our objects, vtables and functions only
# (nothing of the original's code runs), Win32, DirectInput and msvcrt called
# through import libraries, Cc.dll through one made from the player's Cc.dll.
# It runs with the original's Cc.dll (or ours, src/cc), the renderer plugins
# (gtDirect3D.dll, gtSoftware.dll, our gtModern.dll) and data, and reads the
# original's strings and tables from PickupOriginal.exe, a copy of the PT-BR
# disc's Pickup.exe kept beside it.
#
#   src/pickup/build.sh <disc>        -> build-pickup/Pickup.exe (+ .map)
#
# <disc> is the player's disc tree: its Cc.dll gives the export list for the
# import library (tools/re/cc_def.py imports). Same toolchain as
# src/pxgame/build.sh: clang-cl + lld-link + llvm-dlltool, no Windows SDK, no
# MSVC runtime.
set -eu
[ $# -eq 1 ] || { echo "usage: $0 <disc>" >&2; exit 2; }
CC_DLL=$(cd "$1" && pwd)/Cc.dll
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
SRC=$ROOT/src/pickup
OUT=${OUT:-$ROOT/build-pickup}
LLVM=${LLVM:-$(brew --prefix llvm 2>/dev/null || echo /usr)/bin}
LLD=${LLD:-$(brew --prefix lld 2>/dev/null || echo /usr)/bin}
[ -f "$CC_DLL" ] || { echo "no Cc.dll in $1" >&2; exit 1; }
mkdir -p "$OUT/lib" "$OUT/obj"
python3 -I "$ROOT/tools/re/game_lists.py"
python3 -I "$ROOT/tools/re/cc_def.py" imports "$CC_DLL" "$OUT/Cc.def"
for def in "$SRC"/defs/*.def "$OUT/Cc.def"; do
  "$LLVM/llvm-dlltool" -m i386 -k -d "$def" -l "$OUT/lib/$(basename "$def" .def).lib"
done
# src/pickup/std: the few standard C++ headers the shared sources include,
# declared over msvcrt.dll (the build is freestanding). No thread-safe statics
# (they need the MSVC runtime's TLS helpers): the game is single-threaded.
CFLAGS="--target=i686-pc-windows-msvc /nologo /O2 /GS- /GR- /EHs-c- /Zl /X /std:c++20 /arch:IA32
  /Zc:threadSafeInit- /clang:-fno-sized-deallocation
  /clang:-ffreestanding /clang:-fno-math-errno /clang:-mlong-double-80 /W4 /DPUX_STANDALONE
  /clang:-Wno-invalid-offsetof /clang:-Wno-deprecated-copy-with-user-provided-copy
  -I$ROOT/src -I$ROOT/src/cc -I$SRC/std"
OBJS=""
for f in "$SRC"/*.cpp "$ROOT"/src/game/*.cpp; do
  o="$OUT/obj/$(basename "$(dirname "$f")")_$(basename "$f" .cpp).obj"
  # shellcheck disable=SC2086
  "$LLVM/clang-cl" $CFLAGS /c "/Fo$o" -- "$f"
  OBJS="$OBJS $o"
done
# /OPT:NOICF: our vtable arrays stay apart even when identical (the game
# compares vtable words). Windows 4.0 subsystem and OS versions, as the
# original's header.
# shellcheck disable=SC2086
"$LLD/lld-link" /nologo /nodefaultlib /entry:WinMainCRTStartup /machine:x86 /subsystem:windows,4.0 /osversion:4.0 \
  /OPT:REF /OPT:NOICF /merge:.CRT=.rdata "/out:$OUT/Pickup.exe" "/map:$OUT/Pickup.map" $OBJS "$OUT"/lib/*.lib
echo "built $OUT/Pickup.exe"

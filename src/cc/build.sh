#!/bin/sh
# Build our Cc.dll (32-bit Windows, MSVC C++ ABI) from macOS or Linux.
#
#   src/cc/build.sh <disc>
#
# <disc> is the player's own disc tree; its Cc.dll supplies the export list.
# Every export we don't implement yet is forwarded to the original, which must
# sit next to ours renamed CcOrig.dll (docs/cc-replacement.md). Output:
# build-cc/Cc.dll (+ .map, Cc.def, implemented.txt). Same toolchain as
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

mkdir -p "$OUT"
CFLAGS="--target=i686-pc-windows-msvc /nologo /O2 /GS- /GR- /EHs-c- /Zl /X /std:c++20
  /clang:-ffreestanding /W4"
OBJS=""
for f in "$SRC"/*.cpp; do
  o="$OUT/$(basename "$f" .cpp).obj"
  # shellcheck disable=SC2086
  "$LLVM/clang-cl" $CFLAGS /c "/Fo$o" -- "$f"
  OBJS="$OBJS $o"
done

# Names our objects define; the ones that are Cc.dll exports become ours.
# shellcheck disable=SC2086
"$LLVM/llvm-nm" --defined-only --extern-only -j $OBJS | sort -u > "$OUT/implemented.txt"
python3 -I "$ROOT/tools/re/cc_def.py" def "$ORIG" "$OUT/Cc.def" "$OUT/implemented.txt"

# shellcheck disable=SC2086
"$LLD/lld-link" /nologo /dll /nodefaultlib /entry:DllMainCRTStartup /machine:x86 \
  /subsystem:windows "/def:$OUT/Cc.def" "/out:$OUT/Cc.dll" "/map:$OUT/Cc.map" $OBJS
python3 -I "$ROOT/tools/re/cc_def.py" check "$ORIG" "$OUT/Cc.dll" "$OUT/implemented.txt"
echo "built $OUT/Cc.dll"

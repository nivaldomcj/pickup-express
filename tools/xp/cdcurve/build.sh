#!/bin/sh
# Build cdcurve.exe (32-bit Windows, no SDK, no C runtime), as src/pxrec/build.sh.
#   tools/xp/cdcurve/build.sh -> build-xp/cdcurve.exe
set -eu
ROOT=$(cd "$(dirname "$0")/../../.." && pwd)
SRC=$ROOT/tools/xp/cdcurve
OUT=$ROOT/build-xp
LLVM=${LLVM:-$(brew --prefix llvm 2>/dev/null || echo /usr)/bin}
LLD=${LLD:-$(brew --prefix lld 2>/dev/null || echo /usr)/bin}
mkdir -p "$OUT/lib"
for def in "$SRC"/*.def; do
  "$LLVM/llvm-dlltool" -m i386 -k -d "$def" -l "$OUT/lib/$(basename "$def" .def).lib"
done
"$LLVM/clang-cl" --target=i686-pc-windows-msvc /nologo /O2 /GS- /Zl /X /arch:SSE2 /clang:-ffreestanding /W4 \
  /c "/Fo$OUT/cdcurve.obj" -- "$SRC/cdcurve.c"
"$LLD/lld-link" /nologo /nodefaultlib /entry:entry /machine:x86 /subsystem:console,4.0 /osversion:4.0 "/out:$OUT/cdcurve.exe" \
  "$OUT/cdcurve.obj" "$OUT"/lib/*.lib
echo "built $OUT/cdcurve.exe"

#!/bin/sh
# Build the pxrec DINPUT.dll proxy (32-bit Windows) from macOS or Linux: records
# or replays a PickUp Express session (docs/dev/replay.md).
#
#   src/pxrec/build.sh
#
# Needs clang-cl, llvm-dlltool (LLVM) and lld-link (LLD), as src/gtmodern.
# No Windows SDK and no CRT. Output: build-pxrec/DINPUT.dll.
set -eu

ROOT=$(cd "$(dirname "$0")/../.." && pwd)
SRC=$ROOT/src/pxrec
OUT=$ROOT/build-pxrec
LLVM=${LLVM:-$(brew --prefix llvm 2>/dev/null || echo /usr)/bin}
LLD=${LLD:-$(brew --prefix lld 2>/dev/null || echo /usr)/bin}

mkdir -p "$OUT/lib"
for def in "$SRC"/defs/*.def; do
  "$LLVM/llvm-dlltool" -m i386 -k -d "$def" -l "$OUT/lib/$(basename "$def" .def).lib"
done
"$LLVM/clang-cl" --target=i686-pc-windows-msvc /nologo /O2 /GS- /GR- /EHs-c- /Zl /X /std:c++20 \
  /arch:SSE2 /clang:-ffreestanding /W4 /c "/Fo$OUT/pxrec.obj" -- "$SRC/pxrec.cpp"
"$LLD/lld-link" /nologo /dll /nodefaultlib /entry:DllMainCRTStartup /machine:x86 /subsystem:windows \
  "/def:$SRC/DINPUT.def" "/out:$OUT/DINPUT.dll" "/map:$OUT/DINPUT.map" "$OUT/pxrec.obj" "$OUT"/lib/*.lib
echo "built $OUT/DINPUT.dll"

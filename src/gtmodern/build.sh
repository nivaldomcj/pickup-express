#!/bin/sh
# Build gtModern.dll (32-bit Windows, MSVC C++ ABI) from macOS or Linux.
#
#   src/gtmodern/build.sh [disc]
#
# Needs clang-cl, llvm-dlltool (LLVM) and lld-link (LLD); on macOS:
# `brew install llvm lld`. No Windows SDK and no MSVC runtime: the Win32,
# WGL and OpenGL declarations are in win32.h and the import libraries are made
# from defs/*.def. Output: build-gtmodern/gtModern.dll (+ .map).
# With a disc path, also checks the vtable against the disc's gtDirect3D.dll
# (tools/re/gtmodern_check.py). See docs/port/gtmodern.md.
set -eu

ROOT=$(cd "$(dirname "$0")/../.." && pwd)
SRC=$ROOT/src/gtmodern
OUT=$ROOT/build-gtmodern
LLVM=${LLVM:-$(brew --prefix llvm 2>/dev/null || echo /usr)/bin}
LLD=${LLD:-$(brew --prefix lld 2>/dev/null || echo /usr)/bin}

mkdir -p "$OUT/lib"
for def in "$SRC"/defs/*.def; do
  "$LLVM/llvm-dlltool" -m i386 -k -d "$def" -l "$OUT/lib/$(basename "$def" .def).lib"
done

CFLAGS="--target=i686-pc-windows-msvc /nologo /O2 /GS- /GR- /EHs-c- /Zl /X /std:c++20
  /arch:SSE2 /clang:-ffreestanding /W4
  /clang:-Wno-ignored-qualifiers /clang:-Wno-invalid-offsetof"
# (`const float` returns are needed for Cc.dll's mangled names, `?BM`; offsetof
# on the imported classes checks their layout and is fine for these compilers.)
for f in gtmodern runtime; do
  # shellcheck disable=SC2086
  "$LLVM/clang-cl" $CFLAGS /c "/Fo$OUT/$f.obj" -- "$SRC/$f.cpp"
done

"$LLD/lld-link" /nologo /dll /nodefaultlib /entry:DllMainCRTStartup /machine:x86 \
  /subsystem:windows "/def:$SRC/gtModern.def" "/out:$OUT/gtModern.dll" \
  "/map:$OUT/gtModern.map" "$OUT/gtmodern.obj" "$OUT/runtime.obj" "$OUT"/lib/*.lib
echo "built $OUT/gtModern.dll"

if [ $# -ge 1 ]; then
  python3 -I "$ROOT/tools/re/gtmodern_check.py" "$OUT/gtModern.dll" "$OUT/gtModern.map" \
    "$1/gtDirect3D.dll" | tail -1
fi

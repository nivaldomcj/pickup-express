#!/bin/sh
# Compiles every Cc.dll source for a target without an x87 (wasm32 by default,
# the browser build) with CC_PORTABLE: the native port's value type (float),
# no x87 code. Objects only, nothing is linked (the platform layer does not
# exist yet). Prints each file's errors and a summary; exit status 1 if any.
# A 32-bit target keeps the classes' layout, which copies the original's
# (docs/port/cc-replacement.md, "Portable build check").
#
#   src/cc/portable-check.sh [target]     e.g. wasm32-unknown-unknown (default)
set -u
cd "$(dirname "$0")"
LLVM=${LLVM:-$(brew --prefix llvm)/bin}
TARGET=${1:-wasm32-unknown-unknown}
OUT=$(mktemp -d)
trap 'rm -rf "$OUT"' EXIT
FLAGS="--target=$TARGET -std=c++20 -O2 -ffreestanding -fno-exceptions -fno-rtti -fno-math-errno
  -ffp-contract=off -DCC_PORTABLE -Wno-ignored-attributes -Wno-unknown-attributes
  -include native/crt_names.h"
bad=0
total=0
for f in *.cpp; do
    total=$((total + 1))
    # shellcheck disable=SC2086
    if ! err=$("$LLVM/clang++" $FLAGS -c "$f" -o "$OUT/${f%.cpp}.o" 2>&1); then
        bad=$((bad + 1))
        n=$(printf '%s\n' "$err" | grep -c "error:")
        printf '%-16s %4d errors\n' "$f" "$n"
        printf '%s\n' "$err" | grep "error:" | sed 's/^/    /' | head -"${ERRORS:-5}"
    fi
done
echo "$TARGET: $((total - bad)) of $total sources compile"
[ "$bad" -eq 0 ]

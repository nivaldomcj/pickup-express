#!/bin/sh
# Build the XP helpers with mingw-w64 (no C runtime). Usage: build.sh <outdir>
set -eu
cd "$(dirname "$0")"
out=${1:-.}
cc="i686-w64-mingw32-gcc -O2 -s -nostdlib -fno-builtin -Wl,-e,_entry@0"
$cc -mwindows -o "$out/timer1ms.exe" timer1ms.c -lkernel32 -lwinmm
$cc -mconsole -o "$out/timerres.exe" timerres.c -lkernel32 -luser32 -lwinmm
$cc -mconsole -o "$out/mcicd.exe" mcicd.c -lkernel32 -luser32 -lwinmm
$cc -mwindows -o "$out/clipsave.exe" clipsave.c -lkernel32 -luser32
$cc -mwindows -o "$out/printkey.exe" printkey.c -lkernel32 -luser32
for f in "$out/timer1ms.exe" "$out/timerres.exe" "$out/mcicd.exe" "$out/clipsave.exe" "$out/printkey.exe"; do
  echo "$f:"; i686-w64-mingw32-objdump -p "$f" | grep 'DLL Name'
done

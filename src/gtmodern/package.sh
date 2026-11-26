#!/bin/sh
# Build a portable test package of the original game + gtModern.dll for a real
# Windows PC (no installer, nothing written outside its folder except the
# game's own %LOCALAPPDATA%\PickupExpress.cfg).
#
#   src/gtmodern/package.sh <disc>
#
# <disc> is the player's own disc tree (e.g. extracted/<zip>/disc). Output:
# build-gtmodern/PickupExpress-gtModern-test.zip (git-ignored: it contains
# game files; never commit or share it). Needs build-gtmodern/gtModern.dll
# (build.sh) and mingw-w64 for printkey.exe (tools/xp). See docs/gtmodern.md.
set -eu
[ $# -eq 1 ] || { echo "usage: $0 <disc>" >&2; exit 2; }
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
DISC=$(cd "$1" && pwd)
OUT=$ROOT/build-gtmodern
NAME=PickupExpress-gtModern-test
STAGE=$OUT/package/$NAME
[ -f "$OUT/gtModern.dll" ] || { echo "build gtModern.dll first (build.sh)" >&2; exit 1; }

rm -rf "$OUT/package"
mkdir -p "$STAGE/game" "$OUT/package/bin"
# The game runs from its files; leave out the DirectX redistributable and the installer.
rsync -a --exclude directx --exclude Setup.exe --exclude setup.lst --exclude 'dsetup*.dll' \
  --exclude autorun.inf "$DISC/" "$STAGE/game/"
"$ROOT/tools/xp/build.sh" "$OUT/package/bin" >/dev/null
cp "$OUT/gtModern.dll" "$OUT/package/bin/printkey.exe" "$STAGE/game/"

crlf() { python3 -I -c 'import sys; d = sys.stdin.read(); sys.stdout.write(d.replace("\n", "\r\n"))'; }
crlf > "$STAGE/1 gtModern fullscreen.bat" <<'EOF'
@echo off
rem gtModern, fullscreen (borderless window, no display mode change). Waits for
rem the game to close, then keeps its log in results\.
cd /d "%~dp0game"
mkdir "%~dp0results" 2>nul
set GTMODERN_CRASHLOG=1
set GTMODERN_SHOT=1,60,300,900,1500,3000,6000
start "" /wait Pickup.exe -driver gtModern
copy /y gtModern.log "%~dp0results\1-fullscreen.log" >nul
move /y gtModern-*.tga "%~dp0results\" >nul 2>nul
EOF
crlf > "$STAGE/2 gtModern windowed.bat" <<'EOF'
@echo off
rem gtModern in a window (x2 when it fits the screen).
cd /d "%~dp0game"
mkdir "%~dp0results" 2>nul
set GTMODERN_CRASHLOG=1
start "" /wait Pickup.exe -driver gtModern -windowed
copy /y gtModern.log "%~dp0results\2-windowed.log" >nul
EOF
crlf > "$STAGE/3 gtDirect3D windowed.bat" <<'EOF'
@echo off
rem The original Direct3D 7 renderer in a window, for comparison: does the first
rem key press get lost with it too?
cd /d "%~dp0game"
start "" /wait Pickup.exe -driver gtDirect3D -windowed
EOF
crlf > "$STAGE/4 collect results.bat" <<'EOF'
@echo off
rem Packs results\ (logs, frame dumps) and any game screenshots into results.zip.
cd /d "%~dp0"
del results.zip 2>nul
tar -a -c -f results.zip results game\ScreenShots 2>nul
if exist results.zip (echo results.zip written) else (echo nothing to collect yet)
pause
EOF
crlf > "$STAGE/README.txt" <<'EOF'
PickUp Express with gtModern.dll - test on a real Windows GPU (round 2)
=======================================================================

Nothing is installed. The game runs from this folder. Unzip anywhere
(e.g. the Desktop), double-click the .bat files, delete the folder afterwards.

The only file the game writes outside this folder is its settings file:
  %LOCALAPPDATA%\PickupExpress.cfg
Delete it too when you are done. No registry keys, no services, no drivers.
There is no music: the game plays it from the CD's audio tracks.

Quit the game each time with Finalizar Game > Sair (or Alt+F4); each .bat
waits for the game to close and saves that run's log in results\.

1 gtModern fullscreen.bat
    a. At the start, before touching anything: does the first key press work now?
    b. Watch the loading screen ("Aguarde o game ...") and the start of a race
       (Um Jogador > Delivery Express > Corrida Express > Iniciar): any flicker,
       black frames, or a picture with only a bar/text? Say when exactly.
    c. Play a little, Esc for the pause menu, quit.
2 gtModern windowed.bat
    Same a, b and a race start, in a window.
3 gtDirect3D windowed.bat
    The original renderer in a window: is the first key press lost there too?
    If it fails to start, just note it.
4 collect results.bat
    Makes results.zip here. Copy it to the Mac (build-gtmodern/nivaldo/ is fine).

Changes since round 1: the window takes the keyboard focus at start; a frame
the game draws over the previous one keeps that previous picture (as the
original DirectDraw renderer does); no 60 fps cap on a 165 Hz screen.
EOF
rm -f "$OUT/$NAME.zip"
(cd "$OUT/package" && zip -qr -X "../$NAME.zip" "$NAME")
rm -rf "$OUT/package" "$OUT/win11-test"
echo "built $OUT/$NAME.zip"

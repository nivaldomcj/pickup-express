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
rem gtModern, fullscreen (borderless window, no display mode change).
rem Writes gtModern.log and frame dumps gtModern-NNNN.tga into the game folder.
cd /d "%~dp0game"
set GTMODERN_CRASHLOG=1
set GTMODERN_SHOT=60,300,900,1500,3000,6000
start "" Pickup.exe -driver gtModern
EOF
crlf > "$STAGE/2 gtModern windowed.bat" <<'EOF'
@echo off
rem gtModern in a window (x2 when it fits the screen).
cd /d "%~dp0game"
set GTMODERN_CRASHLOG=1
start "" Pickup.exe -driver gtModern -windowed
EOF
crlf > "$STAGE/3 gtModern menu screenshot.bat" <<'EOF'
@echo off
rem gtModern; 20 s after start, presses Print Screen: the game saves the main
rem menu to game\ScreenShots\imageNNN.tga. Don't touch anything until then.
cd /d "%~dp0game"
start "" printkey.exe 20
start "" Pickup.exe -driver gtModern
EOF
crlf > "$STAGE/4 gtDirect3D menu screenshot.bat" <<'EOF'
@echo off
rem The original Direct3D 7 renderer, for comparison (it may not work on
rem Windows 11; that is fine, just note what happens). Same 20 s screenshot.
cd /d "%~dp0game"
start "" printkey.exe 20
start "" Pickup.exe -driver gtDirect3D
EOF
crlf > "$STAGE/5 collect results.bat" <<'EOF'
@echo off
rem Packs the log, frame dumps and screenshots into results.zip next to this file.
cd /d "%~dp0"
del results.zip 2>nul
tar -a -c -f results.zip game\gtModern.log game\gtModern-*.tga game\ScreenShots 2>nul
if exist results.zip (echo results.zip written) else (echo nothing to collect yet)
pause
EOF
crlf > "$STAGE/README.txt" <<'EOF'
PickUp Express with gtModern.dll - test on a real Windows GPU
==============================================================

Nothing is installed. The game runs from this folder. Unzip anywhere
(e.g. the Desktop), double-click the .bat files, delete the folder afterwards.

The only file the game writes outside this folder is its settings file:
  %LOCALAPPDATA%\PickupExpress.cfg
Delete it too when you are done. No registry keys, no services, no drivers.
There is no music: the game plays it from the CD's audio tracks.

Steps (quit the game each time with Finalizar Game > Sair, or Alt+F4):

1 gtModern fullscreen.bat
    Play a little: menus, start a race (Um Jogador > Delivery Express >
    Corrida Express > Iniciar), Esc for the pause menu, quit. Note anything that
    looks wrong (flicker, missing things, wrong colours, speed).
2 gtModern windowed.bat
    Same, briefly, in a window.
3 gtModern menu screenshot.bat
    Start it and wait at the main menu for 20 s without touching anything.
4 gtDirect3D menu screenshot.bat
    The original renderer, same 20 s wait. If it fails or crashes, just note it.
5 collect results.bat
    Makes results.zip here. Copy it to the Mac (repo: captures/win11/).

If Print Screen opens the Snipping Tool instead (Windows 11 setting
"Use the Print screen key to open screen capture"), steps 3 and 4 save no
screenshot; that's fine, the frame dumps from step 1 are enough.

Also useful: the GPU model (Settings > System > Display > Advanced display).
gtModern.log shows the OpenGL driver it got; if it says "GDI Generic", the
graphics driver is not installed and gtModern can't work.
EOF
rm -f "$OUT/$NAME.zip"
(cd "$OUT/package" && zip -qr -X "../$NAME.zip" "$NAME")
rm -rf "$OUT/package" "$OUT/win11-test"
echo "built $OUT/$NAME.zip"

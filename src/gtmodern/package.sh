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
# (build.sh) and mingw-w64 for printkey.exe (tools/xp). See docs/port/gtmodern.md.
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
rem __COMPAT_LAYER=HighDpiAware: with display scaling above 100% the game's
rem window sees the real pixels instead of being stretched by Windows (8.7).
cd /d "%~dp0game"
mkdir "%~dp0results" 2>nul
set __COMPAT_LAYER=HighDpiAware
set GTMODERN_CRASHLOG=1
set GTMODERN_SHOT=1,60,300,900,1500,3000,6000
start "" /wait Pickup.exe -driver gtModern
copy /y gtModern.log "%~dp0results\1-fullscreen.log" >nul
move /y gtModern-*.tga "%~dp0results\" >nul 2>nul
EOF
crlf > "$STAGE/2 gtModern windowed.bat" <<'EOF'
@echo off
rem gtModern in a window (x2 when it fits the screen), DPI-aware as in 1.
cd /d "%~dp0game"
mkdir "%~dp0results" 2>nul
set __COMPAT_LAYER=HighDpiAware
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
PickUp Express with gtModern.dll - test on a real Windows GPU (round 3)
=======================================================================

Nothing is installed. The game runs from this folder. Unzip anywhere
(e.g. the Desktop), double-click the .bat files, delete the folder afterwards.

The only file the game writes outside this folder is its settings file:
  %LOCALAPPDATA%\PickupExpress.cfg
Delete it too when you are done. No registry keys, no services, no drivers.
There is no music: the game plays it from the CD's audio tracks.

Quit the game each time with Finalizar Game > Sair (or Alt+F4); each .bat
waits for the game to close and saves that run's log in results\.

Round 3 is about display scaling above 100% and the NVIDIA GPU. The gtModern
.bat files start the game with __COMPAT_LAYER=HighDpiAware, so Windows no
longer stretches a 96 DPI picture: the log says "DPI: window system-aware" and
the real monitor size. On a laptop with two GPUs, choose the NVIDIA one for
game\Pickup.exe first (Settings > System > Display > Graphics > Add desktop
app > High performance); the log's "GL:" line names the GPU used.

1 gtModern fullscreen.bat
    a. Does the picture fill the screen, sharp (pixels crisp, as at 100%
       scaling), not soft as if stretched?
    b. Play a race (Um Jogador > Delivery Express > Corrida Express >
       Iniciar), Esc for the pause menu, quit.
2 gtModern windowed.bat
    Is the window larger than in round 2 (x2: 1280x960 on a 1080p screen,
    not about 800x600) and sharp? Alt+Enter to fullscreen and back.
3 gtDirect3D windowed.bat
    The original renderer, unchanged, for comparison (Windows stretches it).
4 collect results.bat
    Makes results.zip here. Copy it to the Mac (build-gtmodern/nivaldo/ is fine).

Changes since round 2: the gtModern .bat files start the game DPI-aware; the
log reports the window's DPI awareness and the monitor size.
EOF
rm -f "$OUT/$NAME.zip"
(cd "$OUT/package" && zip -qr -X "../$NAME.zip" "$NAME")
rm -rf "$OUT/package" "$OUT/win11-test"
echo "built $OUT/$NAME.zip"

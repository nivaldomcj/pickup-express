#!/bin/sh
# The Linux AppImage that carries the game (milestone 8.10.2), built in Docker
# on Ubuntu 22.04 (tools/appimage/Dockerfile): PickUpExpress (pux-game) and
# pux-relay, SDL3 and the C++ runtime linked in, the launcher AppRun, and the
# game folder pux-install makes from the player's copy, without the CD music
# for now (docs/improvements.md 11.4). Called by build.sh --target=appimage.
#
#   tools/appimage/build.sh <your copy> <output folder>
#
# Out: <output folder>/PickUp_Express-x86_64.AppImage. With PUX_WINDOWED=1
# (and GTGL_SCALE=<n>) the AppImage opens in a window unless told otherwise,
# as install.sh's macOS app.
set -eu
[ $# -eq 2 ] || { echo "usage: $0 <your copy> <output folder>" >&2; exit 2; }
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
[ -e "$1" ] || { echo "$1: not found" >&2; exit 1; }
mkdir -p "$2"
OUT=$(cd "$2" && pwd)
# The copy is mounted read-only: a folder as it is, an image file with the
# folder it is in (a .cue's .bin, a .ccd's .img beside it).
if [ -d "$1" ]; then SRC=$(cd "$1" && pwd); NAME=; else SRC=$(cd "$(dirname "$1")" && pwd); NAME=$(basename "$1"); fi
DEFAULTS=
[ "${PUX_WINDOWED:-}" = 1 ] && DEFAULTS=': "${PUX_WINDOWED:=1}"; export PUX_WINDOWED'
case "${GTGL_SCALE:-}" in [1-9]) DEFAULTS="$DEFAULTS
: \"\${GTGL_SCALE:=$GTGL_SCALE}\"; export GTGL_SCALE" ;; esac
docker build -q --platform linux/amd64 -t pux-appimage "$ROOT/tools/appimage" >/dev/null
docker run --rm --platform linux/amd64 -v "$ROOT":/repo:ro -v "$SRC":/source:ro -v "$OUT":/out -v pux-appimage-build:/work \
    -e NAME="$NAME" -e DEFAULTS="$DEFAULTS" -e OWNER="$(id -u):$(id -g)" pux-appimage bash -c '
set -eu
mkdir -p /work/src && cd /repo
tar --exclude=./build --exclude="./build-*" --exclude=./extracted --exclude=./captures --exclude=./originals --exclude=./audio \
    --exclude=./.wine --exclude=./analysis --exclude=./.git --exclude=./dist -cf - . | tar -xf - -C /work/src
cmake -S /work/src -B /work/build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DPUX_BUNDLED_SDL=ON \
      "-DCMAKE_EXE_LINKER_FLAGS=-static-libstdc++ -static-libgcc" >/dev/null
ninja -C /work/build pux-game pux-install pux-relay | tail -1
rm -rf /work/game
/work/build/pux-install --no-music "/source/$NAME" /work/game
A=/work/AppDir
rm -rf $A && mkdir -p $A/usr/bin
cp /work/build/pux-game $A/usr/bin/PickUpExpress
cp /work/build/pux-relay $A/usr/bin/
strip $A/usr/bin/*
mv /work/game $A/game
awk "\$0 == \"# PUX_DEFAULTS\" { if (ENVIRON[\"DEFAULTS\"] != \"\") print ENVIRON[\"DEFAULTS\"]; next } { print }" /work/src/tools/appimage/AppRun > $A/AppRun
chmod +x $A/AppRun
# The game icon (pux-install wrote it from the copy, Pickup.exe), else ours.
cp $A/game/pux-icon.png $A/pickup-express.png 2>/dev/null || python3 -I /work/src/tools/appimage/icon.py $A/pickup-express.png
cat > $A/pickup-express.desktop <<DESKTOP
[Desktop Entry]
Type=Application
Name=PickUp Express
Comment=The PickUp Express port
Exec=AppRun
Icon=pickup-express
StartupWMClass=pux.pickupexpress
Categories=Game;
Terminal=false
DESKTOP
echo "needed shared libraries:"; for f in $A/usr/bin/*; do objdump -p $f | sed -n "s/ *NEEDED *//p"; done | sort -u | tr "\n" " "; echo
echo "newest glibc symbol: $(objdump -T $A/usr/bin/* | grep -o "GLIBC_[0-9.]*" | sort -V | tail -1)"
ARCH=x86_64 /opt/appimagetool.d/AppRun --no-appstream --runtime-file /opt/runtime-x86_64 $A /out/PickUp_Express-x86_64.AppImage 2>&1 | tail -2
chown "$OWNER" /out/PickUp_Express-x86_64.AppImage'
ls -l "$OUT/PickUp_Express-x86_64.AppImage"

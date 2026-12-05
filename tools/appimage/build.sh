#!/bin/sh
# The Linux AppImage of our programs (milestone 8.6), built in Docker on
# Ubuntu 22.04 (tools/appimage/Dockerfile): pux-game, pux-install and
# pux-relay, SDL3 and the C++ runtime linked in, the launcher AppRun. No game
# file is in it: the player makes the game folder from their own copy
# (AppRun --install). Out: dist/PickUp_Express-x86_64.AppImage.
#
#   tools/appimage/build.sh
set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
mkdir -p "$ROOT/dist"
docker build -q --platform linux/amd64 -t pux-appimage "$ROOT/tools/appimage" >/dev/null
docker run --rm --platform linux/amd64 -v "$ROOT":/repo:ro -v pux-appimage-build:/work -v "$ROOT/dist":/dist pux-appimage bash -c '
set -eu
mkdir -p /work/src && cd /repo
tar --exclude=./build --exclude="./build-*" --exclude=./extracted --exclude=./captures --exclude=./originals --exclude=./audio \
    --exclude=./.wine --exclude=./analysis --exclude=./.git --exclude=./dist -cf - . | tar -xf - -C /work/src
cmake -S /work/src -B /work/build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DPUX_BUNDLED_SDL=ON \
      "-DCMAKE_EXE_LINKER_FLAGS=-static-libstdc++ -static-libgcc" >/dev/null
ninja -C /work/build pux-game pux-install pux-relay | tail -1
A=/work/AppDir
rm -rf $A && mkdir -p $A/usr/bin
cp /work/build/pux-game /work/build/pux-install /work/build/pux-relay $A/usr/bin/
strip $A/usr/bin/*
cp /work/src/tools/appimage/AppRun $A/AppRun && chmod +x $A/AppRun
python3 -I /work/src/tools/appimage/icon.py $A/pickup-express.png
cat > $A/pickup-express.desktop <<DESKTOP
[Desktop Entry]
Type=Application
Name=PickUp Express
Comment=The PickUp Express port (needs your own copy of the game)
Exec=AppRun
Icon=pickup-express
StartupWMClass=pux.pickupexpress
Categories=Game;
Terminal=false
DESKTOP
echo "needed shared libraries:"; for f in $A/usr/bin/*; do objdump -p $f | sed -n "s/ *NEEDED *//p"; done | sort -u | tr "\n" " "; echo
echo "newest glibc symbol: $(objdump -T $A/usr/bin/* | grep -o "GLIBC_[0-9.]*" | sort -V | tail -1)"
ARCH=x86_64 /opt/appimagetool.d/AppRun --no-appstream --runtime-file /opt/runtime-x86_64 $A /dist/PickUp_Express-x86_64.AppImage 2>&1 | tail -2'
ls -la "$ROOT/dist"

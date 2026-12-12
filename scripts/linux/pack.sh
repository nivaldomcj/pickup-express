#!/bin/bash
# Inside the Linux package container (scripts/linux/build.sh runs it): builds
# our programs, makes the game folder from the copy, and packs one of
# appimage, deb, rpm into /out.
#
# /repo: the repository (read-only); /source: the copy's folder (read-only);
# /work: the build volume. Environment: TARGET, NAME (the copy's file in
# /source; empty for the folder itself), WINDOWED (1 or empty), SCALE (1-9 or
# empty), VERSION (the build's name, scripts/version.sh), OWNER (uid:gid for the package file).
set -euo pipefail

# ---- our programs ----
mkdir -p /work/src && cd /repo
tar --exclude=./build --exclude="./build-*" --exclude=./extracted --exclude=./captures --exclude=./originals --exclude=./audio \
    --exclude=./.wine --exclude=./analysis --exclude=./.git --exclude=./dist -cf - . | tar -xf - -C /work/src
cmake -S /work/src -B /work/build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DPUX_BUNDLED_SDL=ON "-DPUX_VERSION=$VERSION" \
      "-DCMAKE_EXE_LINKER_FLAGS=-static-libstdc++ -static-libgcc" >/dev/null
ninja -C /work/build pux-game pux-install pux-relay | tail -1
# (Ubuntu 22.04's objdump warns about clang 19's DWARF 5 in the unstripped programs.)
echo "needed shared libraries: $(for f in /work/build/pux-game /work/build/pux-relay; do objdump -p $f 2>/dev/null | sed -n 's/ *NEEDED *//p'; done | sort -u | tr '\n' ' ')"
echo "newest glibc symbol: $(objdump -T /work/build/pux-game /work/build/pux-relay 2>/dev/null | grep -o 'GLIBC_[0-9.]*' | sort -V | tail -1)"

# ---- the game folder, with the CD music as FLAC (10.8.4) ----
rm -rf /work/game
/work/build/pux-install --music=flac "/source/$NAME" /work/game
# The licenses (10.8.3): ours and the libraries linked in, into $1.
licenses() { mkdir -p "$1" && cp /work/src/LICENSE /work/src/THIRD-PARTY-LICENSES.md "$1/"; }

# The menu entry; $1 the command it runs.
desktop() {
  cat <<DESKTOP
[Desktop Entry]
Type=Application
Name=PickUp Express
Comment=The PickUp Express port
Exec=$1
Icon=pickup-express
StartupWMClass=pux.pickupexpress
Categories=Game;
Terminal=false
DESKTOP
}
# The game's icon (pux-install wrote it from the copy's exe, 48 x 48)
# from the game folder $1, else ours (drawn, 256 x 256); into $2.
icon() { cp "$1/pux-icon.png" "$2" 2>/dev/null || python3 -I /work/src/scripts/linux/icon.py "$2"; }
DESCRIPTION="The port of PickUp Express (UDS, 2000; Brazilian release Gugu Games, 2002) to
today's systems, with the game's files and its CD music from its builder's own copy."

if [ "$TARGET" = appimage ]; then
  A=/work/AppDir
  rm -rf $A && mkdir -p $A/usr/bin
  cp /work/build/pux-game $A/usr/bin/PickUpExpress
  cp /work/build/pux-relay $A/usr/bin/
  strip --strip-debug $A/usr/bin/* # debug info only: the symbol table stays, for the crash log (10.10)
  mv /work/game $A/game
  licenses $A/usr/share/doc/pickup-express
  DEFAULTS=
  [ -n "$WINDOWED" ] && DEFAULTS=': "${PUX_WINDOWED:=1}"; export PUX_WINDOWED'
  [ -n "$SCALE" ] && DEFAULTS="$DEFAULTS
: \"\${GTGL_SCALE:=$SCALE}\"; export GTGL_SCALE"
  DEFAULTS=$DEFAULTS awk '$0 == "# PUX_DEFAULTS" { if (ENVIRON["DEFAULTS"] != "") print ENVIRON["DEFAULTS"]; next } { print }' \
    /work/src/scripts/linux/AppRun > $A/AppRun
  chmod +x $A/AppRun
  icon $A/game $A/pickup-express.png
  desktop AppRun > $A/pickup-express.desktop
  F=/out/PickUp_Express-x86_64.AppImage
  ARCH=x86_64 /opt/appimagetool.d/AppRun --no-appstream --runtime-file /opt/runtime-x86_64 $A $F 2>&1 | tail -2
  chown "$OWNER" $F
  ls -l $F
  exit 0
fi

# ---- deb and rpm: the same tree ----
# /opt/pickup-express holds the game as it is laid out elsewhere (the program
# finds game/ beside itself, through the /usr/bin link too: SDL resolves it).
R=/work/root
rm -rf $R
P=$R/opt/pickup-express
mkdir -p $P $R/usr/bin $R/usr/share/applications $R/usr/share/icons/hicolor/48x48/apps
licenses $R/usr/share/doc/pickup-express
cp /work/build/pux-game $P/PickUpExpress
cp /work/build/pux-relay $P/pux-relay
strip --strip-debug $P/PickUpExpress $P/pux-relay # debug info only: the symbol table stays, for the crash log (10.10)
mv /work/game $P/game
ln -s ../../opt/pickup-express/PickUpExpress $R/usr/bin/PickUpExpress  # relative, as rpmbuild asks
ln -s ../../opt/pickup-express/pux-relay $R/usr/bin/pux-relay
icon $P/game $R/usr/share/icons/hicolor/48x48/apps/pickup-express.png
ENV=
[ -n "$WINDOWED" ] && ENV="PUX_WINDOWED=1 "
[ -n "$SCALE" ] && ENV="${ENV}GTGL_SCALE=$SCALE "
desktop "${ENV:+env $ENV}/opt/pickup-express/PickUpExpress" > $R/usr/share/applications/pickup-express.desktop
chmod -R u=rwX,go=rX $R

if [ "$TARGET" = deb ]; then
  V=$(PUX_VERSION=$VERSION sh /work/src/scripts/version.sh deb)
  mkdir -p $R/DEBIAN
  cat > $R/DEBIAN/control <<CONTROL
Package: pickup-express
Version: $V
Architecture: amd64
Maintainer: PickUp Express port <pickup-express@localhost>
Installed-Size: $(du -sk --exclude=DEBIAN $R | cut -f1)
Depends: libc6 (>= 2.35)
Recommends: libgl1
Section: games
Priority: optional
Description: PickUp Express, with the game
$(printf '%s\n' "$DESCRIPTION" | sed 's/^/ /')
CONTROL
  F=/out/pickup-express_${V}_amd64.deb
  dpkg-deb --root-owner-group -Zxz --build $R $F >/dev/null
else
  T=/work/rpmbuild
  rm -rf $T && mkdir -p $T/SPECS
  cat > $T/SPECS/pickup-express.spec <<SPEC
Name: pickup-express
Version: $(PUX_VERSION=$VERSION sh /work/src/scripts/version.sh rpm)
Release: 1
Summary: PickUp Express, with the game
License: GPL-3.0-or-later and Proprietary
BuildArch: x86_64
AutoProv: no
%global debug_package %{nil}
%global __os_install_post %{nil}
%global _build_id_links none
%global _binary_payload w6.xzdio

%description
$DESCRIPTION

%install
cp -a $R/. %{buildroot}/

%files
/opt/pickup-express
/usr/bin/PickUpExpress
/usr/bin/pux-relay
/usr/share/applications/pickup-express.desktop
/usr/share/icons/hicolor/48x48/apps/pickup-express.png
%dir /usr/share/doc/pickup-express
%license /usr/share/doc/pickup-express/LICENSE
%license /usr/share/doc/pickup-express/THIRD-PARTY-LICENSES.md
SPEC
  rpmbuild -bb --quiet --define "_topdir $T" $T/SPECS/pickup-express.spec
  F=/out/$(basename $T/RPMS/x86_64/*.rpm)
  cp $T/RPMS/x86_64/*.rpm $F
fi
chown "$OWNER" $F
ls -l $F

#!/bin/sh
# The Linux packages that carry the game (milestones 8.4.2, 8.4.5), built in
# Docker on Ubuntu 22.04 (scripts/linux/Dockerfile; pack.sh inside): our
# programs with SDL3 and the C++ runtime linked in, so they run on
# distributions from 2022 on (glibc 2.35), and the game folder pux-install
# makes from the player's copy, with the CD music as FLAC from an image with audio
# tracks (ROADMAP 10.8.4). x86_64. Called by build.sh --target=<target>.
#
#   scripts/linux/build.sh appimage|deb|rpm <your copy> <output folder>
#
# Out, in <output folder>:
#   appimage  PickUp_Express-x86_64.AppImage (the game inside; run it)
#   deb       pickup-express_<version>_amd64.deb (Debian, Ubuntu and the like)
#   rpm       pickup-express-<version>.x86_64.rpm (Fedora, openSUSE and the like)
# deb and rpm install /opt/pickup-express (PickUpExpress, pux-relay, game/),
# PickUpExpress and pux-relay in /usr/bin, a menu entry and the game's icon; the
# licenses (LICENSE, THIRD-PARTY-LICENSES.md) in usr/share/doc/pickup-express.
# With PUX_WINDOWED=1 (and GTGL_SCALE=<n>) the game opens in a window unless
# told otherwise, as install.sh's macOS app.
set -eu
[ $# -eq 3 ] || { echo "usage: $0 appimage|deb|rpm <your copy> <output folder>" >&2; exit 2; }
case "$1" in appimage|deb|rpm) ;; *) echo "$1: not a Linux package (appimage, deb, rpm)" >&2; exit 2 ;; esac
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
[ -e "$2" ] || { echo "$2: not found" >&2; exit 1; }
mkdir -p "$3"
OUT=$(cd "$3" && pwd)
# The copy is mounted read-only: a folder as it is, an image file with the
# folder it is in (a .cue's .bin, a .ccd's .img beside it).
if [ -d "$2" ]; then SRC=$(cd "$2" && pwd); NAME=; else SRC=$(cd "$(dirname "$2")" && pwd); NAME=$(basename "$2"); fi
WINDOWED=
[ "${PUX_WINDOWED:-}" = 1 ] && WINDOWED=1
SCALE=
case "${GTGL_SCALE:-}" in [1-9]) SCALE=$GTGL_SCALE ;; esac
# The build's name (scripts/version.sh): the container's copy has no .git.
VERSION=$(sh "$ROOT/scripts/version.sh")
docker build -q --platform linux/amd64 -t pux-linux-packages "$ROOT/scripts/linux" >/dev/null
docker run --rm --platform linux/amd64 -v "$ROOT":/repo:ro -v "$SRC":/source:ro -v "$OUT":/out -v pux-linux-packages:/work \
    -e TARGET="$1" -e NAME="$NAME" -e WINDOWED="$WINDOWED" -e SCALE="$SCALE" -e VERSION="$VERSION" \
    -e OWNER="$(id -u):$(id -g)" pux-linux-packages bash /repo/scripts/linux/pack.sh

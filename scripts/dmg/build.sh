#!/bin/sh
# The macOS disk image that carries the game (milestone 8.4.4): PickUp
# Express.app, universal (arm64 and x86_64, macOS 11 on), laid out by
# install.sh with the game inside, its CD music as FLAC (ROADMAP 10.8.6) and the
# licenses in the app's Contents/Resources; pux-relay inside the app
# (Contents/MacOS/pux-relay) and a link to /Applications beside it, to drag
# the app onto. Called by build.sh --target=dmg, on macOS.
#
#   scripts/dmg/build.sh <your copy> <output folder>
#
# Out: <output folder>/PickUp_Express-macOS.dmg. The app is signed ad hoc (no
# Apple Developer ID): on another Mac, macOS asks once before it opens it
# (docs/port/install.md). PUX_WINDOWED=1 (and GTGL_SCALE=<n>): the app opens in a
# window, as install.sh's. Built in build-universal (PUX_BUILD_DIR).
set -eu
[ $# -eq 2 ] || { echo "usage: $0 <your copy> <output folder>" >&2; exit 2; }
[ "$(uname -s)" = Darwin ] || { echo "the dmg is made on macOS" >&2; exit 2; }
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
mkdir -p "$2"
OUT=$(cd "$2" && pwd)
DMG="$OUT/PickUp_Express-macOS.dmg"
STAGE=$(mktemp -d "${TMPDIR:-/tmp}/pux-dmg.XXXXXX")
trap 'rm -rf "$STAGE"' EXIT

# install.sh's output, but for its last line (it names the temporary folder).
if ! PUX_MUSIC=flac PUX_NO_MUSIC= PUX_UNIVERSAL=1 PUX_BUILD_DIR=${PUX_BUILD_DIR:-$ROOT/build-universal} \
    "$ROOT/install.sh" "$1" "$STAGE/dmg" > "$STAGE/install.txt" 2>&1; then
  cat "$STAGE/install.txt" >&2
  exit 1
fi
grep -v '^Done: ' "$STAGE/install.txt"
APP="$STAGE/dmg/PickUp Express.app"
mv "$STAGE/dmg/pux-relay" "$APP/Contents/MacOS/pux-relay"
strip -S "$APP/Contents/MacOS/pux-relay"
codesign --force --sign - "$APP/Contents/MacOS/pux-relay" 2>/dev/null
codesign --force --sign - "$APP" 2>/dev/null
codesign --verify --deep --strict "$APP"
ln -s /Applications "$STAGE/dmg/Applications"

# APFS, not HFS+: HFS+ stores names decomposed (NFD), and the 13 game names
# with Swedish letters, sealed by the signature as pux-install wrote them (NFC),
# no longer match ("a sealed resource is missing or invalid"). macOS 11 reads
# APFS images.
echo "Making $DMG"
rm -f "$DMG"
hdiutil create -quiet -volname "PickUp Express" -srcfolder "$STAGE/dmg" -fs APFS -format ULFO "$DMG"
echo "Done: $DMG ($(du -h "$DMG" | cut -f1)): open it and drag PickUp Express to Applications"

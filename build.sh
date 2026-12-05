#!/bin/sh
# Packages that carry the game (milestone 8.10), made from your own copy:
#
#   ./build.sh --target=<target> --source=<your copy> [--output=<folder>]
#
#   --target   appimage: Linux x86_64, built in Docker (scripts/linux/build.sh)
#              dmg: macOS, the app for arm64 and x86_64 (scripts/dmg/build.sh), on macOS
#              (windows: build.cmd, on Windows; to come: deb, rpm)
#   --source   your copy: a .cue with its .bin, a CloneCD .ccd with its .img,
#              an .iso, or the CD's folder (a mounted CD, an installed copy)
#   --output   where the package goes (default: the current folder)
#
# The package holds our programs and the game's files from your copy, without
# the CD music for now (docs/improvements.md 11.4), and plays on another
# computer as it is. PUX_WINDOWED=1 ./build.sh ...: it opens in a window
# (GTGL_SCALE=<n>: n times 640 x 480). To play on this computer: install.sh.
set -eu
usage() { sed -n '2,16p' "$0" | sed 's/^# \{0,1\}//'; }
TARGET= SOURCE= OUTPUT=.
for a in "$@"; do
  case "$a" in
    --target=*) TARGET=$(printf %s "${a#*=}" | tr 'A-Z' 'a-z') ;;
    --source=*) SOURCE=${a#*=} ;;
    --output=*) OUTPUT=${a#*=} ;;
    -h|--help) usage; exit 0 ;;
    *) echo "build.sh: unknown option $a" >&2; usage >&2; exit 2 ;;
  esac
done
[ -n "$TARGET" ] && [ -n "$SOURCE" ] || { usage >&2; exit 2; }
# "--source=~/x" reaches us with the ~ (shells expand it only at a word's start).
case "$SOURCE" in "~/"*) SOURCE=$HOME/${SOURCE#"~/"} ;; esac
case "$OUTPUT" in "~/"*) OUTPUT=$HOME/${OUTPUT#"~/"} ;; esac
ROOT=$(cd "$(dirname "$0")" && pwd)
case "$TARGET" in
  appimage) exec "$ROOT/scripts/linux/build.sh" "$SOURCE" "$OUTPUT" ;;
  windows) echo "build.sh: --target=windows is made on Windows: build.cmd --target=windows --source=<your copy>" >&2; exit 2 ;;
  dmg) exec "$ROOT/scripts/dmg/build.sh" "$SOURCE" "$OUTPUT" ;;
  deb|rpm) echo "build.sh: --target=$TARGET is not made yet (milestone 8.10)" >&2; exit 2 ;;
  *) echo "build.sh: unknown target \"$TARGET\" (appimage, dmg)" >&2; exit 2 ;;
esac

#!/bin/sh
# Packages that carry the game (milestone 8.4), made from your own copy:
#
#   ./build.sh --target=<target> --source=<your copy> [--output=<folder>]
#   ./build.sh --target=web [--output=<folder>]
#
#   --target   appimage, deb, rpm: Linux x86_64, built in Docker (scripts/linux/build.sh)
#              dmg: macOS, the app for arm64 and x86_64 (scripts/dmg/build.sh), on macOS
#              (windows: build.cmd, on Windows)
#              web: the web version's site, built in Docker (tools/docker/web.sh); no
#              game data in it, each player gives their copy in the browser
#              (docs/port/web.md); the folder goes as it is on a static server
#   --source   your copy: a .cue with its .bin, a CloneCD .ccd with its .img,
#              an .iso, or the CD's folder (a mounted CD, an installed copy)
#   --output   where the package goes (default: the current folder; web: dist/web,
#              the site's files themselves)
#
# The package holds our programs, the game's files from your copy and its CD
# music as FLAC (from an image with the audio tracks), and the licenses, and plays
# on another computer as it is. PUX_WINDOWED=1 ./build.sh ...: it opens in a window
# (GTGL_SCALE=<n>: n times 640 x 480). To play on this computer: install.sh.
set -eu
usage() { sed -n '2,21p' "$0" | sed 's/^# \{0,1\}//'; }
TARGET= SOURCE= OUTPUT=
for a in "$@"; do
  case "$a" in
    --target=*) TARGET=$(printf %s "${a#*=}" | tr 'A-Z' 'a-z') ;;
    --source=*) SOURCE=${a#*=} ;;
    --output=*) OUTPUT=${a#*=} ;;
    -h|--help) usage; exit 0 ;;
    *) echo "build.sh: unknown option $a" >&2; usage >&2; exit 2 ;;
  esac
done
[ -n "$TARGET" ] && { [ -n "$SOURCE" ] || [ "$TARGET" = web ]; } || { usage >&2; exit 2; }
# "--source=~/x" reaches us with the ~ (shells expand it only at a word's start).
case "$SOURCE" in "~/"*) SOURCE=$HOME/${SOURCE#"~/"} ;; esac
case "$OUTPUT" in "~/"*) OUTPUT=$HOME/${OUTPUT#"~/"} ;; esac
ROOT=$(cd "$(dirname "$0")" && pwd)
if [ "$TARGET" = web ]; then
  [ -z "$SOURCE" ] || echo "build.sh: --target=web takes no copy (the player gives it in the browser): --source ignored" >&2
  OUTPUT=${OUTPUT:-$ROOT/dist/web}
  "$ROOT/tools/docker/web.sh" build pux-site
  mkdir -p "$OUTPUT"
  for f in index.html pux.css pux.js store.js music.js install-worker.js music-worker.js \
           pux-game.mjs pux-game.wasm pux-install-web.mjs pux-install-web.wasm pux-oggenc-web.mjs pux-oggenc-web.wasm \
           LICENSE.txt THIRD-PARTY-LICENSES.md; do  # (the licenses, linked from the page: 10.8.3)
    cp "$ROOT/build-web/site/$f" "$OUTPUT/$f"
  done
  echo "build.sh: the web version in $OUTPUT ($(du -sh "$OUTPUT" | cut -f1)); serve the folder as it is (any static server, HTTPS or localhost)"
  exit 0
fi
OUTPUT=${OUTPUT:-.}
case "$TARGET" in
  appimage|deb|rpm) exec "$ROOT/scripts/linux/build.sh" "$TARGET" "$SOURCE" "$OUTPUT" ;;
  windows) echo "build.sh: --target=windows is made on Windows: build.cmd --target=windows --source=<your copy>" >&2; exit 2 ;;
  dmg) exec "$ROOT/scripts/dmg/build.sh" "$SOURCE" "$OUTPUT" ;;
  *) echo "build.sh: unknown target \"$TARGET\" (appimage, deb, rpm, dmg, web)" >&2; exit 2 ;;
esac

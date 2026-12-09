#!/bin/sh
# The native programs for Windows x64, cross-built in Docker (milestone 8.1.5):
# llvm-mingw, SDL3 from its pinned source (PUX_BUNDLED_SDL), everything linked
# statically. The build stays in the Docker volume pux-windows-x64: the Mac's
# antivirus blocks reading Windows binaries on its disk (docs/dev/dev-environment.md).
#
#   tools/docker/windows.sh build
#   tools/docker/windows.sh run <game folder> <out folder> [VAR=value ...]
#       pux-game.exe hidden under Wine (tools/docker/wine: an amd64 image,
#       emulated on an arm64 Mac) with Xvfb and Mesa, the game folder as
#       Z:\disc, the repo as Z:\repo, <out folder> as Z:\out (its settings in
#       Z:\out\settings), e.g. PUX_SCRIPT='Z:\repo\tools\native\express-end.txt'
#       PUX_SHOT='4000:Z:\out\race.ppm'; its output in <out>/out.txt.
#       PUX_GAME_OPTIONS: the game's options after the folder (e.g. "-language english",
#       PUE2, 10.5.8).
#       Wine's plain wine64: the wine launcher fails under Rosetta.
#   tools/docker/windows.sh shell
set -eu
[ $# -ge 1 ] || { echo "usage: $0 build | run <game folder> <out folder> [VAR=value ...] | shell" >&2; exit 2; }
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
docker build -q -t pux-windows "$ROOT/tools/docker/windows" >/dev/null
VOL="pux-windows-x64:/work"
what=$1
case "$what" in
  build)
    # The build's name from here: the container's copy has no .git.
    docker run --rm -v "$ROOT":/repo:ro -v "$VOL" -e VERSION="$(sh "$ROOT/scripts/version.sh")" pux-windows bash -c '
set -eu
mkdir -p /work/src && cd /repo
tar --exclude=./build --exclude="./build-*" --exclude=./extracted --exclude=./captures --exclude=./originals \
    --exclude=./audio --exclude=./.wine --exclude=./analysis --exclude=./.git -cf - . | tar -xf - -C /work/src
cmake -S /work/src -B /work/build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DPUX_BUNDLED_SDL=ON "-DPUX_VERSION=$VERSION" \
      -DCMAKE_SYSTEM_NAME=Windows -DCMAKE_C_COMPILER=x86_64-w64-mingw32-clang -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-clang++ \
      -DCMAKE_RC_COMPILER=x86_64-w64-mingw32-windres >/dev/null
ninja -C /work/build -k 0 | grep -E "error|FAILED" | head -40 || true
ninja -C /work/build | tail -1'
    ;;
  run)
    [ $# -ge 3 ] || { echo "usage: $0 run <game folder> <out folder> [VAR=value ...]" >&2; exit 2; }
    GAME=$(cd "$2" && pwd); mkdir -p "$3/settings"; OUT=$(cd "$3" && pwd); shift 3
    docker build -q --platform linux/amd64 -t pux-wine "$ROOT/tools/docker/wine" >/dev/null
    docker run --rm --platform linux/amd64 -v "$ROOT":/repo:ro -v "$GAME":/disc:ro -v "$OUT":/out -v pux-windows-x64:/work:ro pux-wine \
      env PUX_HIDDEN=1 'PUX_SETTINGS_DIR=Z:\out\settings' "$@" bash -c '
cd /out && xvfb-run -a -s "-screen 0 1024x768x24" /usr/lib/wine/wine64 /work/build/pux-game.exe "Z:\\disc" ${PUX_GAME_OPTIONS:-} > /out/out.txt 2>&1; r=$?
echo "pux-game.exe: exit $r"; exit $r'
    ;;
  shell)
    docker run --rm -it -v "$ROOT":/repo:ro -v "$VOL" pux-windows bash
    ;;
  *) echo "unknown: $what" >&2; exit 2 ;;
esac

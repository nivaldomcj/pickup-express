#!/bin/sh
# The native programs on Linux, in Docker (milestone 8.1.3): built with
# clang and Debian's SDL3, run without a screen (Xvfb and Mesa's software
# OpenGL). The build lives in a Docker volume per architecture
# (pux-linux-<arch>); the sources are copied in from the repo (mounted
# read-only), so the generated include lists are made inside.
#
#   tools/docker/linux.sh [-a arm64|amd64] [-c clang|gcc] build
#   tools/docker/linux.sh [-a arm64|amd64] [-c clang|gcc] run <game folder> <out folder> [VAR=value ...]
#       pux-game hidden on <game folder> (mounted read-only at /disc), with its
#       settings in <out folder>/settings and the given variables, e.g.
#       PUX_SCRIPT=/repo/tools/native/express-end.txt PUX_SHOT=200:/out/menu.ppm
#       (the repo is /repo, <out folder> is /out); its output in <out>/out.txt
#       PUX_GAME_OPTIONS: the game's options after the folder (e.g. "-language english",
#       PUE2, 10.5.8).
#   tools/docker/linux.sh [-a arm64|amd64] [-c clang|gcc] shell [docker run options]
#
# -c: the compiler, clang (clang 19, the default) or gcc (Debian's GCC, 14 in trixie;
# ROADMAP 10.11); a GCC build has its own volume (pux-linux-<arch>-gcc).
#
# amd64 on an arm64 Mac runs emulated (Docker Desktop: Rosetta or QEMU), slowly.
set -eu
ARCH=$(uname -m | sed 's/x86_64/amd64/; s/aarch64/arm64/')
CC_NAME=clang
while [ "${1:-}" = -a ] || [ "${1:-}" = -c ]; do
  if [ "$1" = -a ]; then ARCH=$2; else CC_NAME=$2; fi
  shift 2
done
case "$CC_NAME" in
  clang) SUFFIX="" COMPILERS="" ;;
  gcc) SUFFIX=-gcc COMPILERS="-e CC=gcc -e CXX=g++" ;;
  *) echo "-c: clang or gcc" >&2; exit 2 ;;
esac
[ $# -ge 1 ] || { echo "usage: $0 [-a arm64|amd64] [-c clang|gcc] build | run <game folder> <out folder> [VAR=value ...] | shell" >&2; exit 2; }
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
IMAGE=pux-linux-$ARCH
docker build -q --platform "linux/$ARCH" -t "$IMAGE" "$ROOT/tools/docker/linux" >/dev/null
VOL="pux-linux-$ARCH$SUFFIX:/work"
what=$1; shift
case "$what" in
  build)
    # The build's name from here: the container's copy has no .git.
    # shellcheck disable=SC2086
    docker run --rm --platform "linux/$ARCH" -v "$ROOT":/repo:ro -v "$VOL" $COMPILERS -e VERSION="$(sh "$ROOT/scripts/version.sh")" "$IMAGE" bash -c '
set -eu
mkdir -p /work/src && cd /repo
tar --exclude=./build --exclude="./build-*" --exclude=./extracted --exclude=./captures --exclude=./originals \
    --exclude=./audio --exclude=./.wine --exclude=./analysis --exclude=./.git -cf - . | tar -xf - -C /work/src
cmake -S /work/src -B /work/build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo "-DPUX_VERSION=$VERSION" >/dev/null
ninja -C /work/build | grep -E "error|FAILED" || true
ninja -C /work/build | tail -1'
    ;;
  run)
    [ $# -ge 2 ] || { echo "usage: $0 run <game folder> <out folder> [VAR=value ...]" >&2; exit 2; }
    GAME=$(cd "$1" && pwd); mkdir -p "$2/settings"; OUT=$(cd "$2" && pwd); shift 2
    docker run --rm --platform "linux/$ARCH" -v "$ROOT":/repo:ro -v "$GAME":/disc:ro -v "$OUT":/out -v "$VOL" "$IMAGE" \
      env PUX_HIDDEN=1 PUX_SETTINGS_DIR=/out/settings "$@" bash -c '
cd /out && xvfb-run -a -s "-screen 0 1024x768x24" /work/build/pux-game /disc ${PUX_GAME_OPTIONS:-} > /out/out.txt 2>&1; r=$?
echo "pux-game: exit $r"; exit $r'
    ;;
  shell)
    docker run --rm -it --platform "linux/$ARCH" -v "$ROOT":/repo:ro -v "$VOL" "$@" "$IMAGE" bash
    ;;
  *) echo "unknown: $what" >&2; exit 2 ;;
esac

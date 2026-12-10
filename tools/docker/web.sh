#!/bin/sh
# The web build (ROADMAP 10.7), in Docker: Emscripten 7.0.4 (tools/docker/web/Dockerfile),
# the CMake tree configured with emcmake (PUX_WEB). The build lives in the Docker volume
# pux-web; the sources are copied in from the repo (mounted read-only), as the Linux
# build does. What a browser or Node runs (plain files, no Windows binaries) is then
# copied out to build-web/ on the host (git-ignored).
#
#   tools/docker/web.sh build [target ...]     default: every target
#       WEB_FLAVOR=debug: a debug build (Emscripten's assertions, -O1, names) in its
#       own folders, the site's in build-web/site-debug
#   tools/docker/web.sh node <program> [args]  a check built for Node (NODERAWFS: the
#       host's files), with the repo at /repo and the host's paths under
#       /host (the repo's parent, read-only), e.g.
#       tools/docker/web.sh node pux-exe-data-check /host/pickup-express/extracted/.../disc
#       and a writable folder at /out (WEB_OUT, default build-web/node)
#   tools/docker/web.sh shell
set -eu
[ $# -ge 1 ] || { echo "usage: $0 build [target ...] | node <program> [args] | shell" >&2; exit 2; }
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
IMAGE=pux-web
docker build -q -t "$IMAGE" "$ROOT/tools/docker/web" >/dev/null
VOL="pux-web:/work"
what=$1; shift
case "$what" in
  build)
    mkdir -p "$ROOT/build-web"
    docker run --rm -v "$ROOT":/repo:ro -v "$VOL" -v "$ROOT/build-web":/out -e VERSION="$(sh "$ROOT/scripts/version.sh")" \
      -e FLAVOR="${WEB_FLAVOR:-release}" "$IMAGE" bash -c '
set -eu
mkdir -p /work/src && cd /repo
# The copy follows the repo: files gone from it go from the copy too.
rm -rf /work/src.new && mkdir -p /work/src.new
tar --exclude=./build --exclude="./build-*" --exclude=./extracted --exclude=./captures --exclude=./originals \
    --exclude=./audio --exclude=./.wine --exclude=./analysis --exclude=./.git --exclude=./private --exclude=./dist \
    -cf - . | tar -xf - -C /work/src.new
rsync -a --delete /work/src.new/ /work/src/ && rm -rf /work/src.new
if [ "$FLAVOR" = debug ]; then B=/work/build-debug; T="-DCMAKE_BUILD_TYPE=Debug -DPUX_WEB_DEBUG=ON"; SITE=site-debug
else B=/work/build; T=-DCMAKE_BUILD_TYPE=Release; SITE=site; fi
emcmake cmake -S /work/src -B $B -G Ninja $T "-DPUX_VERSION=$VERSION" >/dev/null
ninja -C $B "$@" 2>&1 | grep -E "error|FAILED|warning: (undefined|unresolved)" | head -80 || true
ninja -C $B "$@" | tail -1
# What runs outside the volume: the page and the game (site/), and the release programs.
if [ "$FLAVOR" = release ]; then
  cd $B && find . -maxdepth 1 -type f \( -name "*.js" -o -name "*.wasm" \) -exec cp {} /out/ \;
fi
if [ -d $B/site ]; then rm -rf /out/$SITE && cp -R $B/site /out/$SITE; fi' bash "$@"
    ;;
  node)
    [ $# -ge 1 ] || { echo "usage: $0 node <program> [args]" >&2; exit 2; }
    prog=$1; shift
    OUT=${WEB_OUT:-$ROOT/build-web/node}; mkdir -p "$OUT"
    docker run --rm -v "$ROOT":/repo:ro -v "$(dirname "$ROOT")":/host:ro -v "$OUT":/out -v "$VOL" "$IMAGE" node "/work/build/$prog.js" "$@"
    ;;
  shell)
    docker run --rm -it -v "$ROOT":/repo:ro -v "$VOL" "$IMAGE" bash
    ;;
  *) echo "unknown: $what" >&2; exit 2 ;;
esac

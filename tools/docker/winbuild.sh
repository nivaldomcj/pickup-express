#!/bin/sh
# Build the 32-bit Windows programs inside a Linux container and copy them
# straight to the XP VM, so they never land on this Mac's disk (where the
# antivirus blocks reading them; docs/game-port.md).
#
#   tools/docker/winbuild.sh <disc> <what...>
#     pxgame   src/pxgame/build.sh  -> C:\PickupRec\pxgame.dll
#     pxrec    src/pxrec/build.sh   -> C:\PickupRec\DINPUT.dll
#     pickup   src/pickup/build.sh  -> C:\PickupStandalone\Pickup.exe
#     check    build pxgame and pickup, upload nothing (link check)
#
# Needs Docker running. The sources are copied into the container (the repo is
# mounted read-only); the disc is mounted read-only; the VM credentials come
# from .vm/ as for tools/vm/xp.sh.
set -eu
[ $# -ge 2 ] || { echo "usage: $0 <disc> pxgame|pxrec|pickup|check ..." >&2; exit 2; }
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
DISC=$(cd "$1" && pwd); shift
docker build -q -t pux-winbuild "$ROOT/tools/docker" >/dev/null
docker run --rm -v "$ROOT":/repo:ro -v "$DISC":/disc:ro pux-winbuild bash -c '
set -eu
rsync -a --exclude "/build*/" --exclude /extracted --exclude /captures --exclude /originals --exclude /audio \
      --exclude /.wine --exclude /analysis --exclude /.git /repo/ /work/
cd /work
put() { tools/vm/xp.sh put "$1" "$2" && echo "uploaded $(basename "$1") -> $2"; }
for what in "$@"; do
  case "$what" in
    pxgame) OUT=/work/out/pxgame src/pxgame/build.sh /disc | tail -1; put /work/out/pxgame/pxgame.dll /C/PickupRec/ ;;
    pxrec)  src/pxrec/build.sh | tail -1; put build-pxrec/DINPUT.dll /C/PickupRec/ ;;
    pickup) src/pickup/build.sh /disc | tail -1; tools/vm/xp.sh "if not exist C:\\PickupStandalone mkdir C:\\PickupStandalone" >/dev/null; put build-pickup/Pickup.exe /C/PickupStandalone/ ;;
    check)  OUT=/work/out/pxgame src/pxgame/build.sh /disc | tail -1; src/pickup/build.sh /disc | tail -1 ;;
    *) echo "unknown: $what" >&2; exit 2 ;;
  esac
done
' sh "$@"

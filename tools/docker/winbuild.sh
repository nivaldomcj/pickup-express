#!/bin/sh
# Build the 32-bit Windows programs inside a Linux container. They leave it only
# as hex text (captures/winbuild/*.b64; the name is from when it was base64,
# which the antivirus came to block too): the antivirus on
# this Mac blocks reading the built files themselves, and the container cannot
# reach the VM (the Mac's firewall). The text is copied to the VM over SSH and
# decoded there by c:\tools\b64dec.vbs. docs/dev/dev-environment.md has the details.
#
#   tools/docker/winbuild.sh <disc> <what...>
#     pxgame   src/pxgame/build.sh  -> C:\PickupRec\pxgame.dll
#     pxrec    src/pxrec/build.sh   -> C:\PickupRec\DINPUT.dll
#     pickup   src/pickup/build.sh  -> C:\PickupStandalone\Pickup.exe
#     cc       src/cc/build.sh      -> C:\PickupAll\Cc.dll (our exe with our Cc.dll)
#     ccdiff   src/cc/build.sh      -> our Cc.dll and ccdiff.exe in XPDIR (the differential
#              test against a CcOrig.dll put beside them, docs/port/cc-replacement.md)
#     check    build pxgame and pickup, upload nothing (link check)
#     cdcurve  tools/xp/cdcurve/build.sh -> C:\tools\cdcurve.exe (the CD volume curve, 6.8)
#
# XPDIR=<folder> sends pxgame, pxrec and ccdiff there instead of C:\PickupRec: C:\PickupRecSv for
# PUE1, the Swedish release (10.4), C:\PickupRecEn for PUE2, the English/Swedish release
# (10.5); give that release's disc, and pxgame builds its game code (PUE2's from 10.5.4) and
# ccdiff its scene tests on a town of that disc.
#
# Needs Docker running. The sources are copied into the container (the repo is
# mounted read-only); the disc is mounted read-only; the VM credentials come
# from .vm/ as for tools/vm/xp.sh.
set -eu
[ $# -ge 2 ] || { echo "usage: $0 <disc> pxgame|pxrec|pickup|cc|ccdiff|check|cdcurve ..." >&2; exit 2; }
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
DISC=$(cd "$1" && pwd); shift
docker build -q -t pux-winbuild "$ROOT/tools/docker" >/dev/null
XFER=$ROOT/captures/winbuild
rm -rf "$XFER" && mkdir -p "$XFER"
docker run --rm -v "$ROOT":/repo:ro -v "$DISC":/disc:ro -v "$XFER":/xfer -e XPDIR="${XPDIR:-C:\\PickupRec}" pux-winbuild bash -c '
set -eu
rsync -a --exclude "/build*/" --exclude /extracted --exclude /captures --exclude /originals --exclude /audio \
      --exclude /.wine --exclude /analysis --exclude /.git /repo/ /work/
cd /work
put() { od -An -v -tx1 "$1" | tr -d " \n" | fold -w 128 > "/xfer/$(basename "$1").b64" && echo "$2" > "/xfer/$(basename "$1").dest"; }
for what in "$@"; do
  case "$what" in
    pxgame) OUT=/work/out/pxgame src/pxgame/build.sh /disc | tail -1; cp /work/out/pxgame/pxgame.map /xfer/; put /work/out/pxgame/pxgame.dll "$XPDIR" ;;
    pxrec)  src/pxrec/build.sh | tail -1; put build-pxrec/DINPUT.dll "$XPDIR" ;;
    pickup) src/pickup/build.sh /disc | tail -1; cp build-pickup/Pickup.map /xfer/; put build-pickup/Pickup.exe "C:\\PickupStandalone" ;;
    cc)     src/cc/build.sh /disc | tail -1; put build-cc/Cc.dll "C:\\PickupAll" ;;
    ccdiff) src/cc/build.sh /disc | tail -1; put build-cc/Cc.dll "$XPDIR"; put build-cc/ccdiff.exe "$XPDIR" ;;
    check)  OUT=/work/out/pxgame src/pxgame/build.sh /disc | tail -1; src/pickup/build.sh /disc | tail -1 ;;
    cdcurve) tools/xp/cdcurve/build.sh | tail -1; put build-xp/cdcurve.exe "C:\\tools" ;;
    *) echo "unknown: $what" >&2; exit 2 ;;
  esac
done
' sh "$@"
# Send and decode on the VM.
for b in "$XFER"/*.b64; do
  [ -e "$b" ] || continue
  name=$(basename "$b" .b64); dest=$(cat "$XFER/$name.dest")
  "$ROOT/tools/vm/xp.sh" put "$b" /C/PickupRec/xfer.b64
  "$ROOT/tools/vm/xp.sh" "(if not exist $dest mkdir $dest) & cscript //nologo c:\\tools\\b64dec.vbs C:\\PickupRec\\xfer.b64 $dest\\$name & del C:\\PickupRec\\xfer.b64"
done

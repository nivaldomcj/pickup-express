#!/bin/sh
# Two hidden pux-game on this machine (milestone 7.5): a host script, then a client script
# 5 s later (default net-host and net-client, in tools/native), each in its own folder
# under <out> with its own settings, PUX_NETLOG=1 (pux-net.log) and screenshots.
#   tools/native/net-session.sh <game folder> <out folder> [host script] [client script]
set -eu
[ $# -ge 2 ] || { echo "usage: $0 <game folder> <out folder> [host script] [client script]" >&2; exit 2; }
HOST=${3:-net-host}
CLIENT=${4:-net-client}
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
GAME=$(cd "$1" && pwd)
mkdir -p "$2/host/settings" "$2/client/settings"
OUT=$(cd "$2" && pwd)
run() {  # <side> <script> <shots>
  cd "$OUT/$1"
  PUX_HIDDEN=1 PUX_NETLOG=1 PUX_SETTINGS_DIR="$OUT/$1/settings" PUX_SCRIPT="$ROOT/tools/native/$2.txt" \
    PUX_SHOT="$3" "$ROOT/build/pux-game" "$GAME" > "$OUT/$1/out.txt" 2>&1
  echo "$1: exit $?" >> "$OUT/status.txt"
}
: > "$OUT/status.txt"
run host "$HOST" "700:$OUT/host/lobby.ppm,2400:$OUT/host/joined.ppm,3200:$OUT/host/later.ppm,4000:$OUT/host/race.ppm,11500:$OUT/host/bonus.ppm,12300:$OUT/host/after.ppm,13600:$OUT/host/left.ppm" &
sleep 5
run client "$CLIENT" "450:$OUT/client/list.ppm,1800:$OUT/client/lobby.ppm,3200:$OUT/client/later.ppm,4000:$OUT/client/race.ppm,11300:$OUT/client/bonus.ppm,11800:$OUT/client/after.ppm,12800:$OUT/client/left.ppm" &
wait

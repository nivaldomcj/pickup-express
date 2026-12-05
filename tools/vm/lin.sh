#!/bin/bash
# Run a shell command line on a Linux test VM over SSH (8.6.4).
#   tools/vm/lin.sh <vm> '<command>'
#   tools/vm/lin.sh <vm> put <local files...> <remote dir or path>
#   tools/vm/lin.sh <vm> get <remote path> <local dir>
# <vm>: x64debian (Debian 13 amd64 on the Windows 11 laptop, bridged) or arm64debian (Debian 13
# arm64 in VMware Fusion on the Mac). Key auth with .vm/test_ed25519 (the Mac's key
# for the test machines); host keys pinned in .vm/known_hosts. docs/dev-environment.md.
set -euo pipefail
repo="$(cd "$(dirname "$0")/../.." && pwd)"
state="$repo/.vm"
case "${1:-}" in
  x64debian)   host=<x64debian-ip> ;;
  arm64debian) host=<arm64debian-ip> ;;
  *) echo "usage: $0 x64debian|arm64debian '<command>' | put <files...> <dest> | get <src> <dir>" >&2; exit 2 ;;
esac
shift
user="${LIN_USER:-<user>}"
mkdir -p /tmp/pux-ssh && chmod 700 /tmp/pux-ssh   # ControlPath must stay < 104 bytes

opts=(-i "$state/test_ed25519" -o IdentitiesOnly=yes -o IdentityAgent=none -o BatchMode=yes
      -o "UserKnownHostsFile=$state/known_hosts" -o StrictHostKeyChecking=yes
      -o ControlMaster=auto -o "ControlPath=/tmp/pux-ssh/%C" -o ControlPersist=30m
      -o ServerAliveInterval=30 -o LogLevel=ERROR)

case "${1:-}" in
  put) shift; dest="${@: -1}"; set -- "${@:1:$(($#-1))}"
       exec scp -q "${opts[@]}" "$@" "$user@$host:$dest" ;;
  get) exec scp -q "${opts[@]}" "$user@$host:$2" "$3" ;;
  "")  echo "usage: $0 <vm> '<command>' | put <files...> <dest> | get <src> <dir>" >&2; exit 2 ;;
  *)   exec ssh "${opts[@]}" "$user@$host" "$@" ;;
esac

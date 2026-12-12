#!/bin/bash
# Run a PowerShell command line on the Windows 11 laptop itself over OpenSSH (8.3.3).
#   tools/vm/win.sh 'Get-ChildItem D:\PickupExpressTest'
#   tools/vm/win.sh put <local files...> <remote dir or path, e.g. D:/PickupExpressTest/>
#   tools/vm/win.sh get <remote path, e.g. D:/x/install.log> <local dir>
#
# State lives in <repo>/.vm/ (git-ignored):
#   test_ed25519  the Mac's key, listed in the Windows 11 laptop's administrators_authorized_keys
#   known_hosts   pinned host key of the Windows 11 laptop's OpenSSH server
#   config        WIN_HOST, WIN_USER
# The session is the user's admin account, elevated, with PowerShell 5.1 as its shell
# (docs/dev/vm-ground-truth.md). Settings can be overridden with WIN_HOST / WIN_USER.
set -euo pipefail
repo="$(cd "$(dirname "$0")/../.." && pwd)"
state="$repo/.vm"
env_host="${WIN_HOST:-}" env_user="${WIN_USER:-}"   # given on the command line: they win
[ -f "$state/config" ] && . "$state/config"   # the machines' addresses and accounts (git-ignored)
host="${env_host:-${WIN_HOST:?set WIN_HOST in .vm/config}}" user="${env_user:-${WIN_USER:?set WIN_USER in .vm/config}}"

[ -r "$state/test_ed25519" ] || { echo "missing $state/test_ed25519" >&2; exit 2; }
mkdir -p /tmp/pux-ssh && chmod 700 /tmp/pux-ssh   # ControlPath must stay < 104 bytes

opts=(-i "$state/test_ed25519" -o IdentitiesOnly=yes -o IdentityAgent=none -o BatchMode=yes
      -o "UserKnownHostsFile=$state/known_hosts" -o StrictHostKeyChecking=yes
      -o ControlMaster=auto -o "ControlPath=/tmp/pux-ssh/%C" -o ControlPersist=30m
      -o ServerAliveInterval=30 -o LogLevel=ERROR)

case "${1:-}" in
  put) shift; dest="${@: -1}"; set -- "${@:1:$(($#-1))}"
       exec scp -q "${opts[@]}" "$@" "$user@$host:$dest" ;;
  get) exec scp -q "${opts[@]}" "$user@$host:$2" "$3" ;;
  "")  echo "usage: $0 '<PowerShell command>' | put <files...> <dest> | get <src> <dir>" >&2; exit 2 ;;
  *)   exec ssh "${opts[@]}" "$user@$host" "$@" ;;
esac

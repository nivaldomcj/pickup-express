#!/bin/bash
# Run a cmd.exe command line on the XP VM over SSH.
#   tools/vm/xp.sh 'dir c:\tools'
#   tools/vm/xp.sh put <local files...> <remote dir or path, e.g. /C/tools/>
#   tools/vm/xp.sh get <remote path, e.g. /C/snap/x.csv> <local dir>
#
# State lives in <repo>/.vm/ (git-ignored):
#   askpass      script that prints the VM account password (chmod 700)
#   known_hosts  pinned host key of the VM's Bitvise SSH Server
#   config       XP_HOST (the VMware host's address), XP_USER, optional XP_PORT
# Settings can be overridden with XP_HOST / XP_PORT / XP_USER.
set -euo pipefail
repo="$(cd "$(dirname "$0")/../.." && pwd)"
state="$repo/.vm"
[ -f "$state/config" ] && . "$state/config"   # the machines' addresses and accounts (git-ignored)
host="${XP_HOST:?set XP_HOST in .vm/config}" port="${XP_PORT:-2222}" user="${XP_USER:?set XP_USER in .vm/config}"

[ -x "$state/askpass" ] || { echo "missing $state/askpass (prints the VM password)" >&2; exit 2; }
mkdir -p /tmp/pux-ssh && chmod 700 /tmp/pux-ssh   # ControlPath must stay < 104 bytes
export SSH_ASKPASS="$state/askpass" SSH_ASKPASS_REQUIRE=force

opts=(-o "UserKnownHostsFile=$state/known_hosts" -o StrictHostKeyChecking=accept-new
      -o ControlMaster=auto -o "ControlPath=/tmp/pux-ssh/%C" -o ControlPersist=30m
      -o ServerAliveInterval=30 -o LogLevel=ERROR
      -o PubkeyAuthentication=no -o IdentitiesOnly=yes -o IdentityAgent=none
      -o PreferredAuthentications=password,keyboard-interactive)

case "${1:-}" in
  put) shift; dest="${@: -1}"; set -- "${@:1:$(($#-1))}"
       exec scp -q -P "$port" "${opts[@]}" "$@" "$user@$host:$dest" ;;
  get) exec scp -q -P "$port" "${opts[@]}" "$user@$host:$2" "$3" ;;
  "")  echo "usage: $0 '<command>' | put <files...> <dest> | get <src> <dir>" >&2; exit 2 ;;
  *)   exec ssh -p "$port" "${opts[@]}" "$user@$host" "$@" ;;
esac

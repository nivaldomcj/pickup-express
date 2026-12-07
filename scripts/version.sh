#!/bin/sh
# The build's name for the shell scripts (docs/project/versioning.md, ROADMAP 10.3), as
# cmake/version.cmake makes it: PUX_VERSION when set, else `git describe --tags
# --dirty` in a clone, else .git-archival.txt (a ZIP from GitHub), else "unknown".
#
#   scripts/version.sh            v0.1.0-14-gabc1234
#   scripts/version.sh deb        0.1.0+14.gabc1234   (dpkg: + sorts after the tag's 0.1.0)
#   scripts/version.sh rpm        0.1.0^14.gabc1234   (rpm 4.15+: ^ sorts after it too)
#   scripts/version.sh plain      0.1.0               (the tag's numbers; 0.0.0 without one)
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
name=${PUX_VERSION:-}
if [ -z "$name" ] && [ -e "$ROOT/.git" ] && command -v git >/dev/null 2>&1; then
  name=$(git -C "$ROOT" describe --tags --match 'v[0-9]*' --dirty --always 2>/dev/null) || name=
fi
if [ -z "$name" ] && [ -f "$ROOT/.git-archival.txt" ]; then
  name=$(sed -n 's/^describe: \([^$ ]*\)$/\1/p' "$ROOT/.git-archival.txt")
fi
[ -n "$name" ] || name=unknown
case "$name" in *[!A-Za-z0-9._+-]*) echo "not a build name: $name" >&2; exit 1 ;; esac

# v0.1.0-14-gabc1234-dirty: the tag's numbers 0.1.0, then 14.gabc1234.dirty; a
# name without a tag (a hash, "unknown") is 0.0.0 with the name after it.
case "$name" in
  v[0-9]*.[0-9]*.[0-9]*) plain=${name#v}; plain=${plain%%-*}; rest=${name#v"$plain"}; rest=${rest#-} ;;
  *) plain=0.0.0; rest=$name ;;
esac
rest=$(printf '%s' "$rest" | tr - .)
case "${1:-}" in
  '') echo "$name" ;;
  plain) echo "$plain" ;;
  deb) echo "$plain${rest:++$rest}" ;;
  rpm) echo "$plain${rest:+^$rest}" ;;
  *) echo "usage: $0 [deb|rpm|plain]" >&2; exit 2 ;;
esac

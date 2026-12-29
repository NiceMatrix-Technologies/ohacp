#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
# The only way to change a version: bumps the patch of one series by 1 in all of its version files.
#
#   tools/version/bump_version.sh [<series>] [--line X.Y]
#
# <series> is required when tools/version/series.conf lists more than one. --line X.Y changes the
# first two digits (explicit human instruction only); the patch still goes +1.
# Normally the pre-commit hook runs this for you (tools/version/install_hooks.sh). By hand: git add the
# printed files; the hooks then add the tag to the message and tag the commit.
set -euo pipefail
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)

cd "$(git rev-parse --show-toplevel)"
. "$here/version_lib.sh"

series="" line=""
while [ $# -gt 0 ]; do
  case "$1" in
    --line) line="${2:?--line needs X.Y}"; shift 2 ;;
    -h|--help) sed -n '4,11p' "$0"; exit 0 ;;
    *) series="$1"; shift ;;
  esac
done

names=$(vl_series | awk '{print $1}')
if [ -z "$series" ]; then
  [ "$(echo "$names" | wc -l)" -eq 1 ] || { echo "Series required: $(echo $names)" >&2; exit 2; }
  series="$names"
fi
echo "$names" | grep -qx "$series" || { echo "Unknown series '$series' (have: $(echo $names))" >&2; exit 2; }
if [ -n "$line" ] && ! echo "$line" | grep -Eq '^[0-9]+\.[0-9]+$'; then
  echo "--line must be X.Y" >&2; exit 2
fi

pubspecs=$(vl_field "$series" 3-)
first=$(echo "$pubspecs" | awk '{print $1}')
cur=$(vl_version_at worktree "$first")
[ -n "$cur" ] || { echo "No version in $first" >&2; exit 1; }
for p in $pubspecs; do
  [ "$(vl_version_at worktree "$p")" = "$cur" ] || { echo "Out of sync: $p differs from $first ($cur)" >&2; exit 1; }
done

patch=${cur##*.}
new="${line:-${cur%.*}}.$((patch + 1))"
for p in $pubspecs; do
  # Portable in-place edit (GNU and BSD sed differ on -i).
  sed -E "s/^version:[[:space:]]*[0-9]+\.[0-9]+\.[0-9]+[^[:space:]]*/version: $new/" "$p" > "$p.tmp"
  mv "$p.tmp" "$p"
done

tag="$(vl_field "$series" 2)$new"
echo "$series: $cur -> $new"
echo "git add $pubspecs"
echo "Tag: $tag (the version hooks add it to the commit message and tag the commit)"
echo "Without the hooks: name $tag in the message, then git tag -a $tag -m $tag and push it."

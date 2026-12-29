#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
# DCO check: every non-merge commit in <base>..<head> must carry a Signed-off-by trailer
# matching its author (git commit -s). Usage: tools/ci/check_dco.sh <base> <head>
set -euo pipefail
base="${1:?base commit required}" head="${2:?head commit required}"

bad=0
for c in $(git rev-list --no-merges "$base..$head"); do
  author=$(git log -1 --format='%an <%ae>' "$c")
  if ! git log -1 --format='%(trailers:key=Signed-off-by,valueonly)' "$c" | grep -qxF "$author"; then
    echo "✗ $(git log -1 --format='%h %s' "$c")"
    echo "    needs: Signed-off-by: $author"
    bad=$((bad + 1))
  fi
done

if [ "$bad" -gt 0 ]; then
  echo "$bad commit(s) without a matching Signed-off-by. Sign off with: git commit -s (or git rebase --signoff $base)."
  echo "See CONTRIBUTING.md (Developer Certificate of Origin)."
  exit 1
fi
echo "DCO OK"

#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
# post-commit: keeps the index in sync with the bumped version files. Commits are not tagged; release
# tags (<tag-prefix><version>) are created by hand after a confirmed release (ADR-0006).
set -euo pipefail
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)

cd "$(git rev-parse --show-toplevel)"
. "$here/version_lib.sh"

vl_in_sequencer && exit 0
[ -f "$VL_CONF" ] || exit 0

# `git commit <paths>` commits from a temporary index, so the bumped pubspecs reach HEAD but the real
# index keeps the old ones. Re-sync a pubspec whose working copy already matches HEAD.
for p in $(for n in $(vl_series | awk '{print $1}'); do vl_field "$n" 3-; done); do
  git diff --quiet HEAD -- "$p" 2>/dev/null && ! git diff --cached --quiet HEAD -- "$p" 2>/dev/null \
    && git reset -q -- "$p"
done

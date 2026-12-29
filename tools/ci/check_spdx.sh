#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
# Fails when a tracked source file lacks an "SPDX-License-Identifier: Apache-2.0" line in its first 5 lines,
# or when any other tracked file names a different license there (phone-side code does not belong in this
# repository, ADR-0016). Header required: *.c *.h *.m *.sh *.cmake *.py CMakeLists.txt .githooks/*
# .github/workflows/* *.dart. third_party/, generated files and the exported example design are exempt.
set -euo pipefail
cd "$(git rev-parse --show-toplevel)"

bad=0
while IFS= read -r f; do
  case "$f" in third_party/*|tools/openanc-designer/app/macos/*|tools/openanc-designer/app/windows/*|tools/openanc-designer/app/assets/example/*|*.g.dart) continue ;; esac
  line=$(head -n 5 "$f" | LC_ALL=C grep -a -m 1 'SPDX-License-Identifier:' || true)
  case "$line" in
    *'SPDX-License-Identifier: Apache-2.0'*) continue ;;
    ?*) echo "wrong license: $f"; bad=$((bad + 1)); continue ;;
  esac
  case "$f" in
    *.c|*.h|*.m|*.sh|*.cmake|*.py|*.dart|*CMakeLists.txt|.githooks/*|.github/workflows/*)
      echo "missing SPDX header: $f"; bad=$((bad + 1)) ;;
  esac
done < <(git ls-files)

[ "$bad" -eq 0 ] || { echo "$bad file(s) with a missing or wrong SPDX header (see CONTRIBUTING.md)"; exit 1; }
echo "SPDX headers OK"

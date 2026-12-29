#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
#
# Installs what windows.sh built for this user, starts the app, measures with its programs, and removes it again.
# For Git Bash. Usage: check_windows.sh FOLDER
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
work="$(mktemp -d)"; trap 'rm -rf "$work"' EXIT
dir="$work/OpenANC Designer"
MSYS2_ARG_CONV_EXCL='*' "$(ls "$1"/OpenANC-Designer-*-windows-x64.exe)" /VERYSILENT /SUPPRESSMSGBOXES /NORESTART "/DIR=$(cygpath -w "$dir")"
for f in openanc_designer.exe msvcp140.dll vcruntime140_1.dll licenses/NOTICE.txt licenses/python.txt; do
  [ -s "$dir/$f" ] || { echo "not installed: $f"; exit 1; }
done
"$dir/openanc_designer.exe" &
for try in $(seq 1 30); do
  sleep 2
  title="$(powershell -NoProfile -Command '(Get-Process openanc_designer | Where-Object Responding).MainWindowTitle' | tr -d '\r')"
  [ "$title" != "OpenANC Designer" ] || break
  [ "$try" -lt 30 ] || { echo "the app shows no window"; exit 1; }
done
echo "the installed app has started"
MSYS2_ARG_CONV_EXCL='*' taskkill /F /IM openanc_designer.exe >/dev/null
"${PYTHON:-python3}" "$here/check_programs.py" "$dir/programs"
MSYS2_ARG_CONV_EXCL='*' "$dir/unins000.exe" /VERYSILENT /SUPPRESSMSGBOXES /NORESTART
for try in $(seq 1 30); do        # it goes on in a copy of itself
  [ -e "$dir" ] || { echo "installed, started, measured, removed"; exit 0; }
  sleep 2
done
echo "left behind:"; find "$dir" | head; exit 1

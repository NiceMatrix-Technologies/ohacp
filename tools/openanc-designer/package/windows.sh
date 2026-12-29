#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
#
# The desktop app for Windows as an installer, FOLDER/OpenANC-Designer-<version>-windows-x64.exe. For Git Bash; needs
# what programs.sh needs, Flutter (.fvmrc), Visual Studio with C++ and Inno Setup 6.
# Usage: windows.sh FOLDER
set -euo pipefail
mkdir -p "${1:?folder}"; out="$(cd "$1" && pwd)"
here="$(cd "$(dirname "$0")" && pwd)"
version="$(sed -n 's/^version: *//p' "$here/../../../version.yaml")"
work="$(mktemp -d)"; trap 'rm -rf "$work"' EXIT

"$here/programs.sh" "$work/programs"
cd "$here/../app"
flutter pub get >/dev/null
flutter build windows --release --build-name="$version" --build-number=0
app="$work/app"; cp -R build/windows/x64/runner/Release "$app"
"${PYTHON:-python3}" "$here/third_party.py" "$app/data/flutter_assets/NOTICES.Z" "$work/programs/licenses"
mv "$work/programs/licenses" "$app/licenses"
mv "$work/programs" "$app/programs"

compiler="$(command -v iscc || echo "/c/Program Files (x86)/Inno Setup 6/ISCC.exe")"
MSYS2_ARG_CONV_EXCL='/D;/O;/Q' "$compiler" /Q "/DVersion=$version" "/DApp=$(cygpath -w "$app")" "/O$(cygpath -w "$out")" \
  "$(cygpath -w "$here/windows.iss")"
ls "$out/OpenANC-Designer-$version-windows-x64.exe"

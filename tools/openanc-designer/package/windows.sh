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

# Inno Setup does not come with Chinese; this is the translation in its own repository.
curl -sfL --retry 3 -o "$work/zh.isl" \
  https://raw.githubusercontent.com/jrsoftware/issrc/is-6_7_1/Files/Languages/Unofficial/ChineseSimplified.isl
echo "7d544b9bb1d142cfa11f2e5d3cc8abe2e55f8e066c5124e3772675aa236e1278  $work/zh.isl" | sha256sum -c --quiet
compiler="$(command -v iscc || echo "/c/Program Files (x86)/Inno Setup 6/ISCC.exe")"
MSYS2_ARG_CONV_EXCL='/D;/O;/Q' "$compiler" /Q "/DVersion=$version" "/DApp=$(cygpath -w "$app")" "/DChinese=$(cygpath -w "$work/zh.isl")" \
  "/O$(cygpath -w "$out")" \
  "$(cygpath -w "$here/windows.iss")"
ls "$out/OpenANC-Designer-$version-windows-x64.exe"

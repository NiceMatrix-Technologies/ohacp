#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
#
# Builds the programs that are delivered with the desktop app (app/lib/src/device/programs.dart) into FOLDER:
#   oad-device/          device/oad_device.py with Python and its Bluetooth client
#   simulated-earphone   the simulated earphone of the example project
#   licenses/            the licenses of what is in oad-device/
# Runs on macOS and Windows (Git Bash with MinGW gcc). Needs CMake, a C compiler and Python 3.14; the Python of
# python.org gives a program for Intel and Apple processors. PYTHON names another python3.
# Usage: programs.sh FOLDER
set -euo pipefail
mkdir -p "${1:?folder}"; out="$(cd "$1" && pwd)"
here="$(cd "$(dirname "$0")" && pwd)"; root="$(cd "$here/../../.." && pwd)"
work="$(mktemp -d)"; trap 'rm -rf "$work"' EXIT
rm -rf "$out/oad-device" "$out/licenses" "$out"/simulated-earphone*

flags=(-DCMAKE_BUILD_TYPE=Release)
case "$(uname)" in
  Darwin) flags+=("-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=12.0) ;;
  # MinGW's own math.h warns about float conversions in isfinite().
  *) flags+=(-G "MinGW Makefiles" -DCMAKE_C_COMPILER=gcc -DCMAKE_EXE_LINKER_FLAGS=-static -DOHACP_WERROR=OFF) ;;
esac
cmake -S "$root" -B "$work/c" "${flags[@]}" >/dev/null
cmake --build "$work/c" --parallel "$(getconf _NPROCESSORS_ONLN 2>/dev/null || nproc)" --target ohacp-periph-pipe-anc >/dev/null
earphone="$(find "$work/c" -type f \( -name ohacp-periph-pipe-anc -o -name ohacp-periph-pipe-anc.exe \) | head -1)"
case "$earphone" in *.exe) cp "$earphone" "$out/simulated-earphone.exe" ;; *) cp "$earphone" "$out/simulated-earphone" ;; esac

"${PYTHON:-python3}" -m venv "$work/v"
python="$work/v/bin/python"; [ -x "$python" ] || python="$work/v/Scripts/python.exe"
"$python" -m pip install -q --disable-pip-version-check --require-hashes --only-binary :all: -r "$here/requirements.txt"
PYINSTALLER_CONFIG_DIR="$work/config" "$python" -m PyInstaller --noconfirm --log-level WARN \
  --distpath "$out" --workpath "$work/p" "$here/programs.spec"
"$python" "$here/licenses.py" "$out/licenses"
"$python" "$here/check_programs.py" "$out"

#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
#
# Runs the app from this repository on macOS. Needs Flutter (.fvmrc), CMake, a C compiler and Python 3; for a real
# earphone also `pip install bleak`. Usage: run.sh [PROJECT]
set -euo pipefail
cd "$(dirname "$0")/.."
root="$(cd ../../.. && pwd)"; programs="$PWD/build/programs"
cmake -S "$root" -B build/simulated -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build build/simulated --parallel "$(getconf _NPROCESSORS_ONLN)" --target ohacp-periph-pipe-anc >/dev/null
tool/programs.sh "$programs" "$(find build/simulated -name ohacp-periph-pipe-anc -type f | head -1)"
flutter pub get >/dev/null
dart run slang >/dev/null
[ $# = 0 ] || export OAD_PROJECT="$1"
OAD_PROGRAMS="$programs" flutter run -d macos

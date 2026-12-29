#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
#
# Analyzes and tests the app, with a simulated earphone built from this repository. Needs Flutter (.fvmrc), CMake and a C compiler. SHOTS=<folder> also saves the pages as PNG.
set -euo pipefail
cd "$(dirname "$0")/.."
root="$(cd ../../.. && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
cmake -S "$root" -B "$work/build" -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build "$work/build" --parallel "$(getconf _NPROCESSORS_ONLN)" --target ohacp-periph-pipe-anc >/dev/null
earphone="$(find "$work/build" -name ohacp-periph-pipe-anc -type f | head -1)"
"$root/tools/openanc-designer/app/tool/programs.sh" "$work/programs" "$earphone"
export OAD_PROGRAMS="$work/programs"
export OAD_TEST_DEVICE="python3|$root/tools/openanc-designer/device/oad_device.py|--pipe|$earphone --quiet --seed 5 --spool-bytes 65000 --flash-kib 4096"
flutter pub get
dart run slang
flutter analyze
flutter test "$@"

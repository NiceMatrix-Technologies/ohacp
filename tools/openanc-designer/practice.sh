#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
#
# Practises all four steps without hardware: opens a copy of app/assets/example/ in the desktop app, connected to a simulated
# earphone (app/assets/guide/, section 6). Needs Flutter (.fvmrc), CMake, a C compiler and Python 3.
# Usage: practice.sh [FOLDER], where the copy goes; one that is there already is opened again.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
folder="${1:-$HOME/OpenANC practice}"
build="$here/app/build/practice"
[ -d "$folder" ] || cp -R "$here/app/assets/example" "$folder"
cmake -S "$here/../.." -B "$build" -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build "$build" --parallel "$(getconf _NPROCESSORS_ONLN)" --target ohacp-periph-pipe-anc >/dev/null
earphone="$(find "$build" -name 'ohacp-periph-pipe-anc*' -type f -perm -u+x | head -1)"
cat > "$build/earphone.sh" <<END
#!/bin/sh
exec python3 "$here/device/oad_device.py" --practice --pipe "'$earphone' --quiet --spool-bytes 65000 --flash-kib 8192 --state '$build/earphone.bin'" "\$@"
END
chmod +x "$build/earphone.sh"
cd "$here/app"
flutter pub get >/dev/null
dart run slang >/dev/null
OAD_DEVICE="$build/earphone.sh" OAD_PROJECT="$folder" flutter run -d "$(uname | sed 's/Darwin/macos/')"

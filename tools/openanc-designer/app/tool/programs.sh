#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
#
# During development, the programs that ../../package/programs.sh builds for the installed app: here the helper is
# started from its Python sources. For OAD_PROGRAMS. Usage: programs.sh FOLDER SIMULATED_EARPHONE
set -euo pipefail
helper="$(cd "$(dirname "$0")/../../device" && pwd)/oad_device.py"
mkdir -p "$1/oad-device"
cp "$2" "$1/simulated-earphone"
printf '#!/bin/sh\nexec python3 "%s" "$@"\n' "$helper" > "$1/oad-device/oad-device"
chmod +x "$1/oad-device/oad-device"

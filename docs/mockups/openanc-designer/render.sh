#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
#
# Renders the mockups to PNG with headless Chrome (macOS path by default; set
# CHROME, and CHROME_FLAGS=--no-sandbox when running as root on Linux).
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
chrome="${CHROME:-/Applications/Google Chrome.app/Contents/MacOS/Google Chrome}"
render() { # name height
  "$chrome" ${CHROME_FLAGS:-} --headless=new --disable-gpu --hide-scrollbars --force-device-scale-factor=2 \
    --window-size=2464,"$2" --screenshot="$here/$1.png" "file://$here/$1.html"
}
render mockup 1700
render mockup-more 3330
render mockup-verify 1700
render mockup-advice 2030
render mockup-sound 3140
"$chrome" ${CHROME_FLAGS:-} --headless=new --disable-gpu --hide-scrollbars --force-device-scale-factor=2 \
  --window-size=1232,1375 --screenshot="$here/mockup-install.png" "file://$here/mockup-install.html"

#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
#
# After a change of icon.svg: writes the icon files of the macOS and Windows projects. Needs rsvg-convert and
# ImageMagick. Windows icons have less space around them than those of macOS.
set -euo pipefail
cd "$(dirname "$0")"
work="$(mktemp -d)"; trap 'rm -rf "$work"' EXIT
for size in 16 32 64 128 256 512 1024; do
  rsvg-convert -w "$size" icon.svg -o "../app/macos/Runner/Assets.xcassets/AppIcon.appiconset/app_icon_$size.png"
done
sed 's/viewBox="0 0 1024 1024"/viewBox="84 84 856 856"/' icon.svg > "$work/windows.svg"
images=()
for size in 16 20 24 32 40 48 64 128 256; do
  rsvg-convert -w "$size" "$work/windows.svg" -o "$work/$size.png"; images+=("$work/$size.png")
done
convert "${images[@]}" ../app/windows/runner/resources/app_icon.ico

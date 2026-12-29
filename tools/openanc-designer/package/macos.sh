#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
#
# The desktop app for macOS as a disk image, FOLDER/OpenANC-Designer-<version>-macos.dmg. Needs what programs.sh
# needs, Flutter (.fvmrc) and Xcode.
#   SIGN_ID         a "Developer ID Application" identity; without it the app is signed for this computer only and
#                   macOS asks other users to allow it in the system settings
#   NOTARY          with SIGN_ID, to have Apple notarize the image: the arguments of `xcrun notarytool` that name the
#                   account, "--keychain-profile NAME" or "--key FILE --key-id ID --issuer ID"
#   APP             signs and packs this finished app instead of building one
# Usage: macos.sh FOLDER
set -euo pipefail
umask 022
mkdir -p "${1:?folder}"; out="$(cd "$1" && pwd)"
here="$(cd "$(dirname "$0")" && pwd)"
version="$(sed -n 's/^version: *//p' "$here/../../../version.yaml")"
work="$(mktemp -d)"; trap 'rm -rf "$work"' EXIT
mkdir "$work/image"; app="$work/image/OpenANC Designer.app"

if [ -z "${APP:-}" ]; then
  "$here/programs.sh" "$work/programs"
  cd "$here/../app"
  flutter pub get >/dev/null
  flutter build macos --release --build-name="$version" --build-number="$version"
  ditto "build/macos/Build/Products/Release/OpenANC Designer.app" "$app"
  python3 "$here/third_party.py" "$app/Contents/Frameworks/App.framework/Resources/flutter_assets/NOTICES.Z" "$work/programs/licenses"
  mv "$work/programs/licenses" "$app/Contents/Resources/licenses"
  ditto "$work/programs" "$app/Contents/Resources/programs"
else
  ditto "$APP" "$app"
fi

chmod -R u+rwX,go+rX "$work/image"
sign=(codesign --force --sign "${SIGN_ID:--}")
[ -z "${SIGN_ID:-}" ] || sign+=(--options runtime --timestamp)
# Programs in Resources are signed one by one, then the frameworks; the app at the end.
programs="$app/Contents/Resources/programs"
find "$programs" -type f -print0 | while IFS= read -r -d '' f; do
  case "$(file -b "$f")" in Mach-O*) "${sign[@]}" "$f" 2>/dev/null ;; esac
done
"${sign[@]}" --entitlements "$here/oad-device.entitlements" "$programs/oad-device/oad-device" 2>/dev/null
"${sign[@]}" "$app/Contents/Frameworks"/* 2>/dev/null
"${sign[@]}" --entitlements "$here/../app/macos/Runner/Release.entitlements" "$app"
codesign --verify --deep --strict "$app"
python3 "$here/check_programs.py" "$programs"     # once more: a signature also takes rights away

ln -s /Applications "$work/image/Applications"
image="$out/OpenANC-Designer-$version-macos.dmg"
for try in 1 2 3; do    # "Resource busy" now and then while the system still looks at the new files
  hdiutil create -quiet -volname "OpenANC Designer" -srcfolder "$work/image" -format UDZO -ov "$image" && break
  [ "$try" -lt 3 ]; sleep 5
done
if [ -n "${SIGN_ID:-}" ]; then
  codesign --sign "$SIGN_ID" --timestamp "$image"
  if [ -n "${NOTARY:-}" ]; then
    read -ra account <<< "$NOTARY"
    xcrun notarytool submit "$image" "${account[@]}" --wait
    xcrun stapler staple "$image"
  fi
fi
echo "$image"

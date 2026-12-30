# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""Completes the licenses delivered with the desktop app: third_party.py NOTICES.Z FOLDER. NOTICES.Z is what Flutter
collects from its engine and the Dart packages; the license and the notice of this repository and the license of the
sound library are added."""
import gzip
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
notices, folder = Path(sys.argv[1]), Path(sys.argv[2])
(folder / "flutter-and-dart-packages.txt").write_bytes(gzip.decompress(notices.read_bytes()))
shutil.copyfile(ROOT / "LICENSE", folder / "openanc-designer.txt")
shutil.copyfile(ROOT / "NOTICE", folder / "NOTICE.txt")
shutil.copyfile(ROOT / "third_party" / "miniaudio" / "LICENSE", folder / "miniaudio.txt")

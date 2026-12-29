# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
# PyInstaller: device/oad_device.py with Python and bleak as one folder, so that users need no Python (programs.sh).
import sysconfig
from pathlib import Path

from PyInstaller.utils.hooks import copy_metadata

root = Path(SPECPATH).parents[2]
a = Analysis(
    [str(root / "tools/openanc-designer/device/oad_device.py")],
    pathex=[str(root / "tools/openanc-designer/device"), str(root / "tools/conformance")],
    datas=[(str(root / "spec/registry/registry.json"), "spec/registry"), *copy_metadata("bleak")],
    hiddenimports=["ohct.ble"],
    # Nothing here goes over the internet or unpacks files: no OpenSSL and no compression libraries to keep up to date.
    excludes=["tkinter", "PyInstaller", "setuptools", "unittest", "pydoc", "ssl", "_ssl", "_hashlib", "bz2", "lzma",
              "_zstd", "sqlite3"],
)
exe = EXE(
    PYZ(a.pure),
    a.scripts,
    exclude_binaries=True,
    name="oad-device",
    console=True,       # the app talks to it over standard input and output; no window appears
    upx=False,
    target_arch="universal2" if sysconfig.get_platform().endswith("universal2") else None,
)
COLLECT(exe, a.binaries, a.datas, name="oad-device", upx=False)

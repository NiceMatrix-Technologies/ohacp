# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""Collects the licenses of Python and of the packages that programs.sh delivers: licenses.py FOLDER, run with the
Python that has them installed. Fails when a package has no license text."""
import shutil
import sys
import sysconfig
from importlib.metadata import distribution, distributions
from pathlib import Path

BUILD_ONLY = {"pip", "altgraph", "macholib", "packaging", "pefile", "pywin32-ctypes", "setuptools",
              "pyinstaller-hooks-contrib"}
SAME_PROJECT = {"pyobjc-core": "pyobjc-framework-cocoa", "pyobjc-framework-libdispatch": "pyobjc-framework-cocoa"}

def texts(d):
    return [f.locate() for f in d.files or [] if any(w in f.name.upper() for w in ("LICENSE", "LICENCE", "COPYING"))
            and f.suffix.lower() in ("", ".txt", ".md", ".rst")]

def python_license():
    places = [Path(sysconfig.get_path("stdlib")) / "LICENSE.txt", Path(sys.base_prefix) / "LICENSE.txt"]
    return next(p for p in places if p.is_file())

def main(out):
    out.mkdir(parents=True)
    shutil.copyfile(python_license(), out / "python.txt")
    for d in distributions():
        name = d.metadata["Name"].lower().replace("_", "-")
        if name in BUILD_ONLY:
            continue
        found = texts(distribution(SAME_PROJECT.get(name, name)))
        if not found:
            sys.exit(f"{name} {d.version} has no license text")
        (out / f"{name}.txt").write_text(
            f"{name} {d.version}\n\n" + "\n\n".join(Path(t).read_text(encoding="utf-8") for t in found), encoding="utf-8")

if __name__ == "__main__":
    main(Path(sys.argv[1]))

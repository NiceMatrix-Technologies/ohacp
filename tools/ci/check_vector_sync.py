#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""Checks that every hex byte string in the test vectors (spec/vectors/*.md) appears verbatim as a
string literal in the C tests of proto/, codec/ and dsp/, so the spec and the implementation tests
cannot drift apart. Standard library only."""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
HEX = re.compile(r"^(?:[0-9a-f]{2} ){3,}[0-9a-f]{2}$")


def spec_hex():
    found = set()
    for md in sorted((ROOT / "spec/vectors").glob("0*.md")):
        text = md.read_text(encoding="utf-8")
        candidates = re.findall(r"`([^`\n]+)`", text)
        for block in re.findall(r"```\n(.*?)```", text, re.S):
            candidates += block.splitlines()
        found.update(c.strip() for c in candidates if HEX.match(c.strip()))
    return found


def test_literals():
    found = set()
    for src in sorted(src for d in ("proto", "codec", "dsp") for src in (ROOT / d / "tests").glob("*.c")):
        text = src.read_text(encoding="utf-8")
        # Join adjacent string literals ("a" "b") before extracting.
        text = re.sub(r'"\s*\n\s*"', "", text)
        text = re.sub(r'"\s+"', "", text)
        for lit in re.findall(r'"([^"\n]*)"', text):
            found.add(" ".join(lit.split()))
    return found


def main():
    missing = sorted(spec_hex() - test_literals())
    for m in missing:
        print("not covered by the tests of proto/, codec/ or dsp/:", m)
    print("vectors in sync" if not missing else f"{len(missing)} vector string(s) missing")
    return 1 if missing else 0


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""Checks that every registry entry with a documented section appears with the same value
in both spec/zh/07-registry.md and spec/en/07-registry.md. Standard library only."""
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def section_rows(md, sec):
    m = re.search(rf"^## {re.escape(sec)}\b.*?$(.*?)(?=^## |\Z)", md, re.M | re.S)
    if not m:
        return None
    rows = []
    for line in m.group(1).splitlines():
        if line.startswith("|") and not line.startswith("|---"):
            cells = [c.strip() for c in line.strip("|").split("|")]
            names = [re.match(r"`([^`]+)`", c).group(1) if re.match(r"`([^`]+)`", c) else c for c in cells]
            rows.append((cells, [n.upper() for n in names]))
    return rows


def main():
    reg = json.loads((ROOT / "spec/registry/registry.json").read_text(encoding="utf-8"))
    errors = 0
    for lang in ("zh", "en"):
        md = (ROOT / f"spec/{lang}/07-registry.md").read_text(encoding="utf-8")
        for group in reg["groups"]:
            sec = group.get("doc")
            if not sec:
                continue
            rows = section_rows(md, sec)
            if rows is None:
                print(f"{lang}: section {sec} missing"); errors += 1; continue
            for name, value in group["items"]:
                shown = f"0x{value:02X}" if group.get("hex") else str(value)
                if not any(shown in cells and name.upper() in names for cells, names in rows):
                    print(f"{lang} {sec}: {name} = {shown} not found"); errors += 1
    print("registry docs consistent" if errors == 0 else f"{errors} mismatch(es)")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())

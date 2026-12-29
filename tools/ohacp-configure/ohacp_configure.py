#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""OHACP integration options (ADR-0012): pick the firmware features that fit a chip.

  ohacp_configure.py PROFILE.json [-o ohacp_user_config.h] [--report r.json] [--with ID] [--without ID]
      writes the configuration header for the chip resources in PROFILE (see presets/)
  ohacp_configure.py measure [--arch A ...]
      regenerates firmware/config/ohacp_feature_sizes.json (needs embedded GCC)
"""
from __future__ import annotations

import argparse
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
CATALOG = os.path.join(ROOT, "firmware/config/ohacp_features.json")
SIZES = os.path.join(ROOT, "firmware/config/ohacp_feature_sizes.json")
sys.path.insert(0, HERE)

from oc_output import header, report, table  # noqa: E402
from oc_select import select  # noqa: E402


def load(path):
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def cmd_measure(args):
    from oc_measure import ARCHES, measure
    data = measure(ROOT, load(CATALOG), args.arch or list(ARCHES))
    with open(SIZES, "w", encoding="utf-8") as f:
        json.dump(data, f, indent=2)
        f.write("\n")
    print(f"wrote {os.path.relpath(SIZES, ROOT)}")
    return 0


def cmd_select(args):
    hw = load(args.profile)
    name = hw.get("name", os.path.splitext(os.path.basename(args.profile))[0])
    sel = select(load(CATALOG), load(SIZES), hw, set(args.with_ or []), set(args.without or []))
    if not sel.errors or args.force:
        with open(args.output, "w", encoding="utf-8") as f:
            f.write(header(sel, name))
    if args.report:
        with open(args.report, "w", encoding="utf-8") as f:
            f.write(report(sel, name))
    sys.stdout.write(table(sel))
    return 1 if sel.errors else 0


def main(argv=None):
    argv = sys.argv[1:] if argv is None else argv
    if argv[:1] == ["measure"]:
        p = argparse.ArgumentParser(prog="ohacp_configure.py measure")
        p.add_argument("--arch", action="append", help="cortex-m0plus, cortex-m4, rv32imc (default: all)")
        return cmd_measure(p.parse_args(argv[1:]))
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument("profile", help="chip resources (JSON, see presets/)")
    p.add_argument("-o", "--output", default="ohacp_user_config.h")
    p.add_argument("--report", help="also write a JSON report")
    p.add_argument("--with", dest="with_", action="append", metavar="ID", help="force a feature on")
    p.add_argument("--without", action="append", metavar="ID", help="leave a feature out")
    p.add_argument("--force", action="store_true", help="write the header even when something does not fit")
    return cmd_select(p.parse_args(argv))


if __name__ == "__main__":
    sys.exit(main())

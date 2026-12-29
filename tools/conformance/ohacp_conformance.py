#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""OHACP device conformance tests: checks an earphone, or a simulated one, against the specification.

  ohacp_conformance.py --ble                       a real earphone (needs: pip install bleak)
  ohacp_conformance.py --pipe "PROGRAM ARGS..."    a simulated device on stdin/stdout

Python >= 3.9; standard library only, except for --ble.
"""
import argparse
import locale
import shlex
import sys

from ohct import report
from ohct.runner import Run
from ohct.suite import CASES
from ohct.transport import PipeTransport


def arguments(argv):
    p = argparse.ArgumentParser(description="OHACP device conformance tests (protocol 1.0)")
    where = p.add_mutually_exclusive_group()
    where.add_argument("--ble", action="store_true", help="test a real earphone over Bluetooth LE")
    where.add_argument("--pipe", metavar="COMMAND", help="test a simulated device (tools/ohacp-periph/pipe)")
    where.add_argument("--list", action="store_true", help="list the cases and the rules checked all the time")
    where.add_argument("--requirements", action="store_true", help="list every MUST of the specification and how it is checked")
    p.add_argument("--address", help="--ble: Bluetooth address (macOS: identifier) instead of the first earphone found")
    p.add_argument("--mtu", type=int, default=247, help="--pipe: ATT MTU (default 247)")
    p.add_argument("--only", action="append", default=[], metavar="ID", help="only this case or section, e.g. 6.4 (repeatable)")
    p.add_argument("--configs", type=int, default=8, help="--ble: how many declared audio configurations to record (default 8)")
    p.add_argument("--no-calls", action="store_true", help="leave out the cases that need a phone call")
    p.add_argument("--quick", action="store_true", help="leave out the cases that wait 30 s")
    p.add_argument("--allow-reset", action="store_true", help="also test the factory reset (erases the earphone)")
    p.add_argument("--report", metavar="FILE", help="write the results as JSON")
    p.add_argument("--lang", choices=("en", "zh"), default="zh" if (locale.getlocale()[0] or "").lower().startswith(
        ("zh", "chinese")) else "en")
    p.add_argument("--seed", type=int, help="seed of the random values, to repeat a run")
    p.add_argument("-v", "--verbose", action="store_true", help="show the console of a simulated device")
    return p, p.parse_args(argv)


def connect(options):
    if options.ble:
        from ohct.ble import BleTransport
        return BleTransport(options.address, options.lang)
    log = (lambda line: print("    |", line)) if options.verbose else None
    return PipeTransport(shlex.split(options.pipe), options.mtu, log)


def main(argv=None):
    parser, options = arguments(argv)
    if options.list:
        report.catalog(CASES, options.lang)
        return 0
    if options.requirements:
        report.requirements()
        return 0
    if not (options.pipe or options.ble):
        parser.error("one of --ble, --pipe, --list, --requirements is required")
    try:
        transport = connect(options)
        run = Run(transport, options)
        try:
            run.run(lambda result: report.line(result, options.lang))
        finally:
            transport.close()
    except (OSError, RuntimeError) as e:        # no device, Bluetooth off, the simulation ended
        print(f"ohacp_conformance: {e}", file=sys.stderr)
        return 2
    report.summary(run, options.lang)
    if options.report:
        report.write(run, options.report)
    return 1 if run.failed() else 0


if __name__ == "__main__":
    sys.exit(main())

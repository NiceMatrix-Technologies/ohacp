#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""Measures with an earphone and loads designs into it (spec 3.13, development firmware only).

  oad_device.py --ble bind PROJECT              binds this computer to the earphone, once per project
  oad_device.py --ble noise PROJECT K           fitting K: outside noise -> measurements/R<K>.csv
  oad_device.py --ble sweep PROJECT K           fitting K: the earphone plays sweeps -> measurements/S<K>.csv
  oad_device.py --ble load PROJECT DESIGN WHAT  designs/<DESIGN>/<WHAT>.anc, e.g. 3 level1 or 3 transparency
  oad_device.py --ble compare PROJECT           noise at the inner microphone, noise cancellation off and on
  oad_device.py --ble serve PROJECT             for the desktop app: commands and events as JSON lines (oad_serve.py)

The recordings stay in PROJECT/recordings/; nothing in the project is ever overwritten. The Bluetooth client is
that of tools/conformance. Python >= 3.9; standard library only, except for --ble (pip install bleak).
"""
import argparse
import platform
import shlex
import shutil
import sys
from pathlib import Path

import oad_serve
import oad_work as work
from oad_earphone import Earphone, Stop
from ohct import wire
from ohct.client import NoAnswer
from ohct.registry import LISTEN


def path_csv(options, wav, csv):
    """The command line of the Designer computes the path."""
    tool = options.designer or shutil.which("openanc-designer")
    if tool:
        work.run_designer(tool, ("path", wav, csv))
        print(f"{csv} written")
    else:
        print(f"openanc-designer is not on the PATH; next: openanc-designer path {wav} {csv}")


def cmd_bind(ear, options):
    work.bind(ear, options.project)
    print(f"Bound; {work.binding_file(options.project)} holds the key of this binding, keep it private.")


def cmd_noise(ear, options):
    print(f"Outside noise must be playing. Recording for {options.seconds:g} s ...")
    path_csv(options, *work.noise(ear, options.project, options.fitting, options.seconds))


def cmd_sweep(ear, options):
    print(f"Keep the room quiet. The earphone plays {options.repeats} sweeps of {options.seconds:g} s at {options.level_dbfs:g} dBFS ...")
    path_csv(options, *work.play(ear, options.project, options.fitting, options.seconds, options.repeats, options.start_hz,
                                 options.end_hz, options.level_dbfs))


def cmd_load(ear, options):
    state = work.load(ear, options.project, options.design, options.what)
    print(f"Loaded, now playing: {LISTEN.name(state.listen)} level {state.level}. It is gone when the earphone restarts.")


def cmd_compare(ear, options):
    print(f"Outside noise must be playing and stay the same. Recording twice for {options.seconds:g} s ...")
    rate, (off, on) = work.off_and_on(ear, options.seconds)
    c = work.Comparison(rate, off, on)
    print("  Hz          outer   inner   change at the inner microphone")
    for lo, hi in ((50, 100), (100, 200), (200, 500), (500, 1000), (1000, 2000), (2000, 5000)):
        outer, inner, change = c.change(lo, hi)
        print(f"  {lo:4}-{hi:<5} {outer:+6.1f}  {inner:+6.1f}  {change:+6.1f} dB")
    print("Measured at the inner microphone of this earphone, not at the eardrum. The last column allows for a change "
          "of the outside noise.")


class About(argparse.Action):
    """Prints the versions this program runs with; fails when its Bluetooth client is incomplete."""

    def __call__(self, parser, *_):
        from ohct.ble import versions
        print(f"Python {platform.python_version()} {platform.machine()}, {versions()}")
        parser.exit()

def arguments(argv):
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--about", action=About, nargs=0, help="the versions of Python and of the Bluetooth client")
    where = p.add_mutually_exclusive_group(required=True)
    where.add_argument("--ble", action="store_true", help="an earphone over Bluetooth LE")
    where.add_argument("--pipe", metavar="COMMAND", help="a simulated device (tools/ohacp-periph/pipe)")
    p.add_argument("--address", help="--ble: Bluetooth address (macOS: identifier) instead of the first earphone found")
    p.add_argument("--console", action="append", default=[], metavar="LINE", help="--pipe: console command before measuring")
    p.add_argument("--practice", action="store_true", help="--pipe with serve: a simulated engineer changes the fitting, "
                   "switches the loudspeaker and covers the earphone")
    p.add_argument("--designer", metavar="PROGRAM", help="the openanc-designer program (default: from the PATH)")
    sub = p.add_subparsers(dest="command", required=True)
    commands = {}
    for name, run in (("bind", cmd_bind), ("noise", cmd_noise), ("sweep", cmd_sweep), ("load", cmd_load), ("compare", cmd_compare),
                      ("serve", None)):
        c = commands[name] = sub.add_parser(name)
        c.set_defaults(run=run)
        c.add_argument("project", type=Path)
        if name in ("noise", "sweep"):
            c.add_argument("fitting", type=int, choices=range(1, 9), help="number of the fitting, 1 to 8")
    commands["noise"].add_argument("--seconds", type=float, default=15)
    commands["compare"].add_argument("--seconds", type=float, default=5)
    s = commands["sweep"]
    s.add_argument("--seconds", type=float, default=4, help="of one sweep")
    s.add_argument("--repeats", type=int, default=2)
    s.add_argument("--start-hz", type=int, default=20)
    s.add_argument("--end-hz", type=int, default=20000)
    s.add_argument("--level-dbfs", type=float, default=-20, help="peak of the sweep; start quietly")
    commands["load"].add_argument("design", type=int)
    commands["load"].add_argument("what", help="level1, level2, ... or transparency")
    return p.parse_args(argv)


def connect(options, say=print):
    if options.ble:
        from ohct.ble import BleTransport
        return BleTransport(options.address, say=say)
    from ohct.transport import PipeTransport
    return PipeTransport(shlex.split(options.pipe))


def main(argv=None):
    options = arguments(argv)
    if options.command == "serve":
        return oad_serve.serve(options, connect)
    transport = None
    try:
        if not (options.project / "project.ini").is_file():
            raise Stop(f"{options.project} is not a project folder: it has no project.ini")
        if options.command != "bind" and not work.binding_file(options.project).is_file():
            raise Stop("not bound yet: run bind first")
        transport = connect(options)
        ear = Earphone(transport)
        ear.connect()
        if options.command != "bind":
            work.login(ear, options.project)
        for line in options.console:
            transport.console(line)
        options.run(ear, options)
        if ear.problems:
            raise Stop("the earphone does not follow the protocol: " + "; ".join(ear.problems[:3]))
        return 0
    except NoAnswer as e:
        print(f"oad_device: {e}", file=sys.stderr)
    except (Stop, OSError, RuntimeError, ValueError, wire.Malformed) as e:
        print(f"oad_device: {e}", file=sys.stderr)
    finally:
        if transport is not None:
            transport.close()
    return 1


if __name__ == "__main__":
    sys.exit(main())

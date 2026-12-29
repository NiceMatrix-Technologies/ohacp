# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""Protocol numbers from spec/registry/registry.json: OP.HELLO, EV.CALL_STATE, ST.OK, ..."""
import json
import sys
from pathlib import Path

# PyInstaller names the folder where a packaged program has its files.
ROOT = Path(getattr(sys, "_MEIPASS", Path(__file__).resolve().parents[3]))
PATH = ROOT / "spec" / "registry" / "registry.json"
_REG = json.loads(PATH.read_text(encoding="utf-8"))
UUID = _REG["uuids"]


class Group:
    """One registry group; bit groups hold masks."""

    def __init__(self, items, bits):
        self._names = {}
        for name, value in items:
            value = 1 << value if bits else value
            setattr(self, name if not name[0].isdigit() else "R" + name, value)
            self._names[value] = name
        self.mask = sum(self._names) if bits else 0

    def __contains__(self, value):
        return value in self._names

    def values(self):
        return list(self._names)

    def name(self, value):
        return self._names.get(value, f"0x{value:02x}")

    def names(self, mask):
        """Names of the bits set in mask."""
        return [n for v, n in self._names.items() if mask & v]


def _group(prefix):
    for g in _REG["groups"]:
        if g["prefix"] == f"OHACP_{prefix}_":
            return Group(g["items"], g.get("bits", False))
    raise KeyError(prefix)


CH = _group("CH")
OP = _group("OP")
EV = _group("EV")
TLV = _group("TLV")
ST = _group("ST")
FEAT = _group("FEAT")
PERM = _group("PERM")
CODEC = _group("CODEC")
RATE = _group("RATE")
LAYOUT = _group("LAYOUT")
SOURCE = _group("SOURCE")
DUR = _group("DUR")
RETAIN = _group("RETAIN")
KIND = _group("KIND")
META = _group("META")
SILENCE = _group("SILENCE")
GAP = _group("GAP")
SEGSTART = _group("SEGSTART")
SEGEND = _group("SEGEND")
RECREASON = _group("RECREASON")
RECSTATE = _group("RECSTATE")
CALL = _group("CALL")
CALLDIR = _group("CALLDIR")
ROUTE = _group("ROUTE")
SCO = _group("SCO")
SESSEND = _group("SESSEND")
INFO_FLAG = _group("INFO_FLAG")
COMPONENT = _group("COMPONENT")
TRACK_FLAG = _group("TRACK_FLAG")
CODEC_FLAG = _group("CODEC_FLAG")
LISTEN = _group("LISTEN")
NOISECAP = _group("NOISECAP")
NOTICECAP = _group("NOTICECAP")
NOTICE = _group("NOTICE")
SET = _group("SET")
EQ = _group("EQ")
GESTURE = _group("GESTURE")
KEY = _group("KEY")
ACTION = _group("ACTION")
PART = _group("PART")
PARTSTATE = _group("PARTSTATE")
STIMULUS = _group("STIMULUS")
MEASUREFLAG = _group("MEASUREFLAG")

RATE_HZ = {0: 8000, 1: 12000, 2: 16000, 3: 24000, 4: 32000, 5: 48000}   # 7.10
DUR_US = {0: 7500, 1: 10000, 2: 20000, 3: 40000, 4: 60000}              # 7.11
LAYOUT_SOURCES = {0: (1,), 1: (2,), 2: (1, 2), 3: (3,), 4: (4,), 5: (5, 6)}   # 4.2

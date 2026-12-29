#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""Makes app/assets/example/, the project to practise with: measured and checked with the simulated earphone, as the desktop app
does it. Usage: make_example.py NEW_FOLDER, with the programs in OHACP_PERIPH_PIPE_ANC, OAD_DESIGNER and
OAD_MAKE_PROJECT."""
import json
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

PIPE, DESIGNER, MAKE = (os.environ[n] for n in ("OHACP_PERIPH_PIPE_ANC", "OAD_DESIGNER", "OAD_MAKE_PROJECT"))
HERE = Path(__file__).resolve().parent
KEY = b"OHACP emulator 1"       # of the simulated firmware (tools/ohacp-periph/periph_anc.c), known to everybody
INI = """# A synthetic earphone to practise with: every number is calculated, none comes from a real one.
name = Example Earphone
side = left
chip = simulated
mics = outer, inner
rate_hz = 48000
ff_sections = 6
ff_band_hz = 80 2000
fb_sections = 4
fb_band_hz = 80 800
music_sections = 3
transparency_sections = 5
transparency_band_hz = 100 6000
out_limit_dbfs = -6
level = strong 1.0 1.0
level = medium 0.6 0.6
level = wind 0.3 1.0
"""


def main(folder):
    subprocess.run([MAKE, str(folder), "5"], check=True)
    (folder / "speaker-inner.wav").unlink()
    for old in (folder / "measurements").glob("[RS]*.csv"):        # these are measured instead; P and O stay
        old.unlink()
    (folder / "project.ini").write_text(INI, encoding="utf-8")
    (folder / "design.key").write_text(KEY.hex() + "\n", encoding="utf-8")
    helper = subprocess.Popen([sys.executable, HERE / "oad_device.py", "--practice", "--pipe",
                               f"{PIPE} --quiet --seed 7 --spool-bytes 65000 --flash-kib 8192", "serve", str(folder)],
                              stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def until(*names):
        while True:
            e = json.loads(helper.stdout.readline())
            if e["event"] == "error":
                raise SystemExit(f"{e['code']}: {e['detail']}")
            if e["event"] in names:
                return e

    def ask(**job):
        print(*job.values(), flush=True)
        helper.stdin.write(json.dumps({"id": 1, **job}) + "\n")
        helper.stdin.flush()
        return until("done")
    until("connected")
    for k in range(1, 6):
        for got in (ask(cmd="sweep", fitting=k, seconds=4, repeats=2, level_dbfs=-20), ask(cmd="noise", fitting=k, seconds=15)):
            subprocess.run([DESIGNER, "path", got["wav"], got["csv"]], check=True)
    subprocess.run([DESIGNER, "design", str(folder)], check=True)
    design = {"design": 1, "what": "level1"}
    ask(cmd="load", **design)
    for k in range(1, 5):                                           # the fifth is left to do
        ask(cmd="check", fitting=k, quiet=False, seconds=10, **design)
        ask(cmd="check", fitting=k, quiet=True, seconds=5, **design)
    for test in ("cupped", "pulled"):
        got = ask(cmd="protect", test=test, seconds=10, **design)
        text = subprocess.run([DESIGNER, "howl", got["wav"]], check=True, stdout=subprocess.PIPE, text=True).stdout
        longest, falls = map(int, re.findall(r"(\d+) ms", text))
        result = {"longest_ms": longest, "falls_ms": falls, "stopped": got["stopped"], "heard": False}
        Path(got["wav"]).with_suffix(".json").write_text(json.dumps(result) + "\n", encoding="utf-8")
        print(result)
    helper.stdin.close()
    helper.wait()
    shutil.rmtree(folder / "recordings")                            # large, and only of the simulation
    for wav in (folder / "verification").rglob("*.wav"):
        wav.unlink()
    (folder / "device.json").unlink()                               # the binding of this run


if __name__ == "__main__":
    main(Path(sys.argv[1]))

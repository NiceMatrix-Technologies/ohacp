# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""oad_device.py against the emulated development firmware with a synthetic ear (tools/ohacp-periph/pipe/pipe_ear.c):
measured paths against the exact ones, and a design that is made from them, signed, loaded and measured again.

Needs OHACP_PERIPH_PIPE_ANC, OAD_DESIGNER and OAD_MAKE_PROJECT (the built programs)."""
import argparse
import bisect
import contextlib
import io
import json
import math
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
import zlib
from pathlib import Path

import oad_device as o
import oad_earphone
import oad_sound
from oad_earphone import Stop
from ohct.registry import ST
from ohct.transport import PipeTransport

PIPE, DESIGNER, MAKE = (os.environ.get(n) for n in ("OHACP_PERIPH_PIPE_ANC", "OAD_DESIGNER", "OAD_MAKE_PROJECT"))
EMULATOR_KEY = b"OHACP emulator 1"       # periph_anc.c
INI = """name = Test Earphone
rate_hz = 48000
ff_sections = 4
ff_band_hz = 150 1000
out_limit_dbfs = -6
level = strong 1.0 0.0
level = half 0.5 0.0
"""


def points(path):
    out = []
    for line in Path(path).read_text(encoding="utf-8").splitlines():
        with contextlib.suppress(ValueError):
            v = [float(x) for x in line.split(",")]
            out.append((v[0], complex(v[1], v[2])))
    return out


def worst_error(measured, exact, lo, hi):
    """Largest relative error (magnitude and phase) between lo and hi."""
    freqs, worst = [f for f, _ in exact], 0.0
    for f, h in measured:
        if lo <= f < hi:
            i = bisect.bisect(freqs, f)
            a = (f - freqs[i - 1]) / (freqs[i] - freqs[i - 1])
            worst = max(worst, abs(h / (exact[i - 1][1] * (1 - a) + exact[i][1] * a) - 1))
    return worst


class Sweep(unittest.TestCase):
    def test_vectors(self):
        """The generator of this tool against the vectors of the specification."""
        text = (Path(__file__).resolve().parents[3] / "spec" / "vectors" / "04-anc-debug.md").read_text(encoding="utf-8")
        rows = {k.strip(): (a.strip(), b.strip()) for k, a, b in re.findall(r"^\|([^|]*)\|([^|]*)\|([^|]*)\|$", text, re.M)}

        def row(start):
            return next(v for k, v in rows.items() if k.startswith(start))
        for i in (0, 1):
            rate, start, end, amplitude, rise = (int(row(k)[i]) for k in ("采样率", "`start_hz`", "终止频率", "`amplitude`", "`growth`"))
            duration, pause = map(int, row("`duration_ms`")[i].split("、"))
            self.assertEqual(oad_earphone.growth(rate, start, end, duration), rise)
            x = oad_earphone.sweep(rate, start, rise, duration, pause, amplitude)
            self.assertEqual(len(x), int(row("采样总数")[i]))
            self.assertEqual(zlib.crc32(struct.pack(f"<{len(x)}h", *x)), int(row("CRC-32")[i].strip("`"), 16))


class Sound(unittest.TestCase):
    def test_levels(self):
        """A tone of -20 dBFS: its level, the band it is in, and the A weighting."""
        rate = 48000
        for hz, weight in ((100, -19.1), (1000, 0.0), (5000, 0.6)):
            x = [round(3276.7 * math.sin(2 * math.pi * hz * i / rate)) for i in range(rate)]
            s = oad_sound.Spectrum(x, rate)
            self.assertAlmostEqual(oad_sound.level_db(x), -23.0, delta=0.05)
            self.assertAlmostEqual(s.band_db(hz / 1.2, hz * 1.2), -23.0, delta=0.05)
            self.assertLess(s.band_db(hz * 1.2, hz * 2), -60)
            self.assertAlmostEqual(s.a_weighted_db(), -23.0 + weight, delta=0.15)


@unittest.skipUnless(PIPE and DESIGNER and MAKE, "the programs are not set")
class Device(unittest.TestCase):
    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, self.tmp)
        self.project = self.tmp / "project"
        self.project.mkdir()
        (self.project / "project.ini").write_text(INI, encoding="utf-8")
        self.transport = PipeTransport([PIPE, "--quiet", "--seed", "3", "--spool-bytes", "65000", "--flash-kib", "4096"])
        self.addCleanup(self.transport.close)
        self.ear = oad_earphone.Earphone(self.transport, say=lambda text: None)
        self.ear.connect()

    def run_command(self, command, **options):
        """What the command prints."""
        out, defaults = io.StringIO(), dict(project=self.project, designer=DESIGNER, seconds=4, repeats=2, start_hz=20,
                                            end_hz=20000, level_dbfs=-20, fitting=1)
        with contextlib.redirect_stdout(out):
            command(self.ear, argparse.Namespace(**{**defaults, **options}))
        self.assertEqual(self.ear.problems, [])
        return out.getvalue()

    def test_measure_design_load(self):
        self.run_command(o.cmd_bind)
        self.assertEqual((self.project / "device.json").stat().st_mode & 0o77, 0)      # the binding key is private
        self.ear.login()
        exact = self.tmp / "exact"
        subprocess.run([MAKE, str(exact)], check=True)
        self.transport.console("noise 12000")
        self.run_command(o.cmd_noise, seconds=8)
        self.transport.console("noise 0")
        self.run_command(o.cmd_sweep)
        for name, lo, limit in (("R1", 50, 0.01), ("S1", 50, 0.02), ("S1", 100, 0.01)):
            got = worst_error(points(self.project / "measurements" / f"{name}.csv"), points(exact / "measurements" / f"{name}.csv"), lo, 5000)
            self.assertLess(got, limit, f"{name} from {lo} Hz")
        with self.assertRaisesRegex(Stop, "never overwritten"):
            self.run_command(o.cmd_noise)

        with self.assertRaisesRegex(Stop, "make a key first"):
            self.run_command(o.cmd_load, design=1, what="level1")
        (self.project / "design.key").write_text(EMULATOR_KEY.hex() + "\n", encoding="utf-8")
        subprocess.run([DESIGNER, "design", str(self.project)], check=True, stdout=subprocess.DEVNULL)
        folder = self.project / "designs" / "1"
        forged = bytearray((folder / "level1.anc").read_bytes())
        forged[8] ^= 1
        (folder / "forged.anc").write_bytes(forged)
        with self.assertRaisesRegex(Stop, "NOT_PERMITTED"):
            self.run_command(o.cmd_load, design=1, what="forged")
        with self.assertRaisesRegex(Stop, "load a design first"):
            self.run_command(o.cmd_compare)

        self.transport.console("noise 4000")
        for level, name in ((1, "strong"), (2, "half")):
            self.assertIn(f"ANC level {level}", self.run_command(o.cmd_load, design=1, what=f"level{level}"))
            text = self.run_command(o.cmd_compare, seconds=4)
            for band in ((200, 500), (500, 1000)):
                measured = float(re.search(rf"^\s*{band[0]}-{band[1]}\s+\S+\s+\S+\s+(\S+) dB", text, re.M).group(1))
                predicted = self.predicted(1, f"{name}_fitting1", *band)
                self.assertLess(predicted, -5)
                self.assertLess(abs(measured - predicted), 2.0, f"{name} {band}: measured {measured}, predicted {predicted:.1f}")

    def test_protection(self):
        """A hand covers the earphone and the feedback loop howls: the engine stops it, and the recording tells how long it took.
        In an earphone that nobody touches there is neither."""
        shutil.rmtree(self.project)
        subprocess.run([MAKE, str(self.project)], check=True)
        (self.project / "design.key").write_text(EMULATOR_KEY.hex() + "\n", encoding="utf-8")
        subprocess.run([DESIGNER, "design", str(self.project)], check=True, stdout=subprocess.DEVNULL)
        self.run_command(o.cmd_bind)
        self.ear.login()
        self.transport.console("noise 1000")
        measure = self.ear.app.measure

        def howl(test, *lines):
            def wrapped(body):
                got = measure(body)
                self.ear.phone.run(1000)
                for line in lines:
                    self.transport.console(line)
                return got
            self.ear.app.measure = wrapped
            wav, stopped = o.work.protection(self.ear, self.project, 1, "level1", test, 4)
            text = subprocess.run([DESIGNER, "howl", str(wav)], check=True, stdout=subprocess.PIPE, text=True).stdout
            return stopped, *map(int, re.findall(r"(\d+) ms", text))
        self.assertEqual(howl("quiet"), (False, 0, 0))
        self.assertEqual(howl("blocked", "outer 0"), (True, 0, 0))         # only the inner microphone hears the noise
        stopped, longest, falls = howl("cupped", "outer 100", "speaker 500")
        self.assertTrue(stopped)
        self.assertTrue(20 <= falls <= longest <= 100, (longest, falls))
        self.assertEqual(howl("pulled", "speaker 100")[1:], (0, 0))         # it was loaded again, so it runs again
        self.assertEqual({p.name for p in (self.project / "verification" / "1-level1").iterdir()},
                         {f"protection-{t}.wav" for t in ("quiet", "blocked", "cupped", "pulled")})

    def predicted(self, design, column, lo, hi):
        """Mean power change of white noise in the band, as the design report predicts it."""
        lines = (self.project / "designs" / str(design) / "prediction.csv").read_text(encoding="utf-8").splitlines()
        at = lines[1].split(",").index(column)
        rows = [[float(v) for v in line.split(",")] for line in lines[2:]]
        total = weight = 0.0
        for a, b in zip(rows, rows[1:]):
            if lo <= a[0] < hi:
                total += (b[0] - a[0]) * 10 ** (a[at] / 10)
                weight += b[0] - a[0]
        return 10 * math.log10(total / weight)

    def test_key(self):
        for _ in range(2):                                # one per project, never replaced
            done = subprocess.run([DESIGNER, "key", str(self.project)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        self.assertNotEqual(done.returncode, 0)
        key = (self.project / "design.key").read_text(encoding="utf-8").strip()
        header = (self.project / "design_key.h").read_text(encoding="utf-8")
        self.assertEqual("".join(re.findall(r"0x([0-9a-f]{2})", header)), key)
        for name in ("design.key", "design_key.h"):
            self.assertEqual((self.project / name).stat().st_mode & 0o77, 0, f"others can read {name}")

    def test_gaps_and_interruptions(self):
        self.run_command(o.cmd_bind)
        self.ear.login()
        measure = self.ear.app.measure

        def then(line):
            """The console command follows right after the measurement has started."""
            def wrapped(body):
                got = measure(body)
                if got.status == ST.OK:
                    self.ear.phone.run(500)
                    self.transport.console(line)
                return got
            self.ear.app.measure = wrapped
        then("call in")
        with self.assertRaisesRegex(Stop, "interrupted .CALL_START"):
            self.run_command(o.cmd_sweep, seconds=1)
        self.ear.app.measure = measure
        with self.assertRaisesRegex(Stop, "BAD_STATE"):
            self.run_command(o.cmd_sweep, seconds=1)
        self.transport.console("hangup")
        then("stall 300")                 # the BLE task of the earphone hangs
        with self.assertRaisesRegex(Stop, "frames are missing .OVERFLOW"):
            self.run_command(o.cmd_sweep, seconds=1)
        self.ear.app.measure = measure
        self.assertFalse((self.project / "recordings" / "S1.wav").exists())
        with self.assertRaisesRegex(Stop, "INVALID_PARAM"):
            self.run_command(o.cmd_sweep, seconds=1, level_dbfs=-3)      # above the limit of the firmware
        self.run_command(o.cmd_sweep, seconds=2)
        self.assertTrue((self.project / "measurements" / "S1.csv").exists())

    def test_app(self):
        """What the desktop app sees: connecting, measuring, stopping, a design checked in noise and in silence."""
        app = subprocess.Popen([sys.executable, o.__file__, "--pipe", f"{PIPE} --quiet --seed 4 --spool-bytes 65000 --flash-kib 4096",
                                "--console", "noise 4000", "serve", str(self.project)],
                               stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True)
        self.addCleanup(app.stdout.close)
        self.addCleanup(app.wait)
        self.addCleanup(app.stdin.close)

        def until(*names):
            got = []
            while not got or got[-1]["event"] not in names:
                got.append(json.loads(app.stdout.readline()))
                self.assertTrue(got[-1]["event"] in names or got[-1]["event"] != "error", got[-1])
            return got

        def ask(**job):
            app.stdin.write(json.dumps({"id": 7, **job}) + "\n")
            app.stdin.flush()
            got = until("done", "error")
            self.assertEqual(got[-1]["id"], 7)
            return got
        self.assertEqual([e["event"] for e in until("connected")], ["searching", "found", "binding", "connected"])
        got = ask(cmd="noise", fitting=1, seconds=8)
        self.assertEqual({e["part"] for e in got[:-1]}, {"record", "fetch"})
        self.assertEqual((got[-2]["part"], got[-2]["done"]), ("fetch", 1))
        subprocess.run([DESIGNER, "path", got[-1]["wav"], got[-1]["csv"]], check=True, stdout=subprocess.DEVNULL)
        self.assertEqual(ask(cmd="noise", fitting=1, seconds=8)[-1]["code"], "exists")
        self.assertEqual(ask(cmd="sweep", fitting=1, seconds=1, repeats=1, level_dbfs=-3)[-1]["code"], "limits")
        got = ask(cmd="sweep", fitting=1, seconds=8, repeats=2, level_dbfs=-13)[-1]      # over the noise that is playing
        subprocess.run([DESIGNER, "path", got["wav"], got["csv"]], check=True, stdout=subprocess.DEVNULL)

        self.assertEqual(ask(cmd="load", design=1, what="level1")[-1]["code"], "no_block")
        (self.project / "design.key").write_text(EMULATOR_KEY.hex() + "\n", encoding="utf-8")
        subprocess.run([DESIGNER, "design", str(self.project)], check=True, stdout=subprocess.DEVNULL)
        self.assertEqual(ask(cmd="check", design=1, what="level1", fitting=1, quiet=False, seconds=4)[-1]["code"], "not_loaded")
        self.assertEqual(ask(cmd="load", design=1, what="level1")[-1], {"event": "done", "id": 7, "listen": "ANC", "level": 1})
        got = ask(cmd="check", design=1, what="level1", fitting=1, quiet=False, seconds=4)
        done = [e["done"] for e in got if e.get("part") == "record"]
        self.assertEqual(done, sorted(done))                                  # both recordings count as one
        curve = dict(got[-1]["curve"])
        self.assertLess(got[-1]["mean_db"], -5)
        self.assertLess(abs(curve[400] - self.predicted(1, "strong_fitting1", 378, 424)), 2.5)
        kept = self.project / "verification" / "1-level1"
        self.assertEqual({p.name for p in kept.iterdir()}, {"1-noise-off.wav", "1-noise-on.wav", "1-noise.json"})
        self.assertIn("noise_dba", ask(cmd="check", design=1, what="level1", fitting=1, quiet=True, seconds=4)[-1])

        app.stdin.write(json.dumps({"id": 8, "cmd": "noise", "fitting": 2, "seconds": 12}) + "\n")
        app.stdin.flush()
        until("progress")
        app.stdin.write(json.dumps({"cmd": "stop"}) + "\n")
        app.stdin.flush()
        got = until("done", "error")[-1]
        self.assertEqual((got["id"], got.get("code")), (8, "cancelled"))
        self.assertFalse((self.project / "recordings" / "R2.wav").exists())
        self.assertEqual(ask(cmd="off")[-1]["event"], "done")                  # still there
        app.stdin.close()
        self.assertEqual(app.wait(20), 0)

    def test_app_errors(self):
        """The connection cannot be made: one event with a code, then the end."""
        def serve(command):
            done = subprocess.run([sys.executable, o.__file__, "--pipe", command, "serve", str(self.project)], input="", text=True,
                                  stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
            self.assertEqual(done.returncode, 1)
            last = json.loads(done.stdout.splitlines()[-1])
            self.assertIsNone(last["id"])
            return last["code"]
        self.assertEqual(serve(str(self.tmp / "nothing")), "not_found")
        (self.project / "device.json").write_text(json.dumps({"device_id": "00" * 8, "binding": 1, "key": "00" * 16, "permissions": 15}),
                                                  encoding="utf-8")
        self.assertEqual(serve(f"{PIPE} --quiet --spool-bytes 65000 --flash-kib 4096"), "other_earphone")

    def test_another_earphone(self):
        (self.project / "device.json").write_text(json.dumps({"device_id": "00" * 8, "binding": 1, "key": "00" * 16, "permissions": 15}),
                                                  encoding="utf-8")
        err = io.StringIO()
        with contextlib.redirect_stderr(err):
            code = o.main(["--pipe", f"{PIPE} --quiet --spool-bytes 65000 --flash-kib 4096", "sweep", str(self.project), "1"])
        self.assertEqual(code, 1)
        self.assertIn("another earphone", err.getvalue())


if __name__ == "__main__":
    unittest.main()

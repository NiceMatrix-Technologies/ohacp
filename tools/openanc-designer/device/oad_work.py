# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""What the tool does with an earphone and a project folder, for the command line (oad_device.py) and the
desktop app (oad_serve.py). Nothing in the project is ever overwritten."""
import json
import os
import subprocess
from pathlib import Path

from oad_earphone import Stop, growth, sweep
from oad_sound import BANDS, Spectrum, level_db, save_wav
from ohct import messages
from ohct.client import Binding
from ohct.registry import LISTEN, MEASUREFLAG, OP, STIMULUS


def new_file(path):
    if path.exists():
        raise Stop(f"{path} exists already; measurements are never overwritten", "exists")
    path.parent.mkdir(parents=True, exist_ok=True)
    return path


def check_level(name, samples, say):
    peak = max(max(samples), -min(samples))
    say(f"  {name}: {level_db(samples):.0f} dBFS, peak {peak / 327.68:.0f} %")
    if peak >= 32767:
        raise Stop(f"the {name} microphone is overloaded: play more quietly", "overload")


def run_designer(tool, arguments):
    """The command line of the Designer (openanc-designer)."""
    if subprocess.run([tool, *map(str, arguments)], stdout=subprocess.DEVNULL).returncode != 0:
        raise Stop(f"openanc-designer {arguments[0]} failed for {arguments[1]}", "path")


# ---- binding ----

def binding_file(project):
    return project / "device.json"


def bind(ear, project):
    path = new_file(binding_file(project))
    ear.bind()
    b = ear.app.binding
    with open(os.open(path, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600), "w", encoding="utf-8") as f:
        json.dump({"device_id": ear.device_id.hex(), "binding": b.id, "key": b.key.hex(), "permissions": b.permissions}, f)


def login(ear, project):
    """With the binding of the project; the earphone has to be the one it belongs to."""
    known = json.loads(binding_file(project).read_text(encoding="utf-8"))
    if known["device_id"] != ear.device_id.hex():
        raise Stop("this is another earphone than the one the project is bound to", "other_earphone")
    ear.app.binding = Binding(known["binding"], bytes.fromhex(known["key"]), known["permissions"])
    ear.login()


# ---- measurements ----

def files(project, name):
    return new_file(project / "recordings" / f"{name}.wav"), new_file(project / "measurements" / f"{name}.csv")


def noise(ear, project, fitting, seconds, say=print):
    """The path from the outer to the inner microphone; the noise comes from outside. Returns (wav, csv)."""
    wav, csv = files(project, f"R{fitting}")
    rate, (outer, inner) = ear.measure(STIMULUS.SILENT, round(seconds * 1000))
    check_level("outer", outer, say)
    check_level("inner", inner, say)
    save_wav(wav, rate, outer, inner)
    return wav, csv


def play(ear, project, fitting, seconds, repeats, start_hz, end_hz, level_dbfs, say=print):
    """The path from the speaker to the inner microphone; the earphone plays sweeps. Returns (wav, csv)."""
    wav, csv = files(project, f"S{fitting}")
    rate, ms = ear.rate(), round(seconds * 1000)
    peak = min(32767, max(1, round(32767 * 10 ** (level_dbfs / 20))))
    rise = growth(rate, start_hz, min(end_hz, 0.45 * rate), ms)
    rate, (_, inner) = ear.measure(STIMULUS.SWEEP, ms, 0, repeats, 200, start_hz, peak, rise)
    check_level("inner", inner, say)
    played = sweep(rate, start_hz, rise, ms, 200, peak) * repeats
    played += [0] * (len(inner) - len(played))
    save_wav(wav, rate, played, inner)
    return wav, csv


# ---- a design in the earphone ----

def load(ear, project, design, what):
    path = project / "designs" / str(design) / f"{what}.anc"
    if not path.is_file():
        raise Stop(f"{path} is missing: make a key first (openanc-designer key), then design again", "no_block")
    return ear.load(path.read_bytes())


def listening(ear):
    return messages.noise(ear.ok(ear.app.request(OP.GET_NOISE_CONTROL), "GET_NOISE_CONTROL"))


def off_and_on(ear, seconds):
    """Two recordings, noise cancellation off and on: (rate, ((outer, inner), (outer, inner)))."""
    if listening(ear).listen == LISTEN.OFF:
        raise Stop("noise cancellation is off: load a design first", "not_loaded")
    ms, report = round(seconds * 1000), ear.progress
    try:
        ear.progress = lambda part, done: report(part, done / 2)
        rate, off = ear.measure(STIMULUS.SILENT, ms)
        ear.phone.run(1000)
        ear.progress = lambda part, done: report(part, 0.5 + done / 2)
        rate, on = ear.measure(STIMULUS.SILENT, ms, MEASUREFLAG.KEEP_LISTENING)
    finally:
        ear.progress = report
    if listening(ear).flags:
        raise Stop("the earphone's protection stopped the noise cancellation: this design is not stable here", "protection")
    return rate, (off, on)


class Comparison:
    """Outside noise that stays the same: what the noise cancellation changes at the inner microphone. The
    outer microphone tells how much the noise itself changed meanwhile."""

    def __init__(self, rate, off, on):
        self.spectra = [Spectrum(x, rate) for x in (*off, *on)]     # outer off, inner off, outer on, inner on
        self.top = 0.45 * rate

    def change(self, lo, hi):
        """(outer, inner, inner without the change of the noise itself), dB."""
        outer_off, inner_off, outer_on, inner_on = (s.band_db(lo, hi) for s in self.spectra)
        return outer_on - outer_off, inner_on - inner_off, (inner_on - inner_off) - (outer_on - outer_off)

    def curve(self):
        return [(f, self.change(f * 2 ** (-1 / 12), f * 2 ** (1 / 12))[2]) for f in BANDS if f * 1.06 < self.top]


def summary(curve):
    """Mean from 100 Hz to 1 kHz and the largest amplification of a curve."""
    middle = [db for f, db in curve if 100 <= f <= 1000]
    at, most = max(curve, key=lambda p: p[1])
    return {"mean_db": round(sum(middle) / len(middle), 2), "boost_db": round(max(most, 0.0), 2), "boost_hz": round(at)}


def added_noise(rate, off, on):
    """Silence outside: how much louder the inner microphone gets, dB(A). The noise of the microphone itself
    is in both recordings, so a small hiss may be hidden."""
    return round(Spectrum(on[1], rate).a_weighted_db() - Spectrum(off[1], rate).a_weighted_db(), 2)


def protection(ear, project, design, what, test, seconds):
    """Records while the engineer does something to the earphone: (wav, whether the earphone's protection stopped the
    noise cancellation). The parameters are loaded again, because a stop lasts until then."""
    wav = new_file(verification(project, design, what, "protection", f"{test}.wav"))
    load(ear, project, design, what)
    ear.phone.run(500)
    rate, (outer, inner) = ear.measure(STIMULUS.SILENT, round(seconds * 1000), MEASUREFLAG.KEEP_LISTENING)
    stopped = bool(listening(ear).flags)
    save_wav(wav, rate, outer, inner)
    return wav, stopped


def verification(project, design, what, fitting, kind):
    """Where the recordings of one check go: verification/<design>-<what>/<fitting>-<kind>..."""
    return Path(project) / "verification" / f"{design}-{what}" / f"{fitting}-{kind}"

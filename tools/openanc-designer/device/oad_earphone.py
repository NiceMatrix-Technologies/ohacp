# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""A development firmware with ANC debugging as the phone side sees it (spec 3.13), on the client of
tools/conformance: measurements, loading parameters, and the sweep the earphone plays."""
import array
import math
import os
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "conformance"))
from ohct import messages, wire  # noqa: E402
from ohct.client import ALL, App, Binding, Phone  # noqa: E402
from ohct.registry import (CODEC, EV, FEAT, GAP, INFO_FLAG, LAYOUT, OP, RATE_HZ, RECREASON, RECSTATE, ST, TLV)  # noqa: E402

FRAME_MS = 10
REFUSED = {ST.BAD_STATE: "busy", ST.STORAGE_FULL: "storage_full", ST.NOT_PERMITTED: "wrong_key", ST.INVALID_PARAM: "limits",
           ST.UNKNOWN_OPCODE: "no_debug_firmware"}


class Stop(Exception):
    """Something the user has to know. The code names it for the desktop app, which has its own wording."""

    def __init__(self, text, code="earphone"):
        super().__init__(text)
        self.code = code


# ---- the sweep of spec 3.13 ----

SINE = [round(32767 * math.sin(2 * math.pi * i / 512)) for i in range(512)]


def sweep(rate, start_hz, growth, duration_ms, pause_ms, amplitude):
    """One sweep and its pause, sample for sample what the earphone plays."""
    n_max, fade, phase = rate * duration_ms // 1000, rate // 100, 0
    step, out = ((start_hz << 32) // rate) << 16, []
    for n in range(n_max):
        i, f = phase >> 23, (phase >> 7) & 0xFFFF
        v = SINE[i] + (((SINE[(i + 1) % 512] - SINE[i]) * f) >> 16)
        out.append((v * (amplitude * min(n, n_max - 1 - n, fade) // fade)) >> 15)
        phase = (phase + (step >> 16)) % 2 ** 32
        step = min(step + (((step >> 16) * growth) >> 16), 2 ** 47)
    return out + [0] * (rate * pause_ms // 1000)


def growth(rate, start_hz, end_hz, duration_ms):
    return round(2 ** 32 * math.log(end_hz / start_hz) / (rate * duration_ms // 1000))


# ---- the earphone ----

class Earphone:
    def __init__(self, transport, say=print):
        self.problems, self.say = [], say
        self.progress = lambda part, done: None     # part: "record" or "fetch", done: 0 to 1
        self.cancelled = lambda: False              # asked while a measurement runs
        self.phone = Phone(transport, lambda rule, text: self.problems.append(f"{rule}: {text}"))
        self.app = App(self.phone, "designer")

    def ok(self, got, what):
        if got.status != ST.OK:
            why = {ST.BAD_STATE: "a call or another recording is going on", ST.STORAGE_FULL: "the earphone's storage is too full",
                   ST.NOT_PERMITTED: "wrong design key, or the binding lacks a permission",
                   ST.INVALID_PARAM: "the firmware refuses these values (its limits are OHACP_CFG_ANC_*_MAX)",
                   ST.UNSUPPORTED: "this earphone cannot do it",
                   ST.UNKNOWN_OPCODE: "not a development firmware with ANC debugging"}.get(got.status, "")
            raise Stop(f"{what}: {ST.name(got.status)}{', ' + why if why else ''}", REFUSED.get(got.status, "refused"))
        return got.body

    def connect(self):
        info = self.phone.connect()
        hello = messages.hello(self.ok(self.app.hello(), "HELLO"))
        if not info.flags & INFO_FLAG.DEV_MODE or not hello.features & FEAT.ANC_DEBUG:
            raise Stop("this earphone has no ANC debugging: it needs development firmware (OHACP_CFG_ANC_DEBUG)", "no_debug_firmware")
        self.rx_max, self.features, self.device_id = hello.rx_max, hello.features, info.device_id
        self.caps, page = {}, 0
        while page is not None:
            r = wire.Reader(self.ok(self.app.request(OP.GET_CAPABILITIES, bytes([page]), session=0), "GET_CAPABILITIES"), "capabilities")
            r.u8(), (more := r.u8())
            for kind, value in r.tlvs():
                self.caps.setdefault(kind & 0x7F, []).append(value)
            page = page + 1 if more else None

    def bind(self):
        key, since = os.urandom(16), len(self.phone.events)
        got = self.app.request(OP.BIND_REQUEST, key + bytes([ALL]), session=0)
        if got.status != ST.ACCEPTED:
            raise Stop(f"BIND_REQUEST: {ST.name(got.status)}", "not_bound")
        self.say("Confirm on the earphone if it asks.")
        e = self.phone.wait(lambda: self.phone.event(EV.BIND_RESULT, since), 35000)
        if e is None or e.value[1] != ST.OK:
            raise Stop("the earphone did not accept the binding", "not_bound")
        self.app.binding = Binding(e.value[0], key, e.value[2])

    def login(self):
        got = self.app.authenticate()
        if got.status != ST.OK:
            raise Stop(f"the earphone does not know this binding any more ({ST.name(got.status)}): "
                       "delete device.json in the project and bind again", "binding_unknown")

    def text(self, kind):
        """MODEL, FW_VERSION or CHIP of the capabilities."""
        return self.caps[kind][0].decode("utf-8", "replace") if kind in self.caps else ""

    def battery(self):
        """Percent, None when the earphone does not know."""
        r = wire.Reader(self.ok(self.app.request(OP.GET_STATUS), "GET_STATUS"), "GET_STATUS")
        level = {k & 0x7F: v for k, v in r.tlvs()}.get(TLV.BATTERY, b"\xff")[0]
        return level if level <= 100 else None

    def rate(self):
        for raw in self.caps.get(TLV.CODEC_CAP, []):
            c = messages.codec_cap(raw)
            if c.codec == CODEC.PCM and c.layouts == 1 << LAYOUT.ANC_MEASURE:
                return next(hz for code, hz in RATE_HZ.items() if c.rates >> code & 1)
        raise Stop("the earphone cannot make measurements: it has no offline storage", "no_storage")

    def measure(self, stimulus, duration_ms, flags=0, repeats=1, pause_ms=0, start_hz=0, amplitude=0, rise=0):
        """Makes a measurement and takes it off the earphone: ([outer mic], [inner mic]), samples."""
        since, rate = len(self.phone.events), self.rate()
        body = wire.pack("BBBBHHHHI", stimulus, flags, repeats, 0, duration_ms, pause_ms, start_hz, amplitude, rise)
        got = self.app.measure(body)
        for _ in range(20):               # deleted recordings are erased a little later
            if got.status not in (ST.STORAGE_FULL, ST.BUSY):
                break
            self.phone.run(500)
            since, got = len(self.phone.events), self.app.measure(body)
        recording = wire.Reader(self.ok(got, "ANC_MEASURE"), "ANC_MEASURE").u32()
        ms, start = repeats * (duration_ms + pause_ms), self.phone.now()

        def ended():
            self.progress("record", min(1, (self.phone.now() - start) / ms))
            return self.cancelled() or stopped()

        def stopped():
            return self.phone.event(EV.RECORDING_STATE, since, lambda v: v.recording == recording and v.state == RECSTATE.STOPPED)
        self.phone.wait(ended, ms + 10000)
        try:
            if self.cancelled():
                self.app.request(OP.STOP_RECORDING, wire.pack("I", recording))
                self.phone.wait(stopped, 3000)
                raise Stop("stopped", "cancelled")
            if (e := stopped()) is None:
                raise Stop("the measurement did not end", "no_end")
            if e.value.reason != RECREASON.DEVICE_LOCAL:
                raise Stop(f"the measurement was interrupted ({RECREASON.name(e.value.reason)}): repeat it", "interrupted")
            mics = self.take(recording, ms)
        finally:
            if stopped():
                self.app.request(OP.DELETE_RECORDING, wire.pack("I", recording))
        return rate, mics

    def take(self, recording, ms):
        got = messages.recording_info(self.ok(self.app.request(OP.GET_RECORDING_INFO, wire.pack("IH", recording, 0)), "GET_RECORDING_INFO"))
        segments = got[2]
        if len(segments) != 1 or segments[0][0].layout != LAYOUT.ANC_MEASURE:
            raise Stop("the earphone returned something else than a measurement")
        rec = self.phone.streams.rec(recording)
        rec.segments = {segments[0][0].number: segments[0][0]}
        want, since = -(-ms // FRAME_MS), len(self.phone.events)
        status, handle = self.app.fetch(recording)
        if status != ST.OK:
            raise Stop(f"FETCH: {ST.name(status)}")

        def arrived():
            self.progress("fetch", min(1, len(rec.fetched) / (2 * want)))
            return self.cancelled() or self.phone.event(EV.FETCH_DONE, since, lambda v: v[0] == handle)
        done = self.phone.wait(arrived, 60000 + 20 * ms)
        if self.cancelled():
            raise Stop("stopped", "cancelled")
        if done is None:
            raise Stop("the transfer did not end", "no_end")
        self.progress("fetch", 1)
        mics = []
        for track in (0, 1):
            frames = [rec.fetched.get((track, s)) for s in range(want)]
            lost = [f for f in frames if not isinstance(f, bytes)]
            if lost:
                why = {GAP.name(f) for f in lost if isinstance(f, int)}
                raise Stop(f"{len(lost)} of {want} frames are missing ({', '.join(sorted(why)) or 'not sent'}): repeat the "
                           "measurement; if it happens again, the earphone's storage is too slow or its polls too far apart", "gaps")
            samples = array.array("h", b"".join(frames))
            if sys.byteorder == "big":
                samples.byteswap()
            mics.append(samples)
        return mics

    def load(self, block):
        size, offset, body = min(self.rx_max - 8 - 4, 256), 0, b""
        while offset < len(block):
            part = block[offset:offset + size]
            body = self.ok(self.app.request(OP.ANC_LOAD, wire.pack("HH", offset, len(block)) + part), "ANC_LOAD")
            offset += len(part)
        return messages.noise(body)

    def listen(self, mode, level=0):
        return messages.noise(self.ok(self.app.request(OP.SET_NOISE_CONTROL, bytes([mode, level, 0])), "SET_NOISE_CONTROL"))

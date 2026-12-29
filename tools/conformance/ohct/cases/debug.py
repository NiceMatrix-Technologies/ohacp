# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""ANC debugging of development firmware (spec 3.13)."""
from .. import messages, wire
from ..registry import CODEC, EV, FEAT, INFO_FLAG, LAYOUT, OP, RATE_HZ, RECREASON, RECSTATE, RETAIN, ST, STIMULUS, TLV
from ..suite import case
from .options import noise
from .store import catch_up, info, listed

SILENT = dict(stimulus=STIMULUS.SILENT, duration_ms=300)
SWEEP = dict(stimulus=STIMULUS.SWEEP, repeats=2, duration_ms=200, pause_ms=55, start_hz=200, amplitude=300)   # quiet


def body(stimulus, duration_ms, flags=0, repeats=1, pause_ms=0, start_hz=0, amplitude=0, growth=0):
    return wire.pack("BBBBHHHHI", stimulus, flags, repeats, 0, duration_ms, pause_ms, start_hz, amplitude, growth)


def measure_rate(t):
    """Sample rate of the CODEC_CAP for measurements."""
    found = [c for c in (messages.codec_cap(v) for v in t.caps[TLV.CODEC_CAP]) if c.layouts >> LAYOUT.ANC_MEASURE & 1]
    t.equal([(c.codec, c.layouts) for c in found], [(CODEC.PCM, 1 << LAYOUT.ANC_MEASURE)], "CODEC_CAP for measurements")
    rates = [hz for code, hz in RATE_HZ.items() if found[0].rates >> code & 1]
    t.equal(len(rates), 1, "sample rates of the CODEC_CAP for measurements")
    return rates[0]


def measurable(t):
    if not t.has(FEAT.OFFLINE):
        t.skip("the device has no offline storage")
    t.call(False)


def start(t, app, **how):
    since = t.mark()
    r = wire.Reader(t.ok(app.measure(body(**how))), "ANC_MEASURE response")
    recording = r.u32("recording_id")
    r.end()
    t.phone.streams.rec(recording).retention = RETAIN.ARCHIVE
    e = t.event(EV.RECORDING_STATE, since, lambda v: v.recording == recording)
    t.equal(tuple(e.value[1:]), (RECSTATE.CAPTURING, RETAIN.ARCHIVE, RECREASON.CLIENT), "RECORDING_STATE at the start")
    return recording


def reported(t, app):
    return TLV.RECORDING_STATE in {k & 0x7F for k, _ in wire.Reader(t.ok(app.request(OP.GET_STATUS)), "GET_STATUS response").tlvs()}


def ended(t, recording, since, ms=3000):
    return t.event(EV.RECORDING_STATE, since, lambda v: v.recording == recording and v.state == RECSTATE.STOPPED, ms)


@case("3.13-1", "ANC debugging exists only in development firmware", "3.13")
def only_development(t):
    dev = t.phone.info.flags & INFO_FLAG.DEV_MODE
    if t.has(FEAT.ANC_DEBUG):
        t.check(dev, "ANC_DEBUG without DEV_MODE")
        if t.has(FEAT.OFFLINE):
            measure_rate(t)
        else:
            t.status(t.app.measure(body(**SILENT)), ST.UNSUPPORTED)
    elif not dev:
        for op in (OP.ANC_MEASURE, OP.ANC_LOAD):
            t.status(t.app.request(op, bytes(20)), ST.UNKNOWN_OPCODE)


@case("3.13-2", "A measurement: both microphones, complete, only for who asked", "3.13", FEAT.ANC_DEBUG, "options")
def measurement(t):
    measurable(t)
    other = t.two_sessions()[1] if t.hello.sessions > 1 else None      # bound before the measurement
    app, rate, since = t.app, measure_rate(t), t.mark()
    before, began = noise(t, app), t.phone.now()
    recording = start(t, app, **SWEEP)
    t.status(app.measure(body(**SILENT)), ST.BAD_STATE)
    t.status(app.request(OP.ANC_LOAD, wire.pack("HH", 0, 32) + bytes(8)), ST.BAD_STATE)
    t.status(app.request(OP.ACQUIRE_CONTROL), ST.CONTROLLED_BY_OTHER)
    t.check(reported(t, app), "no RECORDING_STATE in GET_STATUS")
    t.check(not other or not reported(t, other), "GET_STATUS reports the measurement to another binding")
    e = ended(t, recording, since)
    t.equal(e.value.reason, RECREASON.DEVICE_LOCAL, "reason at the end")
    t.check(e.ms - began >= 510 - t.phone.transport.jitter_ms, f"ended after {e.ms - began} ms instead of 510 ms")
    t.equal(noise(t, app), before, "noise state after the measurement")
    entry = next(i for i in listed(t, app)[1] if i.recording == recording)
    t.equal((entry.layout, entry.tracks, entry.segments, entry.retention), (LAYOUT.ANC_MEASURE, 2, 1, RETAIN.ARCHIVE), "list entry")
    segment, _, ends = info(t, app, recording)[0][0]
    t.equal({(s.codec, RATE_HZ[s.rate], s.spf) for s in segment.tracks}, {(CODEC.PCM, rate, rate // 100)}, "tracks")
    t.equal(ends, {0: 51, 1: 51}, "frames of 10 ms")
    got = catch_up(t, app, recording)
    t.equal(sum(isinstance(v, bytes) for v in got.values()), 102, "frames with audio")
    if other:
        t.check(recording not in [i.recording for i in listed(t, other)[1]], "the measurement is listed for another binding")
    t.ok(t.delete(app, recording))


@case("3.13-3", "Measurements: wrong values, and an early stop", "3.13", FEAT.ANC_DEBUG, "options")
def refused(t):
    measurable(t)
    app, half = t.app, measure_rate(t) // 2
    for change in (dict(stimulus=2), dict(flags=1), dict(repeats=0), dict(repeats=17), dict(duration_ms=99), dict(duration_ms=60001),
                   dict(pause_ms=5001), dict(start_hz=0), dict(start_hz=half), dict(amplitude=0), dict(amplitude=32768)):
        got = app.measure(body(**{**SWEEP, **change}))
        t.check(got.status == ST.INVALID_PARAM, f"a sweep with {change}: {ST.name(got.status)}")
    for change in (dict(repeats=2), dict(pause_ms=1), dict(start_hz=1), dict(amplitude=1), dict(growth=1)):
        got = app.measure(body(**{**SILENT, **change}))
        t.check(got.status == ST.INVALID_PARAM, f"no sound, but {change}: {ST.name(got.status)}")
    t.status(app.measure(body(**SILENT)[:15]), ST.INVALID_PARAM)
    since, recording = t.mark(), start(t, app, stimulus=STIMULUS.SILENT, duration_ms=1000)
    t.phone.run(200)
    t.stop(app, recording)
    t.equal(ended(t, recording, since).value.reason, RECREASON.CLIENT, "reason after STOP_RECORDING")
    t.ok(t.delete(app, recording))


@case("3.13-4", "A call stops a measurement; none during a call", "3.13", FEAT.ANC_DEBUG, "options")
def during_call(t):
    measurable(t)
    app, since = t.app, t.mark()
    recording = start(t, app, stimulus=STIMULUS.SILENT, duration_ms=2000 if t.simulated else 60000)
    t.phone.run(200)
    t.call()
    t.equal(ended(t, recording, since).value.reason, RECREASON.CALL_START, "reason after the call came in")
    t.status(app.measure(body(**SILENT)), ST.BAD_STATE)
    t.status(app.request(OP.ANC_LOAD, wire.pack("HH", 0, 32) + bytes(8)), ST.BAD_STATE)
    t.call(False)
    t.ok(t.delete(app, recording))


@case("3.13-5", "Parameters are loaded only whole and signed", "3.13", FEAT.ANC_DEBUG, "options")
def load(t):
    t.call(False)
    app, before = t.app, noise(t, t.app)

    def piece(offset, total, data):
        return app.request(OP.ANC_LOAD, wire.pack("HH", offset, total) + data)
    block = wire.pack("IBBhhhBBBB", 1, 1, 1, 100, 0, 0, 0, 0, 0, 0) + bytes(16)      # harmless, but not signed
    t.equal(t.ok(piece(0, 32, block[:20])), b"", "response before the last piece")
    t.status(piece(20, 32, block[20:]), ST.NOT_PERMITTED)
    for what, args in (("a beginning in the middle", (20, 32, block[20:])), ("a block that is too short", (0, 31, block[:20])),
                       ("a block that is too long", (0, 393, block[:20])), ("more than the block", (0, 32, block + b"\0")),
                       ("no data", (0, 32, b""))):
        got = piece(*args)
        t.check(got.status == ST.INVALID_PARAM, f"{what}: {ST.name(got.status)}")
    t.ok(piece(0, 32, block[:10]))
    t.status(piece(11, 32, block[11:]), ST.INVALID_PARAM)
    t.ok(piece(0, 32, block[:10]))
    t.status(piece(10, 52, block[10:]), ST.INVALID_PARAM)
    t.equal(noise(t, app), before, "noise state after refused parameters")

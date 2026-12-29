# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""Live recording: segments, frames, gaps, configurations, control (spec chapter 4, 5.1-5.3, 5.7, 5.8)."""
from .. import wire
from ..codecs import spf
from ..messages import rec_state
from ..registry import (CODEC, DUR_US, EV, FEAT, GAP, LAYOUT, OP, RATE_HZ, RECREASON, RECSTATE, RETAIN, SEGEND, SEGSTART, ST,
                        TLV)
from ..suite import case


def recording_status(t, app):
    """RECORDING_STATE of GET_STATUS, or None."""
    r = wire.Reader(t.ok(app.request(OP.GET_STATUS)), "GET_STATUS response")
    raw = {k & 0x7F: v for k, v in r.tlvs()}.get(TLV.RECORDING_STATE)
    return raw and rec_state(raw)


def state_event(t, since, recording, state, ms=3000):
    return t.event(EV.RECORDING_STATE, since, lambda v: v.recording == recording and v.state == state, ms,
                   what=RECSTATE.name(state)).value


def complete(t, rec, allow=(), slack=0):
    """Every frame of every ended segment arrived as audio, silence or a gap with an allowed reason."""
    t.check(rec.tracks and rec.ends, "no audio or no SEGMENT_ENDED")
    for n, track in rec.tracks.items():
        first = min(d.first_seq for s in rec.segments.values() for d in s.tracks if d.track == n)
        missing = track.missing(first, rec.end_seq(n))
        t.check(len(missing) <= slack, f"track {n}: {len(missing)} frames neither sent nor reported as a gap, first {missing[:3]}")
        extra = [s for s in track.frames if s >= rec.end_seq(n)]
        t.check(not extra, f"track {n}: {len(extra)} frames beyond end_seq {rec.end_seq(n)}")
        other = {GAP.name(g) for g in rec.gaps(n).values() if g not in allow}
        if other and t.simulated:
            t.check(False, f"track {n}: gaps {sorted(other)} on a link without losses")
        elif other:
            t.note(f"track {n}: gaps with reason {', '.join(sorted(other))}")
        t.check(rec.audio(n), f"track {n}: no audio frame at all")


def duration_ms(rec, number, track):
    d = next(d for d in rec.segments[number].tracks if d.track == track)
    return (rec.ends[number].ends[track] - d.first_seq) * d.spf * 1000 / RATE_HZ[d.rate]


@case("5.1-1", "A recording waits for the call, captures it and waits again", "5.1, 4.4", stage="record")
def armed(t):
    app = t.app
    t.call(False)
    since = t.mark()
    recording, _ = t.start(app)
    t.equal(state_event(t, since, recording, RECSTATE.ARMED).reason, RECREASON.CLIENT, "reason of the state ARMED")
    t.event(EV.CONTROL_CHANGED, since, lambda v: v[0] == app.session)
    t.equal(recording_status(t, app).state, RECSTATE.ARMED, "state in GET_STATUS")
    t.call()
    s = t.event(EV.SEGMENT_STARTED, since, lambda v: v.recording == recording).value
    t.equal(s.number, 0, "number of the first segment")
    t.check(s.reason in (SEGSTART.CALL_START, SEGSTART.RECORDING_START), f"start reason {SEGSTART.name(s.reason)}")
    t.check(all(d.first_seq == 0 for d in s.tracks), "first_seq of the first segment is not 0")
    state_event(t, since, recording, RECSTATE.CAPTURING)
    begin = t.phone.now()
    t.phone.run(12000)
    if not t.simulated:
        t.note("12 s of the call recorded")
    t.call(False)
    passed = t.phone.now() - begin
    e = t.event(EV.SEGMENT_ENDED, since, lambda v: v.recording == recording).value
    t.equal(SEGEND.name(e.reason), "CALL_END", "end reason")
    t.phone.run(500)
    rec = t.phone.streams.rec(recording)
    complete(t, rec)
    for d in s.tracks:
        ms = duration_ms(rec, 0, d.track)
        t.check(abs(ms - passed) < 700 + 4 * t.phone.transport.jitter_ms + passed * (0 if t.simulated else 0.1),
                f"track {d.track}: {ms:.0f} ms of frames in {passed} ms of the call")
        if t.has(FEAT.TIME_ANCHOR) and not rec.tracks[d.track].anchors:
            t.note(f"track {d.track}: no TIME_ANCHOR in {passed / 1000:.0f} s (about every 10 s recommended)")
    ended = t.mark()
    t.stop(app, recording)
    state_event(t, ended, recording, RECSTATE.STOPPED)
    t.stop(app, recording)                               # repeating is harmless (3.7)


@case("5.1-2", "START and STOP during a call; a repeated START returns the same recording", "5.1, 5.2", stage="record")
def in_call(t):
    app = t.app
    t.call()
    since = t.mark()
    recording, chosen = t.start(app)
    s = t.event(EV.SEGMENT_STARTED, since, lambda v: v.recording == recording).value
    t.equal(SEGSTART.name(s.reason), "RECORDING_START", "start reason")
    t.phone.run(1500)
    t.equal(t.start(app), (recording, chosen), "repeated START_RECORDING")
    t.phone.run(1000)
    stop = t.mark()
    t.stop(app, recording)
    e = t.event(EV.SEGMENT_ENDED, stop, lambda v: v.recording == recording).value
    t.equal(SEGEND.name(e.reason), "RECORDING_STOP", "end reason")
    state_event(t, stop, recording, RECSTATE.STOPPED)
    t.phone.run(300)
    complete(t, t.phone.streams.rec(recording))
    t.check(recording_status(t, app) is None, "RECORDING_STATE in GET_STATUS after the recording stopped")
    again = t.start(app)[0]
    t.check(again != recording, "a new recording has the recording_id of the previous one")
    t.stop(app, again)


@case("5.1-3", "STOP_AT_CALL_END ends the recording with the call", "5.1", stage="record")
def stop_at_end(t):
    app = t.app
    t.call()
    since = t.mark()
    recording, _ = t.start(app, flags=1)
    t.phone.run(1500)
    t.call(False)
    t.equal(state_event(t, since, recording, RECSTATE.STOPPED).reason, RECREASON.CALL_END, "reason of the state STOPPED")
    t.phone.run(300)
    complete(t, t.phone.streams.rec(recording))


@case("5.1-4", "Preferences: the first feasible one is chosen, invalid requests are refused", "5.1", stage="record")
def preferences(t):
    app, good = t.app, t.configs()[0]
    t.call(False)
    lc3 = wire.pack("6B", good[0], CODEC.LC3, good[2], good[3], 0, 0)

    def ask(retention, count, prefs):
        return app.request(OP.START_RECORDING, wire.pack("BBB", retention, 0, count) + prefs)
    t.status(ask(RETAIN.LIVE, 1, lc3), ST.NO_SUPPORTED_CONFIG)
    t.status(ask(RETAIN.LIVE, 0, b""), ST.INVALID_PARAM)
    t.status(ask(RETAIN.LIVE, 9, good * 9), ST.INVALID_PARAM)
    t.status(ask(RETAIN.LIVE, 2, good), ST.INVALID_PARAM)
    for bit, retention in ((FEAT.SPOOL, RETAIN.SPOOL), (FEAT.OFFLINE, RETAIN.ARCHIVE)):
        if not t.has(bit):
            t.status(ask(retention, 1, good), ST.UNSUPPORTED)
    recording, chosen = t.start(app, prefs=[lc3, good])
    t.equal(chosen, 1, "chosen, when only the second preference is feasible")
    t.stop(app, recording)


@case("1.4-1", "Reserved bits in requests are ignored", "1.4", stage="record")
def reserved_bits(t):
    app = t.app
    t.call()
    config = t.configs()[0]
    since = t.mark()
    got = app.request(OP.START_RECORDING, bytes([RETAIN.LIVE, 0xFE, 1]) + config[:5] + b"\x5a")
    recording = wire.Reader(t.ok(got)).u32()
    t.phone.streams.rec(recording).retention = RETAIN.LIVE
    t.event(EV.SEGMENT_STARTED, since, lambda v: v.recording == recording)
    t.phone.run(500)
    t.check(t.phone.event(EV.RECORDING_STATE, since, lambda v: v.state == RECSTATE.STOPPED) is None, "the recording stopped")
    t.stop(app, recording)


@case("4.3-1", "Every declared configuration delivers valid frames", "4.3, 4.4", stage="record")
def all_configs(t):
    app = t.app
    t.call()
    every = t.configs()
    todo = every if t.simulated else every[:t.options.configs]
    if len(todo) < len(every):
        t.note(f"{len(todo)} of {len(every)} declared configurations tested (--configs)")
    offered = 0
    for c in todo:
        layout, codec, rate, dur, _, _ = c
        since = t.mark()
        got = app.request(OP.START_RECORDING, b"\0\0\1" + c)
        if got.status == ST.NO_SUPPORTED_CONFIG:         # not feasible with this call codec
            continue
        recording = wire.Reader(t.ok(got)).u32()
        t.phone.streams.rec(recording).retention = RETAIN.LIVE
        name = f"{LAYOUT.name(layout)} {CODEC.name(codec)} {RATE_HZ[rate]} Hz {DUR_US[dur] / 1000:g} ms"
        s = t.event(EV.SEGMENT_STARTED, since, lambda v, i=recording: v.recording == i, what=f"for {name}").value
        got = {(s.layout, d.codec, d.rate, d.spf) for d in s.tracks}
        t.equal(got, {(layout, codec, rate, spf(rate, dur))}, f"segment description for {name}")
        t.phone.run(1000)
        t.stop(app, recording)
        t.phone.run(200)
        complete(t, t.phone.streams.rec(recording))
        offered += 1
    t.check(offered, "no declared configuration can be recorded in this call")
    t.note(f"{offered} configurations recorded")


@case("4.4-1", "Moving the call audio away and back ends and starts a segment", "4.4", stage="record")
def route(t):
    app = t.app
    t.call()
    since = t.mark()
    recording, _ = t.start(app)
    t.phone.run(1000)
    t.check(t.op.route(False), "no CALL_STATE event for the route change")
    e = t.event(EV.SEGMENT_ENDED, since, lambda v: v.recording == recording).value
    t.equal(SEGEND.name(e.reason), "ROUTE_AWAY", "end reason")
    t.phone.run(1500)
    t.check(t.op.route(True), "no CALL_STATE event for the route change")
    s = t.event(EV.SEGMENT_STARTED, since, lambda v: v.recording == recording and v.number == 1).value
    t.equal(SEGSTART.name(s.reason), "ROUTE_RETURN", "start reason")
    t.phone.run(1000)
    t.stop(app, recording)
    t.phone.run(300)
    complete(t, t.phone.streams.rec(recording))


@case("5.3-1", "SET_STREAM_CONFIG changes the configuration in a new segment", "5.3", stage="record")
def set_config(t):
    app = t.app
    t.call()
    configs = t.configs()
    since = t.mark()
    recording, _ = t.start(app, prefs=configs[:1])
    t.phone.run(1000)
    body = wire.pack("IB", recording, 1) + configs[-1]
    got = app.request(OP.SET_STREAM_CONFIG, body)
    if got.status == ST.UNSUPPORTED:
        t.stop(app, recording)
        t.note("SET_STREAM_CONFIG is not supported (allowed on the lowest tier, 1.6)")
        return
    t.status(got, ST.OK, ST.NO_SUPPORTED_CONFIG)
    if got.status == ST.OK and configs[-1] != configs[0]:
        t.equal(got.body, b"\0", "chosen")
        e = t.event(EV.SEGMENT_ENDED, since, lambda v: v.recording == recording).value
        t.equal(SEGEND.name(e.reason), "CONFIG_CHANGE", "end reason")
        s = t.event(EV.SEGMENT_STARTED, since, lambda v: v.recording == recording and v.number == 1).value
        t.equal(SEGSTART.name(s.reason), "CLIENT_REQUEST", "start reason")
        t.equal((s.layout, s.tracks[0].codec, s.tracks[0].rate), tuple(configs[-1][:3]), "configuration of the new segment")
    t.phone.run(1000)
    t.status(app.request(OP.SET_STREAM_CONFIG, wire.pack("IB", recording ^ 0x5A, 1) + configs[0]), ST.NOT_FOUND)
    t.status(app.request(OP.SET_STREAM_CONFIG, wire.pack("IB", recording, 0)), ST.INVALID_PARAM)
    t.stop(app, recording)
    t.phone.run(300)
    complete(t, t.phone.streams.rec(recording))

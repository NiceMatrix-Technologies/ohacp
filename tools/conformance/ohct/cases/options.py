# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""Noise control, recording notice, automatic recording (spec 3.10, 5.9, 5.11)."""
import zlib

from .. import messages, wire
from ..registry import (EV, FEAT, LAYOUT, LISTEN, NOISECAP, NOTICE, NOTICECAP, OP, RECREASON, RECSTATE, RETAIN, ST, TLV)
from ..suite import case
from .store import catch_up, info, light, listed

SILENT_FRAME = bytes(84)            # IMA ADPCM, 8 kHz, 20 ms: header 0, all codes 0


def noise(t, app):
    return messages.noise(t.ok(app.request(OP.GET_NOISE_CONTROL)))


@case("3.10-1", "Noise control: settings, limits, events", "3.10", FEAT.NOISE_CONTROL, "options")
def noise_control(t):
    app = t.app
    modes, anc, transparency = messages.noise_cap(t.caps[TLV.NOISE_CAP][0])
    before = noise(t, app)
    choices = [(LISTEN.OFF, 0, 0)]
    if modes & NOISECAP.ANC:
        choices += [(LISTEN.ANC, 0, 0)] + ([(LISTEN.ANC, anc, 0)] if anc else [])
    if modes & NOISECAP.TRANSPARENCY:
        choices += [(LISTEN.TRANSPARENCY, transparency, 0)]
    if modes & NOISECAP.UPLINK_NR:
        choices += [(LISTEN.OFF, 0, 1)]
    for c in choices + choices[1:2]:
        since, old = t.mark(), noise(t, app)
        got = messages.noise(t.ok(app.request(OP.SET_NOISE_CONTROL, bytes(c))))
        t.equal(tuple(got[:3]), c, "noise state after SET_NOISE_CONTROL")
        t.equal(noise(t, app), got, "GET_NOISE_CONTROL after SET_NOISE_CONTROL")
        if tuple(old[:3]) != c:
            t.event(EV.NOISE_STATE, since, lambda v, w=got: v == w)
    wrong = [((LISTEN.ANC, anc + 1, 0), ST.UNSUPPORTED), ((LISTEN.TRANSPARENCY, transparency + 1, 0), ST.UNSUPPORTED),
             ((3, 0, 0), ST.INVALID_PARAM), ((LISTEN.OFF, 0, 2), ST.INVALID_PARAM)]
    if not modes & NOISECAP.UPLINK_NR:
        wrong.append(((LISTEN.OFF, 0, 1), ST.UNSUPPORTED))
    for c, status in wrong:
        got = app.request(OP.SET_NOISE_CONTROL, bytes(c))
        t.check(got.status == status, f"SET_NOISE_CONTROL {c}: {ST.name(got.status)}, expected {ST.name(status)}")
    kept = noise(t, app)
    t.phone.disconnect()
    t.phone.run(300)
    t.login(app)
    t.equal(noise(t, app), kept, "noise state after a reconnection")
    app.request(OP.SET_NOISE_CONTROL, bytes(before[:3]))


@case("3.10-2", "A change on the earphone is reported", "3.10", FEAT.NOISE_CONTROL, "options")
def noise_local(t):
    app, since = t.app, t.mark()
    t.op.do("listen")
    e = t.event(EV.NOISE_STATE, since, ms=3000 if t.simulated else 60000, what="after the change on the earphone")
    t.equal(noise(t, app), e.value, "GET_NOISE_CONTROL after the change")
    app.request(OP.SET_NOISE_CONTROL, bytes(3))


def write_notice(t, app, audio, crc, offset=0, lang=b"en"):
    """Writes the notice in pieces; returns the last response."""
    size = min(t.hello.rx_max - 8 - 13 - len(lang), 256)
    while True:
        part = audio[offset:offset + size]
        got = app.request(OP.WRITE_NOTICE_AUDIO, wire.pack("IIIB", offset, len(audio), crc, len(lang)) + lang + part)
        offset += len(part)
        if got.status != ST.OK or offset >= len(audio):
            return got


@case("5.11-1", "Recording notice: writing, checking, switching", "5.11", FEAT.RECORDING_NOTICE, "options")
def notice(t):
    app = t.app
    t.call(False)
    flags, max_ms = messages.notice_cap(t.caps[TLV.NOTICE_CAP][0])

    def state():
        return messages.notice_state(t.ok(app.request(OP.GET_RECORDING_NOTICE)))
    first = state()
    if not flags & NOTICECAP.WRITABLE:
        t.check(first.clip_ms, "a notice that cannot be written and is not built in")
        t.ok(app.request(OP.SET_RECORDING_NOTICE, b"\0"))
        return
    audio = SILENT_FRAME * min(25, max_ms // 20)
    crc = zlib.crc32(audio)
    t.status(write_notice(t, app, audio, crc ^ 1), ST.INVALID_PARAM)
    t.equal((state().clip_ms, state().clip_crc), (0, 0), "notice after a wrong CRC")
    t.ok(app.request(OP.SET_RECORDING_NOTICE, b"\0"))
    t.status(app.request(OP.SET_RECORDING_NOTICE, b"\1"), ST.BAD_STATE)
    t.status(app.request(OP.WRITE_NOTICE_AUDIO, wire.pack("IIIB", 0, 85, crc, 0) + b"\0"), ST.INVALID_PARAM)
    t.status(app.request(OP.WRITE_NOTICE_AUDIO, wire.pack("IIIB", 0, (max_ms // 20 + 1) * 84, crc, 0) + b"\0"), ST.INVALID_PARAM)
    head = wire.pack("IIIB", 0, len(audio), crc, 2) + b"en"
    t.ok(app.request(OP.WRITE_NOTICE_AUDIO, head + audio[:20]))
    t.status(app.request(OP.WRITE_NOTICE_AUDIO, wire.pack("IIIB", 40, len(audio), crc, 2) + b"en" + audio[40:60]), ST.INVALID_PARAM)
    t.ok(write_notice(t, app, audio, crc))
    s = state()
    t.equal((s.clip_ms, s.clip_crc, s.lang), (len(audio) // 84 * 20, crc, "en"), "notice after writing it")
    on = messages.notice_state(t.ok(app.request(OP.SET_RECORDING_NOTICE, b"\1")))
    t.equal(on.enabled, 1, "enabled after switching on")


@case("5.11-2", "The notice plays once per call and never delays the recording", "5.11", FEAT.RECORDING_NOTICE, "options")
def notice_plays(t):
    app = t.app
    flags, max_ms = messages.notice_cap(t.caps[TLV.NOTICE_CAP][0])
    t.call(False)
    if flags & NOTICECAP.WRITABLE:
        audio = SILENT_FRAME * min(25, max_ms // 20)
        t.ok(write_notice(t, app, audio, zlib.crc32(audio)))
    t.ok(app.request(OP.SET_RECORDING_NOTICE, b"\1"))
    config = next((c for c in t.configs() if c[0] in (LAYOUT.DUAL, LAYOUT.MIX, LAYOUT.UPLINK)), t.configs()[0])
    since = t.mark()
    recording, _ = t.start(app, prefs=[config])
    t.call()
    if flags & NOTICECAP.WRITABLE:
        t.status(app.request(OP.WRITE_NOTICE_AUDIO, wire.pack("IIIB", 0, 84, 1, 0) + b"\0"), ST.BAD_STATE)
    e = t.event(EV.NOTICE_STATE, since, ms=max_ms + 5000)
    want = (NOTICE.PLAYED,) if flags & NOTICECAP.UPLINK else (NOTICE.LOCAL_ONLY,)
    t.check(e.value[0] == recording and e.value[1] in want, f"NOTICE_STATE: recording {e.value[0]}, {NOTICE.name(e.value[1])}")
    active = t.phone.event(EV.CALL_STATE, since, lambda v: v.state == 3)
    started = t.phone.event(EV.SEGMENT_STARTED, since)
    t.check(started.ms - active.ms <= 500 + t.phone.transport.jitter_ms, "the recording started later than the call audio")
    after = t.mark()
    t.phone.run(2000)
    t.stop(app, recording)
    again = t.start(app, prefs=[config])[0]
    t.phone.run(2500)
    t.stop(app, again)
    if t.phone.event(EV.NOTICE_STATE, after):
        t.note("a second recording in the same call plays the notice again")
    t.ok(app.request(OP.SET_RECORDING_NOTICE, b"\0"))


@case("5.9-2", "Automatic recording: one per call, also without a phone", "5.9", FEAT.AUTO_CAPTURE, "options")
def policy(t):
    app = t.app
    t.call(False)
    keep = policy_retention(t)
    t.status(set_policy(t, app, 1, RETAIN.LIVE), ST.INVALID_PARAM, ST.UNSUPPORTED)
    t.status(app.request(OP.SET_CAPTURE_POLICY, wire.pack("4B", 1, keep, 1, 0)), ST.INVALID_PARAM)
    before = {i.recording for i in listed(t, app)[1]}
    was, since = policy_in_force(t, app), t.mark()
    t.ok(set_policy(t, app, 1))
    if was != (1, keep):
        t.equal(t.event(EV.CAPTURE_POLICY, since).value, (1, keep), "CAPTURE_POLICY after it was switched on")
    t.equal(policy_in_force(t, app), (1, keep), "CAPTURE_POLICY in GET_STATUS")
    try:
        new = two_calls(t, app, before)
    finally:
        t.login(app)
        since = t.mark()
        t.ok(set_policy(t, app, 0))
    t.equal(t.event(EV.CAPTURE_POLICY, since).value, (0, 0), "CAPTURE_POLICY after it was switched off")
    t.equal(policy_in_force(t, app), (0, 0), "CAPTURE_POLICY in GET_STATUS")
    since = t.mark()
    t.call()
    t.phone.run(1000)
    t.check(t.phone.event(EV.RECORDING_STATE, since) is None, "a recording although the policy is off")
    for i in new:
        t.ok(t.delete(app, i.recording))


@case("5.9-3", "Automatic recording: once stopped, none starts by itself in the same call", "5.9", FEAT.AUTO_CAPTURE, "options")
def stopped(t):
    app = t.app
    t.call(False)
    t.ok(set_policy(t, app, 1))
    since = t.mark()
    try:
        t.call()
        e = t.event(EV.RECORDING_STATE, since, lambda v: v.state == RECSTATE.CAPTURING).value
        t.phone.streams.rec(e.recording).retention = e.retention
        t.phone.run(1000)
        t.phone.streams.restart()
        t.ok(app.request(OP.ACQUIRE_CONTROL))
        t.stop(app, e.recording)
        since = t.mark()
        t.check(t.op.route(False), "no CALL_STATE event for the route change")
        t.phone.run(1500)
        t.check(t.op.route(True), "no CALL_STATE event for the route change")
        t.phone.run(1500)
        again = t.phone.event(EV.RECORDING_STATE, since, lambda v: v.state != RECSTATE.STOPPED)
        t.check(again is None, "another recording started by itself when the call audio came back")
        t.call(False)
    finally:
        t.ok(set_policy(t, app, 0))
    t.ok(t.delete(app, e.recording))


def policy_retention(t):
    return RETAIN.ARCHIVE if t.has(FEAT.OFFLINE) else RETAIN.SPOOL


def set_policy(t, app, on, retention=None):
    keep = policy_retention(t) if retention is None else retention
    return app.request(OP.SET_CAPTURE_POLICY, wire.pack("4B", on, keep, 1, 1) + light(t))


def policy_in_force(t, app):
    r = wire.Reader(t.ok(app.request(OP.GET_STATUS)), "GET_STATUS response")
    found = dict((k & 0x7F, v) for k, v in r.tlvs())
    t.check(TLV.CAPTURE_POLICY in found, "no CAPTURE_POLICY in GET_STATUS")
    return messages.capture_policy(found[TLV.CAPTURE_POLICY])


def two_calls(t, app, before):
    """One call with the phone connected, one without; returns the new entries of the list."""
    since = t.mark()
    t.call()
    e = t.event(EV.RECORDING_STATE, since, lambda v: v.state == RECSTATE.CAPTURING).value
    t.equal(e.reason, RECREASON.AUTO_POLICY, "reason of the automatic recording")
    t.phone.streams.rec(e.recording).retention = e.retention
    t.phone.run(1000)
    t.call(False)
    t.event(EV.RECORDING_STATE, since, lambda v: v == (e.recording, RECSTATE.STOPPED, e.retention, RECREASON.CALL_END))
    t.phone.disconnect()
    t.phone.run(500)
    t.call()
    t.phone.run(1500)
    t.call(False)
    t.phone.run(500)
    t.login(app)
    new = [i for i in listed(t, app)[1] if i.recording not in before]
    t.equal(len(new), 2, "recordings after two calls")
    offline = next(i for i in new if i.recording != e.recording)
    info(t, app, offline.recording)
    got = catch_up(t, app, offline.recording)
    t.check(any(isinstance(v, bytes) for v in got.values()), "no audio in the recording made without a phone")
    return new

# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""Control ownership and disconnections during a live recording (spec 5.7, 5.8)."""
from .. import wire
from ..registry import EV, GAP, OP, RATE_HZ, RECSTATE, ST
from ..suite import case
from .record import complete, recording_status


@case("5.7-1", "One controller at a time; control moves with the live audio", "5.7", stage="record")
def control(t):
    t.link()
    a, b = t.two_sessions()
    t.call()
    recording, _ = t.start(a)
    t.phone.run(1000)
    rec_id = wire.pack("I", recording)
    for op, body in ((OP.ACQUIRE_CONTROL, b""), (OP.STOP_RECORDING, rec_id), (OP.START_RECORDING, b"\0\0\1" + t.configs()[0]),
                     (OP.DELETE_RECORDING, rec_id)):
        got = b.request(op, body)
        want = (ST.CONTROLLED_BY_OTHER, ST.UNSUPPORTED) if op == OP.DELETE_RECORDING else (ST.CONTROLLED_BY_OTHER,)
        t.check(got.status in want, f"{OP.name(op)} without control: {ST.name(got.status)}")
    since = t.mark()
    t.ok(a.request(OP.RELEASE_CONTROL))
    t.event(EV.CONTROL_CHANGED, since, lambda v: v[0] == 0)
    t.phone.run(1000)
    t.phone.streams.restart()
    since = t.mark()
    t.ok(b.request(OP.ACQUIRE_CONTROL))
    t.event(EV.CONTROL_CHANGED, since, lambda v: v[0] == b.session)
    t.event(EV.SEGMENT_STARTED, since, lambda v: v.recording == recording, session=b.session, what="sent again to the new controller")
    before = len(t.phone.streams.rec(recording).track(0).frames)
    t.phone.run(1500)
    t.check(len(t.phone.streams.rec(recording).track(0).frames) > before, "no live audio for the new controller")
    t.stop(b, recording)
    t.phone.run(300)
    complete(t, t.phone.streams.rec(recording), allow=(GAP.LINK, GAP.UNKNOWN))


@case("5.8-1", "LIVE: the recording survives a disconnection, the lost time is a LINK gap", "5.8", stage="record")
def live_reconnect(t):
    app = t.app
    t.call()
    recording, _ = t.start(app)
    t.phone.run(1500)
    away = 3000
    t.phone.disconnect()
    t.phone.run(away)
    t.phone.connect()
    t.ok(app.hello())
    t.login(app)
    state = recording_status(t, app)
    t.check(state is not None and state.recording == recording, f"RECORDING_STATE after the reconnection: {state}")
    t.equal(state.state, RECSTATE.CAPTURING, "recording state after the reconnection")
    since = t.mark()
    t.ok(app.request(OP.ACQUIRE_CONTROL))
    t.event(EV.SEGMENT_STARTED, since, lambda v: v.recording == recording, what="sent again after ACQUIRE_CONTROL")
    t.phone.run(1500)
    t.stop(app, recording)
    t.phone.run(300)
    rec = t.phone.streams.rec(recording)
    # Audio handed to the BLE stack when the link dropped is lost without a gap (5.4): one message, or a
    # little more on a real link.
    complete(t, rec, allow=(GAP.LINK,), slack=16 if t.simulated else 100)
    for d in rec.segments[0].tracks:
        lost = sum(g == GAP.LINK for g in rec.gaps(d.track).values()) * d.spf * 1000 / RATE_HZ[d.rate]
        t.check(lost >= away * 0.9, f"track {d.track}: LINK gap of {lost:.0f} ms after {away} ms without a connection")


@case("5.8-2", "Without a controller the recording ends after 10 minutes", "5.8", stage="record")
def orphan(t):
    t.simulated_only("takes 10 minutes")
    app = t.app
    t.call()
    recording, _ = t.start(app)
    t.phone.run(1000)
    t.phone.disconnect()
    t.phone.run(9 * 60000)
    t.phone.connect()
    t.login(app)
    state = recording_status(t, app)
    t.check(state and state.recording == recording, "the recording ended before 10 minutes without a controller")
    t.phone.disconnect()
    t.phone.run(2 * 60000)
    t.phone.connect()
    t.login(app)
    t.check(recording_status(t, app) is None, "the recording goes on after more than 10 minutes without a controller")

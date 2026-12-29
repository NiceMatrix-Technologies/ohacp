# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""Two earbuds as one device: the primary role moves during a recording (spec 2.2, 5.8)."""
from .. import wire
from ..registry import COMPONENT, EV, FEAT, GAP, OP, RETAIN, SEGSTART, ST
from ..suite import case
from .options import noise
from .record import recording_status
from .store import catch_up, info, light


@case("5.8-3", "Role switch: the recording goes on, frames of the other earbud are TWS_SWITCH gaps", "2.2, 5.8", stage="earbuds")
def role_switch(t):
    phone = t.link()
    if phone.info.component not in (COMPONENT.LEFT, COMPONENT.RIGHT):
        t.skip("not an earbud of a pair (Info.component)")
    app, first = t.app, phone.info
    if t.has(FEAT.NOISE_CONTROL):
        t.ok(app.request(OP.SET_NOISE_CONTROL, b"\1\0\0"))
        noise_before = noise(t, app)
    t.call()
    keep = RETAIN.SPOOL if t.has(FEAT.SPOOL) else RETAIN.LIVE
    recording, _ = t.start(app, keep, [light(t)])
    phone.run(1500)
    rec = phone.streams.rec(recording)
    t.op.do("switch")
    t.check(phone.wait(lambda: not phone.connected, 5000 if t.simulated else 180000), "the link did not end at the role switch")
    sent = rec.track(0).next
    phone.run(1000)
    phone.connect()
    t.equal(phone.info.device_id, first.device_id, "device_id of the other earbud")
    t.check(phone.info.component != first.component, "Info.component is the same after the switch")
    t.login(app)                                         # the binding is known to both earbuds
    state = recording_status(t, app)
    t.check(state and state.recording == recording, f"recording after the switch: {state}")
    since = t.mark()
    t.ok(app.request(OP.ACQUIRE_CONTROL))
    s = t.event(EV.SEGMENT_STARTED, since, lambda v: v.recording == recording, ms=35000).value
    t.equal(SEGSTART.name(s.reason), "TWS_SWITCH", "start reason of the segment after the switch")
    t.check(s.tracks[0].first_seq >= sent, f"first_seq {s.tracks[0].first_seq} repeats frames sent before ({sent})")
    phone.run(1500)
    t.stop(app, recording)
    phone.run(300)
    t.check(any(q >= s.tracks[0].first_seq for q in rec.audio(0)), "no audio after the switch")
    if keep == RETAIN.SPOOL:
        info(t, app, recording)
        got = catch_up(t, app, recording)
        before = {got.get((0, q)) for q in range(sent)}
        t.equal({GAP.name(g) if isinstance(g, int) else type(g).__name__ for g in before}, {"TWS_SWITCH"},
                "catch-up of frames the other earbud captured")
    if t.has(FEAT.NOISE_CONTROL):
        t.equal(noise(t, app), noise_before, "noise setting after the switch")
        t.ok(app.request(OP.SET_NOISE_CONTROL, bytes(3)))
    t.status(app.request(OP.GET_RECORDING_INFO, wire.pack("IH", recording ^ 0x55, 0)), ST.NOT_FOUND, ST.UNSUPPORTED)

# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""Number of the other party (spec 5.12)."""
from .. import messages, wire
from ..registry import CALLDIR, EV, FEAT, OP, RETAIN
from ..suite import case

ALLOWED = set(b"0123456789+*#")


def plain(t, app, recording, direction, number, where):
    t.check(direction != CALLDIR.OUTGOING, f"{where}: an incoming call reported as outgoing")
    t.check(not set(number) <= ALLOWED, f"{where}: the number is not encrypted")
    out = app.cipher.number(recording, number)
    t.check(set(out) <= ALLOWED, f"{where}: decrypted to {out!r}")
    return out


def stored(t, app, recording):
    body = t.ok(app.request(OP.GET_RECORDING_INFO, wire.pack("IH", recording, 0)))
    numbers = messages.recording_info(body)[4]
    t.equal(len(numbers), 1, "CALL_NUMBER TLVs in GET_RECORDING_INFO")
    return plain(t, app, recording, *numbers[0], "GET_RECORDING_INFO")


@case("5.12-1", "The number of the other party is reported, encrypted, and kept with the recording", "5.12, 6.6",
      FEAT.CALL_NUMBER, "record")
def call_number(t):
    app = t.app
    if t.options.no_calls:
        t.skip("needs a phone call (--no-calls)")
    t.call(False)
    retention, since = t.retention(), t.mark()
    recording, _ = t.start(app, retention)
    t.check(t.op.call("call_number"), "no CALL_STATE event for the phone call")

    def reported(start):
        e = t.event(EV.CALL_NUMBER, start, lambda v: v[0] == recording, session=app.session, what="of the running recording")
        return plain(t, app, recording, *e.value[1:], "CALL_NUMBER event")
    number = reported(since)
    if t.simulated:
        t.equal(number, b"+17805550123", "number")
    t.phone.run(1500)
    t.ok(app.request(OP.RELEASE_CONTROL))
    t.phone.run(1000)
    t.phone.streams.restart()
    since = t.mark()
    t.ok(app.request(OP.ACQUIRE_CONTROL))
    t.equal(reported(since), number, "number sent again after ACQUIRE_CONTROL")
    t.call(False)
    t.stop(app, recording)
    if retention != RETAIN.LIVE:
        t.equal(stored(t, app, recording), number, "number in GET_RECORDING_INFO")
        t.phone.disconnect()
        t.phone.run(300)
        t.login(app)
        t.equal(stored(t, app, recording), number, "number after a reconnection, with another session key")
        t.delete(app, recording)

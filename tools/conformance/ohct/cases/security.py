# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""Authentication, sessions and request authentication (spec 6.4, 6.5)."""
from ..crypto import auth_values
from ..registry import EV, OP, SESSEND, ST
from ..suite import case

PING = OP.GET_STATUS


@case("6.4-1", "Mutual authentication; every challenge is new", "6.4")
def handshake(t):
    app = t.app
    nonces = set()
    for _ in range(3):
        got = t.ok(app.challenge(app.binding.id, bytes(8)))
        t.equal(len(got), 16, "length of the AUTH_CHALLENGE response body")
        want = auth_values(app.binding.key, app.binding.id, bytes(8), got[:8], t.phone.info.device_id)[0]
        t.equal(got[8:].hex(), want.hex(), "mac_d")
        nonces.add(got[:8])
    t.equal(len(nonces), 3, "different values of nonce_d in 3 challenges")


@case("6.4-2", "AUTH_PROVE only answers the latest challenge", "6.4")
def prove_order(t):
    app = t.app
    b, nonce = app.binding, bytes(range(8))
    first = t.ok(app.challenge(b.id, nonce))
    t.ok(app.challenge(b.id, nonce))
    mac = auth_values(b.key, b.id, nonce, first[:8], t.phone.info.device_id)[1]
    got = app.request(OP.AUTH_PROVE, bytes([b.id]) + mac, session=0)
    t.status(got, ST.BAD_STATE, ST.AUTH_FAILED)          # an old proof: refused either way
    latest = t.ok(app.challenge(b.id, nonce))
    mac = auth_values(b.key, b.id, nonce, latest[:8], t.phone.info.device_id)[1]
    t.ok(app.request(OP.AUTH_PROVE, bytes([b.id]) + mac, session=0))
    app.session = 0
    t.status(app.request(OP.AUTH_PROVE, bytes([b.id]) + mac, session=0), ST.BAD_STATE)


@case("6.4-3", "A wrong key and an unknown binding look the same", "6.4")
def unknown_binding(t):
    app, known = t.app, [b.id for _, b in t.bound]
    app.session = 0
    t.status(app.authenticate(wrong=True), ST.AUTH_FAILED)
    unknown = next(i for i in range(255, 0, -1) if i not in known)
    got = app.challenge(unknown, bytes(8))
    t.equal((got.status, len(got.body)), (ST.OK, 16), "AUTH_CHALLENGE for a binding that does not exist")
    t.status(app.request(OP.AUTH_PROVE, bytes([unknown]) + bytes(8), session=0), ST.AUTH_FAILED)
    t.login(app)


@case("6.4-4", "Five failed proofs lock authentication for 30 s", "6.4")
def lockout(t):
    if not t.simulated and t.options.quick:
        t.skip("takes 30 s (--quick)")
    app = t.app
    app.session = 0
    for _ in range(5):
        t.status(app.authenticate(wrong=True), ST.AUTH_FAILED)
    start = t.phone.now()
    t.status(app.authenticate(), ST.BUSY)
    t.phone.run(25000)
    t.status(app.authenticate(), ST.BUSY)
    t.phone.run(max(0, 31000 + 2 * t.phone.transport.jitter_ms - (t.phone.now() - start)))
    t.ok(app.authenticate())


@case("6.4-5", "A new session of a binding replaces the previous one", "6.4")
def replaced(t):
    app = t.app
    old, sk, since = app.session, app.sk, t.mark()
    t.ok(app.authenticate())
    t.event(EV.SESSION_ENDED, since, lambda v: v == (old, SESSEND.REPLACED))
    new, new_sk = app.session, app.sk
    app.sk = sk
    if old != new:
        t.status(app.request(PING, session=old, counter=500), ST.NOT_AUTHENTICATED, ST.AUTH_FAILED)
    app.sk = new_sk
    app.counter = 0
    t.ok(app.request(PING))


@case("6.4-6", "Sessions end with END_SESSION and with the link", "6.7")
def session_end(t):
    app = t.app
    session, since = app.session, t.mark()
    t.ok(app.request(OP.END_SESSION))
    t.event(EV.SESSION_ENDED, since, lambda v: v == (session, SESSEND.CLIENT))
    t.status(app.request(PING, session=session), ST.NOT_AUTHENTICATED, ST.AUTH_FAILED)
    app.session = 0
    t.login(app)
    session = app.session
    t.phone.disconnect()
    t.phone.run(300)
    t.phone.connect()
    t.status(app.request(PING, session=session), ST.NOT_AUTHENTICATED, ST.AUTH_FAILED)


@case("6.5-1", "A request with a wrong tag is refused and not executed", "6.5")
def wrong_tag(t):
    app, since = t.app, t.mark()
    body = b"\0\0\1" + t.configs()[0]
    t.status(app.request(OP.START_RECORDING, body, tag=b"\0\0\0\0"), ST.AUTH_FAILED)
    t.phone.run(200)
    t.check(t.phone.event(EV.RECORDING_STATE, since) is None, "a request with a wrong tag started a recording")
    t.ok(app.request(PING))


@case("6.5-2", "Replayed requests and counters too far ahead are refused", "6.5")
def replay(t):
    app = t.app
    seen = app.message(PING)
    t.ok(app.answer(app.send(seen)))
    t.status(app.answer(app.send(seen)), ST.AUTH_FAILED)
    t.ok(app.request(PING))
    t.status(app.request(PING, counter=app.counter + 1025), ST.AUTH_FAILED)
    app.counter += 1024
    t.ok(app.request(PING, counter=app.counter))
    t.ok(app.request(PING))


@case("6.5-3", "The counter goes on beyond 16 bits", "6.5")
def counter_wrap(t):
    app = t.app
    while app.counter < 65536 + 1024:
        app.counter += 1024
        t.ok(app.request(PING, counter=app.counter))
    t.ok(app.request(PING))


@case("6.5-4", "Three failures in a row end the session", "6.5")
def three_failures(t):
    app, since = t.app, t.mark()
    session = app.session
    for _ in range(2):
        t.status(app.request(PING, tag=b"\1\2\3\4"), ST.AUTH_FAILED)
    t.ok(app.request(PING))                              # a good one resets the count
    for _ in range(3):
        t.status(app.request(PING, tag=b"\1\2\3\4"), ST.AUTH_FAILED)
    t.event(EV.SESSION_ENDED, since, lambda v: v == (session, SESSEND.AUTH_FAILURES))
    app.session = 0
    t.login(app)
    t.status(app.request(PING, body=b"\x85\1\1"), ST.UNSUPPORTED)     # critical TLV inside a session

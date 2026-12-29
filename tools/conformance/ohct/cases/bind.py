# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""Binding, permissions and removing bindings (spec 6.3, 6.7, 6.9)."""
from .. import wire
from ..client import ALL, Binding
from ..registry import EV, FEAT, INFO_FLAG, OP, PERM, RETAIN, SESSEND, ST
from ..suite import case


def needs_wearer(t):
    t.link()
    if t.phone.info.flags & INFO_FLAG.DEV_MODE:
        t.skip("development firmware may bind without a confirmation (2.3)")


@case("6.3-1", "A binding needs the confirmation on the earphone", "6.3", stage="bind")
def bind_confirm(t):
    needs_wearer(t)
    app = t.new_app("binding")
    key, since = t.phone.rng.randbytes(16), t.mark()
    t.status(app.request(OP.BIND_REQUEST, key + bytes([ALL]) + wire.tlv(0x01, b"conformance"), session=0), ST.ACCEPTED)
    t.phone.run(1500)
    e = t.phone.event(EV.BIND_RESULT, since)
    t.check(e is None, "BIND_RESULT without any action on the earphone")
    other = t.new_app("another")
    t.status(other.request(OP.BIND_REQUEST, bytes(range(16)) + bytes([ALL]), session=0), ST.BUSY)
    t.op.do("confirm")
    binding, status, granted = t.event(EV.BIND_RESULT, since, ms=30000).value
    t.equal(status, ST.OK, "BIND_RESULT status")
    app.binding = Binding(binding, key, granted)
    t.bound.append((app, app.binding))
    t.ok(app.authenticate())
    t.equal(app.permissions, granted, "permissions of the session against BIND_RESULT")
    t.check(granted & ~ALL == 0, f"granted permissions 0x{granted:02x} were not requested")
    t.unbind(app)


@case("6.3-2", "A refused binding fails and leaves nothing behind", "6.3", stage="bind")
def bind_reject(t):
    needs_wearer(t)
    status = t.bind(t.new_app("refused"), confirm=False)
    t.equal(status, ST.BIND_REJECTED, "BIND_RESULT status")


@case("6.3-3", "A binding that nobody confirms ends after 30 s", "6.3", stage="bind")
def bind_timeout(t):
    needs_wearer(t)
    if not t.simulated and t.options.quick:
        t.skip("takes 30 s (--quick)")
    app, since, start = t.new_app("unconfirmed"), t.mark(), t.phone.now()
    if not t.simulated:
        t.op.say("\n>>> " + {"en": "Do not touch the earphone for 30 s.", "zh": "30 秒内不要碰耳机。"}[t.op.lang])
    t.status(app.request(OP.BIND_REQUEST, t.phone.rng.randbytes(16) + bytes([ALL]), session=0), ST.ACCEPTED)
    _, status, _ = t.event(EV.BIND_RESULT, since, ms=40000).value
    t.equal(status, ST.BIND_REJECTED, "BIND_RESULT status")
    t.check(t.phone.now() - start >= 25000, f"the user had only {t.phone.now() - start} ms to confirm (30 s)")


@case("6.7-1", "Permissions limit what a session may do", "6.7", stage="bind")
def permissions(t):
    t.link()
    app = t.new_app("record only")
    t.equal(t.bind(app, PERM.RECORD), ST.OK, "BIND_RESULT status")
    t.ok(app.authenticate())
    t.equal(app.permissions, PERM.RECORD, "permissions of the session")
    rec = wire.pack("I", 1)
    refused = [(OP.UNBIND, bytes([app.binding.id ^ 1]))]
    if t.has(FEAT.SPOOL) or t.has(FEAT.OFFLINE):
        refused += [(OP.LIST_RECORDINGS, b"\0\0\x08"), (OP.GET_RECORDING_INFO, rec + b"\0\0"),
                    (OP.FETCH, rec + b"\1" + bytes(4) + b"\xff" * 4), (OP.DELETE_RECORDING, rec),
                    (OP.GRANT_ACCESS, bytes([app.binding.id])), (OP.FETCH_CANCEL, b"\1")]
    if t.has(FEAT.AUTO_CAPTURE):
        refused.append((OP.SET_CAPTURE_POLICY, wire.pack("4B", 0, RETAIN.SPOOL, 1, 1) + t.configs()[0]))
    if t.has(FEAT.SETTINGS):
        refused.append((OP.SET_SETTING, b"\x05\x01\0"))
    if t.has(FEAT.RECORDING_NOTICE):
        refused += [(OP.SET_RECORDING_NOTICE, b"\0"), (OP.WRITE_NOTICE_AUDIO, bytes(4) + wire.pack("IIB", 84, 1, 0) + bytes(20))]
    for op, body in refused:
        got = app.request(op, body)
        t.check(got.status == ST.NOT_PERMITTED, f"{OP.name(op)} without the permission: {ST.name(got.status)}")
    t.unbind(app)
    app = t.new_app("no record")
    t.equal(t.bind(app, ALL & ~PERM.RECORD), ST.OK, "BIND_RESULT status")
    t.ok(app.authenticate())
    for op, body in ((OP.START_RECORDING, b"\0\0\1" + t.configs()[0]), (OP.STOP_RECORDING, rec),
                     (OP.SET_STREAM_CONFIG, rec + b"\1" + t.configs()[0]), (OP.ACQUIRE_CONTROL, b"")):
        got = app.request(op, body)
        want = (ST.NOT_PERMITTED, ST.UNSUPPORTED) if op == OP.SET_STREAM_CONFIG else (ST.NOT_PERMITTED,)
        t.check(got.status in want, f"{OP.name(op)} without RECORD: {ST.name(got.status)}")
    t.unbind(app)


@case("6.7-2", "UNBIND ends the sessions of the binding and forgets its key", "6.7", stage="bind")
def unbind(t):
    t.link()
    app = t.new_app("leaving")
    t.equal(t.bind(app), ST.OK, "BIND_RESULT status")
    t.ok(app.authenticate())
    binding, session, since = app.binding, app.session, t.mark()
    t.ok(app.request(OP.UNBIND, bytes([binding.id])))
    t.event(EV.SESSION_ENDED, since, lambda v: v == (session, SESSEND.UNBOUND))
    t.forget(app)
    app.binding = binding
    t.status(app.authenticate(wrong=True), ST.AUTH_FAILED)
    app.binding = None


@case("6.7-3", "UNBIND of another binding needs ADMIN", "6.7")
def unbind_other(t):
    if t.slots() < 2:
        t.skip("the device stores one binding")
    admin, other = t.two_sessions()
    binding, session, since = other.binding, other.session, t.mark()
    t.ok(admin.request(OP.UNBIND, bytes([binding.id])))
    t.event(EV.SESSION_ENDED, since, lambda v: v == (session, SESSEND.UNBOUND))
    t.forget(other)


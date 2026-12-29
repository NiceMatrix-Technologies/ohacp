# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""Device settings, state and actions (spec 3.11, 3.12)."""
import struct

from .. import messages, wire
from ..client import ALL
from ..registry import ACTION, EQ, EV, FEAT, GESTURE, KEY, OP, PARTSTATE, PERM, SET, ST, TLV
from ..suite import case
from .store import light

ON_OFF = (SET.WEAR_DETECTION, SET.LOW_LATENCY, SET.MULTIPOINT)
PHONE_LINK = (SET.MULTIPOINT, SET.LOW_LATENCY, SET.NAME)      # refused during a call


def values(t, kind, offer):
    """(values the offer allows, values it does not); checks the offer itself."""
    def fair(ok, what):
        t.check(ok, f"SETTING_CAP {SET.name(kind)}: {what}: {offer.hex(' ')}")
    if kind in ON_OFF:
        fair(offer == b"", "no offer expected")
        return [b"\0", b"\1"], [b"\2", b"", b"\0\0"]
    if kind in (SET.EQ_PRESET, SET.AUTO_OFF):
        fair(2 <= len(set(offer)) == len(offer) <= 16, "2 to 16 different values")
        if kind == SET.EQ_PRESET:
            fair(all(p in EQ for p in offer), "unknown preset")
        return [bytes([v]) for v in offer], [bytes([next(v for v in range(1, 256) if v not in offer)]), b""]
    if kind == SET.EQ_CUSTOM:
        fair(len(offer) >= 3 and len(offer) % 2 == 1 and 1 <= offer[0] <= 24, "max_db and bands")
        hz = struct.unpack(f"<{len(offer) // 2}H", offer[1:])
        fair(len(hz) <= 10 and 20 <= hz[0] and hz[-1] <= 20000 and list(hz) == sorted(set(hz)), "centre frequencies")
        top = 2 * offer[0]
        return ([bytes(len(hz)), struct.pack(f"{len(hz)}b", *[top if i % 2 else -top for i in range(len(hz))])],
                [struct.pack(f"{len(hz)}b", *[top + 1] * len(hz)), bytes(len(hz) + 1)])
    if kind == SET.KEYS:
        fair(len(offer) == 5 and offer[0] and not offer[0] & ~GESTURE.mask, "gestures")
        functions = [n for n in range(32) if wire.Reader(offer[1:], "functions").u32() >> n & 1]
        fair(len(functions) >= 2 and all(f in KEY for f in functions), "key functions")
        n = 2 * bin(offer[0]).count("1")
        missing = next(f for f in range(33) if f not in functions)
        return ([bytes([functions[0]] * n), bytes([functions[i % 2] for i in range(n)])],
                [bytes([missing] * n), bytes([functions[0]] * (n - 1))])
    if kind == SET.PROMPT_VOLUME:
        fair(len(offer) == 1 and 1 <= offer[0] <= 100, "steps")
        return [b"\0", offer], [bytes([offer[0] + 1])]
    if kind == SET.PROMPT_LANGUAGE:
        tags = offer.decode("ascii").split(",")
        fair(len(tags) >= 2 and all(2 <= len(tag) <= 35 for tag in tags), "language tags")
        return [bytes([i]) for i in range(len(tags))], [bytes([len(tags)])]
    fair(kind == SET.NAME and len(offer) == 1 and 8 <= offer[0] <= 32, "length of the name")
    return ["Test".encode(), "耳机".encode()], [b"", b"x" * (offer[0] + 1), b"a\nb", b"\xff\xfe"]


def offers(t):
    """The settings the device offers, as {id: offer}; those of a later version are left out."""
    raw = [(v[0], v[1:]) for v in t.caps.get(TLV.SETTING_CAP, []) if v]
    t.check(raw, "SETTINGS without a SETTING_CAP")
    t.check(len({i for i, _ in raw}) == len(raw), "a setting is offered twice")
    return {i: o for i, o in raw if i in SET}


def read(t, app, ids=b""):
    return dict(messages.entries(t.ok(app.request(OP.GET_SETTINGS, ids)), "GET_SETTINGS response"))


def write(app, kind, value):
    return app.request(OP.SET_SETTING, bytes([kind, len(value)]) + value)


@case("3.11-1", "Settings: the offer, reading, every kind of change, refusals", "3.11", FEAT.SETTINGS, "options")
def settings(t):
    app, offered = t.app, offers(t)
    t.call(False)
    before = read(t, app)
    t.equal(sorted(set(before) & set(SET.values())), sorted(offered), "settings in GET_SETTINGS")
    for kind, offer in offered.items():
        good, bad = values(t, kind, offer)
        if kind == SET.NAME:
            t.check(1 <= len(before[kind]) <= offer[0] and before[kind].decode("utf-8").isprintable(), "name of the earphone")
        elif kind not in (SET.EQ_CUSTOM, SET.KEYS):
            t.check(before[kind] in good or kind == SET.PROMPT_VOLUME and before[kind] <= offer,
                    f"{SET.name(kind)}: {before[kind].hex()} was not offered")
        for value in bad:
            got = write(app, kind, value)
            t.check(got.status == ST.INVALID_PARAM, f"{SET.name(kind)} = {value.hex()}: {ST.name(got.status)}")
        t.equal(read(t, app, bytes([kind])), {kind: before[kind]}, f"{SET.name(kind)} after refused values")
        for value in good[:2] + [before[kind]]:
            since, old = t.mark(), read(t, app, bytes([kind]))[kind]
            now = messages.entries(t.ok(write(app, kind, value)), "SET_SETTING response")
            t.equal(now, [(kind, value)], "SET_SETTING response")
            t.equal(read(t, app, bytes([kind])), {kind: value}, "GET_SETTINGS after SET_SETTING")
            if value != old:
                t.event(EV.SETTING_CHANGED, since, lambda v, w=(kind, value): v == w)
    unknown = next(i for i in range(99, 256) if i not in before)
    t.status(write(app, unknown, b"\1"), ST.UNSUPPORTED)
    t.status(app.request(OP.SET_SETTING, b""), ST.INVALID_PARAM)
    t.equal(read(t, app, bytes([unknown])), {}, "GET_SETTINGS of an unknown setting")
    kind = next(iter(offered))
    good = values(t, kind, offered[kind])[0]
    other = next(v for v in good if v != before[kind])
    t.ok(write(app, kind, other))
    t.phone.disconnect()
    t.phone.run(300)
    t.login(app)
    t.equal(read(t, app)[kind], other, f"{SET.name(kind)} after a reconnection")
    t.ok(write(app, kind, before[kind]))


@case("3.11-2", "Settings during a call: the phone link is not touched, the recording goes on", "3.11", FEAT.SETTINGS, "options")
def settings_in_call(t):
    app, offered = t.app, offers(t)
    before = read(t, app)
    recording, _ = t.start(app, prefs=[light(t)])
    t.call()
    t.phone.run(500)
    since = t.mark()
    for kind, offer in offered.items():
        value = next(v for v in values(t, kind, offer)[0] if v != before[kind])
        got = write(app, kind, value)
        want = ST.BAD_STATE if kind in PHONE_LINK else ST.OK
        t.check(got.status == want, f"{SET.name(kind)} during a call: {ST.name(got.status)}, expected {ST.name(want)}")
        if want == ST.OK:
            t.ok(write(app, kind, before[kind]))
    t.phone.run(1000)
    t.check(t.phone.event(EV.SEGMENT_ENDED, since) is None, "a setting interrupted the recording")
    t.equal(read(t, app), before, "settings after the changes")
    t.stop(app, recording)


@case("3.11-3", "A setting changed on the earphone is reported", "3.11", FEAT.SETTINGS, "options")
def settings_local(t):
    app, since = t.app, t.mark()
    t.call(False)
    if t.simulated:
        t.ok(write(app, SET.LOW_LATENCY, b"\0"))
        since = t.mark()
    t.op.do("setting")
    e = t.phone.wait(lambda: t.phone.event(EV.SETTING_CHANGED, since), 3000 if t.simulated else 60000)
    if not e and not t.simulated:
        t.skip("no setting was changed on the earphone within a minute")
    t.check(e, "no SETTING_CHANGED event")
    t.equal(read(t, app, bytes([e.value[0]])), dict([e.value]), "GET_SETTINGS after the change")


def state(t, app):
    r = wire.Reader(t.ok(app.request(OP.GET_STATUS)), "GET_STATUS response")
    found = dict((k & 0x7F, v) for k, v in r.tlvs())
    t.check(TLV.DEVICE_STATE in found, "no DEVICE_STATE in GET_STATUS")
    out = messages.device_state(found[TLV.DEVICE_STATE])
    levels = [level for level, _ in out[:2] if level <= 100]
    if levels and found[TLV.BATTERY][0] <= 100:
        t.equal(found[TLV.BATTERY][0], min(levels), "BATTERY, the lower level of the earbuds")
    return out


@case("3.12-1", "Battery and state of the earbuds and the case", "3.12", FEAT.DEVICE_STATE, "options")
def device_state(t):
    app = t.app
    t.equal(state(t, app), state(t, app), "DEVICE_STATE twice")
    since = t.mark()
    t.op.do("wear")
    e = t.event(EV.DEVICE_STATE, since, ms=3000 if t.simulated else 60000, what="after the change")
    t.equal(state(t, app), e.value, "GET_STATUS after the event")
    if t.simulated:
        t.equal(e.value[0][1], PARTSTATE.WORN, "state of the left earbud")
    t.op.do("take off")
    t.phone.run(500 if t.simulated else 10000)


@case("3.12-2", "Finding the earphone: not in an ear, not during a call", "3.12", stage="options")
def find(t):
    app = t.app
    caps = t.caps.get(TLV.ACTION_CAP)
    if not caps or not caps[0][0] >> (ACTION.FIND - 1) & 1:
        t.status(app.request(OP.DEVICE_ACTION, bytes([ACTION.FIND, 1])), *(() if caps else (ST.UNSUPPORTED, ST.UNKNOWN_OPCODE)))
        t.skip("the device does not offer FIND")
    parts = caps[0][1]
    t.call(False)

    def act(arg):
        return app.request(OP.DEVICE_ACTION, bytes([ACTION.FIND, arg]))
    if not t.simulated:
        t.op.ask({"en": "Take both earbuds out of your ears. They will beep. Press Enter. ",
                  "zh": "请把两只耳机都摘下来，它们会发出声音。按回车继续。 "}[t.op.lang])
    t.status(app.request(OP.DEVICE_ACTION, bytes([8, 0])), ST.UNSUPPORTED)
    if parts != 7:
        t.status(act(7), ST.UNSUPPORTED)
    t.ok(act(parts))
    t.phone.run(1000)
    t.ok(act(0))
    if t.has(FEAT.DEVICE_STATE) and t.simulated:
        t.op.do("wear")
        t.status(act(1), ST.BAD_STATE)
        t.ok(act(2))
        t.ok(act(0))
        t.op.do("take off")
    if not t.options.no_calls:
        t.call()
        t.status(act(parts), ST.BAD_STATE)
        t.ok(act(0))


@case("3.12-3", "Factory reset by the app: only with ADMIN, not during a call", "3.12, 6.3", stage="reset")
def reset_by_app(t):
    caps = t.caps.get(TLV.ACTION_CAP)
    if not caps or not caps[0][0] >> (ACTION.FACTORY_RESET - 1) & 1:
        t.skip("the device does not offer FACTORY_RESET")
    body = bytes([ACTION.FACTORY_RESET, 0])
    app = t.new_app("no admin")
    t.equal(t.bind(app, ALL & ~PERM.ADMIN), ST.OK, "BIND_RESULT status")
    t.ok(app.authenticate())
    t.status(app.request(OP.DEVICE_ACTION, body), ST.NOT_PERMITTED)
    t.unbind(app)
    if not (t.simulated or t.options.allow_reset):
        t.skip("erases the earphone; allow it with --allow-reset")
    app = t.app
    if not t.options.no_calls:
        t.call()
        t.status(app.request(OP.DEVICE_ACTION, body), ST.BAD_STATE)
        t.call(False)
    old = app.binding
    t.ok(app.request(OP.DEVICE_ACTION, body))
    t.phone.run(1000 if t.simulated else 10000)
    if not t.simulated:
        t.phone.disconnect()
        t.op.ask({"en": "Press Enter when the earphone is on again. ", "zh": "耳机重新开机后按回车。 "}[t.op.lang])
        t.phone.connect()
    for bound, _ in list(t.bound):
        t.forget(bound)
    app = t.new_app("after the reset")
    app.binding = old
    t.status(app.authenticate(wrong=True), ST.AUTH_FAILED)
    app.binding = None

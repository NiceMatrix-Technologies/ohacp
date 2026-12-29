# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""Info characteristic and link packets (spec chapter 2)."""
from .. import link as frames
from .. import wire
from ..registry import CH, INFO_FLAG, OP, ST
from ..suite import case

HELLO = wire.pack("BBBH", 1, 1, 0, 1024)
NAME = wire.tlv(0x01, b"conformance test client")


def answered(t, app, key, ms=1500):
    return app.answer(key, ms, optional=True)


def alive(t, app, what):
    t.check(answered(t, app, app.send(app.message(OP.HELLO, HELLO, session=0)), 3000), f"no response to HELLO after {what}")


@case("2.3-1", "Info characteristic: 16 bytes, valid fields", "2.3", stage="link")
def info_fields(t):
    phone = t.link()
    raw = phone.transport.info()
    t.equal(len(raw), 16, "length of Info")
    info = phone.info
    t.check(info.major >= 1, f"proto_major = {info.major}")
    t.check(info.rx_max >= 64, f"rx_max_msg = {info.rx_max}, at least 64 required")
    t.equal(bool(info.coc_psm), bool(info.flags & INFO_FLAG.COC), "coc_psm set together with the COC flag")
    t.check(any(info.device_id) and info.device_id != b"\xff" * 8, f"device_id is {info.device_id.hex()}")
    if info.flags & INFO_FLAG.DEV_MODE:
        t.note("DEV_MODE firmware: production firmware must not set this flag")


@case("2.3-2", "Info stays the same after a reconnection", "2.3", stage="link")
def info_stable(t):
    phone = t.link()
    before = phone.info
    phone.disconnect()
    phone.run(500)
    t.equal(phone.connect(), before, "Info after reconnecting")


@case("2.4-1", "Requests in the smallest fragments are reassembled", "2.4", stage="link")
def small_fragments(t):
    app = t.new_app("fragments")
    for size in (20, 7, 2):
        key = app.send(app.message(OP.HELLO, HELLO + NAME, session=0), size=size)
        t.check(answered(t, app, key, 5000), f"no response to HELLO in link packets of {size} bytes")
        t.phone.run(300)


@case("2.4-2", "Fragments of two senders interleave (TAG)", "2.4", stage="link")
def interleaved(t):
    t.link()
    a, b = t.new_app("tag a"), t.new_app("tag b")
    ma, mb = a.message(OP.HELLO, HELLO + NAME, session=0), b.message(OP.HELLO, HELLO + wire.tlv(0x01, b"other"), session=0)
    pa, pb = frames.fragment(ma, CH.CONTROL, a.tag, 15), frames.fragment(mb, CH.CONTROL, b.tag, 9)
    keys = [(m[0], m[1], int.from_bytes(m[2:4], "little")) for m in (ma, mb)]
    for k in keys:
        t.phone.pending[k] = None
    for i in range(max(len(pa), len(pb))):
        for p in (pa, pb):
            if i < len(p):
                t.phone.write(p[i])
    t.check(answered(t, a, keys[0]) and answered(t, b, keys[1]), "a request sent between fragments of another app was lost")


@case("2.4-3", "Broken fragment sequences are discarded, the next message works", "2.4", stage="link")
def broken_fragments(t):
    app = t.new_app("broken")
    parts = frames.fragment(app.message(OP.HELLO, HELLO + NAME, session=0), CH.CONTROL, app.tag, 9)
    for text, packets in (("a message without its last fragment", parts[:-1]), ("a continuation without a start", parts[1:]),
                          ("a last fragment alone", parts[-1:]), ("an empty link packet", [b""]),
                          ("a link packet without data", [bytes([frames.S | frames.E | app.tag])])):
        t.phone.run(150)
        for p in packets:
            t.phone.write(p)
        alive(t, app, text)


@case("2.4-4", "A message longer than rx_max_msg is discarded", "2.4", stage="link")
def oversized(t):
    phone = t.link()
    app = t.new_app("oversized")
    long = app.message(OP.HELLO, HELLO + wire.tlv(0x55, bytes(200)) * (phone.info.rx_max // 200 + 1), session=0)
    got = answered(t, app, app.send(long), 1000)
    t.check(got is None or got.status != ST.OK, f"a request of {len(long)} bytes was executed, rx_max_msg is {phone.info.rx_max}")
    alive(t, app, "an oversized message")


@case("2.4-5", "Two unfinished messages are kept, an older third is dropped", "2.4", stage="link")
def unfinished(t):
    t.link()
    apps = [t.new_app(f"open {i}") for i in range(3)]
    sent = []
    for a in apps:
        m = a.message(OP.HELLO, HELLO + NAME, session=0)
        sent.append(((m[0], m[1], int.from_bytes(m[2:4], "little")), frames.fragment(m, CH.CONTROL, a.tag, 20)))
        t.phone.write(sent[-1][1][0])
        t.phone.run(50)
    for a, (key, parts) in zip(apps[1:], sent[1:]):
        t.phone.pending[key] = None
        for p in parts[1:]:
            t.phone.write(p)
        t.check(answered(t, a, key), "one of the two latest unfinished messages was dropped")


@case("2.5-1", "Client packets on channels other than control are ignored", "2.5", stage="link")
def other_channels(t):
    app = t.new_app("channels")
    for channel in (CH.LIVE, CH.BULK, 3):
        msg = app.message(OP.HELLO, HELLO, session=0)
        key = (msg[0], msg[1], int.from_bytes(msg[2:4], "little"))
        t.phone.pending[key] = None
        for p in frames.fragment(msg, channel, app.tag, 20):
            t.phone.write(p)
        t.check(answered(t, app, key, 500) is None, f"a request on channel {channel} was answered")
        alive(t, app, f"a packet on channel {channel}")

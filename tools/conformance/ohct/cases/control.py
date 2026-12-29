# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""Control messages, handshake, capabilities, status (spec chapter 3)."""
from .. import codecs, messages, wire
from ..registry import (CALL, CODEC, FEAT, LAYOUT, NOISECAP, NOTICECAP, OP, RATE, ST, TLV)
from ..suite import case

NO_SESSION = (OP.HELLO, OP.GET_CAPABILITIES, OP.BIND_REQUEST, OP.AUTH_CHALLENGE, OP.AUTH_PROVE)
HELLO = wire.pack("BBBH", 1, 1, 0, 1024)


@case("3.4-1", "HELLO selects protocol 1.0", "3.4", stage="link")
def hello(t):
    phone = t.link()
    app = t.new_app("hello")
    h = messages.hello(t.ok(app.hello()))
    t.equal((h.major, h.minor), (1, 0), "selected version")
    t.equal(h.rx_max, phone.info.rx_max, "dev_rx_max against Info.rx_max_msg")
    t.check(h.tx_max <= 1024, f"dev_tx_max = {h.tx_max}, at most 1024 allowed")
    t.check(h.outstanding >= 1 and h.sessions >= 1, f"max_outstanding = {h.outstanding}, max_sessions = {h.sessions}")
    t.equal(h.sessions > 1, bool(h.features & FEAT.MULTI_SESSION), "MULTI_SESSION declared with more than one session")
    phone.link.max_msg = h.tx_max
    newer = messages.hello(t.ok(app.hello(minor=9)))
    t.equal((newer.major, newer.minor), (1, 0), "version for a client with minor 9 (the lower minor)")
    wider = messages.hello(t.ok(app.hello(high=7)))
    t.equal(wider.major, 1, "major version for a client that supports 1 to 7")


@case("3.4-2", "HELLO without a common major version", "3.4", stage="link")
def hello_version(t):
    app = t.new_app("version")
    got = t.status(app.hello(low=2, high=3), ST.UNSUPPORTED_VERSION)
    t.equal(len(got.body), 2, "length of the UNSUPPORTED_VERSION body")
    t.check(got.body[0] <= 1 <= got.body[1], f"own version range is {tuple(got.body)}, protocol 1 is expected in it")


@case("3.2-1", "TLVs: unknown ones are skipped, critical ones rejected, broken ones refused", "3.2", stage="link")
def tlvs(t):
    app = t.new_app("tlv")
    t.ok(app.hello(tlvs=wire.tlv(0x55, b"\xaa\xbb") + wire.tlv(0x01, b"name")))
    got = t.status(app.hello(tlvs=wire.tlv(0xD5, b"\xaa\xbb")), ST.UNSUPPORTED)
    t.equal(got.body, b"\xd5", "body for an unknown critical TLV (its type byte)")
    t.status(app.hello(tlvs=b"\x01\x09abc"), ST.INVALID_PARAM)
    t.status(app.hello(tlvs=b"\x01"), ST.INVALID_PARAM)


@case("3.1-1", "Requests that are too short are answered with INVALID_PARAM", "1.4", stage="link")
def short_requests(t):
    app = t.new_app("short")
    for op, body in ((OP.HELLO, HELLO[:4]), (OP.HELLO, b""), (OP.GET_CAPABILITIES, b""), (OP.BIND_REQUEST, bytes(16)),
                     (OP.AUTH_CHALLENGE, bytes(8)), (OP.AUTH_PROVE, bytes(8))):
        t.status(app.request(op, body, session=0), ST.INVALID_PARAM)


@case("3.3-1", "Requests that need a session are refused without one", "3.3", stage="link")
def session_required(t):
    app = t.new_app("no session")
    for op in OP.values():
        if op not in NO_SESSION:
            got = app.request(op, bytes(24), session=0)
            # company not known (3.8); ANC debugging is not in this firmware (3.13)
            may = op == OP.VENDOR or op in (OP.ANC_MEASURE, OP.ANC_LOAD) and not t.has(FEAT.ANC_DEBUG)
            t.check(may and got.status == ST.UNKNOWN_OPCODE or got.status == ST.NOT_AUTHENTICATED, f"{OP.name(op)} without a session: {ST.name(got.status)}")


@case("3.9-1", "Unknown opcodes are answered with UNKNOWN_OPCODE", "3.9")
def unknown_opcodes(t):
    app = t.app
    for op in (0x04, 0x0F, 0x16, 0x25, 0x36, 0x42, 0x53, 0x64, 0x7E):
        t.check(app.request(op, b"\1\2").status == ST.UNKNOWN_OPCODE, f"opcode 0x{op:02x} is not refused as unknown")
    other = t.new_app("no session")
    for op in (0x04, 0x7E):
        got = other.request(op, b"", session=0)
        t.check(got.status == ST.UNKNOWN_OPCODE, f"opcode 0x{op:02x} without a session: {ST.name(got.status)}")


@case("3.8-1", "VENDOR with an unknown company identifier", "3.8")
def vendor(t):
    t.status(t.app.request(OP.VENDOR, wire.pack("H", 0xFFFE) + b"data"), ST.UNKNOWN_OPCODE)


@case("3.9-2", "A flood of requests is limited and does no harm", "3.9", stage="link")
def flood(t):
    app = t.new_app("flood")
    keys = [app.send(app.message(OP.GET_CAPABILITIES, b"\0", session=0)) for _ in range(40)]
    t.phone.run(1000)
    got = [t.phone.responses.pop(k, None) for k in keys]
    for k in keys:
        t.phone.pending.pop(k, None)
    t.check(all(r is None or r.status in (ST.OK, ST.BUSY) for r in got), "a flood of requests gives another status than OK or BUSY")
    t.note(f"40 requests at once: {sum(r is not None and r.status == ST.OK for r in got)} answered, "
           f"{sum(r is not None and r.status == ST.BUSY for r in got)} BUSY, {sum(r is None for r in got)} without a response")
    t.phone.run(1500)
    t.ok(app.hello())


@case("3.9-3", "Random bytes and cut requests do no harm", "3.9")
def garbage(t):
    app, rng = t.app, t.phone.rng
    before = t.phone.info
    t.phone.tolerant = True
    for _ in range(150 if t.simulated else 40):
        t.phone.write(rng.randbytes(rng.randrange(1, min(60, t.phone.transport.mtu - 3))))
        t.phone.run(10)
    t.phone.run(1000)
    t.phone.tolerant = False
    for op in OP.values():
        if op in (OP.UNBIND, OP.END_SESSION, OP.BIND_REQUEST):
            continue
        whole = app.message(op, rng.randbytes(rng.randrange(0, 40)))
        got = app.answer(app.send(whole), optional=True)
        t.check(got is not None, f"no response to {OP.name(op)} with random parameters")
        t.phone.run(20)
    app.session = 0
    t.phone.run(1500)
    t.login(app)
    t.equal(messages.info(t.phone.transport.info()), before, "Info after random input")


@case("3.5-1", "Capabilities are complete and consistent with the feature bits", "3.5", stage="link")
def capabilities(t):
    t.link()
    caps, f = t.caps, t.hello.features
    codecs_ = [messages.codec_cap(v) for v in caps.get(TLV.CODEC_CAP, [])]
    standard = [c for c in codecs_ if c.codec in messages.STANDARD_CODECS and c.layouts != 1 << LAYOUT.ANC_MEASURE]
    t.check(standard, "no standard codec declared (7.9)")
    t.check(all(c.codec != CODEC.LC3 for c in codecs_), "LC3 is reserved and must not be used (4.3)")
    for c in standard:
        pairs = [(r, d) for r in range(6) for d in range(5) if c.rates >> r & 1 and c.durations >> d & 1]
        bad = [f"{RATE.name(r)} Hz / duration code {d}" for r, d in pairs if not codecs.allowed(c.codec, r, d)]
        t.check(len(bad) < len(pairs), f"{CODEC.name(c.codec)}: no combination allowed by spec 4.3 ({', '.join(bad)})")
    for bit, layout in ((FEAT.CALL_DUAL, LAYOUT.DUAL), (FEAT.CALL_MIX, LAYOUT.MIX), (FEAT.CALL_UPLINK, LAYOUT.UPLINK),
                        (FEAT.CALL_DOWNLINK, LAYOUT.DOWNLINK), (FEAT.AMBIENT, LAYOUT.AMBIENT), (FEAT.ANC_DEBUG, LAYOUT.ANC_MEASURE)):
        offered = any(c.layouts >> layout & 1 for c in codecs_)
        t.check(not offered or f & bit, f"layout {LAYOUT.name(layout)} offered without feature bit {FEAT.name(bit)}")
        if bit in (FEAT.CALL_DUAL, FEAT.CALL_MIX):
            t.check(offered or not f & bit, f"feature bit {FEAT.name(bit)} without a codec for layout {LAYOUT.name(layout)}")
    t.check(not f & FEAT.CALL_DUAL or (f & FEAT.CALL_UPLINK and f & FEAT.CALL_DOWNLINK), "CALL_DUAL without uplink and downlink")
    t.check(TLV.BIND_SLOTS in caps and t.slots() >= 1, "BIND_SLOTS missing or 0")
    t.check(not f & FEAT.SPOOL_VOLATILE or f & FEAT.SPOOL, "SPOOL_VOLATILE without SPOOL")
    if f & (FEAT.SPOOL | FEAT.OFFLINE):
        t.check(TLV.BUFFER_CAP in caps, "BUFFER_CAP missing with SPOOL or OFFLINE")
        _, spool, archive = wire.struct.unpack("<3I", caps[TLV.BUFFER_CAP][0][:12])
        t.check(not f & FEAT.SPOOL or spool, "SPOOL declared with spool_bytes = 0")
        t.check(not f & FEAT.OFFLINE or archive, "OFFLINE declared with archive_bytes = 0")
    if f & FEAT.NOISE_CONTROL:
        t.check(TLV.NOISE_CAP in caps and messages.noise_cap(caps[TLV.NOISE_CAP][0])[0] & NOISECAP.mask, "NOISE_CAP missing or empty")
    if f & FEAT.RECORDING_NOTICE:
        t.check(TLV.NOTICE_CAP in caps and messages.notice_cap(caps[TLV.NOTICE_CAP][0])[0] & NOTICECAP.mask,
                "NOTICE_CAP missing or empty")
    if TLV.LINK_BUDGET not in caps or not any(caps[TLV.LINK_BUDGET][0][:2]):
        t.note("LINK_BUDGET not measured: apps start with the lowest configuration (3.5, 4.9)")
    for kind in (TLV.MODEL, TLV.FW_VERSION, TLV.CHIP):
        if kind in caps:
            caps[kind][0].decode("utf-8")


@case("3.6-1", "GET_STATUS describes the idle device", "3.6")
def status(t):
    t.call(False)
    app = t.app
    r = wire.Reader(t.ok(app.request(OP.GET_STATUS)), "GET_STATUS response")
    got = {k & 0x7F: v for k, v in r.tlvs()}
    t.check(TLV.CALL_STATE in got, "CALL_STATE missing")
    t.equal(messages.call_state(got[TLV.CALL_STATE]).state, CALL.IDLE, "call state")
    t.check(TLV.RECORDING_STATE not in got, "RECORDING_STATE present without a recording")
    t.check(TLV.BUFFER_STATE in got, "BUFFER_STATE missing")
    messages.buffer_state(got[TLV.BUFFER_STATE])
    t.check(TLV.BATTERY in got and (got[TLV.BATTERY][0] <= 100 or got[TLV.BATTERY][0] == 0xFF), "BATTERY missing or invalid")
    t.equal(got.get(TLV.CONTROLLER), b"\0", "CONTROLLER without a recording")
    if t.has(FEAT.OFFLINE):
        t.check(TLV.STORAGE_FREE in got and TLV.STORAGE_LOST in got, "STORAGE_FREE or STORAGE_LOST missing with OFFLINE")


@case("5.9-1", "TIME_SYNC returns the running device time", "5.9")
def time_sync(t):
    times = []
    for _ in range(2):
        r = wire.Reader(t.ok(t.app.request(OP.TIME_SYNC, wire.pack("Q", 1767225600000))), "TIME_SYNC response")
        times.append(r.u64("device_us"))
        r.end()
        t.phone.run(1000)
    passed = times[1] - times[0]
    t.check(900000 <= passed <= 1100000 + t.phone.transport.jitter_ms * 1000 * 4, f"device time moved {passed} us in about 1 s")
    t.status(t.app.request(OP.TIME_SYNC, bytes(7)), ST.INVALID_PARAM)

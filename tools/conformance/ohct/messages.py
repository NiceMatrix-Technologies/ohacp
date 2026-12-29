# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""Bodies of responses and events, parsed strictly (spec chapters 2-6)."""
from collections import namedtuple

from .registry import (CALL, CALLDIR, CODEC, CODEC_FLAG, COMPONENT, FEAT, GAP, INFO_FLAG, KIND, LAYOUT, LAYOUT_SOURCES, LISTEN,
                       META, PARTSTATE, NOISECAP, NOTICE, NOTICECAP, PERM, RATE, RECREASON, RECSTATE, RETAIN, ROUTE, SCO,
                       SEGEND, SEGSTART, SESSEND, SILENCE, SOURCE, ST, TLV, TRACK_FLAG)
from .wire import Malformed, Reader, one_of, reserved

Info = namedtuple("Info", "major minor flags component rx_max coc_psm device_id")
Hello = namedtuple("Hello", "major minor rx_max tx_max outstanding sessions features")
Track = namedtuple("Track", "track source codec rate spf kbps frame_bytes flags first_seq anchor_us")
Segment = namedtuple("Segment", "recording number reason layout tracks")
SegmentEnd = namedtuple("SegmentEnd", "recording number reason ends")
CallState = namedtuple("CallState", "state route codec")
RecState = namedtuple("RecState", "recording state retention reason")
Buffer = namedtuple("Buffer", "level pending flags")
Listed = namedtuple("Listed", "recording state retention layout tracks segments start_utc_s duration_ms stored_bytes")
CodecCap = namedtuple("CodecCap", "codec rates layouts durations min_kbps max_kbps flags")
Noise = namedtuple("Noise", "listen level uplink_nr flags")
NoticeState = namedtuple("NoticeState", "enabled flags clip_ms clip_crc lang")
Audio = namedtuple("Audio", "kind track n seq count frames segment recording anchor_us")

STANDARD_CODECS = (CODEC.PCM, CODEC.IMA_ADPCM, CODEC.MSBC, CODEC.CVSD, CODEC.OPUS, CODEC.SPEEX)


def info(raw):
    r = Reader(raw, "Info")
    out = Info(r.u8(), r.u8(), reserved(r.u8(), INFO_FLAG.mask, "Info flags"), one_of(r.u8(), COMPONENT, "Info component"),
               r.u16(), r.u16(), r.take(8))
    r.end()
    return out


def hello(body):
    r = Reader(body, "HELLO response")
    out = Hello(r.u8(), r.u8(), r.u16(), r.u16(), r.u8(), r.u8(), reserved(r.u32(), FEAT.mask, "HELLO features"))
    r.end()
    return out


def track_descriptor(r, what):
    t = Track(r.u8(), one_of(r.u8(), SOURCE, what + " source"), r.u8(), one_of(r.u8(), RATE, what + " rate"), r.u16(),
              r.u8(), r.u16(), reserved(r.u8(), TRACK_FLAG.mask, what + " track flags"), r.u32(), r.u64())
    if t.track > 3 or t.spf == 0:
        raise Malformed(f"{what}: track {t.track}, {t.spf} samples per frame")
    if not t.flags & TRACK_FLAG.ANCHOR_VALID and t.anchor_us:
        raise Malformed(f"{what}: anchor_us must be 0 when ANCHOR_VALID = 0")
    return t


def segment_fields(r, recording, what):
    number, reason = r.u16(), one_of(r.u8(), SEGSTART, what + " start reason")
    layout, count = one_of(r.u8(), LAYOUT, what + " layout"), r.u8()
    tracks = [track_descriptor(r, what) for _ in range(count)]
    if tuple((t.track, t.source) for t in tracks) != tuple(enumerate(LAYOUT_SOURCES[layout])):
        raise Malformed(f"{what}: tracks {[(t.track, t.source) for t in tracks]} do not match layout {LAYOUT.name(layout)}")
    return Segment(recording, number, reason, layout, tracks)


def segment_started(body):
    r = Reader(body, "SEGMENT_STARTED")
    out = segment_fields(r, r.u32(), "SEGMENT_STARTED")
    r.end()
    return out


def segment_ended(body):
    r = Reader(body, "SEGMENT_ENDED")
    recording, number, reason, count = r.u32(), r.u16(), one_of(r.u8(), SEGEND, "SEGMENT_ENDED reason"), r.u8()
    out = SegmentEnd(recording, number, reason, {r.u8(): r.u32() for _ in range(count)})
    r.end()
    return out


def call_state(body):
    r = Reader(body, "CALL_STATE")
    out = CallState(one_of(r.u8(), CALL, "call state"), one_of(r.u8(), ROUTE, "call route"), one_of(r.u8(), SCO, "call codec"))
    r.end()
    return out


def rec_state(body):
    r = Reader(body, "RECORDING_STATE")
    out = RecState(r.u32(), one_of(r.u8(), RECSTATE, "recording state"), one_of(r.u8(), RETAIN, "retention"),
                   one_of(r.u8(), RECREASON, "recording state reason"))
    r.end()
    return out


def buffer_state(body):
    r = Reader(body, "BUFFER_STATE")
    out = Buffer(r.u8(), r.u32(), reserved(r.u8(), 3, "BUFFER_STATE flags"))
    r.end()
    if out.level > 100:
        raise Malformed(f"BUFFER_STATE: level {out.level} %")
    return out


def noise(body, what="noise state"):
    r = Reader(body, what)
    out = Noise(one_of(r.u8(), LISTEN, what + " listen"), r.u8(), r.u8(), reserved(r.u8(), 3, what + " flags"))
    r.end()
    if out.uplink_nr > 1:
        raise Malformed(f"{what}: uplink_nr {out.uplink_nr}")
    return out


def notice_state(body):
    r = Reader(body, "notice state")
    enabled, flags, ms, crc = r.u8(), reserved(r.u8(), 1, "notice state flags"), r.u16(), r.u32()
    out = NoticeState(enabled, flags, ms, crc, r.text(r.u8(), "language tags"))
    r.end()
    if enabled > 1 or len(out.lang) > 35 or (ms == 0) != (crc == 0):
        raise Malformed(f"notice state: {out}")
    return out


def _pair(fmt, *names):
    def parse(body):
        r = Reader(body, " / ".join(names))
        out = [getattr(r, f)(n) for f, n in zip(fmt, names)]
        r.end()
        return tuple(out)
    return parse


def bind_result(body):
    binding, status, perms = _pair(("u8", "u8", "u8"), "binding_id", "status", "permissions")(body)
    return binding, one_of(status, ST, "BIND_RESULT status"), reserved(perms, PERM.mask, "BIND_RESULT permissions")


def fetch_done(body):
    handle, status = _pair(("u8", "u8"), "handle", "status")(body)
    return handle, one_of(status, ST, "FETCH_DONE status")


def session_ended(body):
    session, reason = _pair(("u8", "u8"), "session", "reason")(body)
    return session, one_of(reason, SESSEND, "SESSION_ENDED reason")


def notice_result(body):
    recording, result = _pair(("u32", "u8"), "recording_id", "result")(body)
    return recording, one_of(result, NOTICE, "notice result")


def storage_state(body):
    free, flags = _pair(("u32", "u8"), "free_bytes", "flags")(body)
    return free, reserved(flags, 1, "STORAGE_STATE flags")


def call_number(value, what="CALL_NUMBER"):
    """(direction, encrypted number)"""
    r = Reader(value, what)
    direction, number = one_of(r.u8(), CALLDIR, what + " direction"), r.take(r.left())
    if not 1 <= len(number) <= 24:
        raise Malformed(f"{what}: number of {len(number)} characters")
    return direction, number


def call_number_event(body):
    return (Reader(body, "CALL_NUMBER event").u32(),) + call_number(body[4:], "CALL_NUMBER event")


def entries(data, what):
    """Settings as [(id, value)] (spec 3.11)."""
    r, out = Reader(data, what), []
    while r.left():
        out.append((r.u8("setting id"), r.take(r.u8("setting length"), "setting value")))
    if len({i for i, _ in out}) != len(out):
        raise Malformed(f"{what}: a setting appears twice")
    return out


def setting_changed(body):
    out = entries(body, "SETTING_CHANGED")
    if len(out) != 1:
        raise Malformed(f"SETTING_CHANGED: {len(out)} settings")
    return out[0]


def device_state(body):
    """((level, state) of the left earbud, right earbud, case)"""
    r = Reader(body, "device state")
    out = tuple((r.u8(), reserved(r.u8(), PARTSTATE.mask, "device state bits")) for _ in range(3))
    r.end()
    if any(100 < level < 255 for level, _ in out):
        raise Malformed(f"device state: level {[level for level, _ in out]}")
    return out


def capture_policy(body):
    """(policy, retention)"""
    r = Reader(body, "CAPTURE_POLICY")
    on, retention = r.u8(), r.u8()
    r.end()
    if on > 1 or retention not in ((RETAIN.SPOOL, RETAIN.ARCHIVE) if on else (0,)):
        raise Malformed(f"CAPTURE_POLICY: policy {on}, retention {retention}")
    return on, retention


control_changed = _pair(("u8",), "controller")


def listing(body):
    r = Reader(body, "LIST_RECORDINGS response")
    total, count = r.u16(), r.u8()
    out = [Listed(r.u32(), one_of(r.u8(), RECSTATE, "listed state"), one_of(r.u8(), RETAIN, "listed retention"),
                  one_of(r.u8(), LAYOUT, "listed layout"), r.u8(), r.u16(), r.u32(), r.u32(), r.u32()) for _ in range(count)]
    r.end()
    return total, out


def recording_info(body):
    """(recording, more, [(Segment, end reason, {track: end_seq})], [(track, from, to)], [(direction, number)])"""
    r = Reader(body, "GET_RECORDING_INFO response")
    recording, more, count, segments, retained, numbers = r.u32(), r.u8(), r.u8(), [], [], []
    for _ in range(count):
        s = segment_fields(r, recording, "segment record")
        reason = r.u8()
        ends = {t.track: r.u32() for t in s.tracks}
        if any(e != 0xFFFFFFFF for e in ends.values()):
            one_of(reason, SEGEND, "segment record end reason")
        segments.append((s, reason, ends))
    for kind, value in r.tlvs():
        if kind & 0x7F == TLV.RETAINED:
            v = Reader(value, "RETAINED")
            retained.append((v.u8(), v.u32(), v.u32()))
        elif kind & 0x7F == TLV.CALL_NUMBER:
            numbers.append(call_number(value))
    if more > 1:
        raise Malformed(f"GET_RECORDING_INFO response: more = {more}")
    return recording, more, segments, retained, numbers


def codec_cap(value):
    r = Reader(value, "CODEC_CAP")
    c = CodecCap(r.u8(), reserved(r.u8(), 0x3F, "CODEC_CAP rates"), reserved(r.u8(), 0x3F, "CODEC_CAP layouts"),
                 reserved(r.u8(), 0x1F, "CODEC_CAP durations"), r.u8(), r.u8(), reserved(r.u8(), CODEC_FLAG.mask, "CODEC_CAP flags"))
    r.end()
    if not (c.rates and c.layouts and c.durations):
        raise Malformed(f"CODEC_CAP of {CODEC.name(c.codec)}: no sample rate, layout or frame duration")
    if c.min_kbps > c.max_kbps:
        raise Malformed(f"CODEC_CAP of {CODEC.name(c.codec)}: min_kbps {c.min_kbps} > max_kbps {c.max_kbps}")
    return c


def noise_cap(value):
    modes, anc, transparency = _pair(("u8", "u8", "u8"), "modes", "anc_levels", "transparency_levels")(value)
    return reserved(modes, NOISECAP.mask, "NOISE_CAP modes"), anc, transparency


def notice_cap(value):
    flags, max_ms = _pair(("u8", "u16"), "flags", "max_ms")(value)
    return reserved(flags, NOTICECAP.mask, "NOTICE_CAP flags"), max_ms


def audio(msg, bulk, frame_bytes_of):
    """A live (4.6) or catch-up message (5.6). seq is seq16 on the live channel. frame_bytes_of(track,
    seq) gives the fixed frame length, 0 when every frame carries its own."""
    r = Reader(msg, "catch-up message" if bulk else "live message")
    head = r.u8("hdr")
    kind, track, n = head >> 6, head >> 4 & 3, head & 15
    handle = r.u8("handle") if bulk else None
    seq = r.u32("seq") if bulk else r.u16("seq16")
    count = frames = segment = recording = anchor = None
    if kind == KIND.FRAMES:
        size, frames, count = frame_bytes_of(track, seq), [], n + 1
        for _ in range(count):
            frames.append(r.take(size or r.u8("frame length"), "frame"))
        r.end()
    elif kind in (KIND.GAP, KIND.SILENCE):
        one_of(n, GAP if kind == KIND.GAP else SILENCE, "gap reason" if kind == KIND.GAP else "silence kind")
        count = r.u16("count")
        r.end()
        if count == 0:
            raise Malformed("gap or silence of 0 frames")
    elif bulk:
        raise Malformed("META on the bulk channel")
    elif n == META.POSITION:
        recording, segment, full = r.u32(), r.u16(), r.u32()
        r.end()
        if full & 0xFFFF != seq:
            raise Malformed(f"POSITION: seq16 {seq} is not the low half of {full}")
        seq = full
    elif n == META.TIME_ANCHOR:
        anchor = r.u64()
        r.end()
    else:
        raise Malformed(f"META subtype {n} is reserved")
    return handle, Audio(kind, track, n, seq, count, frames, segment, recording, anchor)

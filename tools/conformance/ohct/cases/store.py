# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""Retained recordings: acknowledgement, listing, catch-up, deletion, access (spec 5.4-5.6, 6.9)."""
import time

from .. import messages, wire
from ..client import ALL
from ..registry import EV, FEAT, GAP, OP, RATE_HZ, RECSTATE, RETAIN, ST
from ..suite import case
from .record import recording_status


def light(t):
    """The configuration that needs the least data: a RAM retention store holds only seconds."""
    def rate(c):
        return (2 if c[0] == 2 else 1) * RATE_HZ[c[2]] * {1: 16, 2: 4, 3: 4, 4: 8}.get(c[1], 1)
    return min(t.configs(), key=rate)


def info(t, app, recording):
    """All segments and the RETAINED ranges of a recording; its segments become known to the client."""
    segments, retained, start = [], [], 0
    while True:
        body = t.ok(app.request(OP.GET_RECORDING_INFO, wire.pack("IH", recording, start)))
        got, more, segs, ranges, _ = messages.recording_info(body)
        t.equal(got, recording, "recording_id in the GET_RECORDING_INFO response")
        segments += segs
        retained = retained or ranges
        if not more:
            break
        t.check(segs, "GET_RECORDING_INFO: more = 1 without a segment")
        start = segs[-1][0].number + 1
    numbers = [s.number for s, _, _ in segments]
    t.equal(numbers, sorted(set(numbers)), "segment numbers in GET_RECORDING_INFO")
    rec = t.phone.streams.rec(recording)
    for s, reason, ends in segments:
        rec.segments.setdefault(s.number, s)
        if any(e != 0xFFFFFFFF for e in ends.values()):
            rec.ends.setdefault(s.number, messages.SegmentEnd(recording, s.number, reason, ends))
    return segments, retained


def catch_up(t, app, recording, tracks=0x0F, first=0, end=0xFFFFFFFF, ms=60000):
    """Fetches a range and waits for FETCH_DONE; returns what arrived as {(track, seq): value}."""
    rec, since = t.phone.streams.rec(recording), t.mark()
    rec.fetched.clear()
    status, handle = app.fetch(recording, tracks, first, end)
    t.status(status, ST.OK)
    done = t.event(EV.FETCH_DONE, since, lambda v: v[0] == handle, ms)
    t.equal(ST.name(done.value[1]), "OK", "FETCH_DONE status")
    count = len(rec.fetched)
    t.phone.run(300)
    t.equal(len(rec.fetched), count, "frames after FETCH_DONE")
    return dict(rec.fetched)


def listed(t, app, start=0, count=8):
    total, items = messages.listing(t.ok(app.request(OP.LIST_RECORDINGS, wire.pack("HB", start, count))))
    t.check(len(items) <= count and start + len(items) <= max(total, start), f"{len(items)} records of {total} from {start}")
    return total, items


def recorded(t, app, retention=None, ms=1500, disconnect=0, config=None):
    """A stopped recording of the running call; returns its id."""
    t.call()
    recording, _ = t.start(app, retention if retention is not None else t.retention(), [config or light(t)])
    t.phone.run(ms)
    if disconnect:
        t.phone.disconnect()
        t.phone.run(disconnect)
        t.phone.connect()
        t.login(app)
        t.ok(app.request(OP.ACQUIRE_CONTROL))
        t.phone.run(1000)
    t.stop(app, recording)
    t.ok(app.request(OP.RELEASE_CONTROL))
    t.phone.run(300)
    return recording


@case("5.4-1", "SPOOL: frames of a disconnection are kept and caught up", "5.4, 5.6, 5.8", FEAT.SPOOL, "store")
def spool(t):
    app = t.app
    recording = recorded(t, app, RETAIN.SPOOL, disconnect=1200)
    rec = t.phone.streams.rec(recording)
    info(t, app, recording)
    live = {(n, s) for n, k in rec.tracks.items() for s, v in k.frames.items() if v is None or isinstance(v, bytes)}
    got = catch_up(t, app, recording)
    for n in rec.tracks:
        end = rec.end_seq(n)
        lost = [s for s in range(end) if (n, s) not in live and not isinstance(got.get((n, s)), (bytes, type(None)))]
        absent = [s for s in range(end) if (n, s) not in live and (n, s) not in got]
        wrong = [s for s in lost if got.get((n, s)) == GAP.NOT_RETAINED]
        t.check(not absent, f"track {n}: {len(absent)} frames are in neither the live audio nor the catch-up")
        t.check(not wrong, f"track {n}: {len(wrong)} frames that never reached the client are NOT_RETAINED")
        t.check(end > 0 and any((n, s) not in live for s in range(end)), f"track {n}: nothing was missing after the disconnection")
        if lost:
            t.check(not t.simulated, f"track {n}: {len(lost)} frames lost although the store has room")
            t.note(f"track {n}: {len(lost)} of {end} frames lost (retention store too small?)")


@case("5.6-1", "LIST_RECORDINGS: fields and paging", "5.6, 5.9", FEAT.SPOOL, "store")
def listing(t):
    app = t.app
    now = int(time.time())
    t.ok(app.request(OP.TIME_SYNC, wire.pack("Q", now * 1000)))
    ids = [recorded(t, app) for _ in range(2)]
    total, items = listed(t, app)
    mine = {i.recording: i for i in items if i.recording in ids}
    t.equal(set(mine), set(ids), "recordings in the list")
    for i in mine.values():
        t.equal((i.state, i.retention), (RECSTATE.STOPPED, t.retention()), "state and retention in the list")
        t.equal((i.layout, i.segments), (light(t)[0], 1), "layout and number of segments in the list")
        t.check(1000 <= i.duration_ms <= 3000, f"duration_ms = {i.duration_ms} for about 1.5 s")
        t.check(i.stored_bytes > 0, "stored_bytes = 0")
        t.check(abs(i.start_utc_s - now) <= 60, f"start_utc_s = {i.start_utc_s}, TIME_SYNC gave {now}")
    every = []
    while len(every) <= total and (page := listed(t, app, len(every))[1]):
        every += page
    t.equal(len(every), total, "number of recordings on all pages against total")
    t.equal(listed(t, app, 0, 1)[0], total, "total with max = 1")
    t.equal(listed(t, app, 1, 1)[1], items[1:2], "second record alone")
    t.equal(listed(t, app, total + 5)[1], [], "records beyond the end")


@case("5.6-2", "GET_RECORDING_INFO describes what live audio showed", "5.6", FEAT.SPOOL, "store")
def recording_info(t):
    app = t.app
    recording = recorded(t, app)
    seen = t.phone.streams.rec(recording)
    segments, retained = info(t, app, recording)
    t.equal([s for s, _, _ in segments], list(seen.segments.values()), "segment records against SEGMENT_STARTED")
    t.equal([(r, e) for _, r, e in segments], [(e.reason, e.ends) for e in seen.ends.values()], "against SEGMENT_ENDED")
    for track, first, end in retained:
        t.check(first < end <= seen.end_seq(track), f"RETAINED track {track} {first}-{end} beyond {seen.end_seq(track)}")
    t.status(app.request(OP.GET_RECORDING_INFO, wire.pack("IH", recording ^ 0x55, 0)), ST.NOT_FOUND)
    t.status(app.request(OP.GET_RECORDING_INFO, wire.pack("I", recording)), ST.INVALID_PARAM)


@case("5.6-3", "FETCH delivers exactly the requested tracks and range", "5.6", FEAT.SPOOL, "store")
def fetch_range(t):
    app = t.app
    t.call()
    dual = next((c for c in t.configs() if c[0] == 2 and c[2] == 0), t.configs()[0])
    recording = recorded(t, app, ms=1000, config=dual)
    rec = t.phone.streams.rec(recording)
    end = rec.end_seq(0)
    a, b = end // 3, end // 2
    for tracks in {1, 1 << max(rec.tracks)}:
        track = tracks.bit_length() - 1
        got = catch_up(t, app, recording, tracks, a, b)
        t.equal(set(got), {(track, s) for s in range(a, b)}, f"frames of track {track} in {a}-{b}")
    got = catch_up(t, app, recording, 0xFF)              # tracks 4-7 do not exist: reserved bits (1.4)
    t.equal(set(got), {(n, s) for n in rec.tracks for s in range(rec.end_seq(n))}, "frames of a fetch to the end")
    t.equal(app.fetch(recording ^ 0x55)[0], ST.NOT_FOUND, "FETCH of an unknown recording")


@case("5.6-4", "A fetch during the recording ends at the current position", "5.6", FEAT.SPOOL, "store")
def fetch_running(t):
    app = t.app
    t.call()
    recording, _ = t.start(app, t.retention(), [light(t)])
    t.phone.run(1000)
    before = t.phone.streams.rec(recording).track(0).next
    got = catch_up(t, app, recording, ms=10000)
    t.check(got, "no catch-up message")
    last = max(s for _, s in got)
    t.check(last < before + 100, f"the fetch ran on to frame {last}, live audio was at {before} when it started")
    t.status(t.delete(app, recording), ST.BAD_STATE)
    t.stop(app, recording)


@case("5.6-5", "FETCH_CANCEL ends a fetch with CANCELLED", "5.6", FEAT.SPOOL, "store")
def fetch_cancel(t):
    app = t.app
    recording = recorded(t, app)
    since = t.mark()
    status, handle = app.fetch(recording)
    t.status(status, ST.OK)
    got = app.request(OP.FETCH_CANCEL, bytes([handle]))
    done = t.event(EV.FETCH_DONE, since, lambda v: v[0] == handle).value[1]
    t.check(done in (ST.CANCELLED, ST.OK), f"FETCH_DONE status {ST.name(done)}")
    t.check(got.status == ST.OK or done == ST.OK, f"FETCH_CANCEL of a running fetch: {ST.name(got.status)}")
    count = len(t.phone.streams.rec(recording).fetched)
    t.phone.run(500)
    t.equal(len(t.phone.streams.rec(recording).fetched), count, "frames after FETCH_DONE")


@case("5.5-1", "ACK_COMMIT releases only what it names", "5.5", FEAT.SPOOL, "store")
def acknowledge(t):
    app = t.app
    recording = recorded(t, app)
    rec = t.phone.streams.rec(recording)
    end, tracks = rec.end_seq(0), sorted(rec.tracks)
    kept = {k for k, v in catch_up(t, app, recording).items() if v != GAP.NOT_RETAINED}

    def ack(seq, tlvs=b""):
        body = wire.pack("IB", recording, len(tracks)) + b"".join(wire.pack("BI", n, seq) for n in tracks)
        return app.request(OP.ACK_COMMIT, body + tlvs)
    t.ok(ack(end // 3))
    t.ok(ack(end // 3))
    t.ok(ack(end // 3, wire.tlv(0x20, wire.pack("BII", 0, end - 4, end - 2) + b"later")))      # longer: accepted (3.2)
    t.status(ack(end // 3, wire.tlv(0x20, wire.pack("BI", 0, end - 4))), ST.INVALID_PARAM)      # shorter: refused
    got = catch_up(t, app, recording)
    gone = [k for k in kept if end // 3 <= k[1] < end - 4 and got.get(k) == GAP.NOT_RETAINED]
    if not t.has(FEAT.SPOOL_VOLATILE):
        t.check(not gone, f"{len(gone)} frames released without an acknowledgement")
    t.ok(ack(end))
    t.phone.run(300)
    got = app.request(OP.GET_RECORDING_INFO, wire.pack("IH", recording, 0))
    t.status(got, ST.OK, ST.NOT_FOUND)                   # released completely: may disappear
    t.status(app.request(OP.ACK_COMMIT, wire.pack("IBBI", recording ^ 0x55, 1, 0, 1)), ST.NOT_FOUND)


@case("5.6-6", "DELETE_RECORDING removes a stopped recording once", "5.6", FEAT.SPOOL, "store")
def delete(t):
    app = t.app
    recording = recorded(t, app)
    t.ok(t.delete(app, recording))
    t.status(t.delete(app, recording), ST.NOT_FOUND)
    t.check(recording not in [i.recording for i in listed(t, app)[1]], "the deleted recording is still listed")
    t.equal(app.fetch(recording)[0], ST.NOT_FOUND, "FETCH of the deleted recording")


@case("5.4-2", "ARCHIVE keeps a whole call without a phone", "5.4, 5.6", FEAT.OFFLINE, "store")
def archive(t):
    app = t.app
    t.call()
    config = light(t)
    recording, _ = t.start(app, RETAIN.ARCHIVE, [config], flags=1)
    t.phone.run(1000)
    t.phone.disconnect()
    t.phone.run(10000)
    t.call(False)
    t.phone.run(1000)
    t.phone.connect()
    t.login(app)
    t.check(recording_status(t, app) is None, "the recording did not stop with the call")
    item = next((i for i in listed(t, app)[1] if i.recording == recording), None)
    t.check(item, "the recording is not in the list")
    t.equal(item.retention, RETAIN.ARCHIVE, "retention in the list")
    info(t, app, recording)
    got = catch_up(t, app, recording)
    rec = t.phone.streams.rec(recording)
    for n in range(2 if config[0] == 2 else 1):
        end = rec.end_seq(n)
        bad = [s for s in range(end) if isinstance(got.get((n, s), 0), int)]
        t.check(not bad, f"track {n}: {len(bad)} of {end} frames missing in the stored recording, first {bad[:3]}")
    t.check(item.duration_ms > 9000, f"duration_ms = {item.duration_ms} for more than 10 s of the call")
    t.ok(t.delete(app, recording))


@case("6.9-1", "A later binding cannot see earlier recordings until access is granted", "6.9", FEAT.SPOOL, "store")
def access(t):
    if t.slots() < 2:
        t.skip("the device stores one binding")
    app = t.app
    recording = recorded(t, app)
    since = t.phone.streams.rec(recording)
    if t.slots() < 3 and t._second:
        t.unbind(t._second)
    late = t.new_app("late")
    t.equal(t.bind(late, ALL), ST.OK, "BIND_RESULT status")
    if t.hello.sessions < 2:
        t.ok(app.request(OP.END_SESSION))
        app.session = 0
    t.login(late)
    t.check(recording not in [i.recording for i in listed(t, late)[1]], "a later binding sees the recording in the list")
    rec_id = wire.pack("I", recording)
    for op, body in ((OP.GET_RECORDING_INFO, rec_id + b"\0\0"), (OP.FETCH, rec_id + b"\1" + bytes(4) + b"\xff" * 4),
                     (OP.ACK_COMMIT, rec_id + b"\1\0" + b"\xff" * 4), (OP.DELETE_RECORDING, rec_id)):
        got = late.request(op, body)
        t.check(got.status == ST.NOT_FOUND, f"{OP.name(op)} without access: {ST.name(got.status)}")
    t.ok(late.request(OP.GRANT_ACCESS, bytes([late.binding.id])))        # gives only what the caller can access
    t.status(late.request(OP.GET_RECORDING_INFO, rec_id + b"\0\0"), ST.NOT_FOUND)
    if t.hello.sessions < 2:
        t.ok(late.request(OP.END_SESSION))
        late.session = 0
    t.login(app)
    t.ok(app.request(OP.GRANT_ACCESS, bytes([late.binding.id])))
    if t.hello.sessions < 2:
        t.ok(app.request(OP.END_SESSION))
        app.session = 0
    t.login(late)
    t.check(recording in [i.recording for i in listed(t, late)[1]], "GRANT_ACCESS did not give access")
    got = catch_up(t, late, recording)
    t.check(any(isinstance(v, bytes) for v in got.values()) or not since.audio(0), "no audio for the granted binding")
    t.unbind(late)
    if t.hello.sessions < 2:
        t.login(app)
    t.check(recording in [i.recording for i in listed(t, app)[1]], "removing the other binding deleted the recording")

# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""What a client knows about recordings: segment descriptions, and which frames arrived as audio, silence
or gap. The rules of spec 4.4-4.8 and 5.4 are checked while the messages arrive."""
from .codecs import frame_length, frame_problem
from .registry import CODEC, GAP, KIND, META, RATE_HZ, RETAIN, TRACK_FLAG

ANCHOR_TOLERANCE_US = 200000
CLOCK_TOLERANCE_MS = 400        # segment events wait behind the live audio before them (2.5)


class Track:
    """Frames of one track of a recording: seq -> bytes, None for silence, or a gap reason (int)."""

    def __init__(self):
        self.frames = {}
        self.next = None         # next live sequence number expected
        self.positioned = False  # POSITION seen since the last segment start or (re)start of live audio
        self.resumed = False     # the link dropped: frames in flight then may be lost without a gap
        self.anchors = []

    def missing(self, first, end):
        return [s for s in range(first, end) if s not in self.frames]


class Recording:
    def __init__(self, recording):
        self.id = recording
        self.retention = None
        self.segments = {}       # number -> Segment
        self.ends = {}           # number -> SegmentEnd
        self.begun = {}          # number -> arrival of SEGMENT_STARTED, for segments seen from their start
        self.attached = False    # the next SEGMENT_STARTED repeats one that began earlier (5.7)
        self.tracks = {}
        self.fetched = {}        # (track, seq) -> bytes, None or gap reason

    def track(self, n):
        return self.tracks.setdefault(n, Track())

    def segment_at(self, track, seq):
        """The segment whose frames include seq, by first_seq."""
        found = None
        for s in self.segments.values():
            for t in s.tracks:
                if t.track == track and t.first_seq <= seq and (found is None or t.first_seq >= found[1].first_seq):
                    found = (s, t)
        return found

    def end_seq(self, track):
        return max((e.ends.get(track, 0) for e in self.ends.values()), default=0)

    def audio(self, track):
        """seq -> bytes of every live frame."""
        return {s: f for s, f in self.track(track).frames.items() if isinstance(f, bytes)}

    def gaps(self, track):
        return {s: f for s, f in self.track(track).frames.items() if isinstance(f, int)}


class Streams:
    """All recordings seen on one connection or several; problem(rule, text) receives deviations."""

    def __init__(self, problem, now, jitter_ms=0):
        self.problem, self.now, self.jitter_ms = problem, now, jitter_ms
        self.encrypted_required = True
        self.recordings = {}
        self.live = None         # recording whose live audio is being received
        self.checked = {}        # rule -> how often it was checked

    def rec(self, recording):
        return self.recordings.setdefault(recording, Recording(recording))

    def seen(self, rule):
        self.checked[rule] = self.checked.get(rule, 0) + 1

    def restart(self):
        """The link dropped or control moved: live audio starts again with POSITION."""
        for r in self.recordings.values():
            for t in r.tracks.values():
                t.positioned, t.resumed = False, True
            r.begun.clear()
            r.attached = True
        self.live = None

    def segment_started(self, s):
        r, again = self.rec(s.recording), None
        self.seen("4.4-segment")
        if s.number in r.segments:
            again = r.segments[s.number]
            if again._replace(reason=0) != s._replace(reason=0):
                self.problem("4.4-segment", f"segment {s.number} described again with other values: {again} / {s}")
        elif r.segments and s.number <= max(r.segments):
            self.problem("4.4-segment", f"segment {s.number} after {max(r.segments)}")
        for t in s.tracks:
            self._descriptor(t)
            if again is None and s.number - 1 in r.ends and s.reason != 6:   # TWS_SWITCH skips numbers
                end = r.ends[s.number - 1].ends.get(t.track)
                self.seen("4.5-first-seq")
                if end is not None and t.first_seq != end:
                    self.problem("4.5-first-seq", f"segment {s.number} track {t.track}: first_seq {t.first_seq}, "
                                                  f"the previous segment ended at {end}")
            r.track(t.track).positioned = False
        if again is None and not r.attached:
            r.begun[s.number] = self.now()
        r.attached = False
        r.segments[s.number] = s
        self.live = r

    def _descriptor(self, t):
        self.seen("4.4-track")
        if t.codec == CODEC.LC3:
            self.problem("4.3-lc3", "LC3 is reserved and must not be used")
        if t.codec in CODEC and t.frame_bytes != frame_length(t.codec, t.spf):
            self.problem("4.4-track", f"track {t.track}: frame_bytes {t.frame_bytes} for {CODEC.name(t.codec)} with "
                                      f"{t.spf} samples per frame")
        if self.encrypted_required:
            self.seen("6.6-encrypted")
            if not t.flags & TRACK_FLAG.ENCRYPTED:
                self.problem("6.6-encrypted", f"track {t.track} is not encrypted")

    def segment_ended(self, e):
        r = self.rec(e.recording)
        if e.number not in r.segments and r.segments:
            self.problem("4.4-segment", f"SEGMENT_ENDED for segment {e.number}, which was never started")
        if e.number in r.segments:
            for t in r.segments[e.number].tracks:
                if e.ends.get(t.track, -1) < t.first_seq:
                    self.problem("4.4-segment", f"segment {e.number}: end_seq {e.ends.get(t.track)} below first_seq {t.first_seq}")
            if e.number in r.begun:
                self._duration(r.segments[e.number], e, self.now() - r.begun[e.number])
        r.ends[e.number] = e

    def _duration(self, s, e, passed):
        """Every frame takes a sequence number, also in a gap: their number follows the clock (4.5)."""
        self.seen("4.5-media-time")
        for t in s.tracks:
            ms = (e.ends.get(t.track, t.first_seq) - t.first_seq) * t.spf * 1000 / RATE_HZ[t.rate]
            if abs(ms - passed) > CLOCK_TOLERANCE_MS + 8 * self.jitter_ms + passed * 0.002:
                self.problem("4.5-media-time", f"segment {s.number} track {t.track}: {ms:.0f} ms of frames in {passed} ms")

    def frame_bytes(self, track, seq16):
        """Frame length for the live message with seq16, from the segment its frames belong to."""
        t = self.live.track(track)
        base = t.next or 0
        found = self.live.segment_at(track, base + (seq16 - base) % 65536)
        return found[1].frame_bytes if found else 0

    def live_message(self, a, decrypt):
        r = self.live
        t = r.track(a.track)
        if a.kind == KIND.META and a.n == META.POSITION:
            self._position(r, t, a)
            return
        self.seen("4.5-position")
        if not t.positioned:
            self.problem("4.5-position", f"track {a.track}: live audio without POSITION at the start of a segment or of "
                                         "live reception")
            t.positioned, t.next = True, t.next or 0
        seq = t.next + (a.seq - t.next) % 65536
        if a.kind == KIND.META:
            self._anchor(r, a, seq)
            return
        if seq - t.next >= 32768:
            self.problem("4.5-position", f"track {a.track}: jump of {seq - t.next} frames without POSITION")
        self.seen("4.7-continuity")
        if seq != t.next and r.retention == RETAIN.LIVE:
            self.problem("4.7-continuity", f"track {a.track}: frames {t.next}-{seq - 1} neither sent nor reported as a gap")
        self._store(r, t, a, seq, decrypt)
        t.next = seq + a.count

    def _position(self, r, t, a):
        self.seen("4.5-position")
        if a.recording != r.id or a.segment not in r.segments:
            self.problem("4.5-position", f"POSITION names recording {a.recording} segment {a.segment}, which was not started")
        if t.next is not None and a.seq < t.next:
            self.problem("4.5-position", f"track {a.track}: POSITION goes back from {t.next} to {a.seq}")
        elif t.next is not None and a.seq > t.next and r.retention == RETAIN.LIVE and not t.resumed:
            self.problem("4.7-continuity", f"track {a.track}: POSITION skips frames {t.next}-{a.seq - 1} without a gap")
        t.positioned, t.resumed, t.next = True, False, max(a.seq, t.next or 0)

    def _store(self, r, t, a, seq, decrypt):
        for i in range(a.count):
            t.frames[seq + i] = (a.n if a.kind == KIND.GAP else None)
        if a.kind == KIND.GAP:
            self.seen("4.7-gap")
            if a.n == GAP.NOT_RETAINED:
                self.problem("4.7-gap", "gap reason NOT_RETAINED on the live channel")
            return
        if a.kind == KIND.FRAMES:
            for i, frame in enumerate(a.frames):
                t.frames[seq + i] = self._frame(r, a.track, seq + i, frame, decrypt)

    def _frame(self, r, track, seq, frame, decrypt):
        found = r.segment_at(track, seq)
        if found is None:
            self.problem("2.5-order", f"track {track}: frame {seq} belongs to no segment described so far")
            return frame
        if found[1].flags & TRACK_FLAG.ENCRYPTED and decrypt is not None:
            frame = decrypt(r.id, track, seq, frame)
        self.seen("6.6-frames")
        text = frame_problem(found[1].codec, frame)
        if text:
            self.problem("6.6-frames", f"recording {r.id} track {track} frame {seq}: {text}")
        return frame

    def _anchor(self, r, a, seq):
        found = r.segment_at(a.track, seq)
        if found is None:
            self.problem("2.5-order", "TIME_ANCHOR outside any segment")
            return
        d = found[1]
        r.track(a.track).anchors.append((seq, a.anchor_us))
        if d.flags & TRACK_FLAG.ANCHOR_VALID:
            self.seen("4.8-anchor")
            expected = d.anchor_us + (seq - d.first_seq) * d.spf * 1000000 // RATE_HZ[d.rate]
            if abs(a.anchor_us - expected) > ANCHOR_TOLERANCE_US:
                self.problem("4.8-anchor", f"track {a.track}: TIME_ANCHOR of frame {seq} is {a.anchor_us - expected} us away "
                                           "from the media time")

    def bulk_message(self, recording, a, decrypt):
        """A catch-up message; r.fetched collects its frames."""
        r = self.rec(recording)
        self.seen("5.6-message")
        for i in range(a.count):
            seq = a.seq + i
            if a.kind == KIND.FRAMES:
                if r.segment_at(a.track, seq) != r.segment_at(a.track, a.seq):
                    self.problem("5.6-message", f"catch-up message from frame {a.seq} crosses a segment boundary at {seq}")
                value = self._frame(r, a.track, seq, a.frames[i], decrypt)
                live = r.track(a.track).frames.get(seq)
                self.seen("6.6-same-frame")
                if isinstance(live, bytes) and live != value:
                    self.problem("6.6-same-frame", f"track {a.track} frame {seq} differs between live and catch-up")
            else:
                value = a.n if a.kind == KIND.GAP else None
            r.fetched[(a.track, seq)] = value

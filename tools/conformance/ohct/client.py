# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""The phone: one link to the device (Phone) and the apps sharing it (App), spec chapters 2, 3 and 6."""
import random
from collections import namedtuple

from . import link, messages, wire
from .crypto import FrameCipher, auth_values, request_tag
from .registry import CH, EV, INFO_FLAG, OP, PERM, ST
from .stream import Streams

Response = namedtuple("Response", "status body")
Event = namedtuple("Event", "ms code session value")
Binding = namedtuple("Binding", "id key permissions")

TIMEOUT_MS = 3000                         # spec 3.7
ALL = PERM.mask
ALL_SESSIONS = (EV.CALL_STATE, EV.RECORDING_STATE, EV.BIND_RESULT, EV.NOTICE_STATE, EV.SETTING_CHANGED,
                EV.DEVICE_STATE, EV.CAPTURE_POLICY)  # session = 0 (3.11, 3.12, 5.9, 5.10, 5.11, 6.3)

PARSERS = {
    EV.CALL_STATE: messages.call_state, EV.RECORDING_STATE: messages.rec_state,
    EV.SEGMENT_STARTED: messages.segment_started, EV.SEGMENT_ENDED: messages.segment_ended,
    EV.BUFFER_STATE: messages.buffer_state, EV.STORAGE_STATE: messages.storage_state, EV.FETCH_DONE: messages.fetch_done,
    EV.BIND_RESULT: messages.bind_result, EV.CONTROL_CHANGED: messages.control_changed,
    EV.SESSION_ENDED: messages.session_ended, EV.NOISE_STATE: messages.noise, EV.NOTICE_STATE: messages.notice_result,
    EV.CALL_NUMBER: messages.call_number_event, EV.SETTING_CHANGED: messages.setting_changed,
    EV.DEVICE_STATE: messages.device_state, EV.CAPTURE_POLICY: messages.capture_policy,
}


class NoAnswer(Exception):
    """No response within the timeout of spec 3.7."""


class Phone:
    def __init__(self, transport, problem, seed=None):
        self.transport = transport
        self.problem = problem
        self.rng = random.Random(seed)
        self.link = link.Reassembler(problem)
        self.info = None
        self.streams = Streams(problem, transport.now, transport.jitter_ms)
        self.apps, self.events, self.responses, self.fetches = [], [], {}, {}
        self.pending = {}                 # (opcode, session, seq) -> called with the Response, or None
        self.unauthenticated = []         # when the last requests without a session were sent
        self.controller = 0
        self.measurements = {}            # recording -> session that asked for it (3.13)
        self.live_cipher = None
        self.last_buffer_ms = None
        self.connected = False
        self.tolerant = False             # random bytes were sent: any response is possible

    # ---- link ----

    def connect(self):
        self.transport.connect()
        self.connected = True
        self.link.reset()
        self.info = messages.info(self.transport.info())
        self.streams.encrypted_required = not self.info.flags & INFO_FLAG.DEV_MODE
        return self.info

    def disconnect(self):
        self.transport.disconnect()
        self._arrived(self.transport.poll(0))       # sent before the link ended
        self._down()

    def _down(self):
        self.connected = False
        self.controller, self.last_buffer_ms = 0, None
        self.fetches.clear()
        self.pending.clear()
        self.streams.restart()
        for a in self.apps:
            a.session = 0

    def write(self, pkt):
        self.transport.write(pkt)

    def now(self):
        return self.transport.now()

    def wait(self, until, ms=TIMEOUT_MS):
        """Processes what the device sends until until() is true (returns its value) or ms have passed."""
        end = self.now() + ms
        while True:
            value = until()
            if value or self.now() >= end:
                return value
            self._step(min(end - self.now(), 10 if self.transport.simulated else 50))

    def run(self, ms):
        end = self.now() + ms
        while self.now() < end:
            self._step(min(end - self.now(), 100))

    def _arrived(self, packets):
        for pkt in packets if self.connected else ():
            try:
                self._packet(pkt)
            except wire.Malformed as e:
                self.problem("1.4-format", str(e))

    def _step(self, ms):
        self._arrived(self.transport.poll(ms))
        if self.connected and self.transport.dropped():
            self._down()

    def pace(self):
        """Keeps unauthenticated requests below the rate a device may refuse (spec 3.9)."""
        self.unauthenticated = [ms for ms in self.unauthenticated if self.now() - ms < 1100]
        if len(self.unauthenticated) >= 8:
            self.run(1100 - (self.now() - self.unauthenticated[0]))
        self.unauthenticated.append(self.now())

    # ---- what the device sends ----

    def _packet(self, pkt):
        got = self.link.feed(pkt, self.transport.mtu - 3)
        if pkt and pkt[0] & link.S and pkt[0] >> 4 & 3 == CH.LIVE:
            self.live_cipher = self._cipher(self.controller)   # whoever has control when the message begins
        if got is None:
            return
        channel, msg = got
        if channel == CH.LIVE and self.streams.live is None:
            self.problem("2.5-order", "live audio message before SEGMENT_STARTED")
        elif channel == CH.LIVE:
            self.streams.live_message(messages.audio(msg, False, self.streams.frame_bytes)[1], self.live_cipher)
        elif channel == CH.BULK:
            self._bulk(msg)
        elif msg[0] < 0x80:
            self._response(msg)
        else:
            self._event(msg)

    def _cipher(self, session):
        for a in self.apps:
            if session and a.session == session:
                return a.cipher.crypt
        return None

    def _bulk(self, msg):
        handle = wire.Reader(msg[1:2], "catch-up handle").u8()
        if handle not in self.fetches:
            self.problem("5.6-message", f"catch-up message with handle {handle}, which no fetch returned")
            return
        recording, session = self.fetches[handle]

        def frame_bytes(track, seq):
            found = self.streams.rec(recording).segment_at(track, seq)
            return found[1].frame_bytes if found else 0
        self.streams.bulk_message(recording, messages.audio(msg, True, frame_bytes)[1], self._cipher(session))

    def _response(self, msg):
        r = wire.Reader(msg, "response")
        key = (r.u8(), r.u8(), r.u16())
        status = r.u8("status")
        body = r.take(r.left())
        self.streams.seen("3.1-response")
        if key not in self.pending:
            if self.tolerant:
                return
            self.problem("3.1-response", f"response to no open request: opcode 0x{key[0]:02x} session {key[1]} seq {key[2]}")
            return
        if status not in ST and status < 0x80:
            self.problem("3.1-response", f"{OP.name(key[0])}: status 0x{status:02x} is not assigned")
        if status not in (ST.OK, ST.ACCEPTED, ST.UNSUPPORTED, ST.UNSUPPORTED_VERSION) and body:
            self.problem("3.1-response", f"{OP.name(key[0])}: body {body.hex()} with status {ST.name(status)}")
        self.responses[key] = Response(status, body)
        arrived = self.pending.pop(key)
        if arrived:                       # before the messages that follow the response
            arrived(self.responses[key])

    def _event(self, msg):
        r = wire.Reader(msg, "event")
        code, session = r.u8(), r.u8()
        body = r.take(r.left())
        self.streams.seen("3.1-event")
        if code == EV.VENDOR_EVENT:
            return
        if code not in EV:
            self.problem("3.1-event", f"event code 0x{code:02x} is not assigned")
            return
        value = PARSERS[code](body)
        measured = self.measurements.get(value.recording) if code == EV.RECORDING_STATE else None
        if code in ALL_SESSIONS and session != (measured or 0):
            self.problem("3.1-event", f"{EV.name(code)} sent with session {session}")
        if code == EV.SEGMENT_STARTED:
            self.streams.segment_started(value)
        elif code == EV.SEGMENT_ENDED:
            self.streams.segment_ended(value)
        elif code == EV.CONTROL_CHANGED:
            self.controller = value[0]
        elif code == EV.RECORDING_STATE:
            self.streams.rec(value.recording).retention = value.retention
        elif code == EV.BUFFER_STATE:
            self._buffer_rate()
        self.events.append(Event(self.now(), code, session, value))

    def _buffer_rate(self):
        self.streams.seen("5.10-buffer-rate")
        if self.last_buffer_ms is not None and self.now() - self.last_buffer_ms < 1000 - self.transport.jitter_ms:
            self.problem("5.10-buffer-rate", f"BUFFER_STATE again after {self.now() - self.last_buffer_ms} ms")
        self.last_buffer_ms = self.now()

    def event(self, code, since=0, where=lambda v: True, session=None):
        """First event with this code from index since, or None."""
        return next((e for e in self.events[since:] if e.code == code and where(e.value) and
                     (session is None or e.session == session)), None)


class App:
    """One app: its sender TAG, sequence numbers, binding and session."""

    def __init__(self, phone, name):
        self.phone, self.name = phone, name
        used = {a.tag for a in phone.apps}
        self.tag = phone.rng.choice([t for t in range(1, 16) if t not in used])
        self.seq = phone.rng.randrange(65536)
        self.binding = None
        self.session = self.permissions = self.counter = 0
        self.sk = self.cipher = None
        phone.apps.append(self)

    # ---- requests ----

    def message(self, op, body=b"", session=None, counter=None, tag=None):
        """Request bytes; with a session including the tag of spec 6.5."""
        session = self.session if session is None else session
        if session == 0:
            self.seq = (self.seq + 1) & 0xFFFF
            return wire.pack("BBH", op, 0, self.seq) + body
        if counter is None:
            self.counter += 1
            counter = self.counter
        raw = wire.pack("BBH", op, session, counter & 0xFFFF) + body
        return raw + (request_tag(self.sk, counter, raw) if tag is None else tag)

    def send(self, msg, size=None, arrived=None):
        """Writes a request in link packets of at most size bytes; returns the key of its response."""
        key = (msg[0], msg[1], int.from_bytes(msg[2:4], "little"))
        self.phone.pending[key] = arrived
        for pkt in link.fragment(msg, CH.CONTROL, self.tag, min(size or 512, self.phone.transport.mtu - 3)):
            self.phone.write(pkt)
        return key

    def answer(self, key, ms=TIMEOUT_MS, optional=False):
        """The response, or None with optional; NoAnswer after ms."""
        got = self.phone.wait(lambda: self.phone.responses.pop(key, None), ms)
        if got is None:
            self.phone.pending.pop(key, None)
            if not optional:
                raise NoAnswer(f"no response to {OP.name(key[0])} within {ms} ms")
        return got

    def request(self, op, body=b"", session=None, **how):
        if session == 0:
            self.phone.pace()
        return self.answer(self.send(self.message(op, body, session, **how)))

    # ---- session ----

    def hello(self, low=1, high=1, minor=0, tlvs=b""):
        return self.request(OP.HELLO, wire.pack("BBBH", low, high, minor, 1024) + tlvs, session=0)

    def challenge(self, binding_id, nonce_c):
        return self.request(OP.AUTH_CHALLENGE, bytes([binding_id]) + nonce_c, session=0)

    def authenticate(self, wrong=False):
        """The handshake of spec 6.4; returns the AUTH_PROVE response. Raises Malformed for a wrong mac_d."""
        nonce_c = self.phone.rng.randbytes(8)
        got = self.challenge(self.binding.id, nonce_c)
        if got.status != ST.OK:
            return got
        r = wire.Reader(got.body, "AUTH_CHALLENGE response")
        nonce_d, mac_d = r.take(8, "nonce_d"), r.take(8, "mac_d")
        r.end()
        want_d, mac_c, sk = auth_values(self.binding.key, self.binding.id, nonce_c, nonce_d, self.phone.info.device_id)
        if not wrong and mac_d != want_d:
            raise wire.Malformed("mac_d is wrong: the device does not hold the binding key")
        got = self.request(OP.AUTH_PROVE, bytes([self.binding.id]) + (bytes(8) if wrong else mac_c), session=0)
        if got.status == ST.OK:
            r = wire.Reader(got.body, "AUTH_PROVE response")
            self.session, self.permissions = r.u8("session"), r.u8("permissions")
            r.end()
            self.sk, self.cipher, self.counter = sk, FrameCipher(sk), 0
        return got

    def measure(self, body):
        """ANC_MEASURE (3.13); the Response."""
        def arrived(got):
            if got.status == ST.OK:
                self.phone.measurements[wire.Reader(got.body, "ANC_MEASURE response").u32("recording_id")] = self.session
        return self.answer(self.send(self.message(OP.ANC_MEASURE, body), arrived=arrived))

    def fetch(self, recording, tracks=0x0F, first=0, end=0xFFFFFFFF):
        """Starts a fetch; (status, handle)."""
        session, handles = self.session, []

        def arrived(got):
            if got.status == ST.OK:
                handles.append(wire.Reader(got.body, "FETCH response").u8("handle"))
                self.phone.fetches[handles[0]] = (recording, session)
        body = wire.pack("IBII", recording, tracks, first, end)
        got = self.answer(self.send(self.message(OP.FETCH, body), arrived=arrived))
        return got.status, handles[0] if handles else None

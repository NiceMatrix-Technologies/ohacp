# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""Cases and what they use: @case registers a test, Context gives it bound apps, calls and checks."""
from collections import namedtuple

from . import messages, wire
from .client import ALL, App, Binding, NoAnswer
from .registry import CODEC, EV, FEAT, LAYOUT, OP, RETAIN, ST, TLV

Case = namedtuple("Case", "id title spec run features stage")
CASES = []
STAGES = ("link", "bind", "session", "record", "store", "options", "earbuds", "reset")


def case(cid, title, spec, features=0, stage="session"):
    """A test of the device. features: capability bits it needs; stage: position in the run."""
    def register(run):
        assert cid not in [c.id for c in CASES] and stage in STAGES, cid
        CASES.append(Case(cid, title, spec, run, features, stage))
        return run
    return register


class Fail(Exception):
    pass


class Skip(Exception):
    pass


class Context:
    def __init__(self, phone, operator, options):
        self.phone, self.op, self.options = phone, operator, options
        self.simulated = phone.transport.simulated
        self.bound = []             # bindings made by this run, as (App, Binding)
        self.hello = self.caps = None
        self._main = self._second = None
        self.notes = []

    # ---- checks ----

    def check(self, ok, text):
        if not ok:
            raise Fail(text)

    def equal(self, got, want, what):
        self.check(got == want, f"{what}: got {got!r}, expected {want!r}")

    def status(self, response, *want):
        got = response.status if hasattr(response, "status") else response
        self.check(got in want, f"status {ST.name(got)}, expected {' or '.join(ST.name(w) for w in want)}")
        return response

    def ok(self, response):
        return self.status(response, ST.OK).body

    def event(self, code, since, where=lambda v: True, ms=3000, session=None, what=""):
        e = self.phone.wait(lambda: self.phone.event(code, since, where, session), ms)
        self.check(e, f"no {EV.name(code)} event{' ' + what if what else ''} within {ms} ms")
        return e

    def mark(self):
        return len(self.phone.events)

    def note(self, text):
        self.notes.append(text)

    def skip(self, reason):
        raise Skip(reason)

    def simulated_only(self, reason):
        if not self.simulated:
            self.skip(reason)

    # ---- link and bindings ----

    def link(self):
        """A connected link; HELLO has been exchanged once."""
        if not self.phone.connected:
            self.phone.connect()
        if self.hello is None:
            self.hello = messages.hello(self.ok(self.new_app("setup").hello()))
            self.caps = self.capabilities()
        return self.phone

    def new_app(self, name):
        if not self.phone.connected:
            self.phone.connect()
        self.phone.apps = [a for a in self.phone.apps if a.session or a in (self._main, self._second) or
                           any(a is b for b, _ in self.bound)]
        return App(self.phone, name)

    def capabilities(self):
        """All TLVs of GET_CAPABILITIES as {type: [values]}."""
        app, out, page = self.new_app("caps"), {}, 0
        while True:
            r = wire.Reader(self.ok(app.request(OP.GET_CAPABILITIES, bytes([page]), session=0)), "GET_CAPABILITIES response")
            self.equal(r.u8("page"), page, "capability page number")
            more = r.u8("more")
            for kind, value in r.tlvs():
                out.setdefault(kind & 0x7F, []).append(value)
            if not more:
                return out
            page += 1
            self.check(page < 32, "GET_CAPABILITIES never ends (more = 1 on 32 pages)")

    def has(self, feature):
        return bool(self.hello.features & feature)

    def slots(self):
        return self.caps[TLV.BIND_SLOTS][0][0] if TLV.BIND_SLOTS in self.caps else 1

    def bind(self, app, permissions=ALL, confirm=True):
        """Binds app; with fewer slots than needed the second app's binding makes room."""
        self.link()
        if len(self.bound) >= self.slots() and self._second:
            self.unbind(self._second)
        key, since = app.phone.rng.randbytes(16), self.mark()
        self.status(app.request(OP.BIND_REQUEST, key + bytes([permissions]), session=0), ST.ACCEPTED)
        self.op.do("confirm" if confirm else "reject")
        e = self.event(EV.BIND_RESULT, since, ms=35000, what="after BIND_REQUEST")
        binding, status, granted = e.value
        if status == ST.OK:
            app.binding = Binding(binding, key, granted)
            self.bound.append((app, app.binding))
        return status

    def unbind(self, app):
        """Removes the binding of app through its own session."""
        if app.binding is None:
            return
        self.login(app)
        self.status(app.request(OP.UNBIND, bytes([app.binding.id])), ST.OK)
        self.forget(app)

    def forget(self, app):
        """The device no longer has the binding of app."""
        self.bound = [(a, b) for a, b in self.bound if a is not app]
        app.binding, app.session = None, 0
        if app is self._main:
            self._main = None
        if app is self._second:
            self._second = None

    def login(self, app):
        self.link()
        if not app.session:
            self.status(app.authenticate(), ST.OK)
        return app

    @property
    def app(self):
        """The main app: bound with every permission, with a session."""
        if self._main is None:
            self._main = self.new_app("main")
            self.equal(self.bind(self._main), ST.OK, "BIND_RESULT status")
        return self.login(self._main)

    @property
    def second(self):
        """A second app on the same phone, bound with every permission; its session needs MULTI_SESSION."""
        if self._second is None:
            other = self.new_app("second")
            self.equal(self.bind(other), ST.OK, "BIND_RESULT status")
            self._second = other
        return self._second

    def two_sessions(self):
        if self.hello.sessions < 2:
            self.skip("the device has one session")
        return self.app, self.login(self.second)

    # ---- calls and recordings ----

    def call(self, on=True):
        """Brings the phone call into the wanted state."""
        if on != self.op.in_call:
            if on and self.options.no_calls:
                self.skip("needs a phone call (--no-calls)")
            self.check(self.op.call() if on else self.op.hangup(), "no CALL_STATE event for the phone call")

    def configs(self):
        """STREAM_CONFIG values the device declares, best first by layout, codec order as declared."""
        out = []
        for raw in self.caps.get(TLV.CODEC_CAP, []):
            c = messages.codec_cap(raw)
            if c.codec not in messages.STANDARD_CODECS:
                continue
            for layout in (LAYOUT.DUAL, LAYOUT.MIX, LAYOUT.UPLINK, LAYOUT.DOWNLINK):
                for rate in range(6):
                    for dur in range(5):
                        if c.layouts >> layout & 1 and c.rates >> rate & 1 and c.durations >> dur & 1:
                            kbps = max(c.min_kbps, min(16, c.max_kbps)) if c.codec in (CODEC.OPUS, CODEC.SPEEX) else 0
                            out.append(wire.pack("6B", layout, c.codec, rate, dur, kbps, 0))
        self.check(out, "no usable CODEC_CAP for a call")
        return out

    def start(self, app, retention=RETAIN.LIVE, prefs=None, flags=0):
        """START_RECORDING; returns (recording_id, chosen)."""
        prefs = prefs or self.configs()[:1]
        body = wire.pack("BBB", retention, flags, len(prefs)) + b"".join(prefs)
        r = wire.Reader(self.ok(app.request(OP.START_RECORDING, body)), "START_RECORDING response")
        out = r.u32("recording_id"), r.u8("chosen")
        r.end()
        self.check(out[1] < len(prefs), f"chosen = {out[1]} with {len(prefs)} preferences")
        self.phone.streams.rec(out[0]).retention = retention
        return out

    def stop(self, app, recording):
        return self.ok(app.request(OP.STOP_RECORDING, wire.pack("I", recording)))

    def delete(self, app, recording):
        return app.request(OP.DELETE_RECORDING, wire.pack("I", recording))

    def retention(self):
        """The best retention the device offers for a recording that must survive a disconnection."""
        return RETAIN.SPOOL if self.has(FEAT.SPOOL) else RETAIN.LIVE

    def tidy(self):
        """After a case: nothing may keep running into the next one."""
        apps = [a for a in (self._main, self._second) if a]
        for app, _ in list(self.bound):
            if app not in apps:                          # a case that failed left its binding
                self.unbind(app)
        for app in apps:
            if app.session:
                app.request(OP.RELEASE_CONTROL)
        app = self._main
        recordings = [r for r in self.phone.streams.recordings.values() if r.retention is not None]
        if app and recordings:
            if not app.session and self.hello.sessions < 2:
                for other in apps:
                    if other.session:
                        other.request(OP.END_SESSION)
                        other.session = 0
            self.login(app)
            app.request(OP.ACQUIRE_CONTROL)
            for r in recordings:
                app.request(OP.STOP_RECORDING, wire.pack("I", r.id))
            app.request(OP.RELEASE_CONTROL)
            self.phone.run(300)
            for r in recordings:
                if r.retention != RETAIN.LIVE:
                    self.delete(app, r.id)
        self.phone.run(200)
        self.phone.streams.recordings.clear()
        self.phone.streams.live = None


__all__ = ["CASES", "Case", "Context", "Fail", "NoAnswer", "Skip", "case"]

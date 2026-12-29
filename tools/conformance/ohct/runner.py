# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""Runs the cases in stage order and collects results and rule violations."""
from collections import namedtuple

from . import cases, wire  # noqa: F401  (cases registers itself)
from .client import NoAnswer, Phone
from .operate import Operator
from .registry import FEAT, TLV
from .rules import AUDIO, PACKETS, RULES
from .suite import CASES, STAGES, Context, Fail, Skip

PASS, FAIL, SKIP = "pass", "fail", "skip"
Result = namedtuple("Result", "id title spec result detail notes violations")
MAX_VIOLATIONS = 5                      # texts kept per rule and case


class Run:
    def __init__(self, transport, options, say=print, ask=input):
        self.violations = {}            # rule -> [text] of the running case
        self.broken = {}                # rule -> [(case, text)] of the whole run
        self.counted = {}
        self.phone = Phone(transport, self._problem, options.seed)
        self.context = Context(self.phone, Operator(self.phone, options.lang, say, ask), options)
        self.options = options
        self.results = []

    def _problem(self, rule, text):
        assert rule in RULES, rule
        self.counted[rule] = self.counted.get(rule, 0) + 1
        texts = self.violations.setdefault(rule, [])
        if len(texts) < MAX_VIOLATIONS:
            texts.append(text)

    def selected(self):
        only = self.options.only
        chosen = [c for c in CASES if not only or any(c.id == o or c.id.startswith(o + "-") or c.id.startswith(o + ".")
                                                      for o in only)]
        return sorted(chosen, key=lambda c: STAGES.index(c.stage))

    def run(self, progress=lambda result: None):
        for c in self.selected():
            self.violations = {}
            self.context.notes = []
            result, detail = self._one(c)
            for rule, texts in self.violations.items():
                self.broken.setdefault(rule, []).extend((c.id, t) for t in texts)
            self.results.append(Result(c.id, c.title, c.spec, result, detail, self.context.notes, dict(self.violations)))
            progress(self.results[-1])
        self._leave()
        return self.results

    def _one(self, c):
        t = self.context
        try:
            t.link()
            missing = [n for n in FEAT.names(c.features) if not t.has(getattr(FEAT, n))]
            if missing:
                return SKIP, "not declared: " + ", ".join(missing)
            c.run(t)
            outcome = PASS, ""
        except Skip as e:
            return SKIP, str(e)
        except (Fail, NoAnswer, wire.Malformed) as e:
            outcome = FAIL, str(e)
        try:
            if not self.phone.connected:
                self.phone.connect()
            t.tidy()
        except (Fail, NoAnswer, wire.Malformed) as e:
            if outcome[0] == PASS:
                outcome = FAIL, f"after the case: {e}"
        return outcome

    def _leave(self):
        """Removes what the run left on the device."""
        t = self.context
        try:
            if not self.phone.connected:
                self.phone.connect()
            t.call(False)
            for app, _ in list(t.bound):
                t.unbind(app)
        except (Fail, Skip, NoAnswer, wire.Malformed) as e:
            self.context.op.say(f"Could not remove the test bindings: {e}")

    # ---- summary ----

    def rules(self):
        """[(rule, result, times checked, [(case, text)])]"""
        seen = dict(self.phone.streams.checked)
        seen.update({r: self.phone.link.packets for r in PACKETS})
        seen.update({r: seen.get("6.6-frames", 0) for r in AUDIO})
        return [(r, FAIL if r in self.broken else PASS if seen.get(r) else SKIP, seen.get(r, 0), self.broken.get(r, []))
                for r in RULES]

    def failed(self):
        return any(r.result == FAIL for r in self.results) or bool(self.broken)

    def device(self):
        """Identity and capabilities for the report."""
        t, text = self.context, {}
        for name in ("BRAND", "MODEL", "FW_VERSION", "CHIP"):
            raw = (t.caps or {}).get(getattr(TLV, name))
            text[name.lower()] = raw[0].decode("utf-8", "replace") if raw else ""
        if t.hello:
            text.update(protocol=f"{t.hello.major}.{t.hello.minor}", features=FEAT.names(t.hello.features),
                        rx_max=t.hello.rx_max, tx_max=t.hello.tx_max, sessions=t.hello.sessions, bind_slots=t.slots(),
                        att_mtu=self.phone.transport.mtu, dev_mode=bool(self.phone.info.flags & 1))
        return text

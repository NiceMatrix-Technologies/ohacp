# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""Tests of the conformance tests: the client reproduces the vectors of the specification, the emulated
earphone passes in every variant, and every case and rule fails for a device that is wrong there.

Needs the emulator on stdin/stdout: OHACP_PERIPH_PIPE=<build>/tools/ohacp-periph/ohacp-periph-pipe, and
next to it ohacp-periph-pipe-nano, the smallest firmware configuration, and ohacp-periph-pipe-anc, development
firmware with ANC debugging."""
import json
import os
import re
import sys
import unittest
from collections import Counter
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent)]

import fake_bleak  # noqa: E402
from faults import FAULTS, Injector  # noqa: E402
from ohacp_conformance import arguments  # noqa: E402
from ohct import codecs, crypto, link, messages, report  # noqa: E402
from ohct.ble import BleTransport  # noqa: E402
from ohct.operate import ACTIONS  # noqa: E402
from ohct.registry import FEAT  # noqa: E402
from ohct.rules import RULES  # noqa: E402
from ohct.runner import FAIL, Run  # noqa: E402
from ohct.suite import CASES  # noqa: E402
from ohct.transport import PipeTransport  # noqa: E402

PIPE = os.environ.get("OHACP_PERIPH_PIPE")
FULL = "--spool-bytes 65000 --flash-kib 1024 --tws"
VARIANTS = {                                  # device options ("nano": the smallest configuration, "anc": ANC debugging), ATT MTU
    "everything": (FULL, 247),
    "single": ("--spool-bytes 65000 --flash-kib 1024", 185),
    "small MTU": ("--spool-bytes 16384", 23),
    "live only": ("--spool-bytes 0", 23),
    "nano": ("nano --spool-bytes 0", 247),
    "nano, a pair of earbuds, small MTU": ("nano --spool-bytes 0 --tws", 23),
    "slow link": ("--spool-bytes 65000 --tx-kbps 200", 247),
    "slow link, live only": ("--spool-bytes 0 --tx-kbps 160", 247),
    "ANC debugging": ("anc " + FULL.replace("1024", "4096"), 247),
    "ANC debugging without flash, small MTU": ("anc --spool-bytes 16384", 23),
    "clock past 2^31 ms": (FULL + " --clock 0x7FFF0000", 247),
    "clock past 2^32 ms": (FULL + " --clock 0xFFFF0000", 247),
}


def run(device, mtu=247, only=(), fault=None):
    """(failed ids, texts) of a run."""
    options = arguments(["--lang", "en", "--seed", "7"] + [a for o in only for a in ("--only", o)])[1]
    build, _, rest = device.partition(" ")
    program, device = (PIPE + "-" + build, rest) if build in ("nano", "anc") else (PIPE, device)
    transport = PipeTransport([program, "--quiet", "--seed", "7"] + device.split(), mtu, faults=fault and Injector(fault))
    try:
        r = Run(transport, options, say=lambda text: None)
        results = r.run()
        return ([x.id for x in results if x.result == FAIL] + list(r.broken),
                [f"{x.id}: {x.detail}" for x in results if x.result == FAIL] + [f"{k}: {v[0]}" for k, v in r.broken.items()])
    finally:
        transport.close()


def variant(name):
    return name, run(*VARIANTS[name])


def faulty(i):
    f = FAULTS[i]
    cases = {c.id for c in CASES}
    # Rules are checked in every case: a short selection shows them.
    only = [e for e in f.expect if e in cases] + (["3.6", "5.1-1", "4.4-1", "5.3", "5.8-1", "5.4-1"] if set(f.expect) - cases else [])
    device = "anc " + FULL if set(only) & {c.id for c in CASES if c.features & FEAT.ANC_DEBUG} else FULL
    return f.name, sorted(set(f.expect) - set(run(device, only=only, fault=f)[0]))


class Vectors(unittest.TestCase):
    """spec/vectors: every hex string is taken from the specification text."""

    @classmethod
    def setUpClass(cls):
        root = HERE.parents[2] / "spec" / "vectors"
        cls.text = {n: (root / n).read_text(encoding="utf-8") for n in
                    ("01-link-and-control.md", "02-security-and-audio.md", "03-codecs.md")}

    def row(self, name, start):
        line = next(x for x in self.text[name].splitlines() if x.startswith("| " + start))
        return bytes.fromhex(re.findall(r"`([0-9a-f ]+)`", line.split("|")[2])[-1])

    def test_link(self):
        f = "01-link-and-control.md"
        msg = self.row(f, "消息 / Message（31 B")
        self.assertEqual(link.fragment(msg, 0, 5, 20), [self.row(f, "链路包 / Link packet 1"), self.row(f, "链路包 / Link packet 2")])
        problems = []
        r = link.Reassembler(lambda rule, text: problems.append(rule))
        response = self.row(f, "消息 / Message（17 B")
        self.assertEqual(r.feed(bytes([0xC0]) + response, 20), (0, response))
        h = messages.hello(response[5:])
        self.assertEqual((h.rx_max, h.tx_max, h.sessions, h.features), (128, 244, 2, 0x10F))
        self.assertEqual(problems, [])

    def test_authentication(self):
        f = "02-security-and-audio.md"
        key, device = self.row(f, "绑定密钥"), self.row(f, "device_id")
        got = crypto.auth_values(key, 1, self.row(f, "nonce_c"), self.row(f, "nonce_d"), device)
        self.assertEqual(got, (self.row(f, "mac_d"), self.row(f, "mac_c"), self.row(f, "SK")))
        for start, counter in (("STOP_RECORDING", 1), ("ACK_COMMIT", 2)):
            msg = self.row(f, start)
            self.assertEqual(crypto.request_tag(got[2], counter, msg[:-4]), msg[-4:])

    def test_audio(self):
        f = "02-security-and-audio.md"
        cipher, msg = crypto.FrameCipher(self.row(f, "SK")), self.row(f, "消息 / Message（117 B")
        audio = messages.audio(msg, False, lambda track, seq: 57)[1]
        for i, start in enumerate(("帧 1 明文", "帧 2 明文")):
            self.assertEqual(cipher.crypt(7, 1, 0x10005 + i, audio.frames[i]), self.row(f, start))
        for start, want in (("GAP", (1, 0, 1, 0x10, 25)), ("SILENCE", (2, 1, 0, 0x100, 50))):
            self.assertEqual(tuple(messages.audio(self.row(f, start), False, None)[1][:5]), want)
        p = messages.audio(self.row(f, "POSITION"), False, None)[1]
        self.assertEqual((p.recording, p.segment, p.seq), (7, 2, 0x12345))
        self.assertEqual(messages.audio(self.row(f, "TIME_ANCHOR"), False, None)[1].anchor_us, 123456789012)

    def test_adpcm(self):
        f = "03-codecs.md"
        frame = bytes.fromhex(re.search(r"\| 帧 / Frame.*`(.*)`", self.text[f]).group(1))
        want = [int(x) for x in re.search(r"Decoded output \| `\[(.*)\]`", self.text[f]).group(1).split(",")]
        self.assertEqual(codecs.adpcm_decode(frame), want)


class Catalog(unittest.TestCase):
    def test_every_case_and_rule_has_a_fault(self):
        known = {c.id for c in CASES} | set(RULES)
        expected = {e for f in FAULTS for e in f.expect}
        self.assertEqual(expected - known, set())
        self.assertEqual(known - expected, set(), "without a device that breaks it")

    def test_requirements(self):
        """requirements.json covers every MUST of the specification and names only what exists."""
        items = json.loads((HERE.parent / "requirements.json").read_text(encoding="utf-8"))["requirements"]
        listed, written, section = Counter(), Counter(), ""
        for i in items:
            listed[i["spec"]] += i["must"]
            self.assertLessEqual(set(i["checked_by"]), {c.id for c in CASES} | set(RULES), i["requirement"])
            self.assertTrue(i["checked_by"] or i["otherwise"] or i["side"] == "-", i["requirement"])
        for f in sorted((HERE.parents[2] / "spec" / "en").glob("0[1-7]*.md")):
            for line in f.read_text(encoding="utf-8").splitlines():
                heading = re.match(r"#+ (\d+(?:\.\d+)?)?", line)
                section = heading.group(1) or section if heading else section
                written[section] += 0 if heading else len(re.findall(r"\bMUST\b", line))
        self.assertEqual(listed, +written)

    def test_chinese_titles(self):
        self.assertEqual(set(report.ZH["cases"]), {c.id for c in CASES})
        self.assertEqual(set(report.ZH["rules"]), set(RULES))


@unittest.skipUnless(PIPE, "OHACP_PERIPH_PIPE is not set")
class Device(unittest.TestCase):
    def test_emulator_conforms(self):
        with ProcessPoolExecutor(min(4, os.cpu_count() or 1)) as pool:
            for name, (failed, texts) in pool.map(variant, VARIANTS):
                with self.subTest(name):
                    self.assertEqual(failed, [], texts)

    def test_bluetooth(self):
        """The Bluetooth side against a stand-in for bleak in real time, with a person at the console."""
        fake = fake_bleak.make([PIPE, "--quiet", "--seed", "7"])
        options = arguments(["--lang", "en", "--seed", "7"] + [a for o in ("2.3", "2.4-3", "5.1-2", "5.8-1") for a in ("--only", o)])[1]
        told = []

        def person(text):
            told.append(text)
            for commands, english, _ in ACTIONS.values():
                if english in text:
                    for c in commands:
                        fake.device.console(c)
        transport = BleTransport(None, "en", fake, person)
        try:
            r = Run(transport, options, say=person, ask=lambda text: told.append(text))
            self.assertEqual([(x.id, x.detail) for x in r.run() if x.result == FAIL] + list(r.broken.items()), [])
            self.assertEqual(sum("phone call" in x for x in told), 2, told)      # one call for both cases
        finally:
            transport.close()
            fake.device.close()

    def test_wrong_devices_are_noticed(self):
        with ProcessPoolExecutor(min(4, os.cpu_count() or 1)) as pool:
            for name, unnoticed in pool.map(faulty, range(len(FAULTS))):
                with self.subTest(name):
                    self.assertEqual(unnoticed, [], "not noticed")


if __name__ == "__main__":
    unittest.main()

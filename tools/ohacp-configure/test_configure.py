# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""Tests of tools/ohacp-configure: selection rules, catalog and size table consistency, and that
every generated header builds the firmware (host compiler) while a broken one does not."""
import glob
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)

from oc_output import header  # noqa: E402
from oc_select import select  # noqa: E402


def load(rel):
    with open(os.path.join(ROOT, rel), encoding="utf-8") as f:
        return json.load(f)


CATALOG = load("firmware/config/ohacp_features.json")
SIZES = load("firmware/config/ohacp_feature_sizes.json")
PRESETS = {os.path.splitext(os.path.basename(p))[0]: json.load(open(p, encoding="utf-8"))
           for p in sorted(glob.glob(os.path.join(HERE, "presets", "*.json")))}
CC = os.environ.get("CC") or shutil.which("cc") or shutil.which("gcc")


class Selection(unittest.TestCase):
    def test_presets(self):
        want = {
            "nano": {"multi_session"},  # one configuration per recording (ADR-0011): rate_adapt does not fit
            "lite": {"queue", "rate_adapt", "time_anchor", "multi_session", "spool"},
            # settings would need 0.6 KiB more code
            "standard": {"queue", "rate_adapt", "time_anchor", "multi_session", "spool", "archive", "auto_capture",
                         "call_number", "noise_control"},
            "pro": {"queue", "rate_adapt", "time_anchor", "multi_session", "spool", "archive", "auto_capture",
                    "call_number", "noise_control", "settings", "recording_notice", "uplink_nr"},
        }
        for name, hw in PRESETS.items():
            sel = select(CATALOG, SIZES, hw)
            self.assertEqual(sel.errors, [], name)
            self.assertEqual(set(sel.selected), want[name], name)
            self.assertLessEqual(sel.code, sel.code_budget, name)
            self.assertLessEqual(sel.ram, sel.ram_budget, name)

    def test_more_room_never_selects_less(self):
        hw = dict(PRESETS["lite"])
        previous = set()
        for ram in range(5, 80, 5):
            sel = select(CATALOG, SIZES, {**hw, "ram_kib": ram, "code_kib": 64})
            self.assertTrue(previous <= set(sel.selected), f"ram {ram}")
            previous = set(sel.selected)

    def test_core_too_big(self):
        sel = select(CATALOG, SIZES, {**PRESETS["nano"], "code_kib": 12})
        self.assertTrue(sel.errors and "core does not fit" in sel.errors[0])

    def test_caps_page_when_tight(self):
        base = SIZES["arch"]["cortex-m0plus"]["base"]
        tight = (base["pcm0_aes1_caps1"]["code"] + 10) / 1024
        sel = select(CATALOG, SIZES, {**PRESETS["nano"], "code_kib": tight})
        self.assertEqual(sel.errors, [])
        self.assertEqual(sel.macros["OHACP_CFG_CAPS_PAGE"], 1)
        self.assertIn("caps_page", sel.build_steps)

    def test_caps_page_makes_room(self):
        """The page generated at build time is used only when a feature fits because of it."""
        s = SIZES["arch"]["rv32imc"]
        page, plain = s["base"]["pcm1_aes1_caps1"]["code"], s["base"]["pcm1_aes1_caps0"]["code"]
        hw = {**PRESETS["lite"], "capture_timestamps": False}
        room = plain + s["steps"]["queue"]["code"] + s["steps"]["rate_adapt"]["code"]
        sel = select(CATALOG, SIZES, {**hw, "code_kib": (room - 8) / 1024})
        self.assertIn("rate_adapt", sel.selected)
        self.assertEqual((sel.build_steps, sel.macros["OHACP_CFG_CAPS_PAGE"]), (["caps_page"], 1))
        self.assertLessEqual(sel.code, room - 8)
        sel = select(CATALOG, SIZES, {**hw, "code_kib": 64})
        self.assertEqual((sel.build_steps, sel.macros["OHACP_CFG_CAPS_PAGE"]), ([], 0))
        self.assertLess(page, plain)

    def test_without_and_requires(self):
        sel = select(CATALOG, SIZES, PRESETS["standard"], without_ids={"spool"})
        reasons = {d.id: d.reason for d in sel.decisions}
        self.assertEqual(reasons["spool"], "excluded")
        self.assertEqual(reasons["archive"], "requires:spool")
        self.assertEqual(reasons["auto_capture"], "requires:spool")

    def test_forced_feature_that_cannot_work(self):
        sel = select(CATALOG, SIZES, PRESETS["lite"], with_ids={"archive"})
        self.assertTrue(any("archive requested" in e for e in sel.errors))

    def test_recording_notice_needs_a_call_audio_path(self):
        reasons = {d.id: d.reason for d in select(CATALOG, SIZES, PRESETS["standard"]).decisions}
        self.assertEqual(reasons["recording_notice"], "needs:uplink_pcm|downlink_pcm")
        sel = select(CATALOG, SIZES, {**PRESETS["standard"], "downlink_pcm": True, "code_kib": 56})
        self.assertIn("recording_notice", sel.selected)  # the wearer hears it (LOCAL only)
        sel = select(CATALOG, SIZES, {**PRESETS["standard"], "uplink_pcm": True, "settings_store": False})
        self.assertNotIn("recording_notice", sel.selected)  # the switch must be kept on the device

    def test_anc_engine_needs_a_low_latency_path(self):
        sel = select(CATALOG, SIZES, PRESETS["pro"])
        self.assertEqual({d.id: d.reason for d in sel.decisions}["anc"], "needs:anc_path")
        sel = select(CATALOG, SIZES, {**PRESETS["lite"], "anc_path": True, "code_kib": 48})
        self.assertTrue({"noise_control", "anc"} <= set(sel.selected), sel.selected)


    def test_two_earbuds_come_first(self):
        self.assertEqual({d.id: d.reason for d in select(CATALOG, SIZES, PRESETS["pro"]).decisions}["tws"], "needs:tws")
        sel = select(CATALOG, SIZES, {**PRESETS["standard"], "tws": True})
        self.assertEqual((sel.selected[0], sel.macros["OHACP_CFG_TWS"]), ("tws", 1))
        # with little room other features give way, not the pair
        core = SIZES["arch"]["rv32imc"]["base"]["pcm1_aes1_caps0"]
        tws = SIZES["arch"]["rv32imc"]["steps"]["tws"]
        tight = {**PRESETS["lite"], "tws": True, "code_kib": (core["code"] + tws["code"] + 8) / 1024,
                 "ram_kib": (core["ram"] + tws["ram"] + 8) / 1024}
        self.assertEqual(select(CATALOG, SIZES, tight, without_ids={"time_anchor"}).selected, ["tws"])


class Catalog(unittest.TestCase):
    def test_macros_exist_in_config_header(self):
        with open(os.path.join(ROOT, "firmware/config/ohacp_config.h"), encoding="utf-8") as f:
            known = set(re.findall(r"#ifndef (OHACP_CFG_\w+)", f.read()))
        names = set(CATALOG["core"]["macros"])
        for step in CATALOG["steps"]:
            names |= set(step.get("macros", {}))
            if "sized" in step:
                names.add(step["sized"]["macro"])
        names |= {o["macro"] for o in CATALOG["options"].values() if "macro" in o}
        self.assertEqual(names - known, set())

    def test_sizes_cover_catalog(self):
        available = [s["id"] for s in CATALOG["steps"] if s.get("status") == "available"]
        for arch, data in SIZES["arch"].items():
            self.assertEqual(sorted(data["steps"]), sorted(available), arch)
            self.assertEqual(len(data["base"]), 8, arch)

    def test_feature_bits_exist(self):
        with open(os.path.join(ROOT, "proto/include/ohacp/ohacp_registry.h"), encoding="utf-8") as f:
            known = set(re.findall(r"#define OHACP_FEAT_(\w+)", f.read()))
        for step in CATALOG["steps"]:
            self.assertEqual(set(step.get("feature_bits", [])) - known, set(), step["id"])


@unittest.skipUnless(CC, "no host C compiler")
class Builds(unittest.TestCase):
    SOURCES = ["firmware/core/*.c", "firmware/security/*.c", "firmware/storage/*.c"]

    def compile(self, text):
        with tempfile.TemporaryDirectory() as tmp:
            with open(os.path.join(tmp, "ohacp_user_config.h"), "w", encoding="utf-8") as f:
                f.write(text)
            for src in [p for g in self.SOURCES for p in sorted(glob.glob(os.path.join(ROOT, g)))]:
                r = subprocess.run([CC, "-std=c99", "-fsyntax-only", "-Werror", "-Wall",
                                    f"-I{tmp}", *[f"-I{os.path.join(ROOT, d)}" for d in
                                                  ("proto/include", "codec/include", "dsp/include", "firmware/include",
                                                   "firmware/config")],
                                    "-DOHACP_USER_CONFIG=\"ohacp_user_config.h\"", src],
                                   capture_output=True, text=True)
                if r.returncode != 0:
                    return r.stderr
        return None

    def test_generated_headers_build(self):
        for name, hw in PRESETS.items():
            for tws in (False, True):
                sel = select(CATALOG, SIZES, {**hw, "tws": tws})
                self.assertIsNone(self.compile(header(sel, name)), f"{name} tws={tws}")

    def test_inconsistent_header_fails(self):
        text = header(select(CATALOG, SIZES, PRESETS["standard"]), "broken")
        text = re.sub(r"#define OHACP_CFG_SPOOL_BYTES \d+", "#define OHACP_CFG_SPOOL_BYTES 0", text)
        err = self.compile(text)
        self.assertIsNotNone(err)
        self.assertIn("spool selected", err)


if __name__ == "__main__":
    unittest.main()

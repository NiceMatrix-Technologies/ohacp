# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""Results on the console and as JSON."""
import datetime
import json
from pathlib import Path

from .registry import PATH as REGISTRY
from .rules import RULES

ZH = json.loads((Path(__file__).parent / "zh.json").read_text(encoding="utf-8"))
WORDS = {"en": {"pass": "PASS", "fail": "FAIL", "skip": "skip"}, "zh": {"pass": "通过", "fail": "失败", "skip": "跳过"}}
TEXT = {
    "en": {"rules": "Checked on everything the device sent", "not_seen": "not seen", "times": "{} times",
           "total": "{} passed, {} failed, {} skipped; {} of {} rules violated",
           "ok": "The device conforms in everything that was tested.", "bad": "The device does NOT conform.",
           "cases": "Cases", "device": "Device"},
    "zh": {"rules": "对设备发出的全部数据持续检查的规则", "not_seen": "没有出现", "times": "{} 次",
           "total": "通过 {}，失败 {}，跳过 {}；{} 条规则被违反（共 {} 条）",
           "ok": "测到的项目全部符合协议。", "bad": "设备不符合协议。", "cases": "用例", "device": "设备"},
}


def title(kind, key, english, lang):
    return ZH[kind].get(key, english) if lang == "zh" else english


def line(r, lang):
    print(f"{WORDS[lang][r.result]:4} {r.id:7} {title('cases', r.id, r.title, lang)}", flush=True)
    if r.detail:
        print(f"             {r.detail}")
    for note in r.notes:
        print(f"             · {note}")
    for rule, texts in r.violations.items():
        for text in texts:
            print(f"             ! {rule}: {text}")


def catalog(cases, lang):
    print(TEXT[lang]["cases"])
    for c in cases:
        print(f"  {c.id:7} {title('cases', c.id, c.title, lang)}  [{c.spec}]")
    print(TEXT[lang]["rules"])
    for rule, text in RULES.items():
        print(f"  {rule:17} {title('rules', rule, text, lang)}")


def requirements():
    """requirements.json as a table."""
    path = Path(__file__).resolve().parents[1] / "requirements.json"
    for r in json.loads(path.read_text(encoding="utf-8"))["requirements"]:
        how = "; ".join(filter(None, [", ".join(r["checked_by"]), r["otherwise"]])) or "-"
        print(f"{r['spec']:5} {r['side']:6} {r['requirement']}\n             {how}")


def summary(run, lang):
    words, text, rules = WORDS[lang], TEXT[lang], run.rules()
    print(f"\n{text['rules']}")
    for rule, result, count, _ in rules:
        times = text["times"].format(count) if count else text["not_seen"]
        print(f"{words[result]:4} {rule:17} {title('rules', rule, RULES[rule], lang)} ({times})")
    count = {k: sum(r.result == k for r in run.results) for k in words}
    device = run.device()
    print(f"\n{text['device']}: {' '.join(filter(None, (device.get('brand'), device.get('model') or '?', device.get('fw_version'), device.get('chip'))))}")
    print(text["total"].format(count["pass"], count["fail"], count["skip"], sum(r[1] == "fail" for r in rules), len(rules)))
    print(text["bad"] if run.failed() else text["ok"])


def write(run, path):
    out = {
        "tool": "ohacp-conformance", "protocol": "1.0",
        "date": datetime.datetime.now(datetime.timezone.utc).isoformat(timespec="seconds"),
        "registry": str(REGISTRY.name), "device": run.device(), "conforms": not run.failed(),
        "cases": [r._asdict() for r in run.results],
        "rules": [{"id": r, "title": RULES[r], "result": res, "checked": n, "violations": [list(b) for b in broken]}
                  for r, res, n, broken in run.rules()],
    }
    Path(path).write_text(json.dumps(out, ensure_ascii=False, indent=1) + "\n", encoding="utf-8")

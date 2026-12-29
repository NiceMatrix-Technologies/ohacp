#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""Summarise an M0 probe run (docs/m0 T1) from the phone probe CSV.

CSV columns (header required): rx_ms,seq,dev_us,len,backlog,event
  lines starting with '#' before the header are run metadata (phone, earphone, settings)
  data rows:  rx_ms = phone monotonic ms, seq/dev_us/backlog from the packet header, len = bytes
  event rows: event = connect | disconnect (other fields may be empty)

Prints per-second throughput percentiles (p5 is the call_kbps candidate, spec LINK_BUDGET),
sequence losses, the longest pause between packets, backlog growth and disconnects. With
--rate the run is judged against the T1 criteria (no loss, no disconnect, backlog not growing).
Standard library only.
"""
import argparse
import csv
import io
import json
import sys


def percentile(values, p):
    if not values:
        return 0.0
    s = sorted(values)
    k = (len(s) - 1) * p / 100.0
    lo = int(k)
    hi = min(lo + 1, len(s) - 1)
    return s[lo] + (s[hi] - s[lo]) * (k - lo)


def analyse(rows):
    pkts = [r for r in rows if not r.get("event")]
    events = [r["event"] for r in rows if r.get("event")]
    out = {"packets": len(pkts), "disconnects": events.count("disconnect")}
    if len(pkts) < 2:
        return out
    t = [float(r["rx_ms"]) for r in pkts]
    t0 = t[0]
    windows = {}
    for r, ts in zip(pkts, t):
        w = int((ts - t0) // 1000)
        windows[w] = windows.get(w, 0) + int(r["len"])
    full = [windows.get(w, 0) * 8 / 1000.0 for w in range(1, int((t[-1] - t0) // 1000))]
    seqs = [int(r["seq"]) for r in pkts]
    lost = sum(max(0, (b - a - 1) & 0xFFFFFFFF) for a, b in zip(seqs, seqs[1:]) if b != a + 1 and b > a)
    out_of_order = sum(1 for a, b in zip(seqs, seqs[1:]) if b <= a)
    gaps = [b - a for a, b in zip(t, t[1:])]
    backlog = [int(r["backlog"]) for r in pkts]
    # backlog per second (mean of the packets in it), so a burst of packets does not weigh more
    per_sec = {}
    for r, ts in zip(pkts, t):
        per_sec.setdefault(int((ts - t0) // 1000), []).append(int(r["backlog"]))
    nsec = int((t[-1] - t0) // 1000) + 1
    tenth = max(1, nsec // 10)

    def mean_backlog(lo, hi):
        means = [sum(v) / len(v) for w, v in per_sec.items() if lo <= w < hi]
        return sum(means) / len(means) if means else 0.0
    out.update({
        "seconds": round((t[-1] - t0) / 1000.0, 1),
        "kbps_p5": round(percentile(full, 5), 1),
        "kbps_p50": round(percentile(full, 50), 1),
        "kbps_min": round(min(full), 1) if full else 0.0,
        "lost": lost,
        "out_of_order": out_of_order,
        "max_pause_ms": round(max(gaps), 1),
        "backlog_max": max(backlog),
        # backlog growth: mean of the last tenth of the seconds minus the first tenth
        "backlog_growth": int(mean_backlog(nsec - tenth, nsec) - mean_backlog(0, tenth)),
    })
    return out


def judge(s, rate, tolerance):
    reasons = []
    if s.get("lost", 0) or s.get("out_of_order", 0):
        reasons.append("packets lost or reordered")
    if s.get("disconnects", 0):
        reasons.append("disconnected")
    if s.get("backlog_growth", 0) > tolerance:
        reasons.append("backlog growing")
    if s.get("kbps_p50", 0) < rate * 0.95:
        reasons.append("median below the set rate")
    return reasons


SELF_TEST = """# phone: self-test
rx_ms,seq,dev_us,len,backlog,event
0,,,,,connect
""" + "".join(f"{i * 30.5:.1f},{i},{i * 30500},244,{i % 3},\n" for i in range(400)) + """12300,,,,,disconnect
"""


def self_test():
    s = analyse(list(csv.DictReader(l for l in io.StringIO(SELF_TEST) if not l.startswith("#"))))
    assert s["packets"] == 400 and s["lost"] == 0 and s["disconnects"] == 1, s
    assert 63.0 < s["kbps_p50"] < 65.0, s
    assert judge(s, 64, 1000) == ["disconnected"], judge(s, 64, 1000)
    print("m0_probe_analyze self-test OK")


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("csv", nargs="?", help="probe CSV exported by the phone app")
    ap.add_argument("--rate", type=float, help="fixed-rate run: set rate in kbit/s, judge T1")
    ap.add_argument("--backlog-tolerance", type=int, default=2000,
                    help="allowed backlog growth in bytes (default 2000)")
    ap.add_argument("--json", action="store_true")
    ap.add_argument("--self-test", action="store_true")
    a = ap.parse_args()
    if a.self_test:
        return self_test()
    if not a.csv:
        ap.error("csv required")
    with open(a.csv, newline="") as f:
        s = analyse(list(csv.DictReader(line for line in f if not line.startswith("#"))))
    if a.rate:
        reasons = judge(s, a.rate, a.backlog_tolerance)
        s["rate_kbps"] = a.rate
        s["pass"] = not reasons
        s["fail_reasons"] = reasons
    if a.json:
        json.dump(s, sys.stdout, indent=2)
        print()
    else:
        for k, v in s.items():
            print(f"{k:16} {v}")


if __name__ == "__main__":
    main()

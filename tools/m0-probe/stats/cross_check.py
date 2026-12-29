#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""Checks that the C statistics (m0-stats, used by the phone apps) and m0_probe_analyze.py give
the same summary on synthetic runs: steady, lossy and reordered, a stall, a growing backlog.
Usage: cross_check.py <m0-stats binary> <work dir>"""
import json
import os
import random
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ANALYZE = os.path.join(HERE, "..", "analyze", "m0_probe_analyze.py")


def run(kind, seed):
    rnd = random.Random(seed)
    rows = ["# phone: cross-check", "rx_ms,seq,dev_us,len,backlog,event", "0,,,,,connect"]
    t, seq = 0.0, 0
    for i in range(3000):
        t += rnd.uniform(5, 40) if kind != "stall" or i != 1500 else 2500.0
        seq += 1
        if kind == "lossy" and rnd.random() < 0.02:
            seq += rnd.randint(1, 3)
        s = seq - 2 if kind == "lossy" and rnd.random() < 0.005 else seq
        backlog = (i * 7 if kind == "growing" else rnd.randint(0, 500))
        rows.append(f"{t:.1f},{s},{int(t * 1000)},{rnd.choice([244, 180, 100])},{backlog},")
    rows.append(f"{t + 5:.1f},,,,,disconnect")
    return "\n".join(rows) + "\n"


def main():
    binary, work = sys.argv[1], sys.argv[2]
    os.makedirs(work, exist_ok=True)
    bad = 0
    for kind in ["steady", "lossy", "stall", "growing"]:
        path = os.path.join(work, f"{kind}.csv")
        with open(path, "w") as f:
            f.write(run(kind, len(kind)))
        c = json.loads(subprocess.check_output([binary, path]))
        p = json.loads(subprocess.check_output([sys.executable, ANALYZE, path, "--json"]))
        for k, v in c.items():
            if abs(float(v) - float(p[k])) > 0.11:
                print(f"{kind}: {k} C={v} python={p[k]}")
                bad += 1
    print("m0 stats cross-check", "OK" if bad == 0 else f"{bad} differences")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())

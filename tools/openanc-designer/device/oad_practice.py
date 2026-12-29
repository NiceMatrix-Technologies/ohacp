# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""Practising without hardware: what the engineer does around the earphone, done to the synthetic one
(tools/ohacp-periph/pipe/pipe_ear.c) for each command of the desktop app: another fitting, the loudspeaker on or
off, a hand over the earphone. The sound is calculated and says nothing about a real earphone."""
LOUDSPEAKER, ROOM = "noise 4000", "noise 0"
HANDS = {"cupped": "later 3500 speaker 500", "pulled": "later 3500 speaker 40", "impact": "later 3500 noise 20000",
         "blocked": "later 3500 outer 5"}


def before(job):
    """Console commands for a command of oad_serve.py."""
    kind, lines = job["cmd"], []
    if "fitting" in job:
        lines.append(f"fit {(job['fitting'] - 1) % 5 + 1}")         # this also takes the hand away
    if kind in ("noise", "check", "sweep"):
        lines.append(LOUDSPEAKER if kind == "noise" or not job.get("quiet", True) else ROOM)
    if kind == "protect":
        lines += ["fit 1", "noise 1000", HANDS[job["test"]]]
    return lines

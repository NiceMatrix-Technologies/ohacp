# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""Draws the app icon proposals: icons.py FOLDER -> icon-a.svg, icon-b.svg, icon-c.svg (1024 x 1024, the macOS grid)."""
import math
import sys
from pathlib import Path

BASE = """<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1024 1024">
<defs><linearGradient id="g" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#3B82F6"/>
<stop offset="1" stop-color="#1D3FA8"/></linearGradient>
<clipPath id="c"><rect x="100" y="100" width="824" height="824" rx="186"/></clipPath></defs>
<rect x="100" y="100" width="824" height="824" rx="186" fill="url(#g)"/><g clip-path="url(#c)">{}</g></svg>
"""

def line(points, color, width, more=""):
    d = "M" + " L".join(f"{x:.1f} {y:.1f}" for x, y in points)
    return f'<path d="{d}" fill="none" stroke="{color}" stroke-width="{width}" stroke-linecap="round" stroke-linejoin="round" {more}/>'

def waves(x0, x1, end, middle, high, turns):
    """Noise and its inverse that fade into silence."""
    def at(x, sign):
        t = (x - x0) / (end - x0)
        a = high * math.cos(math.pi / 2 * t) ** 1.2 if t < 1 else 0
        return x, middle - sign * a * math.sin(2 * math.pi * turns * t)
    xs = [x0 + (x1 - x0) * i / 400 for i in range(401)]
    return [at(x, 1) for x in xs if x <= end], [at(x, -1) for x in xs if x <= end], [(end, middle), (x1, middle)]

def cancel():
    noise, inverse, silence = waves(212, 812, 640, 512, 215, 2)
    return line(inverse, "#93C5FD", 50) + line(noise, "#FFFFFF", 50) + line(silence, "#FFFFFF", 50)

def earbud():
    bud = ('<g transform="translate(30 0) rotate(14 512 512)" fill="#FFFFFF"><path d="M470 300 a150 150 0 0 1 150 150 v290 a52 52 0 0 1 -104 0 '
           'v-146 a150 150 0 1 1 -46 -294 z"/><rect x="250" y="376" width="110" height="148" rx="50" fill="#BFDBFE"/></g>')
    noise, inverse, _ = waves(0, 0.1, 1, 0, 0, 1)
    arcs = "".join(f'<path d="M{700 + 62 * i} {330 - 34 * i} a{190 + 80 * i} {190 + 80 * i} 0 0 1 0 {250 + 68 * i}" fill="none" '
                   f'stroke="#93C5FD" stroke-width="44" stroke-linecap="round"/>' for i in range(2))
    return bud + arcs

def curve():
    grid = "".join(line([(200, y), (824, y)], "#FFFFFF", 6, 'opacity=".22"') for y in (330, 450, 570, 690))
    points = [(200 + 624 * i / 300, 0) for i in range(301)]
    def y(x):
        t = (x - 200) / 624
        return 330 + 345 * math.exp(-((t - 0.40) / 0.21) ** 2) - 78 * math.exp(-((t - 0.84) / 0.075) ** 2)
    c = [(x, y(x)) for x, _ in points]
    area = "M200 330 L" + " L".join(f"{a:.1f} {b:.1f}" for a, b in c) + " L824 330 Z"
    knots = "".join(f'<circle cx="{x}" cy="{y(x):.1f}" r="36" fill="#1D4ED8" stroke="#FFFFFF" stroke-width="22"/>' for x in (330, 450, 590))
    return grid + f'<path d="{area}" fill="#93C5FD" opacity=".35"/>' + line(c, "#FFFFFF", 40) + knots

out = Path(sys.argv[1])
for name, draw in (("a", cancel), ("b", earbud), ("c", curve)):
    (out / f"icon-{name}.svg").write_text(BASE.format(draw()), encoding="utf-8")

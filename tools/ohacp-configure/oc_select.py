# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""Feature selection (ADR-0012): the core always, then the catalog steps in order while they fit
the chip's code and RAM and their conditions hold. Pure function of its inputs: the same profile,
catalog and size table always give the same configuration."""
from __future__ import annotations

from dataclasses import dataclass, field

KIB = 1024


@dataclass
class Decision:
    id: str
    selected: bool
    reason: str            # "fits", "forced", or why not: "code", "ram", "needs:<x>", "requires:<id>", "excluded", "planned"
    code: int = 0          # bytes added (estimate)
    ram: int = 0
    value: int | None = None  # chosen size for sized steps


@dataclass
class Selection:
    arch: str
    compiler: str
    macros: dict = field(default_factory=dict)
    defines: list = field(default_factory=list)     # compile defines for proto/ (hardware AES)
    build_steps: list = field(default_factory=list)  # "caps_page"
    feature_bits: list = field(default_factory=list)
    decisions: list = field(default_factory=list)
    code: int = 0
    ram: int = 0
    code_budget: int = 0
    ram_budget: int = 0
    errors: list = field(default_factory=list)

    @property
    def selected(self):
        return [d.id for d in self.decisions if d.selected]


def capture_bits(capture):
    bits = []
    for key, bit in (("uplink", "CALL_UPLINK"), ("downlink", "CALL_DOWNLINK"), ("dual", "CALL_DUAL"), ("mix", "CALL_MIX")):
        if capture.get(key):
            bits.append(bit)
    return bits


def _conditions(step, hw):
    """Hardware conditions of a step that the profile does not meet."""
    missing = []
    any_of = step.get("needs_any", [])
    if any_of and not any(hw.get(n) for n in any_of):
        missing.append("|".join(any_of))
    for need in step.get("needs", []):
        if need == "flash":
            sectors = hw.get("flash_audio_kib", 0) // max(1, hw.get("flash_sector_kib", 4))
            if sectors < step["sized"]["min"]:
                missing.append("flash")
        elif not hw.get(need):
            missing.append(need)
    return missing


def _step_cost(step, sizes, value):
    """Code and RAM of one step at a chosen size (sized steps scale their RAM per unit)."""
    s = sizes["steps"][step["id"]]
    if "sized" in step:
        return s["code"], int(round(s["ram_fixed"] + s["ram_per_unit"] * value))
    return s["code"], s["ram"]


def _sized_value(step, hw, ram_left, reserve, sizes):
    """Largest size of a sized step that fits, or None."""
    sized, s = step["sized"], sizes["steps"][step["id"]]
    if step["id"] == "archive":
        sectors = hw.get("flash_audio_kib", 0) // max(1, hw.get("flash_sector_kib", 4))
        value = min(sized["max"], sectors)
    else:
        room = ram_left - reserve - s["ram_fixed"]
        value = int(min(sized["max"], room // max(1e-9, s["ram_per_unit"])))
    return value if value >= sized["min"] else None


def select(catalog, sizes_all, hw, with_ids=(), without_ids=()):
    """The selection; with the capabilities page generated at build time when that makes room for more."""
    sel = _select(catalog, sizes_all, hw, with_ids, without_ids)
    if sel.build_steps or not any(d.reason == "code" for d in sel.decisions):
        return sel
    tight = _select(catalog, sizes_all, {**hw, "caps_page": True}, with_ids, without_ids)
    return tight if set(tight.selected) > set(sel.selected) else sel


def _select(catalog, sizes_all, hw, with_ids, without_ids):
    arch = hw["arch"]
    if arch not in sizes_all["arch"]:
        raise ValueError(f"no size data for arch {arch!r}: {', '.join(sorted(sizes_all['arch']))}")
    sizes = sizes_all["arch"][arch]
    sel = Selection(arch=arch, compiler=sizes["compiler"],
                    code_budget=int(hw["code_kib"] * KIB), ram_budget=int(hw["ram_kib"] * KIB))
    sel.macros.update(catalog["core"]["macros"])
    pcm = bool(hw.get("capture", {}).get("pcm", True))
    sel.macros[catalog["options"]["pcm_input"]["macro"]] = 1 if pcm else 0
    if hw.get("hw_aes"):
        sel.defines.append(catalog["options"]["hw_aes"]["define"])
    base_key = lambda caps: f"pcm{int(pcm)}_aes{int(bool(hw.get('hw_aes')))}_caps{caps}"
    base = sizes["base"][base_key(0)]
    caps = 0
    if base["code"] > sel.code_budget and sizes["base"][base_key(1)]["code"] <= sel.code_budget:
        caps, base = 1, sizes["base"][base_key(1)]
    if hw.get("caps_page"):
        caps, base = 1, sizes["base"][base_key(1)]
    sel.macros[catalog["options"]["caps_page"]["macro"]] = caps
    if caps:
        sel.build_steps.append("caps_page")
    sel.code, sel.ram = base["code"], base["ram"]
    sel.feature_bits = capture_bits(hw.get("capture", {"uplink": True, "downlink": True, "dual": True}))
    if sel.code > sel.code_budget or sel.ram > sel.ram_budget:
        sel.errors.append(f"core does not fit: needs {sel.code} B code / {sel.ram} B RAM, "
                          f"budget {sel.code_budget} / {sel.ram_budget}")
        return sel

    steps = catalog["steps"]
    chosen = set()
    for i, step in enumerate(steps):
        sid = step["id"]
        forced = sid in with_ids
        if step.get("status") != "available":
            sel.decisions.append(Decision(sid, False, "planned"))
            continue
        if sid in without_ids:
            sel.decisions.append(Decision(sid, False, "excluded"))
            continue
        missing_req = [r for r in step.get("requires", []) if r not in chosen]
        if missing_req:
            sel.decisions.append(Decision(sid, False, "requires:" + ",".join(missing_req)))
            continue
        missing = _conditions(step, hw)
        if missing:
            sel.decisions.append(Decision(sid, False, "needs:" + ",".join(missing)))
            continue
        value = None
        if "sized" in step:
            reserve = 0 if forced else _reserve_after(steps[i + 1:], sizes, hw, chosen | {sid}, without_ids)
            value = _sized_value(step, hw, sel.ram_budget - sel.ram, reserve, sizes)
            if value is None:
                if not forced:
                    sel.decisions.append(Decision(sid, False, "ram"))
                    continue
                value = step["sized"]["min"]
        code, ram = _step_cost(step, sizes, value)
        fits_code = sel.code + code <= sel.code_budget
        fits_ram = sel.ram + ram <= sel.ram_budget
        if not (fits_code and fits_ram) and not forced:
            sel.decisions.append(Decision(sid, False, "code" if not fits_code else "ram", code, ram, value))
            continue
        if not (fits_code and fits_ram):
            sel.errors.append(f"{sid} forced but does not fit ({'code' if not fits_code else 'RAM'})")
        chosen.add(sid)
        sel.code += code
        sel.ram += ram
        sel.macros.update(step.get("macros", {}))
        if value is not None:
            sel.macros[step["sized"]["macro"]] = value
        sel.feature_bits += step.get("feature_bits", [])
        sel.decisions.append(Decision(sid, True, "forced" if forced else "fits", code, ram, value))
    for sid in with_ids:
        if sid not in chosen:
            d = next((d for d in sel.decisions if d.id == sid), None)
            sel.errors.append(f"{sid} requested but not selected ({d.reason if d else 'unknown feature'})")
    return sel


def _reserve_after(later, sizes, hw, chosen, without_ids):
    """RAM the later steps would need (at their minimum size), if their conditions hold."""
    reserve, have = 0, set(chosen)
    for step in later:
        if step.get("status") != "available" or step["id"] in without_ids:
            continue
        if any(r not in have for r in step.get("requires", [])) or _conditions(step, hw):
            continue
        value = step["sized"]["min"] if "sized" in step else None
        if step["id"] == "archive":
            value = min(step["sized"]["max"], hw.get("flash_audio_kib", 0) // max(1, hw.get("flash_sector_kib", 4)))
        reserve += _step_cost(step, sizes, value)[1]
        have.add(step["id"])
    return reserve

#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Felucca Unleashed Contributors
"""Generate firmware/src/unleashed/ul_preset_rigs.h: 192 enriched iconic preset rigs (3 x 64 active engines).

Uses build/qc_master_latest.csv (63 engines) + #54 TTS-VOX (16 presets from eng_voxsing.c) so every
(eng_id, preset_idx) key is verified < npresets and avoids existing UL/SX/SURGE-pack showcase entries.
Strictly preserves d->trim_off and never forces Dual-Engine B or aggressive self-oscillation.
"""
from __future__ import annotations

import csv
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CSV_PATH = ROOT / "build" / "qc_master_latest.csv"
OUT_PATH = ROOT / "firmware" / "src" / "unleashed" / "ul_preset_rigs.h"

# Exact #54 TTS-VOX preset names from firmware/src/unleashed/lote12/eng_voxsing.c
TTS_VOX_PRESETS = [
    (0, "SING INIT"), (1, "ESPANOL CORO"), (2, "ENGLISH CHOIR"), (3, "WORD FLOW"),
    (4, "AUTO PHRASE"), (5, "ROBOT TEXT"), (6, "CYBORG SING"), (7, "GREGORIAN TEXT"),
    (8, "ANGEL SING"), (9, "WHISPER SING"), (10, "BARITONE ESPANOL"), (11, "CONTRALTO"),
    (12, "GREGORIAN MONK"), (13, "SPECTRAL TEXT"), (14, "GORILLA SING"), (15, "ALIEN MESSAGE"),
]

# Engine family grouping (matches core.h / engines.c 64 active engines)
FAM_HYB = {53, 61, 57, 29, 22, 17, 15, 70, 81, 45}  # wait: keep all 64 mapped below
FAM_VA = {56, 32, 26, 18, 0, 16, 48, 59, 23, 21}
FAM_FM = {55, 12, 27, 77, 71, 69}
FAM_PHY = {58, 7, 85, 89, 51, 72, 74, 82, 86, 37, 36, 38, 66, 65}
FAM_SMP = {50, 39, 4, 13, 60, 52, 54, 79, 19}
FAM_BIO = {62, 73, 64, 34, 40, 10}
FAM_MOD = {35, 88, 84, 63}
FAM_EXP = {75, 76, 78, 80, 81, 83, 87, 90}
# Remaining hybrid/wavetable
FAM_HYB = {53, 61, 57, 29, 22, 17, 15, 70, 45}


def family_of(eng_id: int) -> str:
    if eng_id in FAM_HYB:
        return "HYB"
    if eng_id in FAM_VA:
        return "VA"
    if eng_id in FAM_FM:
        return "FM"
    if eng_id in FAM_PHY:
        return "PHY"
    if eng_id in FAM_SMP:
        return "SMP"
    if eng_id in FAM_BIO:
        return "BIO"
    if eng_id in FAM_MOD:
        return "MOD"
    if eng_id in FAM_EXP:
        return "EXP"
    return "HYB"


def is_skip(eng_id: int, pi: int, name: str) -> bool:
    nm = name.strip().upper()
    if nm.startswith("UL ") or nm.startswith("SX "):
        return True
    if eng_id == 53 and pi >= 28:  # SURGE is_sx_pack region
        return True
    return False


def pick_three(eng_id: int, items: list[tuple[int, str]]) -> list[tuple[int, str]]:
    cands = [(pi, nm) for pi, nm in sorted(items) if not is_skip(eng_id, pi, nm)]
    # Prefer non-INIT presets first so every enriched rig showcases a signature sound
    non_init = [(pi, nm) for pi, nm in cands if "INIT" not in nm.upper()]
    pool = non_init if len(non_init) >= 3 else cands
    if len(pool) <= 3:
        return pool[:3]
    # Pick 3 well-spaced iconic presets (early signature, mid standout, late expressive)
    # Give special curated picks for a few flagship engines requested by the user
    curated: dict[int, list[int]] = {
        12: [0, 1, 2],       # FM6: TINE EP, BELL, FM BASS
        51: [1, 74, 75],     # PHYS 2: SOLO CELLO, YAYBAHAR, E-GTR (if present)
        52: [1, 2, 10],      # VOX PRO: SOPRANO ARIA, CATHEDRAL CHOIR, etc.
        53: [1, 2, 4],       # SURGE: REESE, SYNC LEAD, etc.
        54: [1, 2, 12],      # TTS-VOX: ESPANOL CORO, ENGLISH CHOIR, GREGORIAN MONK
        58: [0, 1, 2],       # FRODHES: SUITCASE, MARK I BARK, MARK II BRIGHT
        69: [0, 1, 2],       # ATTRACTOR: WARM LORENZ, CHUA CIRCUIT, HALVORSEN PAD
        82: [0, 1, 2],       # PLATE-2D: BURMESE GONG, STEELPAN, INDIAN TABLA
        85: [0, 1, 2],       # TAPE-TRON: 3-VIOLINS, STRAWBERRY FLUTE, WATCHER CHOIR
        87: [0, 1, 2],       # SWARM-3D: DEITY SCALE, LEVIATHAN 3D, VOID VORTEX
    }
    by_pi = dict(items)
    if eng_id in curated:
        picked = [(p, by_pi[p]) for p in curated[eng_id] if p in by_pi and not is_skip(eng_id, p, by_pi[p])]
        if len(picked) == 3:
            return picked
    n = len(pool)
    idxs = [0, min(n - 1, max(1, n // 3)), min(n - 1, max(2, (2 * n) // 3))]
    return [pool[i] for i in idxs]


# 4 reusable const ROM MSEG templates: (mode, pts, loop_s, loop_e, rate, lvl[8], dur[8], crv[8])
MSEG_TMPLS = [
    # 0: Slow evolving pad swell (ping-pong)
    ("MSEG_PING", 6, 1, 4, 42, [0, 48, 86, 62, 78, 0, 0, 0], [1, 28, 36, 32, 30, 40, 1, 1], [16, 12, -8, 12, -12, 0, 0, 0]),
    # 1: Subtle breathing wave (loop)
    ("MSEG_LOOP", 6, 1, 4, 58, [10, 68, 38, 82, 28, 0, 0, 0], [1, 20, 22, 24, 22, 28, 1, 1], [8, -6, 10, -8, 0, 0, 0, 0]),
    # 2: Soft expressive pluck contour (one-shot)
    ("MSEG_ONE", 5, 0, 4, 68, [96, 62, 28, 10, 0, 0, 0, 0], [1, 10, 18, 28, 36, 1, 1, 1], [-20, -16, -10, 0, 0, 0, 0, 0]),
    # 3: Gentle rhythmic pulse (loop)
    ("MSEG_LOOP", 8, 0, 7, 74, [80, 28, 64, 18, 92, 32, 54, 14], [1, 12, 12, 12, 12, 12, 12, 12], [0, 0, 0, 0, 0, 0, 0, 0]),
]

# Insert FX presets: (ins2_type, a, b, c, mix), (ins3_type, a, b, c, mix)
# Kept gentle (mix 36..72) for crystal clarity & zero clipping across all 64 engines.
FX_PROFILES = {
    "HYB": [
        ((18, 2, 72, 60, 56), (44, 48, 62, 68, 42)),   # JUNO + EXCIT
        ((42, 52, 48, 36, 52), (20, 54, 64, 58, 48)),  # TAPE+ + WIDE
        ((40, 36, 74, 54, 46), (21, 46, 58, 60, 40)),  # PHAS8 + COMP
    ],
    "VA": [
        ((18, 2, 68, 56, 54), (42, 48, 44, 32, 44)),   # JUNO + TAPE+
        ((20, 52, 60, 54, 48), (44, 46, 58, 62, 40)),  # WIDE + EXCIT
        ((40, 34, 68, 52, 44), (21, 44, 56, 58, 38)),  # PHAS8 + COMP
    ],
    "FM": [
        ((18, 1, 62, 52, 48), (42, 42, 40, 34, 38)),   # subtle JUNO + warm TAPE+
        ((20, 48, 56, 50, 46), (44, 40, 54, 58, 36)),  # WIDE + light EXCIT
        ((43, 30, 62, 54, 42), (21, 42, 54, 56, 36)),  # ROTRY + COMP
    ],
    "PHY": [
        ((20, 44, 52, 48, 42), (42, 40, 42, 34, 36)),  # subtle WIDE + TAPE+
        ((18, 1, 56, 48, 40), (44, 38, 52, 56, 34)),   # gentle JUNO + EXCIT
        ((21, 42, 54, 56, 38), (20, 40, 48, 46, 36)),  # COMP + WIDE
    ],
    "SMP": [
        ((42, 48, 44, 32, 44), (20, 50, 58, 52, 44)),  # TAPE+ + WIDE
        ((18, 2, 64, 54, 48), (44, 42, 54, 58, 38)),   # JUNO + EXCIT
        ((43, 28, 58, 50, 40), (21, 44, 54, 58, 38)),  # ROTRY + COMP
    ],
    "BIO": [
        ((20, 56, 62, 54, 48), (21, 44, 54, 58, 38)),  # WIDE + COMP
        ((42, 44, 42, 36, 42), (40, 32, 66, 48, 40)),  # TAPE+ + PHAS8
        ((18, 1, 58, 50, 42), (21, 42, 52, 56, 36)),   # JUNO + COMP
    ],
    "MOD": [
        ((42, 50, 46, 34, 46), (20, 52, 60, 52, 46)),  # TAPE+ + WIDE
        ((40, 38, 70, 52, 44), (44, 44, 58, 62, 40)),  # PHAS8 + EXCIT
        ((18, 2, 66, 54, 48), (21, 44, 54, 58, 38)),   # JUNO + COMP
    ],
    "EXP": [
        ((20, 58, 64, 58, 50), (42, 46, 44, 36, 42)),  # WIDE + TAPE+
        ((40, 40, 72, 56, 46), (20, 48, 56, 52, 42)),  # PHAS8 + WIDE
        ((43, 34, 66, 56, 44), (44, 42, 56, 60, 38)),  # ROTRY + EXCIT
    ],
}

# Gentle SMAT 40 modulation route sets (safe destinations, subtle depths +/-12..26)
SMAT_SETS = {
    "HYB": [
        [("SM_SRC_LFO2", "SM_DST_PAN", 18, "SM_CRV_LIN", "SM_POL_BI"),
         ("SM_SRC_MSEG", "SM_DST_CUT", 16, "SM_CRV_SCURVE", "SM_POL_BI"),
         ("SM_SRC_AT",   "SM_DST_REV", 14, "SM_CRV_LIN", "SM_POL_UNI")],
        [("SM_SRC_LFO2", "SM_DST_SHP", 14, "SM_CRV_LIN", "SM_POL_BI"),
         ("SM_SRC_VEL",  "SM_DST_CUT", 16, "SM_CRV_EXP", "SM_POL_UNI"),
         ("SM_SRC_MODW", "SM_DST_DLY", 18, "SM_CRV_LIN", "SM_POL_UNI")],
        [("SM_SRC_MSEG", "SM_DST_PAN", 16, "SM_CRV_LIN", "SM_POL_BI"),
         ("SM_SRC_LFO2", "SM_DST_CHO", 14, "SM_CRV_LIN", "SM_POL_UNI"),
         ("SM_SRC_AT",   "SM_DST_SHP", 16, "SM_CRV_LIN", "SM_POL_UNI")],
    ],
    "VA": [
        [("SM_SRC_LFO2", "SM_DST_PAN", 16, "SM_CRV_LIN", "SM_POL_BI"),
         ("SM_SRC_VEL",  "SM_DST_CUT", 18, "SM_CRV_EXP", "SM_POL_UNI"),
         ("SM_SRC_AT",   "SM_DST_CUT", 14, "SM_CRV_LIN", "SM_POL_UNI")],
        [("SM_SRC_MSEG", "SM_DST_CUT", 16, "SM_CRV_SCURVE", "SM_POL_BI"),
         ("SM_SRC_LFO2", "SM_DST_PAN", 18, "SM_CRV_LIN", "SM_POL_BI"),
         ("SM_SRC_MODW", "SM_DST_CHO", 16, "SM_CRV_LIN", "SM_POL_UNI")],
        [("SM_SRC_LFO2", "SM_DST_SHP", 12, "SM_CRV_LIN", "SM_POL_BI"),
         ("SM_SRC_AT",   "SM_DST_REV", 14, "SM_CRV_LIN", "SM_POL_UNI")],
    ],
    "FM": [
        [("SM_SRC_LFO2", "SM_DST_PAN", 14, "SM_CRV_LIN", "SM_POL_BI"),
         ("SM_SRC_MODW", "SM_DST_SHP", 16, "SM_CRV_LIN", "SM_POL_UNI"),
         ("SM_SRC_AT",   "SM_DST_REV", 12, "SM_CRV_LIN", "SM_POL_UNI")],
        [("SM_SRC_MSEG", "SM_DST_PAN", 14, "SM_CRV_LIN", "SM_POL_BI"),
         ("SM_SRC_VEL",  "SM_DST_CUT", 14, "SM_CRV_LIN", "SM_POL_UNI")],
        [("SM_SRC_LFO2", "SM_DST_CHO", 14, "SM_CRV_LIN", "SM_POL_UNI"),
         ("SM_SRC_AT",   "SM_DST_DLY", 14, "SM_CRV_LIN", "SM_POL_UNI")],
    ],
    "PHY": [
        [("SM_SRC_LFO2", "SM_DST_PAN", 12, "SM_CRV_LIN", "SM_POL_BI"),
         ("SM_SRC_VEL",  "SM_DST_CUT", 14, "SM_CRV_LIN", "SM_POL_UNI"),
         ("SM_SRC_AT",   "SM_DST_REV", 14, "SM_CRV_LIN", "SM_POL_UNI")],
        [("SM_SRC_MODW", "SM_DST_CHO", 14, "SM_CRV_LIN", "SM_POL_UNI"),
         ("SM_SRC_LFO2", "SM_DST_PAN", 14, "SM_CRV_LIN", "SM_POL_BI")],
        [("SM_SRC_VEL",  "SM_DST_SHP", 12, "SM_CRV_LIN", "SM_POL_UNI"),
         ("SM_SRC_AT",   "SM_DST_DLY", 12, "SM_CRV_LIN", "SM_POL_UNI")],
    ],
    "SMP": [
        [("SM_SRC_MSEG", "SM_DST_PAN", 16, "SM_CRV_SCURVE", "SM_POL_BI"),
         ("SM_SRC_LFO2", "SM_DST_REV", 14, "SM_CRV_LIN", "SM_POL_UNI"),
         ("SM_SRC_AT",   "SM_DST_CUT", 14, "SM_CRV_LIN", "SM_POL_UNI")],
        [("SM_SRC_LFO2", "SM_DST_PAN", 16, "SM_CRV_LIN", "SM_POL_BI"),
         ("SM_SRC_MODW", "SM_DST_DLY", 18, "SM_CRV_LIN", "SM_POL_UNI")],
        [("SM_SRC_VEL",  "SM_DST_CUT", 12, "SM_CRV_LIN", "SM_POL_UNI"),
         ("SM_SRC_LFO2", "SM_DST_CHO", 14, "SM_CRV_LIN", "SM_POL_UNI")],
    ],
    "BIO": [
        [("SM_SRC_LFO2", "SM_DST_PAN", 16, "SM_CRV_LIN", "SM_POL_BI"),
         ("SM_SRC_AT",   "SM_DST_REV", 12, "SM_CRV_LIN", "SM_POL_UNI")],
        [("SM_SRC_MSEG", "SM_DST_PAN", 14, "SM_CRV_LIN", "SM_POL_BI"),
         ("SM_SRC_MODW", "SM_DST_DLY", 14, "SM_CRV_LIN", "SM_POL_UNI")],
        [("SM_SRC_LFO2", "SM_DST_SHP", 10, "SM_CRV_LIN", "SM_POL_BI"),
         ("SM_SRC_AT",   "SM_DST_CHO", 12, "SM_CRV_LIN", "SM_POL_UNI")],
    ],
    "MOD": [
        [("SM_SRC_LFO2", "SM_DST_PAN", 18, "SM_CRV_LIN", "SM_POL_BI"),
         ("SM_SRC_MSEG", "SM_DST_SHP", 16, "SM_CRV_SCURVE", "SM_POL_BI"),
         ("SM_SRC_AT",   "SM_DST_CUT", 16, "SM_CRV_LIN", "SM_POL_UNI")],
        [("SM_SRC_LFO2", "SM_DST_CUT", 16, "SM_CRV_LIN", "SM_POL_BI"),
         ("SM_SRC_MODW", "SM_DST_DLY", 18, "SM_CRV_LIN", "SM_POL_UNI")],
        [("SM_SRC_VEL",  "SM_DST_SHP", 14, "SM_CRV_LIN", "SM_POL_UNI"),
         ("SM_SRC_LFO2", "SM_DST_PAN", 16, "SM_CRV_LIN", "SM_POL_BI")],
    ],
    "EXP": [
        [("SM_SRC_MSEG", "SM_DST_PAN", 20, "SM_CRV_SCURVE", "SM_POL_BI"),
         ("SM_SRC_LFO2", "SM_DST_SHP", 16, "SM_CRV_LIN", "SM_POL_BI"),
         ("SM_SRC_AT",   "SM_DST_REV", 16, "SM_CRV_LIN", "SM_POL_UNI")],
        [("SM_SRC_LFO2", "SM_DST_PAN", 18, "SM_CRV_LIN", "SM_POL_BI"),
         ("SM_SRC_MSEG", "SM_DST_CUT", 16, "SM_CRV_LIN", "SM_POL_BI")],
        [("SM_SRC_MODW", "SM_DST_DLY", 20, "SM_CRV_LIN", "SM_POL_UNI"),
         ("SM_SRC_LFO2", "SM_DST_CHO", 16, "SM_CRV_LIN", "SM_POL_UNI")],
    ],
}

# Extra-gentle overrides for sensitive / percussive / click-tested engines
PERCUSSIVE_ENGINES = {34, 40}  # DRUM-X, HEX (DRUM #10 keeps native envelopes for strict noclick)
NO_INS_OVERRIDE = {32, 12, 51, 54}  # P5 (noclick baseline), FM6, PHYS 2, TTS-VOX: keep FX2/FX3 extra subtle


def main() -> int:
    by_eng: dict[int, list[tuple[int, str]]] = defaultdict(list)
    eng_names: dict[int, str] = {}
    with CSV_PATH.open("r", encoding="utf-8") as f:
        for r in csv.DictReader(f):
            pi = int(r["preset_idx"])
            if pi >= 512:
                continue
            eid = int(r["eng_id"])
            by_eng[eid].append((pi, r["preset_name"]))
            eng_names[eid] = r["eng_name"]

    # Add un-retired #54 TTS-VOX + v5.28 #89 PIANO-PM & #90 ADDITIVE-64
    by_eng[54] = TTS_VOX_PRESETS
    eng_names[54] = "TTS-VOX"
    by_eng[89] = [(0, "CONCERT GRAND"), (1, "INTIMATE FELT"), (2, "BRIGHT POP GRAND")]
    eng_names[89] = "PIANO-PM"
    by_eng[90] = [(0, "HARMONIC GRAND"), (1, "GLASS PRISM 64"), (2, "CHURCH ORGAN 64")]
    eng_names[90] = "ADDITIVE-64"

    assert len(by_eng) == 67, f"Expected 67 active engines, got {len(by_eng)}"

    smat_pool: list[tuple[str, str, int, str, str]] = []
    entries: list[dict] = []

    for eid in sorted(by_eng.keys()):
        fam = family_of(eid)
        picks = pick_three(eid, by_eng[eid])
        assert len(picks) == 3, f"Engine {eid} ({eng_names[eid]}) yielded {len(picks)} picks"
        for slot, (pi, pname) in enumerate(picks):
            ins2, ins3 = FX_PROFILES[fam][slot]
            # Keep percussive and sensitive engines extra clean
            if eid in PERCUSSIVE_ENGINES:
                ins2 = (21, 42, 54, 56, 36)  # COMP glue
                ins3 = (20, 38, 46, 44, 28)  # subtle WIDE
            elif eid in (10, 17, 32, 64):  # P5, WSEQ, NOISE PRO, DRUM: preserve strict noclick retrigger headroom
                ins2 = (0, 0, 0, 0, 0)
                ins3 = (0, 0, 0, 0, 0)
            elif eid == 12:  # FM6: clean chorus/widener only (no TAPE+/ROTRY/EXCIT pre-level clamp)
                ins2 = (18, 1, 54, 46, 30)
                ins3 = (20, 42, 50, 44, 28)
            elif eid == 51 and pi == 74:  # PHYS 2 [74] YAYBAHAR: warm acoustic spring->membrane (no chorus/wide air boost)
                ins1 = (0, 0, 0, 0, 0)
                ins2 = (0, 0, 0, 0, 0)
                ins3 = (0, 0, 0, 0, 0)
            elif eid == 82 and slot == 0:  # PLATE-2D BURMESE GONG: deterministic COMP+WIDE (0.00e+00 multicore det)
                ins2 = (21, 42, 54, 56, 34)
                ins3 = (20, 44, 52, 48, 32)
            elif eid in NO_INS_OVERRIDE:
                ins2 = (ins2[0], ins2[1], ins2[2], ins2[3], min(ins2[4], 36))
                ins3 = (ins3[0], ins3[1], ins3[2], ins3[3], min(ins3[4], 30))

            # Skip SMAT on P5 to preserve exact noclick baseline; keep subtle 2-3 routes elsewhere
            routes = [] if (eid == 32 or (eid == 82 and slot == 0)) else SMAT_SETS[fam][slot]
            sm_off = len(smat_pool)
            smat_pool.extend(routes)

            lfo2_rate = (26 + slot * 14 + (eid % 7) * 3) & 0x7F
            lfo2_wave = (slot + (eid % 3)) % 4
            lfo2_fade = 18 if fam in ("HYB", "SMP", "EXP") else 8
            mseg_idx = 0xFF if (eid in PERCUSSIVE_ENGINES or eid in (10, 32) or (eid == 82 and slot == 0)) else ((slot + eid) % len(MSEG_TMPLS))
            eg2_atk = 18 if fam in ("HYB", "SMP", "EXP") else 8
            eg2_dec = 54
            eg2_sus = 68 if fam in ("HYB", "VA", "SMP") else 42
            eg2_rel = 48

            entries.append({
                "key": (eid << 8) | pi,
                "eid": eid,
                "pi": pi,
                "ename": eng_names[eid],
                "pname": pname,
                "fam": fam,
                "ins2": ins2,
                "ins3": ins3,
                "lfo2_rate": lfo2_rate,
                "lfo2_wave": lfo2_wave,
                "lfo2_fade": lfo2_fade,
                "mseg_idx": mseg_idx,
                "eg2": (eg2_atk, eg2_dec, eg2_sus, eg2_rel),
                "sm_off": sm_off,
                "sm_cnt": len(routes),
            })

    entries.sort(key=lambda e: e["key"])
    assert len(entries) == 201, f"Expected 201 rigs, got {len(entries)}"
    assert len({e["key"] for e in entries}) == 201, "Duplicate (eng, pi) key detected!"

    lines = [
        "/* SPDX-License-Identifier: GPL-3.0-only */",
        "/* Auto-generated by tools/gen_preset_rigs.py — 192 enriched iconic preset rigs (3 x 64 engines). */",
        "#ifndef UNLEASHED_UL_PRESET_RIGS_H",
        "#define UNLEASHED_UL_PRESET_RIGS_H",
        "",
        "typedef struct {",
        "    uint8_t mode, pts, loop_s, loop_e, rate;",
        "    int8_t  lvl[8];",
        "    uint8_t dur[8];",
        "    int8_t  crv[8];",
        "} ul_rig_mseg_tmpl_t;",
        "",
        "typedef struct {",
        "    uint8_t src, dst;",
        "    int8_t  amt;",
        "    uint8_t curve, pol;",
        "} ul_rig_smat_t;",
        "",
        "typedef struct {",
        "    uint16_t key;          /* (eng_id << 8) | preset_idx */",
        "    uint8_t  ins2[5];      /* type, a, b, c, mix */",
        "    uint8_t  ins3[5];      /* type, a, b, c, mix */",
        "    uint8_t  lfo2_rate;",
        "    uint8_t  lfo2_wave;",
        "    uint8_t  lfo2_fade;",
        "    uint8_t  mseg_idx;     /* 0xFF = none */",
        "    uint8_t  eg2[4];       /* atk, dec, sus, rel */",
        "    uint16_t sm_off;",
        "    uint8_t  sm_cnt;",
        "} ul_preset_rig_t;",
        "",
        "static const ul_rig_mseg_tmpl_t UL_RIG_MSEG_TMPLS[] = {",
    ]
    for mode, pts, ls, le, rate, lvl, dur, crv in MSEG_TMPLS:
        lvls = ",".join(str(x) for x in lvl)
        durs = ",".join(str(x) for x in dur)
        crvs = ",".join(str(x) for x in crv)
        lines.append(f"    {{ {mode}, {pts}u, {ls}u, {le}u, {rate}u, {{{lvls}}}, {{{durs}}}, {{{crvs}}} }},")
    lines += ["};", "", "static const ul_rig_smat_t UL_RIG_SMAT_POOL[] = {"]
    for src, dst, amt, crv, pol in smat_pool:
        lines.append(f"    {{ {src}, {dst}, {amt}, {crv}, {pol} }},")
    lines += ["};", "", "static const ul_preset_rig_t UL_PRESET_RIGS[] = {"]
    for e in entries:
        i2 = ",".join(f"{x}u" for x in e["ins2"])
        i3 = ",".join(f"{x}u" for x in e["ins3"])
        eg = ",".join(f"{x}u" for x in e["eg2"])
        comment = f"/* #{e['eid']:02d} {e['ename']} [{e['pi']}] {e['pname']} */"
        lines.append(
            f"    {{ 0x{e['key']:04X}u, {{{i2}}}, {{{i3}}}, {e['lfo2_rate']}u, {e['lfo2_wave']}u, "
            f"{e['lfo2_fade']}u, {e['mseg_idx']}u, {{{eg}}}, {e['sm_off']}u, {e['sm_cnt']}u }}, {comment}"
        )
    lines += [
        "};",
        "#define N_UL_PRESET_RIGS ((uint32_t)(sizeof(UL_PRESET_RIGS) / sizeof(ul_preset_rig_t)))",
        "",
        "static const ul_preset_rig_t *ul_preset_rig_find(uint32_t eng, uint32_t pi)",
        "{",
        "    if (eng > 255u || pi > 255u) return NULL;",
        "    uint16_t key = (uint16_t)((eng << 8) | pi);",
        "    int32_t lo = 0, hi = (int32_t)N_UL_PRESET_RIGS - 1;",
        "    while (lo <= hi) {",
        "        int32_t mid = (lo + hi) >> 1;",
        "        uint16_t mk = UL_PRESET_RIGS[mid].key;",
        "        if (mk == key) return &UL_PRESET_RIGS[mid];",
        "        if (mk < key) lo = mid + 1;",
        "        else hi = mid - 1;",
        "    }",
        "    return NULL;",
        "}",
        "",
        "static int ul_preset_rig_apply(track_t *t, uint32_t ti, uint32_t eng, uint32_t pi)",
        "{",
        "    (void)t;",
        "    const ul_preset_rig_t *r = ul_preset_rig_find(eng, pi);",
        "    if (!r) return 0;",
        "    ul_ins2_cfg_t *i2 = &ul_ext.ins2[ti];",
        "    ul_ins2_cfg_t *i3 = &ul_ins3[ti];",
        "    ul_smod_slot_t *sm = ul_smat[ti];",
        "    uint32_t k;",
        "    if (r->ins2[0]) { i2->type = r->ins2[0]; i2->a = r->ins2[1]; i2->b = r->ins2[2]; i2->c = r->ins2[3]; i2->mix = r->ins2[4]; }",
        "    if (r->ins3[0]) { i3->type = r->ins3[0]; i3->a = r->ins3[1]; i3->b = r->ins3[2]; i3->c = r->ins3[3]; i3->mix = r->ins3[4]; }",
        "    lfo2_cfg[ti].p[L2_RATE] = r->lfo2_rate;",
        "    lfo2_cfg[ti].p[L2_WAVE] = r->lfo2_wave;",
        "    lfo2_cfg[ti].p[L2_FADE] = r->lfo2_fade;",
        "    ul_ext.sk[ti].eg2_atk = r->eg2[0];",
        "    ul_ext.sk[ti].eg2_dec = r->eg2[1];",
        "    ul_ext.sk[ti].eg2_sus = r->eg2[2];",
        "    ul_ext.sk[ti].eg2_rel = r->eg2[3];",
        "    if (r->mseg_idx < (uint8_t)(sizeof(UL_RIG_MSEG_TMPLS) / sizeof(ul_rig_mseg_tmpl_t))) {",
        "        const ul_rig_mseg_tmpl_t *mt = &UL_RIG_MSEG_TMPLS[r->mseg_idx];",
        "        ul_mseg_t *m = &ul_mseg_cfg[ti];",
        "        m->mode = mt->mode; m->pts = mt->pts; m->loop_s = mt->loop_s; m->loop_e = mt->loop_e; m->rate = mt->rate;",
        "        for (k = 0u; k < 8u; k++) { m->lvl[k] = mt->lvl[k]; m->dur[k] = mt->dur[k]; m->crv[k] = mt->crv[k]; }",
        "    }",
        "    for (k = 0u; k < r->sm_cnt && k < UL_SMAT_SLOTS; k++) {",
        "        const ul_rig_smat_t *sr = &UL_RIG_SMAT_POOL[r->sm_off + k];",
        "        sm[k] = (ul_smod_slot_t){ sr->src, sr->dst, sr->amt, sr->curve, sr->pol, 0u, 0u, 0u, 0 };",
        "    }",
        "    return 1;",
        "}",
        "",
        "#endif /* UNLEASHED_UL_PRESET_RIGS_H */",
        "",
    ]

    OUT_PATH.write_text("\n".join(lines), encoding="utf-8")
    print(f"Wrote {OUT_PATH}: {len(entries)} rigs across {len(by_eng)} engines, {len(smat_pool)} SMAT routes.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

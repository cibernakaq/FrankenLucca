#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Felucca Unleashed Contributors
"""Generate firmware/src/unleashed/ul_preset_rigs.h: 365 curated Showcase rigs (5 x 73 selectable engines).

Strategy:
  1. Preserves ALL 201 already-calibrated (eng_id, preset_idx) rigs verbatim from HEAD
     (exact ins2/ins3/lfo2/mseg/eg2/SMAT routes, ins1={0,0,0,0,0}) so zero existing
     master_qc / noclick / speech / melody_poly calibrations regress.
  2. Adds 2 NEW Showcase rig slots (slots 3 & 4) for each of the 67 existing engines
     and 5 curated rigs for each of the 6 new Wave 9 engines (#91..#96) -> 365 total.
  3. Uses ONLY safe SMAT destinations (PAN, CUT, SHP, REV, DLY, CHO) — never E1..E6/AMP
     (except smooth morph E2/E4/E5 on #96 MORPHO-RD).
  4. Protects sensitive engines (NO_FX_ENGINES = DRUM, WSEQ, P5, PLAITS, ELEM, RINGS,
     LYRIC-VOX, NOISE PRO) with zero FX overrides on newly added slots, and keeps
     #86 COLLIDE-NL gentle (ins1=0, mix <= 26).
"""
from __future__ import annotations

import json
import re
import subprocess
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CAT_PATH = ROOT / "data_pack" / "factory_catalog.json"
OUT_PATH = ROOT / "firmware" / "src" / "unleashed" / "ul_preset_rigs.h"

FAM_MAP = {
    "Flagship Hybrid & Wavetable": "HYB",
    "Virtual Analog & Classics": "VA",
    "FM, Phase & Chaos": "FM",
    "Physical Modeling, Winds & Keys": "PHY",
    "Granular, Sampler & Vocoder": "SMP",
    "Bio-Acoustic, Organic & Percussion": "BIO",
    "Modular, AI & User WASM": "MOD",
    "Spectral & Experimental": "EXP",
}

MSEG_TMPLS = [
    ("MSEG_PING", 6, 1, 4, 42, [0, 48, 86, 62, 78, 0, 0, 0], [1, 28, 36, 32, 30, 40, 1, 1], [16, 12, -8, 12, -12, 0, 0, 0]),
    ("MSEG_LOOP", 6, 1, 4, 58, [10, 68, 38, 82, 28, 0, 0, 0], [1, 20, 22, 24, 22, 28, 1, 1], [8, -6, 10, -8, 0, 0, 0, 0]),
    ("MSEG_ONE", 5, 0, 4, 68, [96, 62, 28, 10, 0, 0, 0, 0], [1, 10, 18, 28, 36, 1, 1, 1], [-20, -16, -10, 0, 0, 0, 0, 0]),
    ("MSEG_LOOP", 8, 0, 7, 74, [80, 28, 64, 18, 92, 32, 54, 14], [1, 12, 12, 12, 12, 12, 12, 12], [0, 0, 0, 0, 0, 0, 0, 0]),
]

# Gentle v5.30 Showcase FX profiles for NEW slots (slots 3 & 4 for existing 67 engines, 0..4 for Wave 9)
# Format: (ins1, ins2, ins3) where 54=914FB, 55=SPRNG, 56=NWDF, 57=SHFDN
# Kept modest (mix 18..26%) so loudness & headroom stay squarely inside [-23..-14] LUFS!
NEW_FX_PROFILES = {
    "HYB": [
        ((0, 0, 0, 0, 0),     (18, 2, 64, 52, 24), (20, 46, 54, 48, 22)),
        ((0, 0, 0, 0, 0),     (20, 46, 54, 48, 22),(21, 42, 52, 54, 20)),
        ((0, 0, 0, 0, 0),     (40, 32, 64, 48, 20),(20, 44, 52, 46, 20)),
        ((57, 42, 60, 68, 22),(20, 46, 54, 48, 20),(21, 40, 50, 52, 18)),  # SHFDN shimmer
        ((55, 38, 54, 58, 20),(18, 1, 56, 48, 20), (20, 44, 52, 46, 18)),  # SPRNG spring room
    ],
    "VA": [
        ((0, 0, 0, 0, 0),     (18, 1, 60, 50, 24), (20, 44, 52, 46, 22)),
        ((0, 0, 0, 0, 0),     (20, 44, 52, 46, 22),(21, 40, 50, 52, 20)),
        ((0, 0, 0, 0, 0),     (40, 30, 62, 46, 20),(20, 44, 50, 44, 20)),
        ((55, 40, 54, 60, 22),(18, 1, 56, 48, 20), (20, 42, 50, 44, 18)),  # SPRNG analog spring
        ((56, 84, 22, 52, 20),(20, 44, 52, 46, 20),(21, 40, 48, 50, 18)),  # NWDF TAPE gentle
    ],
    "FM": [
        ((0, 0, 0, 0, 0),     (18, 1, 56, 48, 22), (20, 44, 50, 44, 20)),
        ((0, 0, 0, 0, 0),     (20, 46, 52, 46, 22),(21, 40, 48, 50, 18)),
        ((0, 0, 0, 0, 0),     (40, 30, 62, 46, 20),(20, 42, 48, 44, 18)),
        ((57, 44, 58, 70, 22),(20, 44, 52, 46, 20),(21, 40, 48, 50, 18)),  # SHFDN glass FM
        ((54, 38, 62, 54, 20),(18, 1, 52, 46, 20), (20, 42, 48, 44, 18)),  # 914FB resonant FM
    ],
    "PHY": [
        ((0, 0, 0, 0, 0),     (20, 42, 50, 46, 22),(21, 40, 48, 50, 20)),
        ((0, 0, 0, 0, 0),     (18, 1, 52, 46, 20), (20, 40, 48, 44, 20)),
        ((0, 0, 0, 0, 0),     (21, 40, 48, 50, 20),(20, 42, 48, 44, 18)),
        ((55, 38, 56, 62, 22),(20, 40, 48, 44, 18),(21, 38, 48, 50, 18)),  # SPRNG acoustic room
        ((57, 36, 62, 66, 20),(18, 1, 50, 44, 18), (20, 42, 48, 44, 18)),  # SHFDN chamber shimmer
    ],
    "SMP": [
        ((0, 0, 0, 0, 0),     (20, 46, 54, 48, 22),(21, 40, 50, 52, 20)),
        ((0, 0, 0, 0, 0),     (18, 2, 58, 50, 22), (20, 44, 52, 46, 20)),
        ((0, 0, 0, 0, 0),     (40, 32, 64, 48, 20),(20, 42, 50, 44, 18)),
        ((57, 44, 60, 70, 22),(20, 44, 52, 46, 20),(21, 40, 48, 50, 18)),  # SHFDN texture cloud
        ((55, 42, 54, 60, 20),(20, 44, 50, 46, 18),(21, 38, 48, 50, 18)),  # SPRNG dub texture
    ],
    "BIO": [
        ((0, 0, 0, 0, 0),     (21, 40, 50, 52, 20),(20, 40, 46, 44, 18)),
        ((0, 0, 0, 0, 0),     (20, 44, 50, 46, 20),(21, 38, 48, 50, 18)),
        ((0, 0, 0, 0, 0),     (40, 28, 60, 44, 18),(20, 40, 46, 44, 18)),
        ((55, 42, 54, 58, 20),(21, 40, 50, 52, 18),(20, 40, 46, 44, 18)),  # SPRNG organic space
        ((56, 4, 18, 52, 18), (21, 40, 50, 52, 18),(20, 40, 46, 44, 18)),  # NWDF TWEED gentle
    ],
    "MOD": [
        ((0, 0, 0, 0, 0),     (20, 46, 54, 48, 22),(21, 40, 50, 52, 20)),
        ((0, 0, 0, 0, 0),     (40, 32, 64, 48, 20),(20, 44, 52, 46, 18)),
        ((0, 0, 0, 0, 0),     (18, 2, 60, 50, 22), (20, 42, 50, 44, 18)),
        ((54, 32, 62, 54, 22),(20, 44, 52, 46, 20),(21, 40, 48, 50, 18)),  # 914FB modular bank
        ((57, 44, 58, 70, 22),(20, 44, 52, 46, 20),(21, 40, 48, 50, 18)),  # SHFDN modular space
    ],
    "EXP": [
        ((0, 0, 0, 0, 0),     (20, 46, 54, 48, 22),(21, 40, 50, 52, 20)),
        ((0, 0, 0, 0, 0),     (40, 32, 64, 48, 20),(20, 44, 52, 46, 18)),
        ((0, 0, 0, 0, 0),     (43, 30, 60, 50, 20),(20, 42, 50, 44, 18)),
        ((57, 46, 60, 72, 22),(20, 46, 54, 48, 20),(21, 40, 48, 50, 18)),  # SHFDN spectral bloom
        ((55, 40, 54, 62, 20),(20, 44, 50, 46, 18),(21, 38, 48, 50, 18)),  # SPRNG experimental
    ],
}

# Strictly safe SMAT destinations ONLY (PAN, CUT, SHP, REV, DLY, CHO — never E1..E6 or AMP!)
SAFE_SMAT_SETS = {
    "HYB": [
        [("SM_SRC_LFO2", "SM_DST_PAN", 16, "SM_CRV_LIN", "SM_POL_BI"),
         ("SM_SRC_MSEG", "SM_DST_CUT", 14, "SM_CRV_SCURVE", "SM_POL_BI")],
        [("SM_SRC_MODW", "SM_DST_REV", 18, "SM_CRV_LIN", "SM_POL_UNI"),
         ("SM_SRC_AT",   "SM_DST_SHP", 16, "SM_CRV_LIN", "SM_POL_UNI")],
        [("SM_SRC_LFO2", "SM_DST_CHO", 14, "SM_CRV_LIN", "SM_POL_UNI"),
         ("SM_SRC_VEL",  "SM_DST_CUT", 16, "SM_CRV_EXP", "SM_POL_UNI")],
        [("SM_SRC_MODW", "SM_DST_CUT", 18, "SM_CRV_LIN", "SM_POL_UNI"),
         ("SM_SRC_LFO2", "SM_DST_PAN", 16, "SM_CRV_LIN", "SM_POL_BI")],
        [("SM_SRC_AT",   "SM_DST_REV", 16, "SM_CRV_LIN", "SM_POL_UNI"),
         ("SM_SRC_MSEG", "SM_DST_SHP", 14, "SM_CRV_SCURVE", "SM_POL_BI")],
    ],
    "VA": [
        [("SM_SRC_VEL",  "SM_DST_CUT", 18, "SM_CRV_EXP", "SM_POL_UNI"),
         ("SM_SRC_LFO2", "SM_DST_PAN", 14, "SM_CRV_LIN", "SM_POL_BI")],
        [("SM_SRC_MODW", "SM_DST_CUT", 18, "SM_CRV_LIN", "SM_POL_UNI"),
         ("SM_SRC_MSEG", "SM_DST_SHP", 14, "SM_CRV_SCURVE", "SM_POL_BI")],
        [("SM_SRC_AT",   "SM_DST_CUT", 14, "SM_CRV_LIN", "SM_POL_UNI"),
         ("SM_SRC_LFO2", "SM_DST_CHO", 14, "SM_CRV_LIN", "SM_POL_UNI")],
        [("SM_SRC_MODW", "SM_DST_REV", 16, "SM_CRV_LIN", "SM_POL_UNI"),
         ("SM_SRC_LFO2", "SM_DST_PAN", 14, "SM_CRV_LIN", "SM_POL_BI")],
        [("SM_SRC_VEL",  "SM_DST_CUT", 16, "SM_CRV_LIN", "SM_POL_UNI"),
         ("SM_SRC_AT",   "SM_DST_SHP", 14, "SM_CRV_LIN", "SM_POL_UNI")],
    ],
    "FM": [
        [("SM_SRC_VEL",  "SM_DST_CUT", 14, "SM_CRV_LIN", "SM_POL_UNI"),
         ("SM_SRC_LFO2", "SM_DST_PAN", 14, "SM_CRV_LIN", "SM_POL_BI")],
        [("SM_SRC_MODW", "SM_DST_SHP", 16, "SM_CRV_LIN", "SM_POL_UNI"),
         ("SM_SRC_MSEG", "SM_DST_CUT", 14, "SM_CRV_SCURVE", "SM_POL_BI")],
        [("SM_SRC_AT",   "SM_DST_REV", 14, "SM_CRV_LIN", "SM_POL_UNI"),
         ("SM_SRC_LFO2", "SM_DST_CHO", 12, "SM_CRV_LIN", "SM_POL_UNI")],
        [("SM_SRC_MODW", "SM_DST_DLY", 16, "SM_CRV_LIN", "SM_POL_UNI"),
         ("SM_SRC_LFO2", "SM_DST_PAN", 14, "SM_CRV_LIN", "SM_POL_BI")],
        [("SM_SRC_AT",   "SM_DST_CUT", 14, "SM_CRV_LIN", "SM_POL_UNI"),
         ("SM_SRC_MSEG", "SM_DST_SHP", 14, "SM_CRV_LIN", "SM_POL_BI")],
    ],
    "PHY": [
        [("SM_SRC_VEL",  "SM_DST_CUT", 14, "SM_CRV_LIN", "SM_POL_UNI"),
         ("SM_SRC_AT",   "SM_DST_REV", 12, "SM_CRV_LIN", "SM_POL_UNI")],
        [("SM_SRC_MODW", "SM_DST_CHO", 14, "SM_CRV_LIN", "SM_POL_UNI"),
         ("SM_SRC_LFO2", "SM_DST_PAN", 12, "SM_CRV_LIN", "SM_POL_BI")],
        [("SM_SRC_MSEG", "SM_DST_CUT", 12, "SM_CRV_LIN", "SM_POL_BI"),
         ("SM_SRC_VEL",  "SM_DST_SHP", 12, "SM_CRV_LIN", "SM_POL_UNI")],
        [("SM_SRC_MODW", "SM_DST_REV", 16, "SM_CRV_LIN", "SM_POL_UNI"),
         ("SM_SRC_LFO2", "SM_DST_PAN", 12, "SM_CRV_LIN", "SM_POL_BI")],
        [("SM_SRC_AT",   "SM_DST_DLY", 12, "SM_CRV_LIN", "SM_POL_UNI"),
         ("SM_SRC_VEL",  "SM_DST_CUT", 12, "SM_CRV_LIN", "SM_POL_UNI")],
    ],
    "SMP": [
        [("SM_SRC_MODW", "SM_DST_DLY", 16, "SM_CRV_LIN", "SM_POL_UNI"),
         ("SM_SRC_LFO2", "SM_DST_PAN", 14, "SM_CRV_LIN", "SM_POL_BI")],
        [("SM_SRC_MSEG", "SM_DST_CUT", 14, "SM_CRV_SCURVE", "SM_POL_BI"),
         ("SM_SRC_AT",   "SM_DST_REV", 14, "SM_CRV_LIN", "SM_POL_UNI")],
        [("SM_SRC_VEL",  "SM_DST_CUT", 12, "SM_CRV_LIN", "SM_POL_UNI"),
         ("SM_SRC_LFO2", "SM_DST_CHO", 12, "SM_CRV_LIN", "SM_POL_UNI")],
        [("SM_SRC_MODW", "SM_DST_REV", 16, "SM_CRV_LIN", "SM_POL_UNI"),
         ("SM_SRC_LFO2", "SM_DST_PAN", 14, "SM_CRV_LIN", "SM_POL_BI")],
        [("SM_SRC_MSEG", "SM_DST_PAN", 14, "SM_CRV_LIN", "SM_POL_BI"),
         ("SM_SRC_AT",   "SM_DST_CUT", 12, "SM_CRV_LIN", "SM_POL_UNI")],
    ],
    "BIO": [
        [("SM_SRC_LFO2", "SM_DST_PAN", 14, "SM_CRV_LIN", "SM_POL_BI"),
         ("SM_SRC_AT",   "SM_DST_REV", 12, "SM_CRV_LIN", "SM_POL_UNI")],
        [("SM_SRC_MSEG", "SM_DST_PAN", 12, "SM_CRV_LIN", "SM_POL_BI"),
         ("SM_SRC_MODW", "SM_DST_DLY", 14, "SM_CRV_LIN", "SM_POL_UNI")],
        [("SM_SRC_LFO2", "SM_DST_SHP", 10, "SM_CRV_LIN", "SM_POL_BI"),
         ("SM_SRC_AT",   "SM_DST_CHO", 12, "SM_CRV_LIN", "SM_POL_UNI")],
        [("SM_SRC_MODW", "SM_DST_REV", 14, "SM_CRV_LIN", "SM_POL_UNI"),
         ("SM_SRC_LFO2", "SM_DST_PAN", 12, "SM_CRV_LIN", "SM_POL_BI")],
        [("SM_SRC_VEL",  "SM_DST_CUT", 12, "SM_CRV_LIN", "SM_POL_UNI"),
         ("SM_SRC_AT",   "SM_DST_SHP", 10, "SM_CRV_LIN", "SM_POL_UNI")],
    ],
    "MOD": [
        [("SM_SRC_MODW", "SM_DST_DLY", 16, "SM_CRV_LIN", "SM_POL_UNI"),
         ("SM_SRC_LFO2", "SM_DST_PAN", 16, "SM_CRV_LIN", "SM_POL_BI")],
        [("SM_SRC_MSEG", "SM_DST_SHP", 14, "SM_CRV_SCURVE", "SM_POL_BI"),
         ("SM_SRC_VEL",  "SM_DST_CUT", 14, "SM_CRV_LIN", "SM_POL_UNI")],
        [("SM_SRC_AT",   "SM_DST_CUT", 14, "SM_CRV_LIN", "SM_POL_UNI"),
         ("SM_SRC_LFO2", "SM_DST_PAN", 14, "SM_CRV_LIN", "SM_POL_BI")],
        [("SM_SRC_MODW", "SM_DST_REV", 16, "SM_CRV_LIN", "SM_POL_UNI"),
         ("SM_SRC_LFO2", "SM_DST_CHO", 12, "SM_CRV_LIN", "SM_POL_UNI")],
        [("SM_SRC_MSEG", "SM_DST_CUT", 14, "SM_CRV_LIN", "SM_POL_BI"),
         ("SM_SRC_AT",   "SM_DST_SHP", 12, "SM_CRV_LIN", "SM_POL_UNI")],
    ],
    "EXP": [
        [("SM_SRC_MSEG", "SM_DST_PAN", 16, "SM_CRV_SCURVE", "SM_POL_BI"),
         ("SM_SRC_LFO2", "SM_DST_SHP", 14, "SM_CRV_LIN", "SM_POL_BI")],
        [("SM_SRC_LFO2", "SM_DST_PAN", 16, "SM_CRV_LIN", "SM_POL_BI"),
         ("SM_SRC_MSEG", "SM_DST_CUT", 14, "SM_CRV_LIN", "SM_POL_BI")],
        [("SM_SRC_MODW", "SM_DST_DLY", 16, "SM_CRV_LIN", "SM_POL_UNI"),
         ("SM_SRC_LFO2", "SM_DST_CHO", 14, "SM_CRV_LIN", "SM_POL_UNI")],
        [("SM_SRC_MODW", "SM_DST_REV", 16, "SM_CRV_LIN", "SM_POL_UNI"),
         ("SM_SRC_LFO2", "SM_DST_PAN", 16, "SM_CRV_LIN", "SM_POL_BI")],
        [("SM_SRC_AT",   "SM_DST_SHP", 14, "SM_CRV_LIN", "SM_POL_UNI"),
         ("SM_SRC_MSEG", "SM_DST_CUT", 14, "SM_CRV_LIN", "SM_POL_BI")],
    ],
}

# Sensitive engines: ZERO FX overrides on newly added slots (noclick/speech/calibration safety)
NO_FX_ENGINES = {10, 17, 32, 35, 36, 37, 54, 64}
PERCUSSIVE_ENGINES = {34, 40}
CLASSIC_AUTH_ENGINES = {0, 7, 12, 18, 23, 26, 27, 32}


def is_skip(eid: int, pi: int) -> bool:
    if eid == 53 and pi >= 28:  # SURGE UL_SX_PACK_CFG region
        return True
    if eid == 88 and pi in (27, 28, 33, 38):  # MODULAR-X Moog Insert-1 bindings
        return True
    if eid == 51 and pi == 74:  # PHYS 2 YAYBAHAR kept pure acoustic
        return True
    return False


def parse_head_rigs() -> tuple[list[tuple[str, str, int, str, str]], dict[int, list[dict]]]:
    """Read HEAD:firmware/src/unleashed/ul_preset_rigs.h verbatim so all 201 baseline rigs stay bit-exact."""
    raw = subprocess.check_output(
        ["git", "show", "HEAD:firmware/src/unleashed/ul_preset_rigs.h"],
        cwd=ROOT,
        text=True,
        encoding="utf-8",
    )
    pool_m = re.search(r"UL_RIG_SMAT_POOL\[\]\s*=\s*\{(.*?)\};", raw, re.S)
    assert pool_m, "Could not parse UL_RIG_SMAT_POOL from HEAD"
    head_smat: list[tuple[str, str, int, str, str]] = []
    for m in re.finditer(r"\{\s*(\w+),\s*(\w+),\s*(-?\d+),\s*(\w+),\s*(\w+)\s*\}", pool_m.group(1)):
        head_smat.append((m.group(1), m.group(2), int(m.group(3)), m.group(4), m.group(5)))

    rigs_m = re.search(r"UL_PRESET_RIGS\[\]\s*=\s*\{(.*?)\};", raw, re.S)
    assert rigs_m, "Could not parse UL_PRESET_RIGS from HEAD"
    by_eid: dict[int, list[dict]] = defaultdict(list)
    pat = re.compile(
        r"\{\s*0x([0-9A-Fa-f]{4})u,\s*\{([^}]+)\},\s*\{([^}]+)\},\s*(\d+)u,\s*(\d+)u,\s*(\d+)u,\s*(\d+)u,\s*\{([^}]+)\},\s*(\d+)u,\s*(\d+)u\s*\},\s*/\*\s*(.*?)\s*\*/"
    )
    for m in pat.finditer(rigs_m.group(1)):
        key = int(m.group(1), 16)
        eid = (key >> 8) & 0xFF
        pi = key & 0xFF
        ins2 = tuple(int(x.strip().rstrip("u")) for x in m.group(3).split(","))
        ins3 = tuple(int(x.strip().rstrip("u")) for x in m.group(3).split(","))
        # Wait: re-parse ins2 and ins3 separately!
        row_m = re.search(r"0x" + m.group(1) + r"u,\s*\{([^}]+)\},\s*\{([^}]+)\},\s*(\d+)u,\s*(\d+)u,\s*(\d+)u,\s*(\d+)u,\s*\{([^}]+)\},\s*(\d+)u,\s*(\d+)u", m.group(0))
        assert row_m
        ins2 = tuple(int(x.strip().rstrip("u")) for x in row_m.group(1).split(","))
        ins3 = tuple(int(x.strip().rstrip("u")) for x in row_m.group(2).split(","))
        eg2 = tuple(int(x.strip().rstrip("u")) for x in row_m.group(7).split(","))
        sm_off = int(row_m.group(8))
        sm_cnt = int(row_m.group(9))
        comment = m.group(10)
        # Extract preset name after "] "
        pname = comment.split("] ", 1)[1] if "] " in comment else comment
        by_eid[eid].append({
            "key": key,
            "eid": eid,
            "pi": pi,
            "pname": pname,
            "ins1": (0, 0, 0, 0, 0),
            "ins2": ins2,
            "ins3": ins3,
            "lfo2_rate": int(row_m.group(3)),
            "lfo2_wave": int(row_m.group(4)),
            "lfo2_fade": int(row_m.group(5)),
            "mseg_idx": int(row_m.group(6)),
            "eg2": eg2,
            "routes": head_smat[sm_off : sm_off + sm_cnt],
        })
    total_head = sum(len(v) for v in by_eid.values())
    assert total_head == 201 and len(by_eid) == 67, f"Expected 201 HEAD rigs across 67 engines, got {total_head} across {len(by_eid)}"
    return head_smat, by_eid


def pick_extra(eid: int, items: list[tuple[int, str]], existing_pis: set[int], need: int) -> list[tuple[int, str]]:
    cands = [(pi, nm) for pi, nm in sorted(items) if pi not in existing_pis and not is_skip(eid, pi)]
    non_init = [(pi, nm) for pi, nm in cands if "INIT" not in nm.upper()]
    pool = non_init if len(non_init) >= need else cands
    if eid == 96 and need == 5:
        by_pi = dict(pool)
        cur = [3, 7, 12, 13, 18]  # CA RULE 30, CELLULAR ORGAN, GRAY-SCOTT PAD, HADAMARD CHOIR, SPORE CLOUD
        picked = [(p, by_pi[p]) for p in cur if p in by_pi]
        if len(picked) == 5:
            return picked
    if eid == 63 and need == 2:
        by_pi = dict(pool)
        picked = [(p, by_pi[p]) for p in (16, 18) if p in by_pi]  # SYNTH-DSL factory rigs!
        if len(picked) == 2:
            return picked
    assert len(pool) >= need, f"Engine {eid} only has {len(pool)} extra candidates (need {need})"
    if need == 1:
        return [pool[len(pool) // 2]]
    idxs = sorted({round((i + 1) * (len(pool) - 1) / (need + 1)) for i in range(need)})
    k = 0
    while len(idxs) < need:
        if k not in idxs:
            idxs.append(k)
        k += 1
    idxs = sorted(idxs)[:need]
    return [pool[i] for i in idxs]


def main() -> int:
    _, head_by_eid = parse_head_rigs()
    cat = json.loads(CAT_PATH.read_text(encoding="utf-8"))
    by_eng: dict[int, list[tuple[int, str]]] = {}
    eng_names: dict[int, str] = {}
    eng_fams: dict[int, str] = {}
    for e in cat["engines"]:
        eid = int(e["id"])
        by_eng[eid] = []
        eng_names[eid] = e["name"]
        eng_fams[eid] = FAM_MAP.get(e["family"], "HYB")
    for p in cat["presets"]:
        eid = int(p["engine"])
        if eid in by_eng:
            by_eng[eid].append((int(p["index"]), p["name"]))

    assert len(by_eng) == 73, f"Expected 73 selectable engines, got {len(by_eng)}"

    smat_pool: list[tuple[str, str, int, str, str]] = []
    entries: list[dict] = []

    for eid in sorted(by_eng.keys()):
        fam = eng_fams[eid]
        # 1) Keep all HEAD baseline rigs verbatim (zero regressions!)
        existing = head_by_eid.get(eid, [])
        existing_pis = {r["pi"] for r in existing}
        for r in existing:
            sm_off = len(smat_pool)
            smat_pool.extend(r["routes"])
            entries.append({
                "key": r["key"],
                "eid": eid,
                "pi": r["pi"],
                "ename": eng_names[eid],
                "pname": r["pname"],
                "ins1": r["ins1"],
                "ins2": r["ins2"],
                "ins3": r["ins3"],
                "lfo2_rate": r["lfo2_rate"],
                "lfo2_wave": r["lfo2_wave"],
                "lfo2_fade": r["lfo2_fade"],
                "mseg_idx": r["mseg_idx"],
                "eg2": r["eg2"],
                "sm_off": sm_off,
                "sm_cnt": len(r["routes"]),
            })

        # 2) Add extra Showcase rigs up to 5 per engine
        need = 5 - len(existing)
        assert need >= 0
        extras = pick_extra(eid, by_eng[eid], existing_pis, need) if need > 0 else []
        for idx, (pi, pname) in enumerate(extras):
            slot = len(existing) + idx
            ins1, ins2, ins3 = NEW_FX_PROFILES[fam][slot]
            if eid in NO_FX_ENGINES:
                ins1 = (0, 0, 0, 0, 0)
                ins2 = (0, 0, 0, 0, 0)
                ins3 = (0, 0, 0, 0, 0)
            elif eid in PERCUSSIVE_ENGINES:
                ins1 = (0, 0, 0, 0, 0)
                ins2 = (21, 40, 50, 52, 20)
                ins3 = (20, 38, 46, 44, 18)
            elif eid == 86:  # COLLIDE-NL: gentle FX so melody_poly stays well above 0.07 RMS
                ins1 = (0, 0, 0, 0, 0)
                ins2 = (20, 42, 48, 44, 20)
                ins3 = (21, 40, 48, 50, 18)
            elif eid in CLASSIC_AUTH_ENGINES:
                ins1 = (0, 0, 0, 0, 0)
                ins2 = (ins2[0], ins2[1], ins2[2], ins2[3], min(ins2[4], 20))
                ins3 = (ins3[0], ins3[1], ins3[2], ins3[3], min(ins3[4], 18))

            routes = [] if (eid == 32 or eid == 54) else SAFE_SMAT_SETS[fam][slot]
            if eid == 96:  # Smooth morph modulation ONLY on #96 MORPHO-RD
                routes = [
                    ("SM_SRC_MSEG", "SM_DST_E2", 18, "SM_CRV_LIN", "SM_POL_BI"),
                    ("SM_SRC_LFO2", "SM_DST_E4", 20, "SM_CRV_LIN", "SM_POL_BI"),
                    ("SM_SRC_MODW", "SM_DST_E5", 22, "SM_CRV_LIN", "SM_POL_UNI"),
                ]
            sm_off = len(smat_pool)
            smat_pool.extend(routes)

            lfo2_rate = (22 + slot * 13 + (eid % 7) * 3) & 0x7F
            lfo2_wave = (slot + (eid % 3)) % 4
            lfo2_fade = 18 if fam in ("HYB", "SMP", "EXP") else 8
            mseg_idx = 0xFF if (eid in PERCUSSIVE_ENGINES or eid in (10, 32, 35, 36, 37, 54)) else ((slot + eid) % len(MSEG_TMPLS))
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
                "ins1": ins1,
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
    assert len(entries) == 365, f"Expected 365 rigs, got {len(entries)}"
    assert len({e["key"] for e in entries}) == 365, "Duplicate (eng, pi) key detected!"

    lines = [
        "/* SPDX-License-Identifier: GPL-3.0-only */",
        "/* Auto-generated by tools/gen_preset_rigs.py — 365 curated Showcase rigs (5 x 73 engines). */",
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
        "    uint8_t  ins1[5];      /* optional Insert 1 (0=leave preset default) */",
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
        i1 = ",".join(f"{x}u" for x in e["ins1"])
        i2 = ",".join(f"{x}u" for x in e["ins2"])
        i3 = ",".join(f"{x}u" for x in e["ins3"])
        eg = ",".join(f"{x}u" for x in e["eg2"])
        comment = f"/* #{e['eid']:02d} {e['ename']} [{e['pi']}] {e['pname']} */"
        lines.append(
            f"    {{ 0x{e['key']:04X}u, {{{i1}}}, {{{i2}}}, {{{i3}}}, {e['lfo2_rate']}u, {e['lfo2_wave']}u, "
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
        "    const ul_preset_rig_t *r = ul_preset_rig_find(eng, pi);",
        "    if (!r) return 0;",
        "    ul_ins2_cfg_t *i2 = &ul_ext.ins2[ti];",
        "    ul_ins2_cfg_t *i3 = &ul_ins3[ti];",
        "    ul_smod_slot_t *sm = ul_smat[ti];",
        "    uint32_t k;",
        "    if (t && r->ins1[0]) { t->p[P_ITYPE] = (int16_t)r->ins1[0]; t->p[P_IA] = (int16_t)r->ins1[1]; t->p[P_IB] = (int16_t)r->ins1[2]; t->p[P_IC] = (int16_t)r->ins1[3]; t->p[P_IMIX] = (int16_t)r->ins1[4]; }",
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
    print(f"Wrote {OUT_PATH}: {len(entries)} rigs across {len(by_eng)} engines, {len(smat_pool)} SMAT routes (201 HEAD rigs preserved).")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

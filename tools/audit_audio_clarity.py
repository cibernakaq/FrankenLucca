#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Intent-aware audio clarity, dullness & unintended distortion auditor (v5.42).

Reads build/qc_master_latest.csv (3,473 factory presets) and optionally
build/clarity_engine_latest.csv (73 engines), classifies each preset by sonic
intent, flags MUFFLED / HARSH_ALIAS / OVERDRIVE_UNINTENDED outliers, writes
build/clarity_report_latest.csv, and prints a concise Top-30 report.
"""
from __future__ import annotations

import argparse
import csv
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

SUB_DARK_RE = re.compile(
    r"\b(SUB|BASS|KICK|808|909|DARK|WARM|FELT|DEEP|MUTE|MUTED|SOFT|CELLO|TUBA|"
    r"BASSOON|MARIMBA|CONGA|BONGO|TOM|TIMPANI|LOW|RUMBLE|THUMP|ROUND|MELLOW|"
    r"TAPE|DUSTY|LOFI|LO-FI|DULL|WOOD|HOLLOW|FLUTE|OCARINA|DOUD|DUDUK)\b",
    re.I,
)
DIST_INTENT_RE = re.compile(
    r"\b(DIST|DISTORT|FUZZ|DRIVE|OVERDRIVE|OD|ACID|303|GRIT|GRITTY|CRUSH|BIT|"
    r"SCREAM|METAL|THRASH|NU METAL|HARD|BARK|RAW|DIRTY|FILTH|INDUSTRIAL|GABBER|"
    r"NOISE|STATIC|GLITCH|CIRCUIT|BEND|BENT|CHAOS|ZAP|LASER|RING|SCRATCH|SNARE|"
    r"HAT|HIHAT|CLAP|CYMBAL|CRASH|RIDE|SHAKER|RAIN|WIND|THUNDER|STORM|SURF|"
    r"BREATH|AIR|HISS|FLAME|FIRE|STEAM|SCREECH|WHINE|ROAR|GROWL|MONSTER)\b",
    re.I,
)
DRUM_ENG_IDS = {10, 34, 40, 92}
NOISE_LOFI_ENG_IDS = {23, 64, 73, 76, 79, 80}


def classify_preset(eng_id: int, eng_name: str, name: str) -> str:
    if eng_id in DRUM_ENG_IDS:
        return "NOISE_DRUM"
    if eng_id in NOISE_LOFI_ENG_IDS:
        return "NOISE_DRUM"
    if DIST_INTENT_RE.search(name):
        return "INTENT_DIST"
    if eng_id in (59, 60) or SUB_DARK_RE.search(name):
        return "SUB_DARK"
    return "CLEAN_TONAL"


def main() -> int:
    ap = argparse.ArgumentParser(description="Intent-aware audio clarity & distortion auditor.")
    ap.add_argument("--qc-csv", type=Path, default=ROOT / "build" / "qc_master_latest.csv")
    ap.add_argument("--eng-csv", type=Path, default=ROOT / "build" / "clarity_engine_latest.csv")
    ap.add_argument("--out-csv", type=Path, default=ROOT / "build" / "clarity_report_latest.csv")
    ap.add_argument("--top", type=int, default=30)
    ap.add_argument("--strict", action="store_true")
    args = ap.parse_args()

    flagged_engs: list[dict[str, str]] = []
    if args.eng_csv.is_file():
        with args.eng_csv.open(encoding="utf-8") as f:
            for r in csv.DictReader(f):
                if r.get("flag", "OK") != "OK":
                    flagged_engs.append(r)

    findings: list[tuple[float, dict[str, object]]] = []
    counts = {"MUFFLED": 0, "HARSH_ALIAS": 0, "OVERDRIVE_UNINTENDED": 0}
    total_scanned = 0

    if args.qc_csv.is_file():
        with args.qc_csv.open(encoding="utf-8") as f:
            for r in csv.DictReader(f):
                pidx = int(r["preset_idx"])
                if pidx >= 65000:
                    continue
                total_scanned += 1
                eid = int(r["eng_id"])
                ename = r["eng_name"]
                pname = r["preset_name"]
                cent = float(r["centroid_hz"])
                b_hi = float(r["b_himid"]) + float(r["b_air"])
                b_air = float(r["b_air"])
                nyq = float(r["nyq_ratio"])
                sat = float(r["sat_pct"])
                crest = float(r["crest_db"])
                rms = float(r["rms"])
                intent = classify_preset(eid, ename, pname)
                if rms < 0.005:
                    continue

                if intent == "CLEAN_TONAL" and cent < 420.0 and b_hi < 0.015:
                    sev = (420.0 - cent) / 420.0 + (0.015 - b_hi) * 20.0
                    counts["MUFFLED"] += 1
                    findings.append((sev, {
                        "eng_id": eid, "eng_name": ename, "preset_idx": pidx, "preset_name": pname,
                        "intent": intent, "flag": "MUFFLED", "severity": round(sev, 3),
                        "centroid_hz": round(cent, 1), "b_hi_air": round(b_hi, 4),
                        "nyq_ratio": round(nyq, 4), "sat_pct": round(sat, 3), "crest_db": round(crest, 2),
                    }))
                if intent not in ("NOISE_DRUM", "INTENT_DIST") and nyq > 0.08:
                    sev = (nyq - 0.08) * 10.0
                    counts["HARSH_ALIAS"] += 1
                    findings.append((sev, {
                        "eng_id": eid, "eng_name": ename, "preset_idx": pidx, "preset_name": pname,
                        "intent": intent, "flag": "HARSH_ALIAS", "severity": round(sev, 3),
                        "centroid_hz": round(cent, 1), "b_hi_air": round(b_hi, 4),
                        "nyq_ratio": round(nyq, 4), "sat_pct": round(sat, 3), "crest_db": round(crest, 2),
                    }))
                if intent == "CLEAN_TONAL" and (sat > 0.5 or (crest < 3.5 and b_air > 0.25)):
                    sev = sat * 2.0 + max(0.0, 3.5 - crest) * 0.5 + max(0.0, b_air - 0.25) * 4.0
                    counts["OVERDRIVE_UNINTENDED"] += 1
                    findings.append((sev, {
                        "eng_id": eid, "eng_name": ename, "preset_idx": pidx, "preset_name": pname,
                        "intent": intent, "flag": "OVERDRIVE_UNINTENDED", "severity": round(sev, 3),
                        "centroid_hz": round(cent, 1), "b_hi_air": round(b_hi, 4),
                        "nyq_ratio": round(nyq, 4), "sat_pct": round(sat, 3), "crest_db": round(crest, 2),
                    }))

    findings.sort(key=lambda x: -x[0])
    args.out_csv.parent.mkdir(parents=True, exist_ok=True)
    cols = ["eng_id", "eng_name", "preset_idx", "preset_name", "intent", "flag", "severity",
            "centroid_hz", "b_hi_air", "nyq_ratio", "sat_pct", "crest_db"]
    with args.out_csv.open("w", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, fieldnames=cols)
        w.writeheader()
        for _, row in findings:
            w.writerow(row)

    print(f"=== Intent-Aware Audio Clarity Report ({total_scanned} presets scanned) ===")
    print(f"Engine flags (clarity_engine_latest.csv): {len(flagged_engs)}")
    for r in flagged_engs:
        print(f"  [ENG] #{int(r['eng_id']):2d} {r['eng_name']:<12s} {r['profile']:<10s} "
              f"SFDR={float(r['sfdr_db']):5.1f}dB ROLL85={float(r['rolloff85_hz']):6.0f}Hz "
              f"CENT={float(r['centroid_hz']):5.0f}Hz IMD={float(r['imd_ratio']):.3f} -> {r['flag']}")
    print(f"Preset flags: MUFFLED={counts['MUFFLED']} HARSH_ALIAS={counts['HARSH_ALIAS']} "
          f"OVERDRIVE_UNINTENDED={counts['OVERDRIVE_UNINTENDED']} (total={len(findings)})")
    print(f"Top {min(args.top, len(findings))} suspects -> {args.out_csv}:")
    for _, row in findings[: args.top]:
        print(f"  [{row['flag']:<20s}] #{row['eng_id']:2d} {row['eng_name']:<11s} "
              f"[{row['preset_idx']:3d}] {row['preset_name']:<24s} "
              f"cent={row['centroid_hz']:6.0f}Hz hi={row['b_hi_air']:.3f} "
              f"nyq={row['nyq_ratio']:.3f} cr={row['crest_db']:4.1f} sev={row['severity']:.2f}")
    return 1 if (args.strict and (flagged_engs or findings)) else 0


if __name__ == "__main__":
    raise SystemExit(main())

#!/usr/bin/env python3
"""Compare build/qc_master_latest.csv against a saved baseline CSV (default: build/qc_master_v536_baseline.csv).

Reports per-engine and worst per-preset deltas (LUFS, centroid Hz, peak, saturation, Nyquist ratio, DC)
so any Tier A/B DSP change that shifts loudness, brightness, or stability can be polished immediately.
"""
from __future__ import annotations

import argparse
import csv
import math
import sys
from collections import defaultdict
from pathlib import Path


def _f(row: dict[str, str], *keys: str, default: float = 0.0) -> float:
    for k in keys:
        if k in row and row[k] not in (None, ""):
            try:
                v = float(row[k])
                if math.isfinite(v):
                    return v
            except ValueError:
                pass
    return default


def load_rows(path: Path) -> dict[tuple[int, int], dict[str, str]]:
    out: dict[tuple[int, int], dict[str, str]] = {}
    with path.open(encoding="utf-8", newline="") as f:
        for row in csv.DictReader(f):
            eng_id = int(row["eng_id"])
            p_idx = int(row["preset_idx"])
            out[(eng_id, p_idx)] = row
    return out


def main() -> int:
    ap = argparse.ArgumentParser(description="Diff FrankenLucca master QC CSVs across DSP changes.")
    ap.add_argument("--base", default="build/qc_master_v536_baseline.csv", help="Baseline CSV path")
    ap.add_argument("--curr", default="build/qc_master_latest.csv", help="Current CSV path")
    ap.add_argument("--lufs-thresh", type=float, default=2.0, help="Highlight |dLUFS| >= thresh")
    ap.add_argument("--cent-pct-thresh", type=float, default=25.0, help="Highlight |dCentroid%| >= thresh")
    ap.add_argument("--top-presets", type=int, default=25, help="Max outlier presets to print")
    args = ap.parse_args()

    base_p = Path(args.base)
    curr_p = Path(args.curr)
    if not base_p.is_file():
        print(f"ERROR: baseline CSV not found: {base_p}", file=sys.stderr)
        return 2
    if not curr_p.is_file():
        print(f"ERROR: current CSV not found: {curr_p}", file=sys.stderr)
        return 2

    base = load_rows(base_p)
    curr = load_rows(curr_p)
    common = sorted(set(base.keys()) & set(curr.keys()))

    eng_stats = defaultdict(lambda: {"name": "", "n": 0, "dlufs": 0.0, "dcent": 0.0, "dpk": 0.0, "dsat": 0.0, "dnyq": 0.0, "ddc": 0.0, "b_cent": 0.0, "b_lu": 0.0, "c_lu": 0.0, "c_sat_bad": 0})
    preset_outliers = []

    for key in common:
        br = base[key]
        cr = curr[key]
        eid = key[0]
        b_lu = _f(br, "lufs_eff", "lufs")
        c_lu = _f(cr, "lufs_eff", "lufs")
        b_cent = _f(br, "centroid_hz")
        c_cent = _f(cr, "centroid_hz")
        b_pk = _f(br, "pre_pk")
        c_pk = _f(cr, "pre_pk")
        b_sat = _f(br, "sat_pct")
        c_sat = _f(cr, "sat_pct")
        b_nyq = _f(br, "nyq_ratio")
        c_nyq = _f(cr, "nyq_ratio")
        b_dc = _f(br, "dc_abs")
        c_dc = _f(cr, "dc_abs")

        st = eng_stats[eid]
        st["name"] = cr.get("eng_name", br.get("eng_name", ""))
        st["n"] += 1
        st["dlufs"] += (c_lu - b_lu)
        st["b_lu"] += b_lu
        st["c_lu"] += c_lu
        st["dcent"] += (c_cent - b_cent)
        st["b_cent"] += b_cent
        st["dpk"] += (c_pk - b_pk)
        st["dsat"] += (c_sat - b_sat)
        st["dnyq"] += (c_nyq - b_nyq)
        st["ddc"] += (c_dc - b_dc)
        if c_sat > 0.01:
            st["c_sat_bad"] += 1

        dlu = c_lu - b_lu
        dcp = ((c_cent - b_cent) / max(b_cent, 50.0)) * 100.0
        if abs(dlu) >= args.lufs_thresh or abs(dcp) >= args.cent_pct_thresh or (c_sat - b_sat) > 0.05 or c_pk > 0.65:
            preset_outliers.append((abs(dlu) + abs(dcp) * 0.05 + (c_sat - b_sat) * 5.0, eid, st["name"], key[1], cr.get("preset_name", ""), dlu, c_lu, dcp, c_pk, c_sat, c_nyq - b_nyq))

    print(f"=== Audio QA Diff: {base_p} -> {curr_p} ===")
    print(f"Matched presets: {len(common)} | Base-only: {len(base) - len(common)} | Curr-only: {len(curr) - len(common)}")
    print()
    print(f"{'ID':>3} {'ENGINE':<14} {'N':>4} {'BASE_LU':>8} {'CURR_LU':>8} {'dLUFS':>7} {'dCENT%':>8} {'dPK':>7} {'dSAT%':>7} {'dNYQ':>8} {'SAT>0':>5}")
    print("-" * 92)

    flagged_engs = 0
    for eid in sorted(eng_stats.keys(), key=lambda k: abs(eng_stats[k]["dlufs"] / max(eng_stats[k]["n"], 1)), reverse=True):
        st = eng_stats[eid]
        n = max(st["n"], 1)
        b_lu = st["b_lu"] / n
        c_lu = st["c_lu"] / n
        dlu = st["dlufs"] / n
        dcp = (st["dcent"] / max(st["b_cent"], 50.0 * n)) * 100.0
        dpk = st["dpk"] / n
        dsat = st["dsat"] / n
        dnyq = st["dnyq"] / n
        mark = ""
        if abs(dlu) >= 1.5 or abs(dcp) >= 20.0 or st["c_sat_bad"] > 0:
            mark = " *"
            flagged_engs += 1
        print(f"{eid:3d} {st['name']:<14} {st['n']:4d} {b_lu:8.2f} {c_lu:8.2f} {dlu:+7.2f} {dcp:+7.1f}% {dpk:+7.3f} {dsat:+7.3f} {dnyq:+8.4f} {st['c_sat_bad']:5d}{mark}")

    print()
    print(f"Engines flagged for polish review (*): {flagged_engs} / {len(eng_stats)}")
    if preset_outliers:
        preset_outliers.sort(key=lambda t: t[0], reverse=True)
        print(f"\nTop {min(args.top_presets, len(preset_outliers))} Preset Shifts:")
        print(f"{'ID':>3} {'ENGINE':<12} {'IDX':>3} {'PRESET':<24} {'dLUFS':>7} {'C_LU':>7} {'dCENT%':>8} {'PK':>6} {'SAT%':>6} {'dNYQ':>7}")
        for _, eid, ename, pidx, pname, dlu, clu, dcp, pk, sat, dnyq in preset_outliers[: args.top_presets]:
            print(f"{eid:3d} {ename:<12} {pidx:3d} {pname[:24]:<24} {dlu:+7.2f} {clu:7.2f} {dcp:+7.1f}% {pk:6.3f} {sat:6.3f} {dnyq:+7.4f}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

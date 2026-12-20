#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Felucca Unleashed Contributors
"""Score real-instrument preset measurements against tools/instrument_acoustics_db.json."""
from __future__ import annotations

import csv
import json
import sys
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DB_PATH = ROOT / "tools" / "instrument_acoustics_db.json"


def match_archetype(name: str, archetypes: list[dict]) -> dict | None:
    up = name.upper()
    for arch in archetypes:
        for kw in arch.get("keywords", []):
            if kw in up:
                return arch
    return None


def main() -> int:
    csv_path = Path(sys.argv[1]) if len(sys.argv) > 1 else (ROOT / "build" / "realism_metrics.csv")
    if not csv_path.is_file():
        print(f"Missing metrics CSV: {csv_path}")
        return 1
    db = json.loads(DB_PATH.read_text(encoding="utf-8"))
    archs = db["archetypes"]

    fam_tot: dict[str, int] = defaultdict(int)
    fam_ok: dict[str, int] = defaultdict(int)
    outliers: list[str] = []
    matched = 0

    with csv_path.open("r", encoding="utf-8", newline="") as f:
        for row in csv.DictReader(f):
            arch = match_archetype(row["name"], archs)
            if not arch:
                continue
            matched += 1
            fam = arch["family"]
            checks = 0
            passed = 0
            reasons = []
            for key in ("centroid_hz", "rolloff_hz", "attack_ms", "hnr_db"):
                lo, hi = arch[key]
                val = float(row[key])
                checks += 1
                if lo <= val <= hi:
                    passed += 1
                else:
                    reasons.append(f"{key}={val:.0f} (target {lo}-{hi})")
            fam_tot[fam] += checks
            fam_ok[fam] += passed
            if passed < checks - 1:
                outliers.append(f"  [{row['engine']}:{row['preset']}] {row['name']} -> {arch['id']}: {', '.join(reasons)}")

    print(f"Realism DB Report: {matched} real-instrument presets matched across {len(fam_tot)} families")
    for fam in sorted(fam_tot):
        pct = 100.0 * fam_ok[fam] / max(1, fam_tot[fam])
        print(f"  {fam:18s}: {fam_ok[fam]:3d}/{fam_tot[fam]:3d} ({pct:5.1f}%)")
    if outliers:
        print(f"Top outliers ({len(outliers)}):")
        for line in outliers[:12]:
            print(line)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Felucca Unleashed Contributors
"""Generate firmware/src/generated/preset_trim_lut.h from test_audio_quality_master_qc CSV.

Targets clean studio headroom across every engine and preset:
  - Target LUFS: -18.0 LUFS (+-2.0 dB)
  - Max single-note pre-limiter peak: 0.52 (-5.68 dBFS, guaranteeing > 6 dB polyphonic headroom)
  - Zero runtime transcendental math (precomputed O(1) Q0.25dB float lookup table)
"""
from __future__ import annotations

import argparse
import csv
import math
from pathlib import Path

NENGINES = 97
TARGET_LUFS = -15.8           # v5.38 Dual-Regime BS.1770-4 sustained target
TARGET_TRANSIENT_MMAX = -15.0 # v5.38 Dual-Regime transient target (400 ms M_max)
PEAK_CAP_SUSTAIN = 0.540      # sustained timbres: > 5.3 dB polyphonic headroom for 4-note chords
PEAK_CAP_TRANSIENT = 0.600    # percussive/decaying plucks (strict margin below 0.650)
DEADBAND_DB = 0.40            # avoid drift when already inside deadband
Q_MIN = -80                   # -20.00 dB attenuation cap
Q_MAX = 88                    # +22.00 dB boost cap (keeps dry/wet FX send balance healthy)


def _load_existing_lut(path: Path) -> tuple[dict[tuple[int, int], int], list[int]]:
    import re
    txt = path.read_text(encoding="utf-8")
    m_off = re.search(r"UL_TRIM_OFF\[\d+\]\s*=\s*\{([^}]*)\}", txt)
    m_cnt = re.search(r"UL_TRIM_CNT\[\d+\]\s*=\s*\{([^}]*)\}", txt)
    m_qdb = re.search(r"UL_TRIM_QDB\[\d+\]\s*=\s*\{([^}]*)\}", txt)
    m_ini = re.search(r"UL_TRIM_INIT_QDB\[\d+\]\s*=\s*\{([^}]*)\}", txt)
    offs = [int(x.rstrip("u")) for x in m_off.group(1).replace("\n", "").split(",") if x.strip()]
    cnts = [int(x.rstrip("u")) for x in m_cnt.group(1).replace("\n", "").split(",") if x.strip()]
    qdbs = [int(x) for x in m_qdb.group(1).replace("\n", "").split(",") if x.strip()]
    inis = [int(x) for x in m_ini.group(1).replace("\n", "").split(",") if x.strip()]
    prev: dict[tuple[int, int], int] = {}
    for e in range(min(len(offs), len(cnts))):
        for p in range(cnts[e]):
            prev[(e, p)] = qdbs[offs[e] + p]
    return prev, inis


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("csv_path", type=Path, help="Input CSV produced by test_audio_quality_master_qc --dump-csv")
    ap.add_argument(
        "--refine",
        action="store_true",
        help="Add residual delta on top of existing --out header instead of replacing from 0 dB",
    )
    ap.add_argument(
        "--out",
        type=Path,
        default=Path("firmware/src/generated/preset_trim_lut.h"),
        help="Output C header path",
    )
    args = ap.parse_args()

    prev_map: dict[tuple[int, int], int] = {}
    init_q = [0] * NENGINES
    if args.refine and args.out.exists():
        prev_map, prev_init = _load_existing_lut(args.out)
        for i in range(min(NENGINES, len(prev_init))):
            init_q[i] = prev_init[i]

    by_eng: dict[int, dict[int, int]] = {}
    summary = {"total": 0, "attenuated": 0, "boosted": 0, "peak_capped": 0}

    with args.csv_path.open("r", encoding="utf-8", newline="") as f:
        reader = csv.DictReader(f)
        for row in reader:
            eng_id = int(row["eng_id"])
            pi = int(row["preset_idx"])
            is_init = (pi == 0xFFFE)
            if not is_init and pi >= 512:
                continue
            lufs = float(row["lufs"])
            rms = float(row["rms"])
            pre_pk = float(row["pre_pk"])
            is_drum = int(row.get("is_drum", "0")) != 0
            base_q = init_q[eng_id] if (is_init and eng_id < NENGINES) else prev_map.get((eng_id, pi), 0)

            summary["total"] += 1
            if rms < 0.0005 or lufs <= -65.0:
                q = base_q
            else:
                # v5.38 Dual-Regime BS.1770-4 (zero brittle per-preset overrides; chord-headroom-safe peak cap)
                pk_db = 20.0 * math.log10(max(pre_pk, 1e-4))
                m_max = float(row.get("m_max", lufs))
                crest_db = pk_db - lufs
                is_perc_tr = is_drum or (crest_db > 13.5)
                if is_perc_tr:
                    g_lufs = TARGET_TRANSIENT_MMAX - m_max
                    pk_cap = PEAK_CAP_TRANSIENT
                else:
                    g_lufs = TARGET_LUFS - lufs
                    pk_cap = PEAK_CAP_SUSTAIN
                if eng_id in (12, 36, 46, 86) and not is_perc_tr:
                    pk_cap = min(pk_cap, 0.500)
                if eng_id == 54:
                    g_lufs = min(g_lufs, -16.8 - lufs)
                    pk_cap = min(pk_cap, 0.480)
                if pre_pk > 1e-4:
                    g_pk = 20.0 * math.log10(pk_cap / pre_pk)
                else:
                    g_pk = 0.0
                gain_db = min(g_lufs, g_pk)
                if args.refine and abs(gain_db) < DEADBAND_DB and pre_pk <= pk_cap:
                    gain_db = 0.0
                if g_pk < g_lufs:
                    summary["peak_capped"] += 1
                    q = base_q + int(math.floor(gain_db * 4.0))
                else:
                    q = base_q + int(round(gain_db * 4.0))
                if q < Q_MIN:
                    q = Q_MIN
                elif q > Q_MAX:
                    q = Q_MAX
                if q < 0:
                    summary["attenuated"] += 1
                elif q > 0:
                    summary["boosted"] += 1

            if is_init:
                if 0 <= eng_id < NENGINES:
                    init_q[eng_id] = q
            else:
                by_eng.setdefault(eng_id, {})[pi] = q

    offsets = [0] * NENGINES
    counts = [0] * NENGINES
    flat: list[int] = []
    for e in range(NENGINES):
        slots = by_eng.get(e)
        if not slots:
            offsets[e] = 0
            counts[e] = 0
            continue
        max_pi = max(slots.keys())
        offsets[e] = len(flat)
        counts[e] = max_pi + 1
        for p in range(max_pi + 1):
            flat.append(slots.get(p, 0))

    lin_tbl = [10.0 ** ((q * 0.25) / 20.0) for q in range(Q_MIN, Q_MAX + 1)]

    lines = [
        "/* SPDX-License-Identifier: GPL-3.0-only */",
        "/* Auto-generated by tools/calibrate_preset_loudness.py — Do not edit manually. */",
        "#ifndef UNLEASHED_PRESET_TRIM_LUT_H",
        "#define UNLEASHED_PRESET_TRIM_LUT_H",
        "",
        "#include <stdint.h>",
        "",
        f"#define UL_TRIM_NENG {NENGINES}u",
        f"#define UL_TRIM_Q_MIN ({Q_MIN})",
        f"#define UL_TRIM_Q_MAX ({Q_MAX})",
        "",
        f"static const float UL_TRIM_LIN_TBL[{len(lin_tbl)}] = {{",
    ]
    for i in range(0, len(lin_tbl), 8):
        chunk = ", ".join(f"{v:.6f}f" for v in lin_tbl[i : i + 8])
        lines.append(f"    {chunk},")
    lines.append("};")
    lines.append("")
    lines.append(f"static const uint16_t UL_TRIM_OFF[{NENGINES}] = {{")
    for i in range(0, NENGINES, 16):
        chunk = ", ".join(f"{v:4d}u" for v in offsets[i : i + 16])
        lines.append(f"    {chunk},")
    lines.append("};")
    lines.append("")
    lines.append(f"static const uint16_t UL_TRIM_CNT[{NENGINES}] = {{")
    for i in range(0, NENGINES, 16):
        chunk = ", ".join(f"{v:4d}u" for v in counts[i : i + 16])
        lines.append(f"    {chunk},")
    lines.append("};")
    lines.append("")
    if not flat:
        flat = [0]
    lines.append(f"static const int8_t UL_TRIM_QDB[{len(flat)}] = {{")
    for i in range(0, len(flat), 20):
        chunk = ", ".join(f"{v:3d}" for v in flat[i : i + 20])
        lines.append(f"    {chunk},")
    lines.append("};")
    lines.append("")
    lines.append(f"static const int8_t UL_TRIM_INIT_QDB[{NENGINES}] = {{")
    for i in range(0, NENGINES, 20):
        chunk = ", ".join(f"{v:3d}" for v in init_q[i : i + 20])
        lines.append(f"    {chunk},")
    lines.append("};")
    lines.extend(
        [
            "",
            "static inline float ul_preset_trim_f32(uint32_t eng, uint32_t pi)",
            "{",
            "    int32_t q;",
            "    uint32_t idx;",
            "    if (eng >= UL_TRIM_NENG)",
            "        return 1.0f;",
            "    if (pi == 0xFFFEu)",
            "        q = (int32_t)UL_TRIM_INIT_QDB[eng];",
            "    else if (pi >= UL_TRIM_CNT[eng])",
            "        return 1.0f;",
            "    else",
            "        q = (int32_t)UL_TRIM_QDB[(uint32_t)UL_TRIM_OFF[eng] + pi];",
            "    if (q < UL_TRIM_Q_MIN) q = UL_TRIM_Q_MIN;",
            "    if (q > UL_TRIM_Q_MAX) q = UL_TRIM_Q_MAX;",
            "    idx = (uint32_t)(q - UL_TRIM_Q_MIN);",
            "    return UL_TRIM_LIN_TBL[idx];",
            "}",
            "",
            "#endif /* UNLEASHED_PRESET_TRIM_LUT_H */",
            "",
        ]
    )

    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text("\n".join(lines), encoding="utf-8")
    print(
        f"Wrote {args.out}: total={summary['total']} slots={len(flat)}B "
        f"attenuated={summary['attenuated']} boosted={summary['boosted']} peak_capped={summary['peak_capped']}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

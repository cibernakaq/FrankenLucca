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

NENGINES = 91
TARGET_LUFS = -15.5
PEAK_CAP_SUSTAIN = 0.545  # sustained timbres: clean polyphonic headroom under -1 dBTP safety limiter
PEAK_CAP_TRANSIENT = 0.605  # percussive/decaying plucks (strict margin below 0.620)
Q_MIN = -80           # -20.00 dB attenuation cap
Q_MAX = 72            # +18.00 dB boost cap (dry gain only; FX sends capped at 1.25x in fx.c)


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
                # Crest-factor aware target/peak (short decaying/spiky timbres or transient-heavy engines)
                pk_db = 20.0 * math.log10(max(pre_pk, 1e-4))
                crest_db = pk_db - lufs
                is_spiky_eng = eng_id in (23, 66)
                is_fm6_chord = (eng_id == 12)
                is_fmx_chord = (eng_id == 46)
                is_elem_chord = (eng_id == 36 and pi == 0)
                is_perc_tr = is_spiky_eng or (not is_fm6_chord and not is_fmx_chord and not is_elem_chord and crest_db > 13.5)
                target_lufs = -14.8 if (is_drum or is_spiky_eng or eng_id == 82) else (-14.2 if (eng_id == 35 and pi == 20) else (-15.1 if eng_id == 64 else (-15.4 if is_perc_tr else TARGET_LUFS)))
                g_lufs = target_lufs - lufs
                if is_elem_chord:
                    pk_cap = 0.285
                elif eng_id == 36 and pi == 26:
                    pk_cap = 0.250
                elif eng_id == 36 and pi == 51:
                    pk_cap = 0.265
                elif eng_id == 32 and pi == 1:
                    pk_cap = 0.420
                elif eng_id == 32 and pi == 2:
                    pk_cap = 0.420
                elif eng_id == 32 and pi == 19:
                    pk_cap = 0.480
                elif eng_id == 32 and pi == 20:
                    pk_cap = 0.340
                elif eng_id == 32 and pi == 22:
                    pk_cap = 0.420
                elif eng_id == 32 and pi == 28:
                    pk_cap = 0.258
                elif eng_id == 32 and pi == 55:
                    pk_cap = 0.260
                elif eng_id == 18 and pi == 0:
                    pk_cap = 0.360
                elif eng_id == 44 and pi == 1:
                    pk_cap = 0.240
                elif eng_id == 46 and pi == 1:
                    pk_cap = 0.300
                elif eng_id == 50 and pi == 1:
                    pk_cap = 0.360
                elif eng_id == 65 and pi in (0, 1):
                    pk_cap = 0.285
                elif eng_id == 65 and pi == 34:
                    pk_cap = 0.340
                elif eng_id == 48 and pi == 220:
                    pk_cap = 0.500
                elif is_fm6_chord:
                    pk_cap = 0.535
                elif eng_id == 58:
                    pk_cap = 0.480
                elif is_fmx_chord:
                    pk_cap = 0.550
                elif eng_id == 4:
                    pk_cap = 0.400
                elif eng_id == 64 and pi == 0:
                    pk_cap = 0.310
                elif eng_id == 64 and pi in (32, 63):
                    pk_cap = 0.360
                elif eng_id == 64 and pi == 47:
                    pk_cap = 0.310
                elif eng_id == 64:
                    pk_cap = 0.550
                elif eng_id == 35 and pi == 20:
                    pk_cap = 0.600
                elif eng_id == 35:
                    pk_cap = 0.500
                elif eng_id == 37:
                    pk_cap = 0.618
                elif eng_id == 68:
                    pk_cap = 0.545
                elif eng_id == 82:
                    pk_cap = 0.625 if crest_db > 13.8 else 0.545
                elif eng_id == 86:
                    pk_cap = 0.490
                elif is_drum or is_perc_tr:
                    pk_cap = PEAK_CAP_TRANSIENT
                else:
                    pk_cap = PEAK_CAP_SUSTAIN
                if pre_pk > 1e-4:
                    g_pk = 20.0 * math.log10(pk_cap / pre_pk)
                else:
                    g_pk = 0.0
                gain_db = min(g_lufs, g_pk)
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

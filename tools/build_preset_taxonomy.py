#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Generate Surge XT-style hierarchical Preset Taxonomy v2:
  - Updates data_pack/factory_catalog.json (schema v2) and Android mirror packs/factory_catalog.json
  - Emits firmware/src/generated/preset_taxonomy_lut.h (~20.8 KiB const ROM, 0 B RAM)
Assigns every factory preset:
  - cat_top (0..11): BASS, LEAD, PAD, KEYS, PLUCK, BRASS/WIND, STRINGS, VOCAL, DRUM/PERC, SEQ/ARP, FX/ATMOS, INIT
  - subcat  (0..55): canonical musical role subcategory
  - tags_mask (uint32_t): 24 character tags enriched from name, engine family, and build/qc_master_latest.csv
"""
from __future__ import annotations

import csv
import json
import re
import shutil
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CORE_CATALOG = ROOT / "data_pack" / "factory_catalog.json"
STUDIO_ROOT = next((p for p in (ROOT.parent / "FrankenLucca-Studio", ROOT.parent / "RemoteFM1Android") if p.is_dir()), ROOT.parent / "RemoteFM1Android")
ANDROID_CATALOG = STUDIO_ROOT / "app" / "src" / "main" / "assets" / "packs" / "factory_catalog.json"
OUT_LUT = ROOT / "firmware" / "src" / "generated" / "preset_taxonomy_lut.h"
QC_CSV = ROOT / "build" / "qc_master_latest.csv"
TRIM_LUT = ROOT / "firmware" / "src" / "generated" / "preset_trim_lut.h"

CAT_TOP = [
    "BASS", "LEAD", "PAD", "KEYS", "PLUCK", "BRASS/WIND",
    "STRINGS", "VOCAL", "DRUM/PERC", "SEQ/ARP", "FX/ATMOS", "INIT",
]

SUBCATS = [
    "GENERAL",
    # BASS (1..6)
    "SUB", "ACID", "REESE", "FM BASS", "ANALOG BASS", "ACOUSTIC BASS",
    # LEAD (7..12)
    "SOLO LEAD", "SYNC LEAD", "MONO LEAD", "SAW/SUPERSAW", "CHIPL/RETRO", "EXPRESSIVE",
    # PAD (13..18)
    "WARM PAD", "DARK PAD", "EVOLVING", "DRONE", "CHOIR PAD", "AMBIENT PAD",
    # KEYS (19..24)
    "PIANO", "E-PIANO", "ORGAN", "CLAV/HARPSI", "BELL/MALLET", "SYNTH KEYS",
    # PLUCK (25..28)
    "PLUCK", "GUITAR/PLK", "KOTO/HARP", "PERC PLUCK",
    # BRASS/WIND (29..32)
    "BRASS", "HORN", "FLUTE/REED", "WIND BOW",
    # STRINGS (33..35)
    "STRINGS", "ENSEMBLE", "SOLO STRING",
    # VOCAL (36..39)
    "CHOIR", "FORMANT", "SPEECH/LYRIC", "VOCODER",
    # DRUM/PERC (40..45)
    "KICK", "SNARE/CLAP", "HAT/CYM", "KIT", "PERCUSSION", "METALLIC PERC",
    # SEQ/ARP (46..48)
    "ARP", "SEQUENCE", "RHYTHMIC",
    # FX/ATMOS (49..52)
    "RISER/SWEEP", "TEXTURE", "GLITCH/NOISE", "FOLEY/BIO",
    # INIT (53)
    "INIT",
]

TAG_NAMES = [
    "WARM", "BRIGHT", "DARK", "ANALOG", "DIGITAL", "ACID", "METALLIC", "LO-FI",
    "EVOLVING", "AGGRESSIVE", "SOFT", "MONO", "POLY", "CHORD", "MPE", "VINTAGE",
    "AMBIENT", "EXPERIMENTAL", "PLUCKY", "PERCUSSIVE", "STEREO", "VOCAL",
    "MICROTONAL", "SIDECHAIN",
]
TAG_BIT = {n: (1 << i) for i, n in enumerate(TAG_NAMES)}
CAT_IDX = {n: i for i, n in enumerate(CAT_TOP)}
SUB_IDX = {n: i for i, n in enumerate(SUBCATS)}


def load_qc_features() -> dict[tuple[int, int], dict[str, float]]:
    out: dict[tuple[int, int], dict[str, float]] = {}
    if not QC_CSV.is_file():
        return out
    with QC_CSV.open("r", encoding="utf-8", errors="replace", newline="") as f:
        r = csv.DictReader(f)
        for row in r:
            try:
                ei = int(row.get("eng", row.get("engine", -1)))
                pi = int(row.get("idx", row.get("preset", -1)))
                out[(ei, pi)] = {
                    "centroid": float(row.get("centroid_hz", row.get("centroid", 1500.0)) or 1500.0),
                    "crest": float(row.get("crest_db", row.get("crest", 10.0)) or 10.0),
                    "flat": float(row.get("flatness", row.get("flat", 0.05)) or 0.05),
                }
            except Exception:
                continue
    return out


def classify(p: dict, qc: dict[str, float] | None) -> tuple[int, int, int]:
    nm = p["name"].upper()
    fam = p.get("family", "").upper()
    en = p.get("engine_name", "").upper()
    old_c = p.get("cat_name", "OTHER").upper()
    tags = 0

    def has(*words: str) -> bool:
        return any(w in nm for w in words)

    # Top category & subcategory
    if nm == "INIT" or nm.endswith(" INIT"):
        ct, sc = "INIT", "INIT"
    elif old_c == "DRUM" or en in {"DRUM", "DRUM-X", "HEX", "PHISEM"} or has("KICK", "SNARE", "HIHAT", "HAT ", "CLAP", "CYMBAL", "KIT", "TOM "):
        ct = "DRUM/PERC"
        if has("KICK", "808 SUB", "BD "): sc = "KICK"
        elif has("SNARE", "CLAP", "RIM"): sc = "SNARE/CLAP"
        elif has("HAT", "CYM", "RIDE", "CRASH", "SHAK"): sc = "HAT/CYM"
        elif has("KIT"): sc = "KIT"
        elif has("BELL", "GONG", "METAL", "ANVIL"): sc = "METALLIC PERC"
        else: sc = "PERCUSSION"
    elif old_c == "BASS" or has("BASS", "SUB ", "REESE", "808", "303"):
        ct = "BASS"
        if has("SUB", "808"): sc = "SUB"
        elif has("ACID", "303", "SQUELCH"): sc = "ACID"
        elif has("REESE", "HOOVER"): sc = "REESE"
        elif has("FM") or en in {"FM6", "FMX", "TZFM-LPG"}: sc = "FM BASS"
        elif has("ACOUST", "UPRIGHT", "SLAP", "PICK", "FRETLESS"): sc = "ACOUSTIC BASS"
        else: sc = "ANALOG BASS"
    elif old_c == "VOCAL" or en in {"VOX PRO", "LYRIC-VOX", "VOX SING", "LPC-BEND"} or has("VOX", "VOICE", "CHOIR", "FORMANT", "VOCOD", "SING", "PHRASE"):
        ct = "VOCAL"
        if has("CHOIR", "SATB", "CHANT"): sc = "CHOIR"
        elif has("VOCOD"): sc = "VOCODER"
        elif has("PHRASE", "LYRIC", "SPEECH", "TALK", "WORD"): sc = "SPEECH/LYRIC"
        else: sc = "FORMANT"
    elif old_c == "BRASS" or old_c == "WIND" or en in {"BRASS-LIP", "WIND-BOW"} or has("BRASS", "HORN", "TRUMP", "SAX", "FLUTE", "OBOE", "CLARINET", "REED", "OCARINA", "BASSOON"):
        ct = "BRASS/WIND"
        if has("BRASS", "FANFARE", "STAB"): sc = "BRASS"
        elif has("HORN", "TROMB", "TUBA", "TRUMP"): sc = "HORN"
        elif has("BOW", "ERKECHO"): sc = "WIND BOW"
        else: sc = "FLUTE/REED"
    elif old_c == "STRING" or has("STRING", "CELLO", "VIOLIN", "VIOLA", "ENSEMB", "ORCH"):
        ct = "STRINGS"
        if has("ENSEMB", "ORCH", "SECTION"): sc = "ENSEMBLE"
        elif has("CELLO", "VIOLIN", "VIOLA", "SOLO"): sc = "SOLO STRING"
        else: sc = "STRINGS"
    elif old_c == "KEYS" or old_c == "ORGAN" or en in {"FRODHES", "PIANO-PM", "TONEWHEEL"} or has("PIANO", "EP ", "E-PIANO", "RHODES", "WURLI", "ORGAN", "CLAV", "HARPSI", "BELL", "MARIMBA", "VIBE", "KALIMBA", "CHIME"):
        ct = "KEYS"
        if has("E-PIANO", "EP ", "RHODES", "WURLI", "SUITCASE", "TINE"): sc = "E-PIANO"
        elif has("PIANO", "GRAND", "FELT", "UPRIGHT"): sc = "PIANO"
        elif has("ORGAN", "B3", "DRAWBAR", "LESLIE", "HAMMOND", "WHEEL"): sc = "ORGAN"
        elif has("CLAV", "HARPSI"): sc = "CLAV/HARPSI"
        elif has("BELL", "MARIMBA", "VIBE", "CHIME", "GONG", "GLOCK", "MALLET"): sc = "BELL/MALLET"
        else: sc = "SYNTH KEYS"
    elif old_c == "PLUCK" or has("PLUCK", "GUITAR", "KOTO", "HARP", "SITAR", "BANJO", "LUTE", "MANDOLIN", "CHARANGO", "STRUM"):
        ct = "PLUCK"
        if has("GUITAR", "CHARANGO", "BANJO", "STRUM"): sc = "GUITAR/PLK"
        elif has("KOTO", "HARP", "SITAR", "LUTE", "MANDOLIN"): sc = "KOTO/HARP"
        elif has("PERC", "CLICK", "WOOD"): sc = "PERC PLUCK"
        else: sc = "PLUCK"
    elif old_c == "SEQ" or has("ARP", "SEQ", "RHYTHM", "PULSE", "STEP", "GROOVE", "TRANCE"):
        ct = "SEQ/ARP"
        if has("ARP"): sc = "ARP"
        elif has("SEQ", "STEP"): sc = "SEQUENCE"
        else: sc = "RHYTHMIC"
    elif old_c == "PAD" or en in {"DRONE", "GRIMM", "TEXTURA"} or has("PAD", "DRONE", "ATMOS", "CLOUD", "MIST", "SWELL", "WASH", "SHIMMER", "AMBIENT"):
        ct = "PAD"
        if has("DRONE"): sc = "DRONE"
        elif has("DARK", "SHADOW", "ABYSS", "GOTH", "NOIR"): sc = "DARK PAD"
        elif has("CHOIR", "VOX", "ANGEL"): sc = "CHOIR PAD"
        elif has("EVOLV", "MORPH", "SWEEP", "MOTION"): sc = "EVOLVING"
        elif has("AMBIENT", "SPACE", "COSMIC", "RAIN", "MIST", "OCEAN"): sc = "AMBIENT PAD"
        else: sc = "WARM PAD"
    elif old_c == "LEAD" or has("LEAD", "SOLO", "SCREAM", "SUPERSAW", "HOOVER", "SYNC"):
        ct = "LEAD"
        if has("SYNC"): sc = "SYNC LEAD"
        elif has("SUPERSAW", "SAW"): sc = "SAW/SUPERSAW"
        elif has("8-BIT", "CHIP", "GAME", "SID", "RETRO"): sc = "CHIPL/RETRO"
        elif has("MONO"): sc = "MONO LEAD"
        elif has("EXP", "MPE", "BEND"): sc = "EXPRESSIVE"
        else: sc = "SOLO LEAD"
    elif old_c == "FX" or en in {"FAUNA", "NOISE", "BYTEBEAT", "GENDYN", "COLLIDE-NL"} or has("FX", "RISER", "SWEEP", "NOISE", "GLITCH", "LASER", "SIREN", "THUNDER", "RAIN", "BIRD", "WHALE", "CREAK"):
        ct = "FX/ATMOS"
        if has("RISER", "SWEEP", "DROP", "IMPACT"): sc = "RISER/SWEEP"
        elif has("GLITCH", "NOISE", "BIT", "BYTE"): sc = "GLITCH/NOISE"
        elif en == "FAUNA" or has("BIRD", "WHALE", "WOLF", "FROG", "WASP", "CREAK", "DOOR", "THUNDER", "RAIN", "OCEAN"): sc = "FOLEY/BIO"
        else: sc = "TEXTURE"
    else:
        ct, sc = "KEYS", "SYNTH KEYS"

    # Character tags (name + family + objective acoustic features)
    if fam in {"ANALOG", "CLASSIC"} or en in {"ANALOG", "P5", "POLY-600", "J-106", "VA PRO", "CS-POLY", "RODEO", "MARE", "SEM"}:
        tags |= TAG_BIT["ANALOG"]
    if fam in {"FM", "WAVETABLE", "SPECTRAL", "FRONTIER"} or en in {"FM6", "FMX", "HYPER8", "VITALIS", "SURGE", "SID", "WAVE", "BYTEBEAT"}:
        tags |= TAG_BIT["DIGITAL"]
    if has("WARM", "LUSH", "VELVET", "CREAM", "TAPE", "SILK"): tags |= TAG_BIT["WARM"]
    if has("BRIGHT", "SHIMMER", "CRYSTAL", "GLASS", "ICE", "SPARKLE", "AIR"): tags |= TAG_BIT["BRIGHT"]
    if has("DARK", "DEEP", "SHADOW", "ABYSS", "NOIR", "GHOST", "GRAVE"): tags |= TAG_BIT["DARK"]
    if has("ACID", "303", "RES", "SQUELCH"): tags |= TAG_BIT["ACID"]
    if has("METAL", "BELL", "GONG", "STEEL", "CHROME", "CLANG", "FM"): tags |= TAG_BIT["METALLIC"]
    if has("LOFI", "LO-FI", "DUSTY", "VHS", "TAPE", "VINYL", "BIT", "8-BIT", "GRIT"): tags |= TAG_BIT["LO-FI"]
    if has("EVOLV", "MORPH", "SWEEP", "DRIFT", "SHIFT", "MOTION", "SCAN"): tags |= TAG_BIT["EVOLVING"]
    if has("AGGR", "BRUTAL", "DIST", "FUZZ", "GRIME", "HARD", "SCREAM", "OVERDRIVE", "ROCK", "METAL"): tags |= TAG_BIT["AGGRESSIVE"]
    if has("SOFT", "GENTLE", "MELLOW", "CALM", "DREAM", "WHISPER", "DELICATE"): tags |= TAG_BIT["SOFT"]
    if has("MONO"): tags |= TAG_BIT["MONO"]
    if has("POLY", "CHORD", "STAB"): tags |= TAG_BIT["POLY"]
    if has("CHORD"): tags |= TAG_BIT["CHORD"]
    if has("MPE", "EXPR"): tags |= TAG_BIT["MPE"]
    if has("VINTAGE", "70S", "80S", "CLASSIC", "RETRO", "OLD"): tags |= TAG_BIT["VINTAGE"]
    if has("AMBIENT", "SPACE", "COSMIC", "AURA", "SANCTUARY", "MIST"): tags |= TAG_BIT["AMBIENT"]
    if has("EXP", "ALIEN", "QUANTUM", "CHAOS", "TURING", "CELLULAR", "RULE"): tags |= TAG_BIT["EXPERIMENTAL"]
    if ct == "PLUCK" or has("PLUCK", "PICK", "PIZZ"): tags |= TAG_BIT["PLUCKY"]
    if ct == "DRUM/PERC" or has("PERC", "HIT", "STRIKE"): tags |= TAG_BIT["PERCUSSIVE"]
    if en in {"SWARM-3D", "MARE", "J-106"} or has("STEREO", "WIDE", "SPATIAL", "ORBIT"): tags |= TAG_BIT["STEREO"]
    if ct == "VOCAL" or has("VOX", "CHOIR", "VOICE"): tags |= TAG_BIT["VOCAL"]
    if has("MICRO", "GAMLAN", "GAMELAN", "SITAR", "KOTO", "RAGA", "MAQAM"): tags |= TAG_BIT["MICROTONAL"]
    if has("PUMP", "SIDECHAIN", "DUCK"): tags |= TAG_BIT["SIDECHAIN"]

    if qc:
        if qc["centroid"] < 850.0: tags |= TAG_BIT["DARK"]
        elif qc["centroid"] > 2800.0: tags |= TAG_BIT["BRIGHT"]
        else: tags |= TAG_BIT["WARM"]
        if qc["crest"] > 14.5: tags |= TAG_BIT["PERCUSSIVE"]
        if qc["flat"] > 0.14: tags |= TAG_BIT["EXPERIMENTAL"]

    return CAT_IDX[ct], SUB_IDX[sc], tags


def parse_trim_offsets() -> dict[int, tuple[int, int]]:
    s = TRIM_LUT.read_text(encoding="utf-8")
    m_off = re.search(r"UL_TRIM_OFF\[[^\]]+\]\s*=\s*\{([^}]+)\}", s, re.S)
    m_cnt = re.search(r"UL_TRIM_CNT\[[^\]]+\]\s*=\s*\{([^}]+)\}", s, re.S)
    offs = [int(x) for x in re.findall(r"-?\d+", m_off.group(1))]
    cnts = [int(x) for x in re.findall(r"-?\d+", m_cnt.group(1))]
    return {i: (offs[i], cnts[i]) for i in range(len(offs))}


def main() -> int:
    data = json.loads(CORE_CATALOG.read_text(encoding="utf-8"))
    qc_map = load_qc_features()
    trim_map = parse_trim_offsets()

    # Clean leading POLY-600 slot numbers inside catalog to match p600_bank.h (Option A)
    cleaned_n = 0
    for p in data["presets"]:
        if p.get("engine_name") == "POLY-600":
            nn = re.sub(r"^\d+\s+", "", p["name"]).strip()
            if nn and nn != p["name"]:
                p["name"] = nn
                cleaned_n += 1

    # Disambiguate exact same-engine duplicates cleanly (Option A hygiene)
    seen_eng_nm: dict[tuple[int, str], int] = {}
    dedup_n = 0
    for p in data["presets"]:
        key = (p["engine"], p["name"])
        c = seen_eng_nm.get(key, 0) + 1
        seen_eng_nm[key] = c
        if c > 1:
            suf = " II" if c == 2 else (" III" if c == 3 else f" {c}")
            p["name"] = p["name"][:29].rstrip() + suf
            dedup_n += 1

    # Classify every preset into Surge XT-style v2 taxonomy
    total_slots = max((off + cnt for off, cnt in trim_map.values()), default=len(data["presets"]))
    lut_rows: list[tuple[int, int, int]] = [(11, 53, 0)] * total_slots
    for p in data["presets"]:
        ct, sc, tm = classify(p, qc_map.get((p["engine"], p["index"])))
        p["cat_top"] = CAT_TOP[ct]
        p["subcat"] = SUBCATS[sc]
        p["tags"] = [TAG_NAMES[i] for i in range(len(TAG_NAMES)) if (tm >> i) & 1]
        p["tags_mask"] = tm
        if p["engine"] in trim_map:
            off, cnt = trim_map[p["engine"]]
            if 0 <= p["index"] < cnt:
                lut_rows[off + p["index"]] = (ct, sc, tm)

    data["schema_version"] = 2
    data["taxonomy"] = {"cat_top": CAT_TOP, "subcats": SUBCATS, "tags": TAG_NAMES}
    CORE_CATALOG.write_text(json.dumps(data, indent=2), encoding="utf-8")
    if ANDROID_CATALOG.parent.is_dir():
        shutil.copy2(CORE_CATALOG, ANDROID_CATALOG)

    lines = [
        "/* SPDX-License-Identifier: GPL-3.0-only */",
        "/* Auto-generated by tools/build_preset_taxonomy.py — Surge XT-style v2 preset taxonomy (ROM const, 0 B RAM). */",
        "#ifndef PRESET_TAXONOMY_LUT_H",
        "#define PRESET_TAXONOMY_LUT_H",
        "#include <stdint.h>",
        f"#define UL_TAX_CAT_N {len(CAT_TOP)}u",
        f"#define UL_TAX_SUB_N {len(SUBCATS)}u",
        f"#define UL_TAX_TAG_N {len(TAG_NAMES)}u",
        f"#define UL_TAX_COUNT {total_slots}u",
        "static const char *const UL_TAX_CAT_NAMES[UL_TAX_CAT_N] = {",
        "    " + ", ".join(f'"{n}"' for n in CAT_TOP),
        "};",
        "static const char *const UL_TAX_SUB_NAMES[UL_TAX_SUB_N] = {",
        "    " + ", ".join(f'"{n}"' for n in SUBCATS),
        "};",
        "static const char *const UL_TAX_TAG_NAMES[UL_TAX_TAG_N] = {",
        "    " + ", ".join(f'"{n}"' for n in TAG_NAMES),
        "};",
        "typedef struct { uint8_t cat_top; uint8_t subcat; uint32_t tags; } ul_tax_entry_t;",
        "static const ul_tax_entry_t UL_TAX_LUT[UL_TAX_COUNT] = {",
    ]
    for i in range(0, len(lut_rows), 6):
        chunk = ", ".join(f"{{{c},{s},0x{t:06x}u}}" for c, s, t in lut_rows[i:i + 6])
        lines.append(f"    {chunk},")
    lines.extend(["};", "#endif /* PRESET_TAXONOMY_LUT_H */", ""])
    OUT_LUT.write_text("\n".join(lines), encoding="utf-8")
    print(f"TAXONOMY v2 OK: presets={len(data['presets'])}, cleaned_p600={cleaned_n}, dedup={dedup_n}, lut={total_slots} rows -> {OUT_LUT}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

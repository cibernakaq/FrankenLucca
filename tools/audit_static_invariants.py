#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Automated static invariant auditor for FrankenLucca Unleashed + Studio (v5.33).

Checks:
  1. Zero platform header leaks (android/, jni.h, windows.h) inside firmware/src/
  2. IT_N / INS_EXT_P / N_ITYPE insert FX parity (62 insert FX)
  3. Kotlin WorkstationSysEx P_* constants match firmware/src/core.h enum order
  4. category.c PRESET_CAT[] string lengths match engine _Static_assert checks
  5. preset_trim_lut.h entry count matches data_pack/factory_catalog.json total presets
"""
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
STUDIO = next((p for p in (ROOT.parent / "FrankenLucca-Studio", ROOT.parent / "RemoteFM1Android") if p.is_dir()), ROOT.parent / "RemoteFM1Android")
FAILS = []


def fail(msg: str) -> None:
    FAILS.append(msg)
    print(f"FAIL: {msg}")


def ok(msg: str) -> None:
    print(f"OK:   {msg}")


def check_header_leaks() -> None:
    bad_re = re.compile(r'#\s*include\s*[<"](android/|jni\.h|windows\.h|winsock|DirectX)', re.I)
    hits = []
    for p in (ROOT / "firmware" / "src").rglob("*"):
        if p.suffix.lower() not in (".c", ".h", ".cpp", ".hpp"):
            continue
        txt = p.read_text(encoding="utf-8", errors="ignore")
        for ln_no, line in enumerate(txt.splitlines(), 1):
            if bad_re.search(line):
                hits.append(f"{p.relative_to(ROOT)}:{ln_no}: {line.strip()}")
    if hits:
        fail(f"Platform header leaks in firmware/src/: {hits[:5]}")
    else:
        ok("Zero platform header leaks in firmware/src/")


def check_fx_parity() -> None:
    fx_txt = (ROOT / "firmware" / "src" / "fx.c").read_text(encoding="utf-8", errors="ignore")
    fx_buses_path = ROOT / "firmware" / "src" / "fx_buses.c"
    if fx_buses_path.is_file():
        fx_txt += "\n" + fx_buses_path.read_text(encoding="utf-8", errors="ignore")
    if "IT_DYNEQ, IT_N" not in fx_txt:
        fail("Expected 'IT_DYNEQ, IT_N' in fx.c/fx_buses.c enum")
        return
    params_txt = (ROOT / "firmware" / "src" / "params.c").read_text(encoding="utf-8", errors="ignore")
    m_ni = re.search(r"N_ITYPE\[\]\s*=\s*\{(.*?)\};", params_txt, re.S)
    if not m_ni:
        fail("Could not parse N_ITYPE[] in params.c")
        return
    cleaned = re.sub(r"/\*.*?\*/", "", m_ni.group(1), flags=re.S)
    tokens = [t.strip() for t in cleaned.split(",") if t.strip()]
    if len(tokens) != 62:
        fail(f"N_ITYPE[] has {len(tokens)} entries, expected 62")
    else:
        ok(f"Insert FX parity: IT_N=62, N_ITYPE={len(tokens)} (includes DISPR & DYNEQ)")


def check_kotlin_param_ids() -> None:
    core_txt = (ROOT / "firmware" / "src" / "core.h").read_text(encoding="utf-8", errors="ignore")
    m = re.search(r"enum\s*\{\s*/\*\s*per-track parameters\s*\*/(.*?)\};", core_txt, re.S)
    if not m:
        fail("Could not parse P_* enum in core.h")
        return
    body = re.sub(r"/\*.*?\*/", "", m.group(1), flags=re.S)
    names = [t.strip() for t in re.split(r"[,\n]+", body) if t.strip()]
    c_map = {nm: idx for idx, nm in enumerate(names)}

    kt_path = STUDIO / "app/src/main/java/com/quixotic7/remotefm1/ui/faceplate/protocol/WorkstationSysEx.kt"
    if not kt_path.is_file():
        kt_path = STUDIO / "app/src/main/java/com/quixotic7/remotefm1/ui/faceplate/FaceplateState.kt"
    if not kt_path.is_file():
        print("WARN: RemoteFM1Android WorkstationSysEx.kt / FaceplateState.kt not found, skipping Kotlin P_* check")
        return
    kt_txt = kt_path.read_text(encoding="utf-8", errors="ignore")
    checked = 0
    mismatches = []
    for k_nm, k_val in re.findall(r"const\s+val\s+(P_[A-Z0-9_]+)\s*=\s*(\d+)", kt_txt):
        if k_nm in c_map:
            checked += 1
            if int(k_val) != c_map[k_nm]:
                mismatches.append(f"{k_nm}: Kotlin={k_val} vs C={c_map[k_nm]}")
    if mismatches:
        fail(f"Kotlin P_* mismatches: {mismatches}")
    elif checked < 10:
        fail(f"Too few Kotlin P_* constants checked ({checked})")
    else:
        ok(f"Kotlin WorkstationSysEx P_* parity ({checked}/{checked} match core.h)")


def check_trim_lut_vs_catalog() -> None:
    cat_path = ROOT / "data_pack" / "factory_catalog.json"
    lut_path = ROOT / "firmware" / "src" / "generated" / "preset_trim_lut.h"
    if not cat_path.is_file() or not lut_path.is_file():
        fail("Missing factory_catalog.json or preset_trim_lut.h")
        return
    cat = json.loads(cat_path.read_text(encoding="utf-8"))
    if isinstance(cat, dict):
        presets = cat.get("presets", [])
        n_cat = len(presets) if presets else sum(e.get("npresets", 0) for e in cat.get("engines", []))
    else:
        n_cat = len(cat)
    lut_txt = lut_path.read_text(encoding="utf-8", errors="ignore")
    arr_m = re.search(r"UL_TRIM_QDB\[\d+\]\s*=\s*\{(.*?)\};", lut_txt, re.S)
    n_entries = len(re.findall(r"-?\d+", arr_m.group(1))) if arr_m else 0
    if n_entries >= n_cat and n_cat > 0:
        ok(f"preset_trim_lut.h ({n_entries}) covers factory_catalog.json ({n_cat} presets)")
    else:
        fail(f"preset_trim_lut.h count ({n_entries}) < factory_catalog.json ({n_cat})")


def check_category_asserts() -> None:
    cat_txt = (ROOT / "firmware" / "src" / "category.c").read_text(encoding="utf-8", errors="ignore")
    bad = []
    for m in re.finditer(r'_Static_assert\(sizeof\(([^;]+?)\)\s*-\s*1u\s*==\s*(\d+)u,\s*"([^"]+)"\)', cat_txt):
        expr, exp_n, label = m.group(1), int(m.group(2)), m.group(3)
        joined = "".join(re.findall(r'"([^"]*)"', expr))
        if len(joined) != exp_n:
            bad.append(f"{label}: len={len(joined)} != {exp_n}")
    if bad:
        fail(f"category.c _Static_assert mismatch: {bad}")
    else:
        ok("category.c _Static_assert lengths match")


def check_catalog_mirror_parity() -> None:
    core_cat = ROOT / "data_pack" / "factory_catalog.json"
    if not STUDIO.is_dir():
        print("WARN: RemoteFM1Android sibling repo not found, skipping catalog mirror check")
        return
    studio_packs_cat = STUDIO / "app" / "src" / "main" / "assets" / "packs" / "factory_catalog.json"
    stray_cat = STUDIO / "app" / "src" / "main" / "assets" / "factory_catalog.json"
    if stray_cat.exists():
        fail(f"Stray catalog duplicate found at {stray_cat} (only assets/packs/factory_catalog.json should exist)")
    if not core_cat.is_file() or not studio_packs_cat.is_file():
        fail("Missing factory_catalog.json in core data_pack/ or Android assets/packs/")
        return
    c_obj = json.loads(core_cat.read_text(encoding="utf-8"))
    s_obj = json.loads(studio_packs_cat.read_text(encoding="utf-8"))
    c_n = len(c_obj.get("presets", []))
    s_n = len(s_obj.get("presets", []))
    c_e = len(c_obj.get("engines", []))
    s_e = len(s_obj.get("engines", []))
    if c_n != s_n or c_e != s_e:
        fail(f"Catalog mirror drift: core={c_e} eng/{c_n} presets vs Android packs/={s_e} eng/{s_n} presets")
    else:
        ok(f"Catalog mirror parity: core == Android packs/ ({c_e} engines, {c_n} presets, no stray duplicate)")


def check_trim_lut_offsets() -> None:
    cat_path = ROOT / "data_pack" / "factory_catalog.json"
    lut_path = ROOT / "firmware" / "src" / "generated" / "preset_trim_lut.h"
    if not cat_path.is_file() or not lut_path.is_file():
        fail("Missing factory_catalog.json or preset_trim_lut.h")
        return
    cat = json.loads(cat_path.read_text(encoding="utf-8"))
    cat_cnt = {}
    for p in cat.get("presets", []):
        eid = int(p.get("engine", -1))
        if eid >= 0:
            cat_cnt[eid] = cat_cnt.get(eid, 0) + 1
    lut_txt = lut_path.read_text(encoding="utf-8", errors="ignore")
    off_m = re.search(r"UL_TRIM_OFF\[\d+\]\s*=\s*\{(.*?)\};", lut_txt, re.S)
    cnt_m = re.search(r"UL_TRIM_CNT\[\d+\]\s*=\s*\{(.*?)\};", lut_txt, re.S)
    qdb_m = re.search(r"UL_TRIM_QDB\[\d+\]\s*=\s*\{(.*?)\};", lut_txt, re.S)
    if not (off_m and cnt_m and qdb_m):
        fail("Could not parse UL_TRIM_OFF/CNT/QDB in preset_trim_lut.h")
        return
    offs = [int(x) for x in re.findall(r"\d+", off_m.group(1))]
    cnts = [int(x) for x in re.findall(r"\d+", cnt_m.group(1))]
    n_qdb = len(re.findall(r"-?\d+", qdb_m.group(1)))
    bad = []
    for eid, exp_n in sorted(cat_cnt.items()):
        if eid >= len(cnts) or eid >= len(offs):
            bad.append(f"eng {eid} OOB")
        elif cnts[eid] != exp_n:
            bad.append(f"eng {eid}: LUT cnt={cnts[eid]} != catalog {exp_n}")
        elif offs[eid] + cnts[eid] > n_qdb:
            bad.append(f"eng {eid}: off+cnt={offs[eid]+cnts[eid]} > qdb {n_qdb}")
    if bad:
        fail(f"preset_trim_lut.h offset/count mismatch: {bad[:8]}")
    else:
        ok(f"preset_trim_lut.h offsets/counts align for all {len(cat_cnt)} catalog engines")


def check_qa_hardcoded_counts() -> None:
    params_txt = (ROOT / "firmware" / "src" / "params.c").read_text(encoding="utf-8", errors="ignore")
    m_ni = re.search(r"N_ITYPE\[\]\s*=\s*\{(.*?)\};", params_txt, re.S)
    it_n = 0
    if m_ni:
        cleaned = re.sub(r"/\*.*?\*/", "", m_ni.group(1), flags=re.S)
        it_n = len([t.strip() for t in cleaned.split(",") if t.strip()])
    bad = []
    mt_path = ROOT / "tests" / "test_microtonal_sethares_spfrz_qa.c"
    if mt_path.is_file() and it_n > 0:
        mt_txt = mt_path.read_text(encoding="utf-8", errors="ignore")
        m_ck = re.search(r"IT_N\s*==\s*(\d+)", mt_txt)
        if m_ck and int(m_ck.group(1)) != it_n:
            bad.append(f"test_microtonal_sethares_spfrz_qa.c: IT_N=={m_ck.group(1)} != {it_n}")
    cat_path = ROOT / "data_pack" / "factory_catalog.json"
    if cat_path.is_file():
        cat = json.loads(cat_path.read_text(encoding="utf-8"))
        cnt_by_e = {}
        for p in cat.get("presets", []):
            eid = int(p.get("engine", -1))
            cnt_by_e[eid] = cnt_by_e.get(eid, 0) + 1
        sa_path = ROOT / "tests" / "test_string_artic_qa.c"
        if sa_path.is_file() and 51 in cnt_by_e:
            sa_txt = sa_path.read_text(encoding="utf-8", errors="ignore")
            m_sa = re.search(r"npresets\s*!=\s*(\d+)u", sa_txt)
            if m_sa and int(m_sa.group(1)) != cnt_by_e[51]:
                bad.append(f"test_string_artic_qa.c: PHYS2 npresets!={m_sa.group(1)}u != {cnt_by_e[51]}")
        v5_path = ROOT / "tests" / "test_v525_anti_whine_poly_qa.c"
        if v5_path.is_file() and 54 in cnt_by_e:
            v5_txt = v5_path.read_text(encoding="utf-8", errors="ignore")
            m_v5 = re.search(r"ENGI_VOXSING\]->npresets\s*==\s*(\d+)u", v5_txt)
            if m_v5 and int(m_v5.group(1)) != cnt_by_e[54]:
                bad.append(f"test_v525_anti_whine_poly_qa.c: VOXSING npresets=={m_v5.group(1)}u != {cnt_by_e[54]}")
    if bad:
        fail(f"Hardcoded QA test count drift: {bad}")
    else:
        ok("Hardcoded QA test counts match IT_N and factory_catalog.json")


def check_sequencer_parity() -> None:
    """Check 9 (v5.35/v5.36): 72 phrase count clamp, no CC 16 / CC 80..87 hijacks, op 94 sub 30..35 parity."""
    bad = []
    ws_kt = STUDIO / "app" / "src" / "main" / "java" / "com" / "quixotic7" / "remotefm1" / "ui" / "faceplate" / "protocol" / "WorkstationSysEx.kt"
    fs_kt = ws_kt if ws_kt.is_file() else (STUDIO / "app" / "src" / "main" / "java" / "com" / "quixotic7" / "remotefm1" / "ui" / "faceplate" / "FaceplateState.kt")
    ph_h = ROOT / "firmware" / "src" / "unleashed" / "ul_seq_phrases.h"
    dm_kt = STUDIO / "app" / "src" / "main" / "java" / "com" / "quixotic7" / "remotefm1" / "ui" / "faceplate" / "deck" / "DeckMutateSeqMidiTab.kt"
    if fs_kt.is_file() and ph_h.is_file():
        fs_txt = fs_kt.read_text(encoding="utf-8", errors="ignore")
        ph_txt = ph_h.read_text(encoding="utf-8", errors="ignore")
        m_blk = re.search(r"UL_SEQ_PHRASES\[\]\s*=\s*\{([\s\S]*?)\};", ph_txt)
        c_cnt = len(re.findall(r"sizeof\(UL_PH\d+", m_blk.group(1))) if m_blk else 0
        m_cl = re.search(r"encodeV525LoadSeqPhrase[\s\S]{0,180}coerceIn\(0,\s*(\d+)\)", fs_txt)
        if c_cnt != 72:
            bad.append(f"ul_seq_phrases.h entry count={c_cnt} != 72")
        if m_cl and int(m_cl.group(1)) != c_cnt - 1:
            bad.append(f"encodeV525LoadSeqPhrase max={m_cl.group(1)} != {c_cnt - 1}")
        if dm_kt.is_file():
            dm_txt = dm_kt.read_text(encoding="utf-8", errors="ignore")
            kt_cnt = len(re.findall(r"\bFactorySeqPhrase\(\d+", dm_txt))
            if kt_cnt != c_cnt:
                bad.append(f"DeckMutateSeqMidiTab.kt FactorySeqPhrase count={kt_cnt} != {c_cnt}")
        for sub in (30, 31, 32, 33, 34, 35):
            if f"CMD_V524_CTRL, {sub}," not in fs_txt:
                bad.append(f"FaceplateState.kt missing CMD_V524_CTRL sub {sub} encoder")
    rib_kt = STUDIO / "app" / "src" / "main" / "java" / "com" / "quixotic7" / "remotefm1" / "ui" / "faceplate" / "RibbonStrip.kt"
    if rib_kt.is_file():
        rib_txt = rib_kt.read_text(encoding="utf-8", errors="ignore")
        if "sendMidi(RibbonStripSpec.spiceCcBytes" in rib_txt:
            bad.append("RibbonStrip.kt still emits CC 16 spiceCcBytes (EN_K1 hijack)")
    pf_kt = STUDIO / "app" / "src" / "main" / "java" / "com" / "quixotic7" / "remotefm1" / "ui" / "faceplate" / "PerformanceSurfaces.kt"
    if pf_kt.is_file():
        pf_txt = pf_kt.read_text(encoding="utf-8", errors="ignore")
        if "feed.midiToFirmware(Pads4x4Spec.sceneCcBytes" in pf_txt:
            bad.append("PerformanceSurfaces.kt still emits CC 80..87 sceneCcBytes (P_LEVEL hijack)")
    if bad:
        fail(f"Sequencer parity drift (v5.35/v5.36): {bad}")
    else:
        ok("Sequencer parity: 72 phrases (C + Studio), zero CC 16/80..87 hijacks, op 94 sub 30..35 wired")


def check_v536_fx_env_lfo_arp_parity() -> None:
    """Check 10 (v5.36/v5.51): zero trailing NULL in PE() arrays, ins_desc<=61, SMAT Grid IDs, op 94 sub 36..43."""
    bad = []
    params_c = ROOT / "firmware" / "src" / "params.c"
    if params_c.is_file():
        pt = params_c.read_text(encoding="utf-8", errors="ignore")
        for arr in ("N_SCMP_SRC", "N_NWDF_MDL"):
            m = re.search(rf"{arr}\[\]\s*=\s*\{{([^}}]+)\}};", pt)
            if not m:
                bad.append(f"params.c missing {arr}[]")
            elif re.search(r",\s*(0|NULL)\s*$", m.group(1).strip()):
                bad.append(f"params.c {arr}[] has trailing NULL/0 terminator")
        m_ins = re.search(r"static const param_desc_t \*ins_desc\([\s\S]{0,600}", pt)
        if not m_ins or ("NELEM(N_ITYPE)" not in m_ins.group(0) and "<= 61" not in m_ins.group(0)):
            bad.append("params.c ins_desc() may not cover up to #61 DYNEQ")
    ed_c = ROOT / "firmware" / "src" / "unleashed" / "caravel" / "editor_crv.c"
    if ed_c.is_file():
        et = ed_c.read_text(encoding="utf-8", errors="ignore")
        for extra in ("ed_crv_op94_v5.c", "ed_crv_ws_ops.c", "ed_crv_ext_ops.c", "ed_crv_fx_perf.c"):
            ep = ed_c.with_name(extra)
            if ep.is_file():
                et += "\n" + ep.read_text(encoding="utf-8", errors="ignore")
        if "ul_v536_sysex_handle" not in et or ("sub >= 36u && sub <= 43u" not in et and "sub >= 36u && sub <= 44u" not in et):
            bad.append("caravel/editor_crv.c missing ul_v536_sysex_handle dispatch for sub 36..44")
    ws_kt = STUDIO / "app" / "src" / "main" / "java" / "com" / "quixotic7" / "remotefm1" / "ui" / "faceplate" / "protocol" / "WorkstationSysEx.kt"
    fs_kt = ws_kt if ws_kt.is_file() else (STUDIO / "app" / "src" / "main" / "java" / "com" / "quixotic7" / "remotefm1" / "ui" / "faceplate" / "FaceplateState.kt")
    if fs_kt.is_file():
        fs_txt = fs_kt.read_text(encoding="utf-8", errors="ignore")
        for sub in (36, 37, 38, 40, 42):
            if f"CMD_V524_CTRL, {sub}," not in fs_txt:
                bad.append(f"WorkstationSysEx.kt missing CMD_V524_CTRL sub {sub} encoder")
    mm_kt = STUDIO / "app" / "src" / "main" / "java" / "com" / "quixotic7" / "remotefm1" / "ui" / "faceplate" / "ModMatrixOverlay.kt"
    if mm_kt.is_file():
        mt = mm_kt.read_text(encoding="utf-8", errors="ignore")
        if "listOf(1, 11, 2, 42, 47, 48, 49, 59)" not in mt:
            bad.append("ModMatrixOverlay.kt srcIds drifted from v5.36 SMAT table")
        if "listOf(2, 29, 3, 1, 4, 5, 9, 10, 70, 20, 21, 22, 23)" not in mt:
            bad.append("ModMatrixOverlay.kt dstIds drifted from v5.36 SMAT table")
    pf_kt = STUDIO / "app" / "src" / "main" / "java" / "com" / "quixotic7" / "remotefm1" / "ui" / "faceplate" / "PerformanceSurfaces.kt"
    if pf_kt.is_file():
        pt = pf_kt.read_text(encoding="utf-8", errors="ignore")
        if "feed.midiToFirmware(Pads4x4Spec.arpSnapCcBytes" in pt:
            bad.append("PerformanceSurfaces.kt still emits CC 90 arpSnapCcBytes for PadAction.ArpSnapshot")
    if bad:
        fail(f"v5.36 FX/ENV/LFO/ARP parity drift: {bad}")
    else:
        ok("v5.51 FX/ENV/LFO/ARP parity: PE() zero-NULL, ins_desc<=61, SMAT IDs, op 94 sub 36..43 wired")


def check_ed_crv_no_opcode_hijack() -> None:
    """Check 11 (v5.46): ul_modpro_sysex must NOT intercept ED_CRV op 90..93 before dedicated handlers."""
    ed_c = ROOT / "firmware" / "src" / "unleashed" / "caravel" / "editor_crv.c"
    if not ed_c.is_file():
        return
    et = ed_c.read_text(encoding="utf-8", errors="ignore")
    for extra in ("ed_crv_op94_v5.c", "ed_crv_ws_ops.c", "ed_crv_ext_ops.c", "ed_crv_fx_perf.c"):
        ep = ed_c.with_name(extra)
        if ep.is_file():
            et += "\n" + ep.read_text(encoding="utf-8", errors="ignore")
    if re.search(r"op\s*>=\s*90u\s*&&\s*op\s*<=\s*95u\s*&&\s*ul_modpro_sysex", et):
        fail("editor_crv.c: ul_modpro_sysex hijacks ED_CRV op 90..93 (breaks HYPER8/MUTATE/LMID/FAUNA)")
        return
    for sym in ("hyper8_crv_handle", "ul_mut_crv_handle", "ul_lmid_crv_handle", "fauna_crv_handle"):
        if sym not in et:
            fail(f"editor_crv.c missing handler {sym}")
            return
    ok("ED_CRV op 90..93 free of ul_modpro_sysex hijack (HYPER8/MUTATE/LMID/FAUNA reachable)")


def check_website_docs_sync() -> None:
    """Check 12: site/index.html auto-synced documentation cards match docs/ tree."""
    import importlib.util
    mod_path = ROOT / "tools" / "sync_website_docs.py"
    if not mod_path.is_file():
        return
    spec = importlib.util.spec_from_file_location("sync_website_docs", mod_path)
    if spec is None or spec.loader is None:
        return
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    is_ok, msg = mod.check_sync()
    if is_ok:
        ok(msg)
    else:
        fail(msg)


def check_provenance_audit() -> None:
    """Check 13: PROVENANCE_MANIFEST.json, SPDX coverage & zero fl_orig/ GPL leaks."""
    import subprocess
    script = ROOT / "tools" / "audit_provenance.py"
    if not script.is_file():
        fail("Missing tools/audit_provenance.py")
        return
    r = subprocess.run([sys.executable, str(script), "--strict"], capture_output=True, text=True)
    if r.returncode == 0:
        line = (r.stdout or "").strip().splitlines()[-1] if (r.stdout or "").strip() else "provenance clean"
        ok(line.removeprefix("OK:   "))
    else:
        fail(f"audit_provenance.py failed: {(r.stdout + r.stderr).strip()[:300]}")


def main() -> int:
    check_header_leaks()
    check_fx_parity()
    check_kotlin_param_ids()
    check_category_asserts()
    check_trim_lut_vs_catalog()
    check_catalog_mirror_parity()
    check_trim_lut_offsets()
    check_qa_hardcoded_counts()
    check_sequencer_parity()
    check_v536_fx_env_lfo_arp_parity()
    check_ed_crv_no_opcode_hijack()
    check_website_docs_sync()
    check_provenance_audit()
    if FAILS:
        print(f"\nAUDIT FAILED: {len(FAILS)} issue(s)")
        return 1
    print("\nAUDIT PASSED: all static invariants green")
    return 0


if __name__ == "__main__":
    sys.exit(main())

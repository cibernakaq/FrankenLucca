# FrankenLucca Unleashed `v5.62` (Maintenance LTS) — Release Notes

**Release Pairing:** `FrankenLucca Unleashed v5.62` + `FrankenLucca Studio 5.5.17` (`versionCode = 88`)  
**Lifecycle Status:** **V1 Maintenance LTS** (bug fixes, security/CI upkeep, and optional surgical backports only; new clean-room architecture and Hexagon NPU work moves to future V2).

---

## Highlights

### 1. Expanded CI Sanitizers (`ASan + UBSan` `3 → 5` Suites)
- **Restored `tests/test_f12_ulp3_roundtrip.c`:** Updated canonical alias assertion (`ENGI_FMX` → `ENGI_HYPER8`) and added it to `.github/workflows/ci.yml` (`linux-x64-asan-ubsan`).
- **Restored `tests/test_midi_file_smf.c`:** Replaced stale manual UI/MI stubs with the current unity UI include chain and linked `libmi_dsp.a`, adding full Standard MIDI File parsing/export coverage to `ASan + UBSan` CI.

### 2. Deep Documentation Overhaul, Tutorial 40 & Website Sync
- Added **[Tutorial 40 — Live Performance Quad, `JUMP`, `PROBE SILICON` & V1 Maintenance LTS Stack](tutorials/40_live_performance_quad_quick_jump_silicon_probe_and_lts_guide.md)**.
- Updated **`docs/ROADMAP.md`** (10-Pillar Scorecard refreshed to `v5.62 / 5.5.17 LTS` + formal Maintenance LTS banner), **`docs/ARCHITECTURE_QUALITY_AUDIT_AND_CLEANROOM_BLUEPRINT.md`** (added post-Wave 1/2 Scorecard `Section 1b`), **`docs/MANUAL.md`**, **`docs/WORKSTATION-MANUAL.md`**, **`README.md`**, academic reference headers, and **`site/index.html`** (auto-synced via `tools/sync_website_docs.py`).
- Refreshed the `5`-flyer `1080×1350` promotional batch for `v5.62 / 5.5.17 LTS`.

### 3. DAW & Cross-Platform Version Parity
- Synchronized `versions.lock.json`, `FELUCCA_VERSION` (`"v5.62"`), `daw/CMakeLists.txt` (`5.62.0`), `fl_vst3.cpp` (`5.62.0`), `fl_clap.c` (`5.62.0`), and `about_meta.h`.

---

## Verified Baseline Summary (`v5.62` LTS)
- **73 consolidated engines (`97` total)** · **3,473 calibrated ALL-CAPS EN presets** (+ `641` Surge Base) · **61 active insert FX (`62` slots)** · **40 `GEN LAB PRO` engines** · **`TESSERA ARCHITECT` (`15×4`, `32` cords)** · **`FL-GEN-EDIT`** · **187 LCD pages (`159` `GR_*`)**.
- **`--profile diversity`:** `73/73 OK`, `near_dup_pairs = 0`.
- **`--profile clarity`:** `73/73 flagged = 0`, `OVERDRIVE_UNINTENDED = 0`.
- **`--profile dsp`:** `28/28 PASS`, `0/73` loudness regressions.
- **`--profile seq-full`:** `9/9 PASS` (`test_seq_master_battery_qa` `29/29`).
- **Paired Android Release:** [FrankenLucca Studio `5.5.17` (`code = 88`, `0` lint errors, `~22.2 MB` R8 APK)](https://github.com/cibernakaq/FrankenLucca-Studio/releases/tag/v5.5.17).

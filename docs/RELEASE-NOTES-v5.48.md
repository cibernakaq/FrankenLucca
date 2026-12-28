# FrankenLucca Unleashed `v5.48` — Release Notes

**Paired Host:** FrankenLucca Studio **`5.4.9`** (`versionCode = 70`) · **Date:** December 28, 2026

This flagship parity milestone upgrades the native `800×600` `HOME` workstation to an **8-control two-row flagship surface**, unlocks **14 new native `800×600` LCD engine parity pages (`184` pages / `156` `GR_*`)**, adds **9-ch `HOA2` Ambisonics DAW auxiliary buses**, finishes **end-to-end `ADDITIVE-512`**, delivers **aligned 16D `MOSAIC` perceptual cosine k-NN**, and fixes real stereo/dispatch/reset bugs—all with **zero unintended audio shifts across all 73 engines (`3,540` presets)**.

---

## Highlights

### 1. Flagship `HOME` 8-Control Surface & Universal `CORE PAGES`
- **Three `HOME` Knob Modes (`ED_CRV op 112 sub 8`):** **`8 ENG`** default (`P_E0..P_E7`), **`4+4`** (`E1–E4` + `ATK/REL/DIST/REV`), and **`MIX`** (`E1–E4` + `T1–T4 LEVEL`).
- **Top-right quick bar:** Instant draggable **`LVL`**, **`REL`**, and **`REV`** cards plus 1-tap mode toggle pill.
- **Tap-to-cycle `HOME` Scope:** **`SCOPE` → `FFT` (24-bar real-time spectrum) → `3D`**.
- **Universal Page Introspection (`ED_CRV op 112 sub 9/10/11`):** Exposes every visible `FAM_EDIT` page and its 4 slots to Android Studio's `CORE PAGES` drawer.

### 2. Full Engine Parity, Tier-2 Expansions & 14 New `800×600` LCD Pages
- **Unlocked hidden DSP structs:**
  - `#17 WSEQ` (`USR1–USR4`, `sync_div`, length, step editor — `op 94 sub 64`, `.f12` `WSEQ`).
  - `#13 SLICE` (per-slice pitch/gain/rev/choke, Time-Lock, Lazy Chop — `op 37 sub 6/7`, `.f12` `SLCF`).
  - `#57 SEEDS` (4 waypoints, auto trajectory, seed envelope & spread — `op 94 sub 65`, `.f12` `SEED`).
  - `#22 VECTOR` (4-stage editable XY envelope — `op 94 sub 66`, `.f12` `VEC4`).
- **Tier-2 Expansions (bit-identical factory presets via `custom_en = 0`):**
  - **`#7 TONEWHEEL`:** 9 individual Hammond drawbars (`16'..1'`), C/V scanner override, and Leslie mic distance (`op 94 sub 67`, `.f12` `B3CW`).
  - **`#75 SUBHARM`:** 4 independent integer dividers (`1..16`) + levels (`op 94 sub 68`, `.f12` `SHDV`).
- **`ADDITIVE-512` Full Integration:** 32 track-isolated voices (`8×4`), full parameter shaping & pitch modulation, native `GR_ADD_PRO` LCD page, and `.f12` `ADD5`.
- **14 New Native `800×600` LCD Pages (`ul_v548_parity_ui.c`):** `GR_WSEQ_USR`, `GR_SLICE_PRO`, `GR_SEEDS_PRO`, `GR_VEC_ENV`, `GR_B3_BARS`, `GR_SUBH_DIV`, `GR_SURGE_SCN`, `GR_VOX_SATB`, `GR_MODX_PB`, `GR_FAUNA_EXT`, `GR_VTL_WARPB`, `GR_MRD_TRAJ`, `GR_J106_PRO`, `GR_GTR_ARTIC`.
- **`WaveScan` (`op 94 sub 46`):** Added `mode = 2` GET and backwards-compatible 15-byte extended reply (`enabled`, `pos`, `mod_amt`, `target`, `slots[0..7]`).

### 3. Frontier DSP, Stereo Isolation & `HOA2` 9-Ch DAW Buses
- **`op 94 sub 54` Bugfix:** Fixed silent opcode drop blocking `NPU Studio Forge` WAV auto-load.
- **`FEM 3D` & `TUBE RACK` Stereo Isolation:** Split state arrays into independent L/Mid & R/Side channels; replaced fake `sinf()` bar in `GR_FEM3D` with live `mode_rms[0..15]`.
- **Ambisonics `FOA` (`4 ch`) + `HOA2` (`9 ch` ACN/SN3D):** Exact order-2 spherical harmonics (`Zotter & Frank 2019`), `FDN8` reverb projection, and real optional auxiliary buses across **`VST3`**, **`CLAP`**, and **`LV2`**.
- **`#68 MOSAIC v2` Aligned 16D Top-K:** Added `ul_mosaic_embed_topk()` (`k ≤ 6` cosine ranking with round-robin repetition guard) aligned with `MosaicEmbeddingIndexer.kt`.
- **`.f12` Reset Fix:** Properly zeroes `vec_trk_cfg` and `seeds_trk_cfg` before re-init on load.
- **`RST` After `MUTATE` Fix:** Tapping `RST` (`ED_CRV op 116 sub 0`) after `MUTATE` now escalates automatically to restore the full preset baseline (clearing mutation undo state, restoring `ARP`, and resetting `TONEWHEEL`/`SUBHARM` custom overrides); on non-mutated `HOME`, `RST` resets all 8 active controls.

### 4. Documentation & Verification
- **New Tutorials:** `34a` (`HOME` 8-Control & `CORE PAGES`), `34b` (`WaveScan` & `ADDITIVE-512`), `34c` (Deep Engine Parity), `34d` (`MOSAIC` 16D, `NPU Forge v2` & `HOA2` DAW).
- **Academic References:** Appended citations for `HOA2`, `#7 TONEWHEEL`, `#75 SUBHARM`, `MOSAIC` perceptual k-NN, and `NPU Forge v2` Rectified Flow / DiffSinger conditioning.
- **Verification:** `audit_static_invariants` `11/11` · `check_versions --target all` `4/4` · `run_qa --profile audit` `11/11` (incl. `test_v548_parity_qa 18/18`) · `quick` / `sbc` / `clarity` / `dsp` PASS (`master_qc --strict` `3,540` presets, `0` errors) · `diff_engine_audio_qa.py` **`0 / 73` flagged** (`+0.00` delta) · DAW Release **`CTest 4/4`** · WebAssembly `felucca.wasm` (`7,239,063 B`) **`emu: all ok`**.

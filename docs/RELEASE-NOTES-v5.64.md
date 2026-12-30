# FrankenLucca Unleashed `v5.64` — Release Notes

**Release Pairing:** `FrankenLucca Unleashed v5.64` + `FrankenLucca Studio 5.5.19` (`versionCode = 90`)  
**Scope:** Tier 2A Provenance & Pure C11 Kernel Isolation (`Ola R4c` FX/Seq + `13` Original Flagship Engines + `ADD512` NEON Core + `fl_orig_wdf.h`), Deep Documentation Refresh & Tutorial 41 — remaining under `GPL-3.0-only`.

## What's New

### Pure C11 Zero-GPL Isolation (`35` Functional Modules under `firmware/src/fl_orig/`)
All extracted headers carry `SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only` + `FL-Provenance: ORIGINAL_SOLO_AUTHORED`, compile cleanly under `-std=c11 -O2 -Wall -Wextra -Werror` with zero `core.h`/`dsp_float.h`/`ul_dsp_compat.h` includes, and contain zero mutable globals:

- **Math & WDF Filter Foundation:**
  - Extended `fl_orig_math.h` with `flm_db2lin`, `flm_sin_pi`, `flm_blep_after`, `flm_blep_before`, `flm_asym_tanh_adaa1`, and `flm_hiir_2x_up`.
  - Added `fl_orig_wdf.h` (`fl_nr2_ladder_tick`, `fl_nr2_diode_tick`, `fl_nr2_k35_tick`, `fl_nr2_sem_tick`, `fl_vicanek_*`, `fl_tpt_smooth_*`), converting `ul_vapro_wdf.h` into a thin forwarding shim.
- **`Ola R4c` — 5 Original FX Kernels (`firmware/src/fl_orig/fx/`):**
  - `dispr_kernel.h` (`#60 IT_DISPR`), `dyneq_kernel.h` (`#61 IT_DYNEQ`), `ebur128_tp4x_kernel.h` (BS.1770-4 / 49-tap 4× FIR TP), `tube_rack_kernel.h` (`TUBE RACK` ADAA1/2), `fem_cavity3d_kernel.h` (6 3D FEM cavities).
- **`Ola R4c` — 6 Original Sequencer Primitives (`firmware/src/fl_orig/seq/`):**
  - `aksak_kernel.h` (+ Friberg–Sundström 2002 swing), `flpat_kernel.h` (`FL-PAT v2`), `symbolic_groove_kernel.h`, `canon_kernel.h`, `chord_cond_kernel.h`, `polyrhythm_kernel.h`.
- **13 Additional Original Flagship Engines + `ADD512` NEON (`firmware/src/fl_orig/kernels/`):**
  - Wave 8: `add512_neon_kernel.h`, `#90 ADDITIVE-64`, `#89 PIANO-PM`, `#86 COLLIDE-NL`.
  - Wave 6: `#77 CHEBYSHEV`, `#75 SUBHARM`, `#79 LPC-BEND`, `#76 GENDYN`, `#78 GLISSON`, `#74 BRASS-LIP`, `#80 BYTEBEAT` (pure infix compiler + dual int/float VM, zero globals).
  - Classic Flagships: `#60 GRIMM` (voice + FDN cavern post), `#58 FRODHES` (10-mode SIMD + 2× HIIR), `#64 NOISE PRO` (optional `out_side` for `DUST3D`).
- **Thin Adapter Compatibility:** Exported `SH_DIV_RATIOS` (`eng_subharm.c`) and `bb_eval_user_vm` (`eng_bytebeat.c`) so `ui_graph.c` and `ul_v548_parity_*` remain untouched.

### Standalone Proof-of-Isolation & Audio Parity
- Expanded `tests/test_fl_orig_kernels_standalone.c` to cover all **35** modules (WDF/Vicanek, 5 FX, 6 seq, 23 engines + `ADD512`), passing `0` warnings / `0` failures under `-std=c11 -O2 -Wall -Wextra -Werror`.
- Verified **0/73** engines flagged in `diff_engine_audio_qa.py` (`build/qc_master_pre_v564.csv` → `build/qc_master_latest.csv`).

### Deep Documentation Refresh & Tutorial 41
- Added **[Tutorial 41 — Provenance Manifests, Pure C11 `fl_orig/` Kernels & Studio `protocol/` Boundary](tutorials/41_provenance_fl_orig_kernels_and_protocol_architecture.md)**.
- Deep-updated `README.md`, `docs/MANUAL.md`, `docs/WORKSTATION-MANUAL.md`, `docs/ROADMAP.md`, `docs/ARCHITECTURE_QUALITY_AUDIT_AND_CLEANROOM_BLUEPRINT.md`, and `site/index.html` (`sync_website_docs.py` verified).

### Provenance LOC Summary (`audit_provenance.py --strict --report`)
- **Core (`762` files, `390,271` LOC):** Bucket A Permissive `293` (`103,033` LOC, `26.4%`) · Bucket B Adapter on GPL `163` (`101,678` LOC, `26.1%`) · Bucket B Isolated Zero-GPL **`42` (`13,374` LOC, `3.4%`)** *(up from `16` / `5,719` / `1.5%`, **+26 files / +7,655 LOC**)* · Bucket C LGPL Optional `1` (`272` LOC, `0.1%`) · Bucket C Third-Party GPL `263` (`171,914` LOC, `44.0%`).

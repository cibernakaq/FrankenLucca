# FrankenLucca Unleashed `v5.67` — Release Notes

**Release Pairing:** `FrankenLucca Unleashed v5.67` + `FrankenLucca Studio 5.5.22` (`versionCode = 93`)  
**Scope:** Complete **Tier 2C** pure C11 kernel isolation (`100%` of original solo-authored engines isolated in `firmware/src/fl_orig/kernels/` — **`71` isolated zero-GPL Core files / `36,498` LOC, `9.2%`**), **`Ola R6`** surgical God-file modular splits (**`−4,163` LOC** out of `ui_graph.c`, `project.c`, and `fx.c`), **`#82 PLATE-2D` `do_fade` voice-steal guard**, and **`test_v539_targeted_fixes_qa` `5/5 PASS`** (closing Gate `T5_DIVERSITY` on `#94 QUANTUM`).

## What's New

### Tier 2C — 100% Original Engine Kernel Isolation (`fl_orig/`)
Isolated the final 5 remaining solo-authored synthesis engines into zero-GPL pure C11 headers under `firmware/src/fl_orig/kernels/` (`MPL-2.0 OR GPL-3.0-only`, zero Felucca globals, zero GPL includes, verified ARM64 NEON & scalar `-Werror` clean):
- **`#62 FAUNA`** → `fauna_kernel.h` (`2,276` LOC; `eng_fauna.c` `2,475 → 357` LOC)
- **`#56 VA PRO`** → `vapro_kernel.h` (`313` LOC; `ul_vapro_wdf.h` GPL kept in `eng_vapro.c` `1,215 → 1,036` LOC)
- **`#61 VITALIS`** → `vitalis_spectral_kernel.h` (`1,070` LOC; `eng_vitalis.c` `2,875 → 2,064` LOC)
- **`#50 GRNSM`** → `grnsm_kernel.h` (`834` LOC; `eng_grnsm.c` `1,018 → 618` LOC)
- **`#55 HYPER8 v2`** → `hyper8_kernel.h` (`1,997` LOC; `eng_hyper8.c` `4,033 → 2,630` LOC; `fmx_mipmap.h` isolated via callback)
- **Provenance jump:** Core `ISOLATED_ZERO_GPL` reached **`71` files / `36,498` LOC (`9.2%`)** with `0` `NO_SPDX` and `0` `fl_orig` leaks (`Core=796`, `Studio=254`).
- **Bit-exact acoustic preservation:** `diff_engine_audio_qa.py` confirmed **`0 / 73` engines flagged** and exact `+0.00 dLUFS`, `+0.0% centroid`, `+0.000 dPK` across `FAUNA`, `VA PRO`, `VITALIS`, `HYPER8`, `GRNSM`, and `PLATE-2D`.

### `Ola R6` — Surgical God-File Splits (`−4,163` LOC)
Zero-behavior-change unity-build extractions with verified `#if/#endif` balance:
- `firmware/src/ui_graph.c`: `8,826 → 6,971` LOC (**`−1,855`**) → `firmware/src/ui_graph_panels_hd.c` (`1,864` LOC)
- `firmware/src/project.c`: `4,697 → 2,969` LOC (**`−1,728`**) → `firmware/src/project_f12.c` (`1,737` LOC)
- `firmware/src/fx.c`: `3,524 → 2,944` LOC (**`−580`**) → `firmware/src/fx_buses.c` (`589` LOC)
- Updated `tools/audit_static_invariants.py` and `tools/sync_github_about.py` to scan `fx.c` + `fx_buses.c`.

### QA Polish — `test_v539_targeted_fixes_qa` `5/5 PASS` & `#82 PLATE-2D` `do_fade`
- **`#94 QUANTUM` Gate `T5_DIVERSITY` fixed:** Differentiated `20 TUNNEL BEATS` and `11 PACKET SCATTER` cleanly (`mean=1.389 >= 1.300`, **`min=0.604 >= 0.550`**; `MORPHO_CA_CELL(8)` `mean=2.393 min=1.101`).
- **`#82 PLATE-2D` `do_fade` voice-steal guard:** Added explicit `uint8_t do_fade` parameter to `fl_plate_2d_note_on()` gated on live `(v->env != 0 || v->env_out != 0)` across `plate_2d_kernel.h`, `eng_plate_2d.c`, and `test_fl_orig_kernels_standalone.c`, preventing double-fade artifacts on top of `voice_steal_fade()` (`pi=15 AMBIENT PLATE PAD` `poly-steal maxD2 = 0.0606 < 0.0650`).

## Verification (100% Desktop-Only)
- `audit_static_invariants.py`: PASS (`0` issues) · `audit_provenance.py --strict`: PASS (`0` `NO_SPDX`, `0` leaks)
- `test_v539_targeted_fixes_qa`: **`5/5 PASS`** · `test_fl_orig_kernels_standalone` (`59` modules): **PASS**
- `--profile sbc`: **`6/6 PASS`** · `--profile quick`: **`14/14 PASS`** · `--profile audit` C suites: **`16/16 PASS`**
- `--profile dsp`: **`28/28 PASS`** (`3,540` presets, `0` silent/NaN/clip/hot/quiet)
- `--profile clarity`: **`73/73` flagged=`0`** (`OVERDRIVE_UNINTENDED=0`) · `--profile diversity`: **`73/73` `low_div=0`**
- Native DAW Release (`VST3`/`CLAP`/`LV2`): **`CTest 4/4 PASS`** · WebAssembly `/demo/`: **`emu: all ok`** (`7.49 MB` wasm)

### Deep Documentation Refresh & New `Tutorial 43`
- **New [`Tutorial 43 — Complete Engine Kernel Isolation (fl_orig/), Callback Injection & Modular Core Splits`](tutorials/43_tier2c_full_engine_isolation_and_god_file_modularity.md)** covering the 5 final isolated kernels, callback/buffer injection, `Ola R6` splits, and `do_fade` voice-steal gating.
- Deep-updated [`docs/MANUAL.md`](MANUAL.md), [`docs/WORKSTATION-MANUAL.md`](WORKSTATION-MANUAL.md), [`docs/ENGINE_ACADEMIC_REFERENCES.md`](ENGINE_ACADEMIC_REFERENCES.md), [`docs/ARCHITECTURE_QUALITY_AUDIT_AND_CLEANROOM_BLUEPRINT.md`](ARCHITECTURE_QUALITY_AUDIT_AND_CLEANROOM_BLUEPRINT.md), [`Tutorial 41`](tutorials/41_provenance_fl_orig_kernels_and_protocol_architecture.md), [`Tutorial 42`](tutorials/42_core_protocol_dispatch_thin_host_and_native_provenance.md), and synced `site/index.html` via `tools/sync_website_docs.py`.

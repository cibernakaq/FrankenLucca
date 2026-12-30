# FrankenLucca Unleashed `v5.65` — Release Notes

**Release Pairing:** `FrankenLucca Unleashed v5.65` + `FrankenLucca Studio 5.5.20` (`versionCode = 91`)  
**Scope:** Bug Fixes (`#32 P5` HOME sync, `#71 TZFM-LPG` screech/clicks, `#86 COLLIDE-NL` volume/clicks), Tier 2B Pure C11 Kernel Isolation (`59` isolated `fl_orig/` modules), and `Ola R5` Core Protocol Dispatch & Thin-Host Hardening — remaining under `GPL-3.0-only`.

## What's New

### User-Reported Engine Fixes
- **`#32 P5` (`HOME` showing `0`):** Fixed bidirectional absolute parameter synchronization between `p5s_patch[tr].raw[]` and `ENG_P5_SAADET.edit[0..7]` across `eng_p5_saadet.c`, `ui_p5.c`, and `editor_p5.c` (plus legacy `.f12` all-zero guard). Verified via `test_p5_home_param_sync()` (`57/57` presets `0` fails, `+0.00 dLUFS`).
- **`#71 TZFM-LPG` (screeching & clicks):** Rewrote `flm_fold_F1_d`, `flm_fold_F2_d`, and `flm_fold_adaa2` in centered `double` precision with full 3-difference guard and double ADAA1 fallback (`fl_orig_math.h`); added clean note-on state reset, `2.0 ms` onset ramp, `96`-sample post-scaling crossfade, tighter `aa_fm` rolloff (`dt_c_1x > 0.025f`), and `dt_inst` clamping (`tzfm_lpg_kernel.h`). Result: **`sfdr_db` `31.42 → 42.39 dB` (`+10.97 dB`)**, **`imd_ratio` `0.0232 → 0.0001` (`232×` cleaner)**, `dLUFS -0.03 dB`.
- **`#86 COLLIDE-NL` (low volume & clicks):** Removed redundant velocity attenuation (`vel^3`), shortened Hann excitation pulse (`8..64`), lifted `disp_tgt` and upper-mode pickups, moved `128`-sample raised-cosine crossfade after output `tanh`, smoothed `poly_gain`/`bow_env`/`stks_env`/`wid_c` per-sample, and lowered block-step cutoff (`40 Hz`). Re-calibrated surgical trims in `preset_trim_lut.h` (mean trim **`+6.99 → +3.36 dB`**, freeing FX send headroom; `MUFFLED` `29 → 28`).
- **`#37 RINGS` (surgical peak/RMS balance):** Applied 4-entry surgical trim stabilization in `preset_trim_lut.h` (`982: -33`, `984: -11`, `988: +5`, `1029: +23`) to keep stochastic `MODAL BELL` peak within `-1.0 dBTP` headroom while keeping `#37` above the `0.08` RMS floor.

### Tier 2B Pure C11 Zero-GPL Isolation (`+24` Headers → `59` Modules under `firmware/src/fl_orig/`)
All extracted headers carry `SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only` + `FL-Provenance: ORIGINAL_SOLO_AUTHORED`, contain zero mutable globals, and pass `-std=c11 -O2 -Wall -Wextra -Werror` with zero GPL/core header leaks:
- **FX / Spatial (`4` new in `fl_orig/fx/`):** `ambi_vbap_kernel.h`, `mosaic_embed_kernel.h`, `spfrz_kernel.h`, `htune_kernel.h`.
- **Generative Sequencers (`3` new in `fl_orig/seq/`):** `seq_gen_acad_kernel.h`, `seq_gen_frontier_kernel.h`, `gen_editor_kernel.h`.
- **`16` Flagship Engines (`17` new in `fl_orig/kernels/`):** `wavelet`, `tapetron`, `plate_2d`, `phase_voc`, `pulsar`, `scanned`, `neural`, `spectra_sms`, `attractor`, `bs2` (removed stale `bs2_diode_fb` global ref from `test_v525_anti_whine_poly_qa.c`), `seeds`, `swarm_3d`, `wguide`, `voxpro`, `mosaic`, `voxsing_g2p`, and `voxsing`.
- Expanded `tests/test_fl_orig_kernels_standalone.c` to cover all **`59` modules** + continuous `ADAA2:FOLD` sweep (`0` warnings / `0` failures).

### `Ola R5` — Protocol Dispatch Table, Provenance & Thin-Host Hardening
- Extracted `ed_crv_op94_v5.c` and `ed_crv_fx_perf.c` from `editor_crv.c` and introduced `ed_crv_dispatch_fn()` (`tbl[128]`), cutting **`-763` net lines** from `editor_crv.c`.
- Added explicit `BUCKET_C_THIRD_PARTY_GPL` overrides in `PROVENANCE_MANIFEST.json` for `ul_vapro_wdf.h`, `eng_surge.c`, and `eng_hex.c`.
- Wired `SymbolicGrooveEngine.cpp` (`RemoteFM1Android`) to `fl_orig/seq/symbolic_groove_kernel.h` (`fl_sg_snap_mask()`), extended `audit_provenance.py` to scan `native/rfmcore/`, and moved `V548ParitySysEx.kt` to `ui/faceplate/protocol/`.

### Provenance LOC Summary (`audit_provenance.py --strict --report`)
- **Core (`788` files, `394,005` LOC):** Bucket A Permissive `293` (`103,083` LOC, `26.2%`) · Bucket B Adapter on GPL `160` (`86,415` LOC, `21.9%`) · Bucket B Isolated Zero-GPL **`66` (`30,003` LOC, `7.6%`)** *(up from `42` / `13,374` `3.4%` in `v5.64` — **`+24` files / `+16,629` LOC**)* · Bucket C LGPL Optional `1` (`272` LOC, `0.1%`) · Bucket C Third-Party GPL `268` (`174,232` LOC, `44.2%`).
- **Studio (`254` files incl. `native/rfmcore/`, `116,940` LOC):** Bucket A Permissive `6` (`4,650` LOC, `4.0%`) · Bucket B Adapter `55` (`28,616` LOC, `24.5%`) · Bucket B Isolated Zero-GPL **`19` (`10,950` LOC, `9.4%`)** · Bucket C GPL `174` (`72,724` LOC, `62.2%`).

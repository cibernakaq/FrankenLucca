# FrankenLucca Unleashed `v5.66` — Release Notes

**Release Pairing:** `FrankenLucca Unleashed v5.66` + `FrankenLucca Studio 5.5.21` (`versionCode = 92`)  
**Scope:** `#86 COLLIDE-NL` (`MAGNETIC SPRING` & all 37 presets) + `#71 TZFM-LPG` double-fade voice-steal click fix, signed SAV passivity, deep manual refresh (`MANUAL.md`, `WORKSTATION-MANUAL.md`, `Tutorial 23b`, `Tutorial 41`), and new **`Tutorial 42`** — remaining under `GPL-3.0-only`.

## What's New

### `#86 COLLIDE-NL` & `#71 TZFM-LPG` Click / Screech Elimination
- **Double-Fade Voice-Steal Click Fix:** `voice.c:840` calls `voice_steal_fade()` (rendering 64 samples of the old voice into `steal_buf[]` and clearing `v->env` / `v->env_out`) before calling `e->note_on()`. Both `fl_cnl_note_on()` and `fl_tzfm_note_on()` previously injected `fade_l = prev_l` (sample `+64`) unconditionally on top of `steal_buf[]`. Added an explicit `do_fade` parameter gated on live `(v->env != 0 || v->env_out != 0)` across `collide_nl_kernel.h`, `eng_collide_nl.c`, `tzfm_lpg_kernel.h`, and `eng_tzfm_lpg.c`.
- **`MAGNETIC SPRING` (`pi=28`) Diff-Note Retrigger:** **`maxD2` dropped `0.1513 → 0.0083` (`18.2×` cleaner)** with `hi_ratio = 0.0000`.
- **Musical Strike Pulse & Velocity Pickups (`collide_nl_kernel.h`):** Softened the Hann excitation pulse (`8..64` → **`18..88`** samples) and balanced velocity-derivative pickups (`0.24`/`0.22` → **`0.11`/`0.10`**) to eliminate metallic strike chirps while preserving presence and gain.
- **Signed SAV Passivity (`collide_nl_kernel.h`):** Removed erroneous `psi < 0` / `psi_self < 0` hard clamps in the Bilbao/Ducceschi Scalar Auxiliary Variable update; `psi` and `psi_self` remain signed in `[-32, 32]` and relax gently toward signed `±sqrt(2V)`.
- **Regression Gate (`test_v539_targeted_fixes_qa.c`):** Extended Gate `T3` with `MAGNETIC SPRING` rapid diff-note retrigger (`maxD2 < 0.055`) and `TZFM-LPG` poly-steal boundary (`maxD2 < 0.065`) checks.

### Deep Documentation Refresh & New `Tutorial 42`
- **New [`Tutorial 42 — Core Protocol Dispatch Table, Thin-Host Boundary & Native Provenance`](tutorials/42_core_protocol_dispatch_thin_host_and_native_provenance.md)** covering `ed_crv_dispatch_fn()` (`tbl[128]`), `ui/faceplate/protocol/` (`V548ParitySysEx.kt`), `SymbolicGrooveEngine.cpp` → `fl_sg_snap_mask()`, and unified cross-repo SPDX scanning (`native/rfmcore/`).
- Deep-updated [`docs/MANUAL.md`](MANUAL.md) (synced to `v5.66` / `5.5.21`, `59` isolated modules, `ED_CRV` dispatch table, corrected `#86 COLLIDE-NL` row with `7` topologies & `37` presets), [`Tutorial 41`](tutorials/41_provenance_fl_orig_kernels_and_protocol_architecture.md), [`Tutorial 23b`](tutorials/23b-collide-nl-nonlinear-physics.md), and [`docs/ENGINE_ACADEMIC_REFERENCES.md`](ENGINE_ACADEMIC_REFERENCES.md).
- Automatically registered `Tutorial 42` in `site/index.html` and `site/studio_docs_cache.json` via `tools/sync_website_docs.py`.

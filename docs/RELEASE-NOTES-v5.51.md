# FrankenLucca Unleashed `v5.51` — Release Notes

**Release Date:** 2026-12-28
**Paired Android Host:** [FrankenLucca Studio `5.5.2` (`versionCode = 73`)](https://github.com/cibernakaq/FrankenLucca-Studio/releases/tag/v5.5.2)

## Highlights
- **ITU-R BS.1770-4 Annex 2 49-Tap 4× Polyphase FIR True-Peak Detector & Limiter (`ul_ebur128.h` / `fx_master_ul.c`):** Replaced the legacy broken HIIR allpass stub in `ul_tp4x_sample()` with a `fl_simd.h`-vectorized 49-tap 4× Hann-windowed sinc polyphase FIR interpolator matching `third_party/libebur128`. Verified DC gain `1.0000` and worst-case `fs/4` (`+3.01 dB` inter-sample) error **`-0.041 dB`** (well within ITU-R BS.1770-4's `±0.20 dB` spec). Automatically upgrades `ul_lufs_process_stereo_f32`, `ul_mlim_step_f32`, and `ul_master_out_f32` (`saf_tp`).
- **New Insert FX `#60 IT_DISPR` — Cascaded Allpass Phase Disperser (`ul_fx_dispr.h`):** Peer-reviewed (Välimäki, Abel & Smith *JAES* 2009; Välimäki, Parker & Abel *JAES* 2010; Abel & Berners *DAFx-06*) 4–32 stage cascaded 2nd-order TDF-II allpass disperser (`FREQ` `60 Hz..8 kHz`, `PNCH` pole radius `0.25..0.94`, pure series `STAG` 4..32 with zero comb notches, `MIX`), strictly unit-magnitude (`|H(e^{jω})|=1`) with 3 ms parameter slewing.
- **New Insert FX `#61 IT_DYNEQ` — Zero-Latency 8-Band SIMD Dynamic EQ / Resonance Suppressor (`ul_fx_dyneq.h`):** Peer-reviewed (Zölzer *DAFX* 2011; Bristow-Johnson RBJ; Giannoulis, Massberg & Reiss *JAES* 2012) `2×4` `fl_simd.h` constant-Q bandpass sidechain driving a quadratic soft-knee gain computer (`T=2.5 dB`, `W=6.0 dB`, max `-12 dB` cut) and zero-latency RBJ peaking EQ biquads (`DPTH` / `FREQ` / `SHRP` / `MIX`), safe for `PARALLEL` and `M/S` topologies with exact identity bypass when idle or `DPTH=0`. Total insert FX raised to **`61` active (`62` slots incl. `IT_OFF`, `IT_N = 62`)**.
- **Linux CI `master_qc --strict` Headroom Fix (`preset_trim_lut.h`):** Surgical per-preset trims on `#39 BEADS` (`12` presets), `#94 QUANTUM P0`, `#73 TEXTURA P0`, and `#89 PIANO-PM P23` eliminating the cross-compiler `HOT_PRE_PK` (`hot_pre=3 → 0`) failure on Linux GCC/Clang CI while preserving loudness balance.
- **Academic References & Audit Updated:** Documented governing equations, primary citations, and design decisions in `docs/ENGINE_ACADEMIC_REFERENCES.md` and `docs/ENV_LFO_FX_ACADEMIC_AUDIT.md`.

## Verified Desktop QA Matrix (100% Desktop-Only Mode)
- `audit` (`12/12`), `quick` (`11/11`), `sbc` (`6/6`), `clarity` (`73/73 flagged=0`), `dsp` (`28/28`, `master_qc --strict` `hot_pre=0`), Native DAW Release (`CTest 4/4`), WebAssembly `/demo/` (`emu: all ok`), and GitHub Actions Linux CI `Core CI & ARM64 SBC Portability` verified green.
- Physical Android tablet (`OPD2514`) on-device testing remains temporarily paused while in Remote Desktop-Only Mode.

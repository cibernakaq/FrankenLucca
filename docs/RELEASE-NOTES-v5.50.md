# FrankenLucca Unleashed `v5.50` — Release Notes

**Release Date:** 2026-12-28
**Paired Android Host:** [FrankenLucca Studio `5.5.1` (`versionCode = 72`)](https://github.com/cibernakaq/FrankenLucca-Studio/releases/tag/v5.5.1)

## Highlights
- **Root-Cause Fix — Seamless Sound Switching (`SSS`) Ghost-Tail Capture (`firmware/src/ui.c`):** Added a live-voice gate before calling `ul_sss_capture_switch()` inside `apply_preset_to()`, preventing stale ring buffer audio from being captured and mixed onto the next note when switching presets on an idle/stopped track. Added `ul_sss_reset_all()` hygiene in `test_speech_engine_qa.c`, `test_v530_moog_modular_qa.c`, and `test_geno_evolve_qa.c`.
- **Full `--profile dsp` Green (`28/28 PASS`):** That single root-cause fix cleanly resolved all three pre-existing `dsp` failures without touching `#54 LYRIC-VOX`, `#96 MORPHO-RD`, or `IT_FFB914` DSP equations:
  - `IT_FFB914_914FB`: `rms=0.1209->0.0918` (`0.759×`), `simd_err=5.96e-08`, `sel_db=34.1`, `pk=0.1764`, `nan=0`, `clip=0` — **PASS**
  - `S3_FRICATIVES`: `CoG[S=5248 SH=2498 F=1283 H=1845]`, `rel_dB=[-16.8,-11.7,-10.0,-8.2]` — **PASS**
  - `G4_MRD_IMPACT_PP`: `drift20=0.131 drift127=0.343 (ratio=2.62x)`, `pp_mid=0.82`, `pp_end=0.19`, `bad=0` — **PASS**
- **Zero Loudness Regressions:** `diff_engine_audio_qa.py` (`v5.49` baseline → `v5.50`) reported **`0 / 73` flagged engines** (`+0.00 dB`, `+0.0%` delta across all 73 engines). `master_qc --strict` passed with `hot_pre=0`, `hot_lu=0`, `quiet_lu=0`, `s_sat=0`, `chord_sat=0`, `spec_bad=0`, `drywet_bad=0`, `dc_bad=0`, `nan=0`, `clip=0` (`max_pre_pk=0.6312`).
- **Roadmap & Academic References Updated:** Synced `docs/ROADMAP.md` (`Horizon 2c`) and `docs/ENGINE_ACADEMIC_REFERENCES.md` with the `v5.50` / `Studio 5.5.1` (`code = 72`) milestone and live-voice SSS gate.

## Verified Desktop QA Matrix (100% Desktop-Only Mode)
| Suite | Result | Notes |
| --- | --- | --- |
| `--profile audit` | **12/12 PASS** | Static invariants, `test_all_fx_qa`, `test_parallel_perf_qa` (`2x=40.0%`, `4x=40.1%`, `8x=32.1% RT`), `test_stress_bench_unit` (11/11), `test_v548_parity_qa`, `test_v549_flagship_qa` (27/27) |
| `--profile quick` | **11/11 PASS** | Zero header leaks, `rt_audio_safety`, `arm64_cortex_a76_neon`, `platform_ctest`, `fl_simd` native+scalar, `P5 57/57` |
| `--profile sbc` | **6/6 PASS** | `linux-arm64-sbc` + `check_versions.py` green |
| `--profile vocal` | **3/3 PASS** | `VOCAL_ACADEMIC_QA: total_failures=0` |
| `--profile speech` | **3/3 PASS** | `SPEECH_ENGINE_QA: total_failures=0` (`S1..S10`) |
| `--profile clarity` | **1/1 PASS** | `73/73` engines, `flagged=0`, `strict=0` |
| `--profile dsp` | **28/28 PASS** | `master_qc --strict` (`hot_pre=0`, `hot_lu=0`), `0/73` diff regressions vs `v5.49` |
| Native DAW Release (`VST3`/`CLAP`/`LV2`) | **CTest 4/4 PASS** | `FrankenLucca-Unleashed-v5.50-native-daw-bundle.zip` (`15,388,870 B`, 18 files) |
| WebAssembly `/demo/` | **PASS** | `felucca.wasm` (`7,238,626 B`), `emu_test.mjs`: `emu: all ok` |

> **Note:** Physical Android tablet (`OPD2514`) on-device verification is temporarily paused while the tablet is in Remote Desktop-Only Mode; all Core, DAW, Wasm, and Android JVM/APK builds were verified 100% on desktop.

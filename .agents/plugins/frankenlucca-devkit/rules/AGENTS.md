# FrankenLucca DevKit — Shared Cross-Repo Guardrails

This plugin connects both repositories around one boundary:

- **Core (`Felucca Unleashed`):** Portable C11/C++17 synthesizer brain (`67` consolidated engines / `91` total, `53` FX incl. `IT_OTT3B`, `1024`-step SEQ/Tessera/GEN LAB, presets, state). Optimized via `firmware/src/fl_simd.h` (ARM64 NEON + x86 SSE2 + scalar fallback) and `platform/fl_hal.h`.
- **Host (`RemoteFM1Android`):** Thin Kotlin/Jetpack Compose Android interface inspired by flagship hardware synths (Iridium MK2, Leviasynth, MiniFreak). Zero DSP/sequencer duplication in Kotlin.

## Unified QA Runner
Prefer `python tools/run_qa.py --profile <profile>` from `Felucca Unleashed/`:
- `quick`: header-leak check, `test_fl_simd_unit` (SIMD + scalar), `test_multicore_voice_safety`, `test_p5_noclick_release`, `platform/` CMake + CTest.
- `dsp`: all 6 mandatory audio audits (`master_qc --strict`, `rms`, `melody_poly`, `distinctness`, `noclick`, `multicore`) + `test_fl_simd_unit`.
- `bench`: per-engine CPU benchmark (`tests/test_dsp_cpu_bench.c`) writing `build/dsp_cpu_bench_latest.csv`.
- `sbc`: header-leak check, `platform/` build + CTest, and `check_versions.py --target felucca`.
- `all`: `sbc` + `dsp` + `bench`.

## Available Skills & Subagents
- Skills: `dsp-neon-engineering`, `sbc-portability-gate`, `studio-flagship-ui`, `tablet-release-deploy`, `dual-repo-release`, `promo-flyers-bilingual`.
- Subagents: `dsp-neon-architect`, `sbc-portability-auditor`, `studio-compose-designer`, `audio-qa-verifier`.

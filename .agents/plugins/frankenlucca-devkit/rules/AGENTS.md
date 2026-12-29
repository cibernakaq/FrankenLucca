# FrankenLucca DevKit — Shared Cross-Repo Guardrails

This plugin connects both repositories around one boundary:

- **Core (`Felucca Unleashed`):** Portable C11/C++17 synthesizer brain (`67` consolidated engines / `91` total, `53` FX incl. `IT_OTT3B`, `1024`-step SEQ/Tessera/GEN LAB, presets, state). Optimized via `firmware/src/fl_simd.h` (ARM64 NEON + x86 SSE2 + scalar fallback) and `platform/fl_hal.h`.
- **Host (`RemoteFM1Android`):** Thin Kotlin/Jetpack Compose Android interface inspired by flagship hardware synths (Iridium MK2, Leviasynth, MiniFreak). Zero DSP/sequencer duplication in Kotlin.
- **Plan Completeness Gate:** Always audit and verify that every item in an approved plan is implemented completely end-to-end (Core C + JNI + UI + QA + docs) before concluding; never leave silent stubs or unwired plumbing, and explicitly report any real technical blocker.
- **End-to-End DSP & UX Wiring Verification Gate:** Always verify that every new DSP and UX change is genuinely implemented end-to-end and properly connected to existing components (real audio/DSP path, live `ED_CRV` dispatch through `ed_crv_handle()`, Core `800×600` LCD, `.f12` persistence, Android Studio UI, DAW/Wasm parity, and automated QA tests — zero silent opcode drops, zero placebo UI toggles, zero hardcoded dummy inputs, and zero orphaned structs).
- **Documentation & Tutorials Gate (Ask on Significant Changes):** Whenever significant changes are implemented (new engines, FX, sequencers, workflows, UI surfaces, storage/MIDI architecture, or major refactors), **always explicitly ask the user** whether to (1) run a deep documentation update and (2) author new tutorials and/or zero-to-expert guides as needed.
- **Website Documentation Sync Rule (Mandatory):** Whenever updating the website (`site/`), adding/editing documentation (`docs/`, `docs/tutorials/`, `README.md`), or preparing a release, **always run `python tools/sync_website_docs.py`** (and verify with `python tools/sync_website_docs.py --check`) so `site/index.html` (`AUTO-SYNC` blocks) and `site/studio_docs_cache.json` stay deterministically synchronized. Never hand-edit cards inside the `AUTO-SYNC:DOCS_*` blocks (customize flagship summaries/exclusions only via `site/docs_config.json`).

## Unified QA Runner
Prefer `python tools/run_qa.py --profile <profile>` from `Felucca Unleashed/` (always start with **`audit`** — Zero-Token Bug-Hunting Gate):
- `audit`: mandatory first gate — `audit_static_invariants.py` (leaks, `IT_N`, Kotlin `P_*`, `category.c`, `preset_trim_lut.h` offsets, Android `packs/factory_catalog.json` mirror, hardcoded QA counts) + `test_all_fx_qa` + `test_parallel_perf_qa` + `test_stress_bench_unit`.
- `quick`: header-leak check, `test_fl_simd_unit` (SIMD + scalar), `test_multicore_voice_safety`, `test_p5_noclick_release`, `platform/` CMake + CTest.
- `dsp`: all 6 mandatory audio audits (`master_qc --strict` with **ITU-R BS.1770-4 Dual-Regime**, `rms`, `melody_poly`, `distinctness`, `noclick`, `multicore`) + `test_fl_simd_unit` + feature QA tests.
- `diversity`: 20-dim BS.1770-normalized MFCC + spectral objective diversity matrix (`tests/test_preset_diversity_matrix.c`) across all factory presets → `build/preset_diversity_latest.csv`.
- `clarity`: per-engine SFDR aliasing, open-filter rolloff85/tilt, THD/IMD (`tests/test_engine_clarity_distortion_qa.c`) + intent-aware preset scan (`tools/audit_audio_clarity.py`) → `build/clarity_report_latest.csv`.
- `bench`: per-engine CPU benchmark (`tests/test_dsp_cpu_bench.c`) writing `build/dsp_cpu_bench_latest.csv`.
- `sbc`: header-leak check, `platform/` build + CTest, and `check_versions.py --target felucca`.
- `all`: `sbc` + `dsp` + `diversity` + `bench`.

## DSP Conformance, Polish & References Gate
- **Academic Mathematical Verification Rule (Mandatory for New/Revised Engines):** Before coding any new synthesis engine (or revising a core model), verify against authoritative peer-reviewed academic sources (IEEE, DAFx, JASA, CMJ, AES): the mathematical model and governing equations, exact equation-to-code correspondence (signs, discretization, CFL/stability, normalization, `FS` invariance), and published follow-up improvements and critiques. *Rationale:* Without upfront verification, agents can emit erroneous equations that silently persist across iterations and distort the intended sound. Record citations, critiques, and deliberate deviations in `docs/ENGINE_ACADEMIC_REFERENCES.md`.
- Before any DSP refactor, snapshot `build/qc_master_latest.csv` and diff afterward via `python tools/diff_engine_audio_qa.py` to polish shifted engines/presets.
- Verify CFL/stability, dispersion sign, PolyBLEP/BLAMP/ADAA, and `FS` invariance; update `docs/ENGINE_ACADEMIC_REFERENCES.md` whenever an engine is added or revised.

## Available Skills & Subagents
- Skills: `dsp-neon-engineering`, `sbc-portability-gate`, `studio-flagship-ui`, `tablet-release-deploy`, `dual-repo-release`, `promo-flyers-bilingual`.
- Subagents: `dsp-neon-architect`, `sbc-portability-auditor`, `studio-compose-designer`, `audio-qa-verifier`.

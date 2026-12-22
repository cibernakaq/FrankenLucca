---
name: dsp-neon-engineering
description: >-
  Guides designing, profiling, and optimizing real-time C/C++ synthesis engines,
  filters, and FX in FrankenLucca Unleashed using portable ARM64 NEON SIMD
  (fl_simd.h) and running all mandatory audio quality, loudness, and click audits.
---

# DSP & ARM64 NEON Engineering

Use this skill whenever adding, modifying, or optimizing any engine, preset, envelope, LFO, FX, or gain path inside `firmware/src/`.

## Workflow

0. **Academic Mathematical Verification & Literature Review (Mandatory Before Coding New/Revised Engines)**
   Before writing or revising any engine's synthesis model, verify against authoritative peer-reviewed sources (IEEE, DAFx, JASA, CMJ, AES, standard textbooks):
   - The exact mathematical model and governing equations.
   - Exact **equation-to-code correspondence**: signs, discretization scheme, CFL/stability bounds, gain/energy normalization, anti-aliasing (PolyBLEP/BLAMP/ADAA), and `FS` invariance.
   - **Published improvements, refinements, and critiques** of the model from follow-up literature so known pitfalls are avoided upfront.
   - *Rationale:* Skipping this step allows AI agents to introduce subtle erroneous equations that persist across iterations and make the intended sonic character far harder to achieve.
   - Document verified primary references, critiques/improvements, and any deliberate deviations in `docs/ENGINE_ACADEMIC_REFERENCES.md`.

1. **Zero-Token Audit & Baseline Profile First**
   Run the fast deterministic audit gate (`<45 s`) and per-engine CPU benchmark before touching hot loops:
   ```powershell
   python tools/run_qa.py --profile audit
   python tools/run_qa.py --profile bench
   ```
   Review `build/dsp_cpu_bench_latest.csv` to identify the top `us/block` engines (e.g. `SURGE v2`, `HYPER8 v2`, `SEEDS`, `VITALIS`, `PHASE-VOC`, `PLATE-2D`, `SWARM-3D`).

2. **Real-Time & Portability Checklist**
   - Zero heap allocations (`malloc`/`free`/`new`/`delete`), locks, file I/O, or `printf` in audio render callbacks.
   - Zero platform headers (`<jni.h>`, `<android/*>`, `<windows.h>`) in `firmware/src/`.
   - Guard denormals at block render entry with `fl_audio_ftz_enter()` / `fl_audio_ftz_leave()`.
   - Use `FL_ALIGN16` and SoA layouts where vectorizing 4 voices/channels/oscillators.

3. **Vectorize with `firmware/src/fl_simd.h`**
   Use `fl_f32x4_t` and helpers (`fl_vload4`, `fl_vfma4`, `fl_vclamp4`, `fl_vhsum4`, `fl_vfast_tanh4`) instead of direct `<arm_neon.h>` intrinsics so the same code compiles identically on ARM64 NEON (Android + Raspberry Pi 5), x86 SSE2, and scalar fallback (`-DFL_SIMD_FORCE_SCALAR=1`).

4. **Verify SIMD Parity, Dual-Regime Loudness, Diversity & All Mandatory Audio Audits**
   Snapshot `build/qc_master_latest.csv` before editing DSP code, then run:
   ```powershell
   python tools/run_qa.py --profile dsp
   python tools/run_qa.py --profile diversity
   python tools/diff_engine_audio_qa.py
   ```
   All gates must pass with zero failures:
   - `test_fl_simd_unit` (both host SIMD and `FL_SIMD_FORCE_SCALAR=1`)
   - `test_audio_quality_master_qc --strict` — **ITU-R BS.1770-4 Dual-Regime** (Sustained `crest <= 13.5 dB`: Gated Integrated `[-17.5 .. -14.0]`, `pre_pk <= 0.57`; Transient `crest > 13.5 dB`: 400 ms `M_max` `[-17.0 .. -13.0]`, `pre_pk <= 0.65`; per-engine mean `±1.5 dB` of `-15.8 LUFS`; `sat%=0%`, `dc_bad=0`, `nan=0`, `clip=0`)
   - `test_preset_diversity_matrix` (BS.1770 pre-norm to `-16 LUFS` + 20-dim vector: 13 MFCCs + Centroid + Flatness + 4 bands + Crest/Env + ZCR → `build/preset_diversity_latest.csv`)
   - `test_all64_rms_audit` (avg RMS `~0.10–0.28`, `peak < 0.90`, `0` silent)
   - `test_all_engines_melody_poly_audit`
   - `test_all69_preset_distinctness` (`failed_engines=0`)
   - `test_all69_noclick_poly_seq` (`failed_engines=0`)
   - `test_multicore_voice_safety` (`total_failures=0`)
   - **Academic Conformance:** Verify CFL/stability, dispersion sign, PolyBLEP/BLAMP/ADAA, and `FS` invariance; update `docs/ENGINE_ACADEMIC_REFERENCES.md` whenever an engine changes.

5. **Confirm CPU Gain**
   Re-run `python tools/run_qa.py --profile bench` and compare `us/block` against the baseline CSV. If optimizing a single engine, pass `--engine <idx>` directly to `build/host/test_dsp_cpu_bench.exe`.

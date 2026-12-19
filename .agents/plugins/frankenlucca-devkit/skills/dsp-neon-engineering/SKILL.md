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

1. **Baseline & Profile First**
   Run the per-engine CPU benchmark before touching hot loops:
   ```powershell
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

4. **Verify SIMD Parity & All Mandatory Audio Audits**
   ```powershell
   python tools/run_qa.py --profile dsp
   ```
   All gates must pass with zero failures:
   - `test_fl_simd_unit` (both host SIMD and `FL_SIMD_FORCE_SCALAR=1`)
   - `test_audio_quality_master_qc --strict` (`hot_pre=0`, `quiet_lu=0`, `hot_lu=0`, `s_sat=0`, `chord_sat=0`, `spec_bad=0`, `drywet_bad=0`, `dc_bad=0`, `nan=0`, `clip=0`)
   - `test_all64_rms_audit` (avg RMS `~0.10–0.28`, `peak < 0.90`, `0` silent)
   - `test_all_engines_melody_poly_audit`
   - `test_all69_preset_distinctness` (`failed_engines=0`)
   - `test_all69_noclick_poly_seq` (`failed_engines=0`)
   - `test_multicore_voice_safety` (`total_failures=0`)

5. **Confirm CPU Gain**
   Re-run `python tools/run_qa.py --profile bench` and compare `us/block` against the baseline CSV. If optimizing a single engine, pass `--engine <idx>` directly to `build/host/test_dsp_cpu_bench.exe`.

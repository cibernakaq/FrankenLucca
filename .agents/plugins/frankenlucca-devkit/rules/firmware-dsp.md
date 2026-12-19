---
trigger: glob
globs: **/firmware/**
description: Strict C11/C++17 RT-audio, ARM64 NEON SIMD (fl_simd.h), and audio quality invariants for firmware/ DSP code.
---

# `firmware/` — Core C/C++ DSP & Real-Time Audio Rules

## Strict Real-Time Safety
- **Zero RT violations in audio render paths:** Never call `malloc`, `calloc`, `realloc`, `free`, `new`, `delete`, mutexes/locks, blocking syscalls, file I/O, or `printf` inside voice, engine, FX, or sequencer audio callbacks.
- **Denormal protection:** Wrap block render entry points on x86/ARM64 with `fl_audio_ftz_enter()` / `fl_audio_ftz_leave()` from `firmware/src/fl_simd.h`.
- **Numerical safety:** Guard divisions, `sqrt`, `log`, and filter feedback states against `NaN`/`Inf` and runaway resonance.

## ARM64 NEON & Portable SIMD
- Prefer `FL_ALIGN16` and Structure-of-Arrays (SoA) layouts for oscillator/filter hot loops.
- Use `firmware/src/fl_simd.h` (`fl_f32x4_t`, `fl_vadd4`, `fl_vfma4`, `fl_vfast_tanh4`, etc.) instead of raw `<arm_neon.h>` intrinsics. It compiles identically on ARM64 NEON (`-march=armv8-a+simd -mcpu=cortex-a76`), x86 SSE2, and scalar fallback (`FL_SIMD_FORCE_SCALAR=1`).
- Profile & iterate fast on a single engine via `python tools/run_qa.py --profile bench --engine <NAME>` and `python tools/run_qa.py --profile dsp --engine <NAME>`, then run full `python tools/run_qa.py --profile dsp` before finishing the batch.

## Forbidden Platform Headers (Hard Gate)
- **NEVER** include `<jni.h>`, `<android/...>`, or `<windows.h>` inside `firmware/src/`.

## Mandatory Audio Quality & Balance Targets
- **`test_audio_quality_master_qc --strict`**: `hot_pre=0`, `quiet_lu=0`, `hot_lu=0`, `s_sat=0`, `chord_sat=0`, `spec_bad=0`, `drywet_bad=0`, `dc_bad=0` (`< 0.005`), `nan=0`, `clip=0`; preserve classic Dry/Wet fidelity under `PRESET FX = AUTHENTIC`.
- **`test_all64_rms_audit`**: Avg engine RMS `~0.10–0.28` (none `< 0.08` or `> 0.35`), `peak < 0.90`, `0` silent/NaN/clipping.
- **`test_all_engines_melody_poly_audit`**, **`test_all69_preset_distinctness`**, **`test_all69_noclick_poly_seq`**, and **`test_multicore_voice_safety`**: `0` failures.

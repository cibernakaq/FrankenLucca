# Tutorial 44 — V1 Gold: Portable SIMD Optimization, 65/65 Isolation & Parser Fuzz CI

**Goal:** Understand how FrankenLucca Unleashed `v5.68` + Studio `5.5.23` (**V1 Gold**) cuts Top-6 engine CPU load by **`42.6%` (`1.74×`)** using portable `fl_simd.h` SIMD, proves **65 pure C11 zero-GPL modules** standalone, trims **`8,962` LOC** across four God files, and hardens file/compiler parsers with **`2,404` deterministic fuzz cases** in CI.  
**Reading time:** ~5 min · **Prerequisites:** [Tutorial 43](43_tier2c_full_engine_isolation_and_god_file_modularity.md)

---

## 1. Complete Original-Engine Isolation (`#88 MODULAR-X` & `65/65` Proof)

All solo-authored synthesis engines live behind pure C11 headers in `firmware/src/fl_orig/` (`MPL-2.0 OR GPL-3.0-only`, zero Felucca globals, zero mutable statics, zero platform headers).

- **`#88 MODULAR-X` → [`modular_x_kernel.h`](../../firmware/src/fl_orig/kernels/modular_x_kernel.h):** `767` LOC pure C11 kernel (16 patch cords, Moog 904A/904C/SVF, CP3 ADAA1 saturation, S960 sequencer, Benjolin rungler). `eng_modular_x.c` drops from `1,174 → 630` LOC with `_Static_assert` ABI parity checks (`sizeof == 80`).
- **Provenance snapshot (`audit_provenance.py --strict --report`):** Core reaches **`72` isolated zero-GPL files / `39,165` LOC (`9.8%`)** across `800` files; Studio stays at `257` files (`19` isolated / `10,953` LOC, `9.4%`), with **`0` `NO_SPDX`** and **`0` `fl_orig/` leaks**.
- **65-module standalone test:** [`tests/test_fl_orig_kernels_standalone.c`](../../tests/test_fl_orig_kernels_standalone.c) validates **65** pure C11 modules (`+FAUNA`, `VA PRO`, `VITALIS`, `GRNSM`, `HYPER8`, `MODULAR-X`) in three configurations: native host SIMD, scalar fallback (`-DFL_SIMD_FORCE_SCALAR=1`), and ARM64 NDK 29 clang (`-std=c11 -O2 -Wall -Wextra -Werror`).

---

## 2. Portable `fl_simd.h` Top-6 CPU Optimization (`1.74×` Combined)

Rather than writing target-only assembly, every optimization uses portable 4-lane vectors from `firmware/src/fl_simd.h` (compiling natively to ARM64 NEON, x86 SSE2, or clean scalar C11).

| Engine | Key Vectorization / Hoisting Change | `chord4` Before | `chord4` After | Speedup |
|---|---|---:|---:|---:|
| **`#95 PORT-HAM`** | Per-system loop specialization, hoisted reciprocals, `fl_phm_tanh4` Padé, reused bow trig | `126.81 µs` | **`42.27 µs`** | **`3.00×`** |
| **`#93 ITER-MOD`** | 4-lane oversampled sub-samples (`fl_vsin_turns4`/`fl_vexp_4`), stereo carrier sharing, cached double ADAA2 | `130.25 µs` | **`45.73 µs`** | **`2.85×`** |
| **`#85 TAPE-TRON`** | 4-lane formant SVF bank & LFO trig, geometric mallet decay recurrence, cached double ADAA1 | `130.47 µs` | **`72.79 µs`** | **`1.79×`** |
| **`#78 GLISSON`** | Dense SoA active-grain batches (`fl_simd.h`), hoisted EXP recurrence, `fl_vrsqrt4` pulsar normalization | `106.16 µs` | **`65.97 µs`** | **`1.61×`** |
| **`#83 WAVELET`** | 4-lane mother-wavelet packet synthesis (`k=0..3`), muted-band skip, mono fast-path | `124.70 µs` | **`90.67 µs`** | **`1.38×`** |
| **`#55 HYPER8`** | Zero-edge compaction, SIMD DAG pre-render for `SAW`/`SQR`/`TRI`/`PULSE`, chunked `all_pre` carrier mix | `114.97 µs` | **`103.16 µs`** | **`1.11×`** |
| **Combined Top 6** | **`32` frames @ `44.1 kHz` (`725.62 µs` RT budget)** | **`733.36 µs`** | **`420.59 µs`** | **`1.74×`** |

> **Acoustic Safety:** `diff_engine_audio_qa.py` confirms **`0 / 73` engines flagged** against the previous release (`sat% = 0.000`, `OVERDRIVE_UNINTENDED = 0`, `clarity` engine flags = `0`, `diversity` `low_div = 0`).

Only 4 chaotic double-pendulum `#95 PORT-HAM` presets (and `+0.05 dB` on `#88 MODULAR-X CHAOS FM`) diverge in exact trajectory from single-precision trig/tanh rounding — every one remains clean and strictly inside ITU-R BS.1770-4 limits.

---

## 3. Modular God-File Splits (`Ola R7`: `−8,962` LOC)

Keeping both repos readable and easy to review removes nearly 9,000 lines from the four largest UI and protocol dispatch files with zero behavior change:

- **Core (`−5,059` LOC):**
  - `editor_crv.c` (`6,504 → 2,503` LOC) → `ed_crv_ws_ops.c` (`2,329`) + `ed_crv_ext_ops.c` (`1,690`).
  - `ui_graph.c` (`6,971 → 5,913` LOC) → `ui_graph_home_hd.c` (`1,067`).
- **Android Studio (`−3,903` LOC):**
  - `SoundLabV100Panels.kt` (`3,874 → 1,121` LOC) → `SoundLabUserDspAiPanels.kt` (`1,753`) + `SoundLabMixerSurgePanels.kt` (`1,109`).
  - `WorkstationControls.kt` (`3,507 → 2,357` LOC) → `WorkstationKnobsAndRails.kt` (`1,214`).

Static invariant checks (`tools/audit_static_invariants.py`) automatically scan all extracted `ed_crv_*.c` files for opcode hijacks and parity.

---

## 4. Deterministic Parser Fuzzing (7th CI `ASan+UBSan` Suite) & DAW Warnings

User-loaded files should never crash the host or corrupt audio state. [`tests/test_parsers_fuzz_asan.c`](../../tests/test_parsers_fuzz_asan.c) runs **`2,404` deterministic fuzz cases** under `AddressSanitizer` + `UndefinedBehaviorSanitizer` on every CI push:

| Parser Surface | Fuzz Cases | What It Stresses |
|---|---:|---|
| `.f12` TLV project loader | `604` | Valid magic/CRC mutations, truncated chunks, oversized lengths |
| SMF `.mid` parse/import | `600` | Variable-length deltas, bad meta lengths, truncated tracks |
| SoundFont SF2 RIFF/`sfbk` | `400` | Malformed subchunk sizes, cyclic headers, empty zones |
| `FL-CODE` & `FL-PAT v2` compilers | `800` | Deep nesting, unbalanced delimiters, invalid opcodes |

On desktop DAW builds, [`daw/CMakeLists.txt`](../../daw/CMakeLists.txt) enables `/W3` / `-Wall -Wextra -Wno-unused-parameter -Wno-unused-function` specifically on `userdsp_wasm.cpp` while keeping warning suppression isolated to legacy `fl_daw_core.c` and third-party libraries (`mi_dsp`, `wasm3`, `mts_esp`).

---

## 5. Try It Right Now

Run these commands from `Felucca Unleashed/` to reproduce every V1 Gold check locally:

```bash
# 1. Verify 72 zero-GPL Core files, 0 NO_SPDX, and 0 fl_orig leaks
python tools/audit_provenance.py --strict --report

# 2. Verify static invariants, opcode wiring, and synced website docs
python tools/audit_static_invariants.py

# 3. Profile all 73 engines (outputs build/dsp_cpu_bench_latest.csv)
python tools/run_qa.py --profile bench

# 4. Run 65-module standalone kernel check + 2,404-case parser fuzz suite (Clang + ASan/UBSan)
clang -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -std=c11 -Wall -Wextra -Werror \
  -Ifirmware/src/fl_orig -Ifirmware/src tests/test_fl_orig_kernels_standalone.c -lm -o build/test_orig && ./build/test_orig
```

---

Prev: [43 — Complete Engine Kernel Isolation & Modular Core Splits](43_tier2c_full_engine_isolation_and_god_file_modularity.md) | [User Manual](../MANUAL.md) | [Architecture Audit & Clean-Room Blueprint](../ARCHITECTURE_QUALITY_AUDIT_AND_CLEANROOM_BLUEPRINT.md) | Next: [45 — V1 Gold Final: Single-Source UserDspWasm, Top-12 SIMD (1.71×), Ola R8 & TSan/detekt CI](45_v1_gold_final_userdsp_simd_top12_ola_r8_and_tsan_detekt_ci.md)

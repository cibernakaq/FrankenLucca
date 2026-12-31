# Tutorial 45 — V1 Gold Final: Single-Source UserDspWasm, Top-12 SIMD (1.71×), Ola R8 & TSan/detekt CI

**Goal:** Understand how FrankenLucca Unleashed `v5.69` + Studio `5.5.24` (**V1 Gold Final**) eliminates duplicate `UserDspWasm.cpp`/`wasm3` builds (`−2,568` LOC), cuts a second Top-6 engine batch by **`40.1%` (`1.67×`, cumulative Top-12 `1.71×`)**, splits **`6,791` LOC** across five large files (`Ola R8`), and adds **`TSan`** multi-core race checking plus Android **`dev.detekt 2.0`** enforcement in CI.  
**Reading time:** ~5 min · **Prerequisites:** [Tutorial 44](44_v1_gold_simd_top6_isolation_and_parser_fuzz_ci.md)

---

## 1. Single-Source `UserDspWasm` & `wasm3` Unification (`−2,568` LOC)

Rather than maintaining two separate copies of the `wasm3` runtime and `UserDspWasm` engine wrapper across Core and Android, `v5.69` / `5.5.24` compiles Core's implementation **once** and shares it across both native libraries:

- **Export macro:** [`firmware/src/unleashed/userdsp_wasm.h`](../../firmware/src/unleashed/userdsp_wasm.h) defines `FL_USERDSP_API` (`__attribute__((visibility("default")))` under `FL_USERDSP_EXPORT`).
- **CMake ordering fix:** `RemoteFM1Android/native/CMakeLists.txt` detects `FL_ROOT` before declaring `fl_wasm3` and `rfmcore` (also fixing `FL_HAS_ORIG_SYMGROOVE=1` evaluation order), builds Core `userdsp_wasm.cpp` + `third_party/wasm3/source` **once** inside `libfl_wasm3.so`, and links both `librfmcore.so` and `libfm1core_frankenlucca.so` to it.
- **Duplicate removed:** The redundant `native/rfmcore/UserDspWasm.cpp` (`2,568` LOC) is deleted, leaving a thin alias (`using UserDspWasm = ::fl::UserDspWasm;`) and standalone no-op fallback in `native/rfmcore/UserDspWasm.h`.
- **Binary impact:** `librfmcore.so` **`−64,296 B`**, `libfm1core_frankenlucca.so` **`−92,288 B`**, `libfl_wasm3.so` **`+107,320 B`** (**net `−49,264 B` uncompressed**). Final R8 Release APK: **`21.21 MB`** (`22,240,039 B`).

---

## 2. 2nd-Wave Portable `fl_simd.h` Top-6 & Cumulative Top-12 (`1.71×`)

All six kernels gain portable 4-lane vectorization via `firmware/src/fl_simd.h` (ARM64 NEON, x86 SSE2, scalar fallback), `fl_audio_ftz_enter/leave` denormal guards, and GCC-clean `= {0}` initializers (`chord4`, `32` frames @ `44.1 kHz`, `725.62 µs` RT budget):

| Engine | Key Vectorization / Hoisting Change | `v5.68` `chord4` | `v5.69` `chord4` | Speedup | RT % |
|---|---|---:|---:|---:|---:|
| **`#65 PULSAR`** | 4-lane `fl_vsin_turns4`/`fl_vexp_4` + 4-lane PolyBLEP (`pulsar_kernel.h`) | `96.70 µs` | **`47.96 µs`** | **`2.02×`** | `6.61%` |
| **`#52 VOX PRO`** | 4-lane formant/excitation vectorization & hoisted voice coeffs (`voxpro_kernel.h`) | `108.00 µs` | **`57.87 µs`** | **`1.87×`** | `7.97%` |
| **`#86 COLLIDE-NL`** | 4-lane `fl_cnl_ln_cosh4` ADAA1 + vectorized modal update (`collide_nl_kernel.h`) | `107.27 µs` | **`58.62 µs`** | **`1.83×`** | `8.08%` |
| **`#57 SEEDS`** | 4-lane grain/resonator batching + `fl_seeds_ln_cosh4` (`seeds_kernel.h`) | `101.10 µs` | **`62.06 µs`** | **`1.63×`** | `8.55%` |
| **`#73 TEXTURA`** | 4-lane `fl_tx_tanh_F1_4` + vectorized modal/event banks (`textura_kernel.h`) | `91.21 µs` | **`56.35 µs`** | **`1.62×`** | `7.77%` |
| **`#87 SWARM-3D`** | 4-lane kinematics, `fl_sw3d_tpt_g4` (`sin/(sin+cos)`), Catmull-Rom ITD (`swarm_3d_kernel.h`) | `95.62 µs` | **`76.60 µs`** | **`1.25×`** | `10.56%` |
| **2nd Top 6 Combined** | **`v5.69` wave total** | **`599.90 µs`** | **`359.46 µs`** | **`1.67×`** | **`−40.1%`** |
| **Top 12 Combined** | **`v5.68` + `v5.69` cumulative** | **`1,333.26 µs`** | **`780.05 µs`** | **`1.71×`** | **`−41.5%`** |

> **Acoustic & Cross-Platform Safety:** `72/73` engines run below `94 µs` (`< 13%` RT). `diff_engine_audio_qa.py` flags **`0 / 73` engines** (`+0.00 dLUFS`, `+0.0%` centroid, `+0.000` peak). Browser WebAssembly `/demo/` heavy-song load drops from **`30.7% → 25.0%` RT**.

---

## 3. `Ola R8` Modular God-File Splits (`−6,791` LOC; `Ola R7+R8` `−15,753` LOC)

Zero-behavior-change splits keep `#if/#endif` nesting balanced and preserve SPDX L1 headers across every extracted file:

- **Core (`−5,382` LOC):**
  - `firmware/src/ui_graph.c`: `5,913 → 4,383` → `ui_graph_roll_hd.c` (`894`) + `ui_graph_right_hd.c` (`644`)
  - `firmware/src/unleashed/tessera/ts_ui.c`: `3,468 → 783` → `ts_ui_cards.c` (`1,109`) + `ts_ui_draw.c` (`1,584`)
  - `firmware/src/ui.c`: `4,185 → 3,562` → `ui_pages_ul.c` (`627`)
  - `firmware/src/voice.c`: `3,005 → 2,461` → `voice_mod_lfo.c` (`548`)
- **Android Studio (`−1,409` LOC):**
  - `PresetBrowserOverlay.kt`: `2,476 → 1,067` → `PresetBrowserColumns.kt` (`724`) + `PresetBrowserDialogs.kt` (`770`)

**Provenance snapshot (`audit_provenance.py --strict --report`):** Core tracks `806` files / `399,822` LOC (**`72` isolated zero-GPL files / `41,192` LOC, `10.3%`**); Studio tracks `258` files / `114,441` LOC (**`19` isolated / `10,953` LOC, `9.6%`**); **`0` `NO_SPDX`**, **`0` `fl_orig/` leaks**.

---

## 4. CI Concurrency & Kotlin Static Analysis (`TSan` + `dev.detekt 2.0`)

Two automated CI gates lock in thread safety and Kotlin maintainability on every push:

| CI Gate | Scope & Configuration | Verified Result |
|---|---|---|
| **`TSan` Multi-Core Pool** | [`tests/test_mc_posix_tsan.c`](../../tests/test_mc_posix_tsan.c) runs `2` init/shutdown cycles × `500` waves × `6` workers × disjoint `float32` slices + futex sleep/wake transitions under `-fsanitize=thread` in `.github/workflows/ci.yml`. | Zero data races on `fl_mc_posix` |
| **Android `dev.detekt 2.0`** | `dev.detekt 2.0.0-alpha.8` with bug/complexity rules (`config/detekt/detekt.yml`) and a `102`-entry `baseline.xml` in `.github/workflows/android-ci.yml`. | `0` new issues (`560/560` JVM, `0` lint errors) |

---

## 5. Try It Right Now

Verify the V1 Gold Final checks locally from each repository root:

```bash
# 1. Core provenance, static invariants & CPU benchmark (Felucca Unleashed/)
python tools/audit_provenance.py --strict --report
python tools/run_qa.py --profile bench

# 2. ThreadSanitizer stress test on fl_mc_posix (Linux/macOS Clang or GCC)
cc -O1 -g -fsanitize=thread -std=c11 -Wall -Wextra -Werror -pthread \
  -Iplatform tests/test_mc_posix_tsan.c platform/fl_mc_posix.c -o build/test_mc_tsan && ./build/test_mc_tsan

# 3. Android static analysis & JVM suite (RemoteFM1Android/)
./gradlew :app:detekt testDebugUnitTest --no-daemon
```

---

Prev: [44 — V1 Gold: Portable SIMD Optimization, 65/65 Isolation & Parser Fuzz CI](44_v1_gold_simd_top6_isolation_and_parser_fuzz_ci.md) | [User Manual](../MANUAL.md) | [Architecture Audit & Clean-Room Blueprint](../ARCHITECTURE_QUALITY_AUDIT_AND_CLEANROOM_BLUEPRINT.md)

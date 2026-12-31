# FrankenLucca Unleashed `v5.69` (V1 Gold Final) — Release Notes

**Release Pairing:** `FrankenLucca Unleashed v5.69` + `FrankenLucca Studio 5.5.24` (`versionCode = 95`)  
**Scope:** Closes all 4 optional minor V1 refactors (`UserDspWasm.cpp` single-source unification, `Ola R8` Core+Android splits, 2nd-wave portable `fl_simd.h` Top-6 CPU optimization, and CI `TSan` + `detekt 2.0` hardening).

## What's New

### Bloque 1 — Single-Source `UserDspWasm.cpp` & `wasm3` Unification (`−2,568` LOC)
- Added `FL_USERDSP_API` (`__attribute__((visibility("default")))` when `FL_USERDSP_EXPORT`) in `firmware/src/unleashed/userdsp_wasm.h`.
- `RemoteFM1Android/native/CMakeLists.txt` detects `FL_ROOT` before `fl_wasm3`/`rfmcore` (also fixing `FL_HAS_ORIG_SYMGROOVE=1` ordering), compiles `userdsp_wasm.cpp` **once** inside `libfl_wasm3.so` (reusing `third_party/wasm3/source`), and links both `librfmcore.so` and `libfm1core_frankenlucca.so` to it.
- Replaced duplicate `native/rfmcore/UserDspWasm.cpp` (`−2,568` LOC deleted) with a thin alias header (`using UserDspWasm = ::fl::UserDspWasm;`) and standalone no-op fallback stub.

### Bloque 2 — `Ola R8` Core & Android Modular Splits (`−6,791` LOC)
Zero-behavior-change splits with verified `#if/#endif` balance and SPDX L1 headers:
- **Core (`−5,382` LOC):**
  - `firmware/src/ui_graph.c`: `5,913 → 4,383` (`−1,530`) → `ui_graph_roll_hd.c` (`894`) + `ui_graph_right_hd.c` (`644`)
  - `firmware/src/unleashed/tessera/ts_ui.c`: `3,468 → 783` (`−2,685`) → `ts_ui_cards.c` (`1,109`) + `ts_ui_draw.c` (`1,584`)
  - `firmware/src/ui.c`: `4,185 → 3,562` (`−623`) → `ui_pages_ul.c` (`627`)
  - `firmware/src/voice.c`: `3,005 → 2,461` (`−544`) → `voice_mod_lfo.c` (`548`)
- **Android Studio (`−1,409` LOC):**
  - `PresetBrowserOverlay.kt`: `2,476 → 1,067` (`−1,409`) → `PresetBrowserColumns.kt` (`724`) + `PresetBrowserDialogs.kt` (`770`)

### Bloque 3 — 2nd-Wave Portable `fl_simd.h` Top-6 CPU Optimization (`1.67×` Combined)
4-lane SIMD + FTZ/DAZ guards + `= {0}` GCC-clean initializers (`chord4`, `32` frames @ `44.1 kHz`, `725.62 µs` RT budget):

| Engine | `v5.68` `chord4` | `v5.69` `chord4` | Speedup | RT Budget % |
|---|---:|---:|---:|---:|
| **`#52 VOX PRO`** | `108.00 µs` | **`57.87 µs`** | **`1.87×`** | `14.88% → 7.97%` |
| **`#86 COLLIDE-NL`** | `107.27 µs` | **`58.62 µs`** | **`1.83×`** | `14.78% → 8.08%` |
| **`#57 SEEDS`** | `101.10 µs` | **`62.06 µs`** | **`1.63×`** | `13.93% → 8.55%` |
| **`#65 PULSAR`** | `96.70 µs` | **`47.96 µs`** | **`2.02×`** | `13.33% → 6.61%` |
| **`#87 SWARM-3D`** | `95.62 µs` | **`76.60 µs`** | **`1.25×`** | `13.18% → 10.56%` |
| **`#73 TEXTURA`** | `91.21 µs` | **`56.35 µs`** | **`1.62×`** | `12.57% → 7.77%` |
| **Combined 2nd Top 6** | **`599.90 µs`** | **`359.46 µs`** | **`1.67×`** | **`−40.1%`** |

- **Combined `v5.68` + `v5.69` (Top 12 engines):** `1,333.26 → 780.05 µs` (**`1.71×`, `−41.5%`**); `72/73` engines now run below `94 µs` (`< 13%` RT).
- **Acoustic diff vs `v5.68`:** **`0 / 73` engines flagged** (`+0.00 dLUFS`, `+0.0%` centroid, `+0.000` peak across every engine).

### Bloque 4 — CI Hardening (`TSan` Multi-Core + Android `detekt 2.0`)
- **`tests/test_mc_posix_tsan.c`:** Deterministic stress test (`2` init/shutdown cycles × `500` waves × disjoint `float32` slices + sleep/wake futex transitions), wired under `-fsanitize=thread` in `.github/workflows/ci.yml`.
- **Android `dev.detekt 2.0.0-alpha.8`:** Bug/complexity-focused config (`config/detekt/detekt.yml`, `102`-entry `baseline.xml`, `0` new issues) enforced in `android-ci.yml`.

## Verification (100% Desktop-Only)
- `audit_provenance.py --strict --report`: **PASS** (`Core=806`, `72` zero-GPL / **`41,192` LOC `10.3%`**; `Studio=258`, `114,441` LOC; `0 NO_SPDX`, `0` leaks)
- `test_fl_orig_kernels_standalone` (`65` modules): **PASS** (native + `-DFL_SIMD_FORCE_SCALAR=1` + ARM64 NEON/scalar `-Werror`)
- `test_mc_posix_tsan`: **PASS** (`2` cycles × `6` workers × `500` waves)
- `test_parsers_fuzz_asan`: **`2,404` cases, `bad_state=0` PASS**
- `--profile audit`: **`17/17 PASS`** · `--profile quick`: **`14/14 PASS`** · `--profile sbc`: **`6/6 PASS`**
- `--profile dsp`: **`28/28 PASS`** · `--profile clarity`: **`1/1 PASS`** (`Engine flags=0`, `OVERDRIVE_UNINTENDED=0`)
- `--profile diversity`: **`1/1 PASS`** (`73/73`, `low_div=0`) · `--profile bench`: **`3/3 PASS`** (`73/73`, `total_nans=0`)
- `test_v539_targeted_fixes_qa`: **`5/5 PASS`** (`T1_TEXTURA_BUBBLE non_water_bad=0`, `T3_COLLIDE_NOISE maxD2=0.0083`)
- `diff_engine_audio_qa.py` vs `v5.68`: **`0 / 73` engines flagged** (`+0.00 dLUFS`, `+0.0%` centroid)

**Guide:** See [Tutorial 45 — V1 Gold Final: Single-Source UserDspWasm, Top-12 SIMD (1.71×), Ola R8 & TSan/detekt CI](tutorials/45_v1_gold_final_userdsp_simd_top12_ola_r8_and_tsan_detekt_ci.md).

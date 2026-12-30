# FrankenLucca Unleashed `v5.68` (V1 Gold) — Release Notes

**Release Pairing:** `FrankenLucca Unleashed v5.68` + `FrankenLucca Studio 5.5.23` (`versionCode = 94`)  
**Scope:** **V1 Gold** optimization, full original-engine isolation, modularity, and parser hardening milestone (`GPL-3.0-only`, keeping V1 clean and fast while preparing Clean-Room V2 for the medium term).

## What's New

### Bloque A — Final Engine Isolation (`#88 MODULAR-X`) & `65/65` Standalone C11 Proof
- **`#88 MODULAR-X` → `firmware/src/fl_orig/kernels/modular_x_kernel.h` (`767` LOC):** Pure C11 zero-GPL kernel (`MPL-2.0 OR GPL-3.0-only`), zero Felucca globals/mutable statics, verified ARM64 NDK 29 clang C11 & C++17 (`-Wall -Wextra -Werror -Wshadow`). `eng_modular_x.c` reduced **`1,174 → 630` LOC**.
- **Provenance audit:** Core `ISOLATED_ZERO_GPL` reached **`72` files / `39,165` LOC (`9.8%`)** across `800` files (`0` `NO_SPDX`, `0` `fl_orig` leaks); Studio at `257` files / `117,119` LOC (`19` isolated / `10,953` LOC, `9.4%`).
- **`test_fl_orig_kernels_standalone.c` extended `59 → 65` modules:** Added `FAUNA`, `VA PRO`, `VITALIS`, `GRNSM`, `HYPER8`, and `MODULAR-X` — **`65/65 PASS` (`0` failures)** in native SIMD, `-DFL_SIMD_FORCE_SCALAR=1`, and ARM64 NDK clang (`-std=c11 -O2 -Wall -Wextra -Werror`).
- Fixed `-Wpointer-sign` cast at `eng_hyper8.c:1900` and bumped `daw/CMakeLists.txt` to `VERSION 5.68.0`.

### Bloque B — `Ola R7` Core & Android God-File Splits (`−8,962` LOC)
Zero-behavior-change modular extractions with balanced `#if/#endif` and SPDX L1 headers:
- **Core (`−5,059` LOC):**
  - `firmware/src/unleashed/caravel/editor_crv.c`: `6,504 → 2,503` LOC (**`−4,001`, `−61.5%`**) → `ed_crv_ws_ops.c` (`2,329` LOC) + `ed_crv_ext_ops.c` (`1,690` LOC)
  - `firmware/src/ui_graph.c`: `6,971 → 5,913` LOC (**`−1,058`**) → `ui_graph_home_hd.c` (`1,067` LOC)
  - Updated `tools/audit_static_invariants.py` to scan the extracted `ed_crv_*.c` files.
- **Android Studio (`−3,903` LOC):**
  - `SoundLabV100Panels.kt`: `3,874 → 1,121` LOC → `SoundLabUserDspAiPanels.kt` (`1,753` LOC) + `SoundLabMixerSurgePanels.kt` (`1,109` LOC)
  - `WorkstationControls.kt`: `3,507 → 2,357` LOC → `WorkstationKnobsAndRails.kt` (`1,214` LOC)

### Bloque C — Top-6 CPU SIMD/Hoisting Optimization & Deterministic Parser Fuzz CI
- **Portable `fl_simd.h` SIMD & hoisting (`chord4`, `32` frames @ `44.1 kHz`, `725.62 µs` RT budget):**

| Engine | `v5.67` `chord4` | `v5.68` `chord4` | Speedup | RT Budget % |
|---|---:|---:|---:|---:|
| **`#85 TAPE-TRON`** | `130.47 µs` | **`72.79 µs`** | **`1.79×`** | `17.98% → 10.03%` |
| **`#93 ITER-MOD`** | `130.25 µs` | **`45.73 µs`** | **`2.85×`** | `17.95% → 6.30%` |
| **`#95 PORT-HAM`** | `126.81 µs` | **`42.27 µs`** | **`3.00×`** | `17.48% → 5.82%` |
| **`#83 WAVELET`** | `124.70 µs` | **`90.67 µs`** | **`1.38×`** | `17.18% → 12.50%` |
| **`#55 HYPER8`** | `114.97 µs` | **`103.16 µs`** | **`1.11×`** | `15.84% → 14.22%` |
| **`#78 GLISSON`** | `106.16 µs` | **`65.97 µs`** | **`1.61×`** | `14.63% → 9.09%` |
| **Combined Top 6** | **`733.36 µs`** | **`420.59 µs`** | **`1.74×`** | **`−42.6%`** |

- **`tests/test_parsers_fuzz_asan.c` (7th CI `ASan+UBSan` suite):** **`2,404` deterministic fuzz cases (`bad_state=0`)** across `.f12` TLV (`604`), SMF `.mid` (`600`), SoundFont SF2 (`400`), and `FL-CODE` / `FL-PAT v2` compilers (`800`), wired into `.github/workflows/ci.yml`.
- **DAW C++ warnings enabled:** `daw/CMakeLists.txt` enables `/W3` / `-Wall -Wextra -Wno-unused-parameter -Wno-unused-function` on `userdsp_wasm.cpp` (keeping `-w` / `/w` strictly on legacy `fl_daw_core.c` and third-party `mi_dsp`, `wasm3`, `mts_esp`).

## Verification (100% Desktop-Only)
- `audit_provenance.py --strict --report`: **PASS** (`0` `NO_SPDX`, `0` leaks, `72` Core zero-GPL files)
- `test_fl_orig_kernels_standalone` (`65` modules): **PASS** (native + `-DFL_SIMD_FORCE_SCALAR=1` + ARM64 NDK clang `-Werror`)
- `test_parsers_fuzz_asan`: **`2,404` cases, `bad_state=0` PASS**
- `--profile audit`: **`17/17 PASS`** · `--profile quick`: **`14/14 PASS`** · `--profile sbc`: **`6/6 PASS`**
- `--profile dsp`: **`28/28 PASS`** · `--profile clarity`: **`1/1 PASS`** (`Engine flags=0`, `OVERDRIVE_UNINTENDED=0`)
- `--profile diversity`: **`1/1 PASS`** (`73/73`, `low_div=0`) · `--profile bench`: **`3/3 PASS`** (`73/73`, `total_nans=0`)
- `test_v539_targeted_fixes_qa`: **`5/5 PASS`**
- `diff_engine_audio_qa.py` vs `v5.67`: **`0 / 73` engines flagged** (only 4 chaotic double-pendulum `#95 PORT-HAM` presets and `+0.05 dB` `#88 MODULAR-X CHAOS FM` drifted, all `sat=0.000` within `master_qc --strict`).

### Deep Documentation Refresh, New `Tutorial 44` & 5 Promo Flyers
- **New [`Tutorial 44 — V1 Gold: Portable SIMD Optimization, 65/65 Isolation & Parser Fuzz CI`](tutorials/44_v1_gold_simd_top6_isolation_and_parser_fuzz_ci.md)** covering `#88 MODULAR-X`, `65/65` standalone proof, Top-6 `fl_simd.h` optimizations, `Ola R7` splits, and `test_parsers_fuzz_asan`.
- Deep-updated [`docs/MANUAL.md`](MANUAL.md), [`docs/WORKSTATION-MANUAL.md`](WORKSTATION-MANUAL.md), [`docs/ENGINE_ACADEMIC_REFERENCES.md`](ENGINE_ACADEMIC_REFERENCES.md), [`docs/ARCHITECTURE_QUALITY_AUDIT_AND_CLEANROOM_BLUEPRINT.md`](ARCHITECTURE_QUALITY_AUDIT_AND_CLEANROOM_BLUEPRINT.md), and synced `site/index.html` via `tools/sync_website_docs.py`.

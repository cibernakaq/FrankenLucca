# FrankenLucca Unleashed `v5.61` — Wave 2 (P1) CI, DAW Hygiene & Clean-Room V2 Blueprint

Paired Android release: **[FrankenLucca Studio `5.5.15`](https://github.com/cibernakaq/FrankenLucca-Studio/releases/tag/v5.5.15)** (`versionCode = 86`).

## Highlights
- **Core CI Hardening (`.github/workflows/ci.yml`):**
  - Added **`linux-x64-asan-ubsan`** job running strict `-fsanitize=address,undefined -fno-sanitize-recover=all` on `test_fl_simd_unit`, `test_p0_hardening_unit`, and `test_v554_f12_seq_integrity`.
  - Added **`linux-x64-daw-plugins`** job building native `CLAP`, `LV2`, and `VST3` plugins in Release mode and running `ctest` (`4/4`).
- **DAW Compiler Warning Hygiene (`daw/CMakeLists.txt`):**
  - Enabled `/W3` (MSVC) and `-Wall -Wextra -Wno-unused-parameter` (Clang/GCC) on `fl_daw_gui`, `fl_clap`, `fl_lv2`, and `fl_vst3` while keeping third-party/unity targets isolated.
  - Synchronized Core & DAW version strings to `v5.61` / `5.61.0`.
- **Staged Clean-Room V2 Blueprint (Near-Future Option · License TBD):**
  - Documented the 3-bucket license provenance audit, 3–4× size reduction vs V1, and phased vertical milestones (**Fases 0–4+**, unlocking Hexagon QNN NPU at Fase 2) in `docs/ARCHITECTURE_QUALITY_AUDIT_AND_CLEANROOM_BLUEPRINT.md` and `docs/ROADMAP.md`.
- **Paired Android Improvements (`Studio 5.5.15`):**
  - Single shared `libfl_wasm3.so` DSO, unified `LiteRtRuntimeManager` + `onTrimMemory()`, consolidated JSON parsers, `AppModel` async RAM/diffed status polling, Compose `drawWithCache`/`@Immutable`/`derivedStateOf`, Android CI (`testDebugUnitTest` + `lintDebug`), and **R8 shrinking (`isMinifyEnabled = true`)**.

## Downloads & Integrity
- `FrankenLucca-Unleashed-v5.61-native-daw-bundle.zip` — Windows VST3/CLAP/LV2 + `demo_sine.wasm` + packs
- `SHA256SUMS.txt` — SHA-256 verification checksums for every attached artifact

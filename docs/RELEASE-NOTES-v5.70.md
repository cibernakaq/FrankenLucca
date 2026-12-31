# FrankenLucca Unleashed `v5.70` (V1 LTS Seal) — Release Notes

**Release Pairing:** `FrankenLucca Unleashed v5.70` + `FrankenLucca Studio 5.5.25` (`versionCode = 96`)  
**Scope:** Final pre-LTS hardening seal closing the remaining low-risk residual items identified in the `v5.69` engineering audit (no synthesis DSP, preset, or `.f12` format changes).

## What's New
- **Strict C11 POSIX `TSan` CI Fix (`tests/test_mc_posix_tsan.c`):** Defines `_POSIX_C_SOURCE 200809L` and replaces `usleep()` with standard `nanosleep()` so the `TSan` multi-core race test compiles cleanly under `-std=c11 -Wall -Wextra -Werror` on Linux CI.
- **DAW Real-Time Safety (`daw/src/fl_daw_core.c`):** Adds `daw_trylock()` (`TryEnterCriticalSection` / `pthread_mutex_trylock`) inside `fl_daw_process()`, outputting clean silence without blocking the DAW audio thread when the UI or state loader holds the lock.
- **Honest VST3 Instance Cardinality (`daw/src/fl_vst3.cpp`):** Sets `info->cardinality = 1` across `getClassInfo`, `getClassInfo2`, and `getClassInfoW` to match the single-instance core guard (`g_daw_in_use`).
- **Single-Source DAW Plugin Version (`daw/CMakeLists.txt`, `fl_vst3.cpp`, `fl_clap.c`):** Exports `FL_DAW_VERSION_STR` (`5.70.0`) directly from CMake `PROJECT_VERSION`, eliminating stale hardcoded plugin version strings.
- **Paired Android Host (`5.5.25`, `code = 96`):** Adds `android:configChanges` rotation/USB stability, removes duplicate `.syx` intent filter, triggers lock-free `RtNeuralInsert` state reset on `NN-TUBE ↔ NN-TAPE` transitions, introduces `runCatchingCancellable` (`Coroutines.kt`), and cleans the final silent `catch (_: Throwable)` in `BleMidiManager.kt`.

## Verification (100% Desktop-Only)
- Core: `audit_static_invariants.py`, `audit_provenance.py --strict`, `check_versions.py --target all`, `--profile audit`, `--profile quick`, `--profile sbc`, `--profile dsp`, `test_mc_posix_tsan` (host + ARM64 C11 `-Werror`).
- Native DAW Release (`5.70.0`): **`CTest 4/4 PASS`**, packaged `FrankenLucca-Unleashed-v5.70-native-daw-bundle.zip`.
- WebAssembly `/demo/` (`v5.70`): **`emu: all ok`**.
- Note: V1 now enters **Maintenance LTS** (`~8.6 / 10` engineering ceiling); deeper structural upgrades remain earmarked for **Staged Clean-Room V2**.

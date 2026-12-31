# Architecture & Code-Quality Audit + Clean-Room Engineering Blueprint

> **Baseline Audited:** `v5.59` Core / `FrankenLucca Studio 5.5.13` (`versionCode = 84`) · **Scale:** `~591,000 LOC` across `~1,283` files (`305.6k` Core C/C++, `10.6k` DAW, `1.6k` `platform/`, `98.8k` Android Kotlin/Compose, `17.8k` Android C++/JNI glue, `16.2k` Python tools, `140.5k` automated tests).

This document preserves our full software-engineering audit and establishes the **12 Day-1 Engineering Laws** to apply whenever we execute **Wave 1 / Wave 2 hardening** on the current codebase or design a future **clean-room, dual-licensed re-implementation** replacing inherited `GPL-3.0-only` components.

---

## 1. Scorecard Snapshot (`6.9 / 10` Overall)

| Dimension | Score | Summary |
|---|---:|---|
| **DSP Engineering, SIMD & Acoustic Rigor** | **9.0 / 10** | Portable `fl_simd.h` (NEON/SSE2/scalar), zero-heap native C engines, peer-reviewed refs, BS.1770-4 / MFCC / SFDR QA gates. |
| **QA Coverage & Test Discipline** | **8.3 / 10** | `140.5k LOC` of tests (`24%` of codebase), `audit_static_invariants.py`, `RecompositionTest`, 91 JVM unit suites. Missing CI sanitizers/fuzzing and BLE/rotation tests. |
| **Core C Architecture & Modularity** | **5.0 / 10** | Unity-build monolith (`332` `#include "*.c"`), `~844` mutable file-scope globals, God files (`ui_graph.c` 8.8k, `ed_crv_handle()` 3.2k LOC), unwired `fl_hal.h`. |
| **Real-Time Audio Safety & Concurrency** | **5.5 / 10** | Strong native C engines & Linux/Android futex pool, but RT violations in DAW/VST3/`mi_fx.cc`/ADPF `dlopen` and broken ARM64 lock-free barriers. |
| **DAW Plugins (`VST3`/`CLAP`/`LV2`) & Wasm** | **5.5 / 10** | Single-instance guard (`g_daw_in_use`) contradicts `kManyInstances`; LV2/CLAP/X11 bugs and double-clocked `fm1_ms` when GUI is open. |
| **Android Kotlin/Compose & Thin-Host Boundary** | **5.8 / 10** | Duplicate `wasm3` in APK + DSP leaks in Kotlin/C++ glue, `FaceplateState.kt` (`6.7k` LOC), `0` `ViewModel`s, lifecycle leaks, broken BLE MIDI outputs. |
| **Parser Security & `UserDspWasm` Sandbox** | **6.0 / 10** | Good CRC32/magic & SF2/VLQ guards, but 25+ raw struct `memcpy`s in `.f12`/`ULP3`, OOB/overflow risks in `userdsp_wasm.cpp`, and no preemptive fuel metering. |
| **Compiler Hygiene, Tooling & CI** | **5.8 / 10** | `platform/` uses `-Wall -Wextra -Werror`, but `fl_daw_core`/`mi_dsp`/`wasm3` build with `-w`/`/w`; zero ASan/UBSan/TSan in CI; zero Android CI/detekt/R8. |

### Verified Strengths to Preserve
- Zero OS-header leaks (`windows.h`, `jni.h`, `android/`) inside `firmware/src/`, enforced in CI.
- Zero `TODO`/`FIXME`/`HACK` comment debt in Core; explicit `_Static_assert` binary layout guards (`core.h:616`).
- Clean `fl_simd.h` 4-lane abstraction (ARM64 NEON / x86 SSE2 / scalar parity) and documented scalar math (`dsp_float.h`).
- Solid Linux/Android futex worker pool (`platform/fl_mc_posix.c`): 64-byte cache-line-aligned atomic slots, Big/Prime pinning, `SCHED_FIFO`.
- Battle-hardened Oboe state machine (`AudioControl.kt`), anti-symlink `realpath()` containment (`RFMFileApi.cpp`), LRU FD cap (`SafRemoteFolder.kt`), zero `GlobalScope`/`runBlocking`, and strict Release signing check (`preReleaseBuild`).

---

## 1b. Post-Wave 1 & Wave 2 Scorecard (`v5.62` / `Studio 5.5.17 LTS`, `code = 88`)

| Dimension | Baseline (`v5.59`) | LTS (`v5.62 / 5.5.17`) | Verified Hardening |
|---|---:|---:|---|
| **DSP Engineering, SIMD & Acoustic Rigor** | `9.0` | **`9.2`** | `dsp_float.h` UB shift fixed; `73/73` diversity (`near_dup_pairs=0`); `0` `OVERDRIVE_UNINTENDED`. |
| **QA Coverage & Test Discipline** | `8.3` | **`9.0`** | `5` CI `ASan+UBSan` suites (incl. restored `.f12`/ULP3 & SMF), Android CI (`558/558` + `0` lint errors). |
| **Real-Time Audio Safety & Concurrency** | `5.5` | **`7.8`** | Acquire/release atomics, top-level FTZ/DAZ, eliminated DAW/VST3/MI/ADPF RT violations. |
| **DAW Plugins (`VST3`/`CLAP`/`LV2`)** | `5.5` | **`7.6`** | Fixed double-clocked GUI ticks, X11/Win32 bugs, LV2/CLAP safety, warnings hygiene, `5.62.0` parity. |
| **Android Kotlin/Compose & Runtime** | `5.8` | **`8.0`** | Single `libfl_wasm3.so`, unified `LiteRtRuntimeManager` + `onTrimMemory()`, R8 (`22.2 MB`, `-57%`), `0` lint errors, BLE MIDI Out + `CC 120/123`. |
| **Parser Security & `UserDspWasm`** | `6.0` | **`7.6`** | Bounds/overflow/NaN guards across `.f12`, `ULP3`, WAV export & `userdsp_wasm.cpp`. |
| **Compiler Hygiene & CI** | `5.8` | **`8.5`** | `6/6` green GH Actions workflows (`ASan+UBSan`, Linux DAW, ARM64 SBC, Pages, Android CI w/ `abortOnError = true`). |
| **Core C Modularity (`Wave 3B`)** | `5.0` | `5.0` *(deferred)* | Unity-build (`~332` `#include "*.c"`) & `~844` globals intentionally deferred to Clean-Room V2. |

---

## 2. Catalogued Debts & Concrete Findings

### A. Core C Structure & Legacy Remnants (Wave 3B — Deferred to Clean-Room)
- **Monolithic Unity Build:** `332` `#include "*.c"` directives across `felucca.c` and `fl_daw_core.c`; `core.h:747-750` includes `.c` directly; multi-pass double inclusion (`ul_wave_pro.c` via `*_DSP_DONE`/`*_UI_DONE`).
- **Process-Global State:** `~844` file-scope mutable `static` globals (`song`, `trk`, `ul_ext`, `abuf`, `cld_proc`, `w3_convl_bank`, `g_slots`, `fl_mc_posix` pool). `fl_daw_core.c:622-627` hard-fails on a 2nd instance (`g_daw_in_use`).
- **God Files & Functions:** `ui_graph.c` (`8,826` LOC), `editor_crv.c` (`7,267` LOC; `ed_crv_handle()` **`3,221` LOC**), `project.c` (`4,694` LOC), `eng_hyper8.c` (`4,033` LOC), `fx.c` (`3,513` LOC).
- **Unwired HAL & FM-1 Hardware Remnants:** `platform/fl_hal.h` is only included by `sbc_host_stub.c`; DAW/Android mock `nor[0x100000]`, `fm1_adc_read()`, and carry **`421`** `__PI32V2__` references.

### B. Real-Time Audio, Concurrency & DAW Bugs (Wave 1 — P0)
- `daw/src/fl_daw_core.c`: `fl_daw_process()` holds blocking `daw_lock` and calls `fs1_poll_tick()`/`ed_service()`/`ui_input()` on the audio thread; meanwhile `state_save/load_f11`, `reset`, and `userdsp_*` run unlocked. Double-clocked `fm1_ms` / `daw_ticks` (~2× real-time) when Win32 GUI `WM_TIMER` is open.
- `daw/src/fl_vst3.cpp:598-635`: 4× `std::malloc`/`std::free` per block under `kSample64`. Advertises `kManyInstances` despite singleton guard.
- `firmware/src/unleashed/mi/mi_fx.cc:560, 908`: lazy `std::vector`/FFT allocations in `W3FdnReverb::process()` and `W3ConvolverBank::process()`.
- `daw/src/fl_android_native.c:316, 359`: `fl_adpf_ensure()` triggers `dlopen("libandroid.so")` + 5× `dlsym` on first audio callback.
- `firmware/src/unleashed/ul_rt_telem.h:30-74` & `lote19/eng_rave_ai.c:117`: non-atomic `volatile` index/seq toggles without hardware release/acquire barriers (ARM64 data race).
- `fl_audio_ftz_enter()` only invoked in 5/97 engines instead of top-level `mix_block()` / `fl_daw_process()` / `fl_mc_worker()`.
- `daw/src/fl_lv2.c:180-196`: potential 8-byte output atom overflow (`cap + sizeof(LV2_Atom_Sequence_Body)`).
- `daw/src/fl_clap.c:531-580`: single stack `sx_buf[8192]` reused/dangling across SysEx output events.
- `daw/gui/fl_daw_gui_x11.cpp:259-277`: X11 GUI frozen in VST3/CLAP (no timer/runloop calls `fl_daw_gui_tick()`).
- `daw/gui/fl_daw_gui_win32.cpp:253, 355-366`: `Resize()` on every `WM_PAINT` (30 Hz) and `RegisterClassExW` using host `.exe` `HINSTANCE`.
- Stale DAW version strings (`fl_vst3.cpp` `"5.33.0"`, `fl_clap.c` `"2.1.0"`, `daw/CMakeLists.txt` `"5.33.0"`).

### C. JNI, Android Host & Thin-Host Violations (Wave 1 P0 + Wave 2 P1)
- **Duplicate `wasm3` & `UserDspWasm.cpp`** linked into both `librfmcore.so` and `libfm1core_frankenlucca.so` (`RemoteFM1Android/native/CMakeLists.txt:48-70, 175-200`).
- **DSP/seq leaks outside Core:** `RtNeuralInsert.cpp`, `SymbolicGrooveEngine.cpp`, `AudioToMidiPyin.cpp` (C++ glue); `HexagonQnnRunner.kt` (`predictLocalQ8`), `SymbolicGrooveBridge.kt`, `MosaicEmbeddingIndexer.kt`, `NpuForgeRunner.kt` (`expandToAudiblePcm`), `VitalisWavetableMath` (Kotlin).
- **JNI safety:** `rfm_jni.cpp` omits `if (!h)` null-checks across most entry points; `nativeRenderBlocks` negative `frames` wraps to `std::bad_alloc`; `rfm_v100_jni.cpp:20-25` uses offset-0 anonymous-struct type punning; `RFMEngine.cpp:1788-2386` accesses `e->core`/`e->dev` without `coreLock` (UAF race); `RtNeuralInsert.cpp:125-128` `memset`s state from UI thread.
- **BLE MIDI (`BleMidiManager.kt`):** `openMidi`/`outPorts` never populated (`sendMidiOut` always `false`, `flushAllNotesOff` no-op), `disconnect()` omits `RfmMidi.closeBluetooth()`, `BluetoothGatt.close()` leaks slots; 0 unit tests.
- **Lifecycle & Main-Thread I/O (`MainActivity.kt`, `AppUi.kt`):** no `onDestroy()`, no `configChanges`, leaks `Activity` & `LkPresetApply` executor per rotation; synchronous SAF/state copy in Main Thread.
- **LiteRT & Error Handling:** 5 divergent LiteRT loaders, `NpuForgeRunner` per-step buffer churn + `fitBuffer` bug, `MosaicEmbeddingIndexer` recreates `CompiledModel` per atom, 11 silent `catch (_: Throwable)` blocks, 463 `runCatching` (swallows `CancellationException`/`OOM`), 0 `onTrimMemory()`.
- **Compose & Maintainability:** `FaceplateState.kt` (`6,774` LOC), 81 composables >= 150 LOC, `0` `ViewModel`, `0` `@Stable`, `0` `derivedStateOf`, `0` `drawWithCache`, 71 per-frame `Canvas` allocations, 15 Hz `JSONObject` allocation + `/proc/self/statm` on Main Thread (`AppModel.kt`), 284 hardcoded `Color(0x...)`, 3 duplicate JSON parsers (`MiniJson`/`Json`), 99 raw `0xF0`/`0x7D` SysEx frames across 29 UI files.

### D. Parser Security, `UserDspWasm` Sandbox & CI Gaps (Wave 1 P0 + Wave 2 P1)
- `firmware/src/unleashed/userdsp_wasm.cpp`: non-preemptive `8 ms` timeout (infinite loop hangs RT thread), Heavy multi-channel output OOB read (`L2302`), Faust `uint32_t` overflow → `memset` OOB (`L1218-1267`), hot-reload data race (`L1290`), unchecked `fl_dsp_alloc` alignment.
- `project.c:4051-4625` & `upreset.c:1249-1346`: 25+ unvalidated raw-struct `memcpy`s (missing enum clamp / `isfinite()`), uninitialized stack read `vals[np..7]` in `ulp3_apply` (`np < 8`), `SEQP` cursor desync.
- `lote07/ul_usr_smp.h:158-231`: `uint32_t` underflow → buffer overflow in `ul_usr_export_wav` when `64 <= cap < 112`; `NaN` → `int32_t` UB.
- Build/CI: `daw/CMakeLists.txt` compiles `fl_daw_core`, `mi_dsp`, and `wasm3` with `-w`/`/w`; zero ASan/UBSan/TSan in `.github/workflows/ci.yml`; no `daw/` build or modern fuzzing (`.f12`, `ULP3`, `.mid`, `.sf2`, `UserDspWasm`); zero Android CI/detekt/R8 (`isMinifyEnabled = false`).

---

## 3. Clean-Room Day-1 Engineering Laws (Mandatory for Future Re-Implementation)

> **Why not do a Wave 3B total refactor on the current GPL-3.0 codebase?**
> Rewriting `630` unity-build files (`~305k` LOC) carrying FM-1 remnants (`__PI32V2__`, `nor[]`, `844` globals) carries **8–15× token/cost** and **high regression risk**. Apply these **12 laws from Commit #1** in any clean-room, dual-licensed re-implementation instead:

1. **Explicit Instance Context (`fl_core_t*`)** — Zero mutable process globals; native multi-instance DAW execution (`VST3`/`CLAP`/`AUv2`/`LV2`) from Day 1.
2. **True Modular Translation Units** — Standard CMake static libraries & `.c`/`.cpp` TUs; zero `#include "*.c"`, zero dual-inclusion macros, target `< 800 LOC/file`, table-driven dispatch instead of monolithic `switch` functions.
3. **Single Wired Host HAL (`fl_hal_host_t`)** — All audio, MIDI, display, storage, and threads pass through one explicit context-bearing vtable; zero legacy MCU mocks (`nor[]`, `fm1_adc_read`).
4. **Strict Real-Time Audio Isolation** — Zero heap allocs, zero blocking mutexes, zero `dlopen`/FS/UI calls on audio callbacks; lock-free SPSC queues for MIDI/SysEx/params; FTZ/DAZ enabled once at every audio & worker thread entry.
5. **Formal Cross-Thread Atomics** — C11 `_Atomic` / C++20 `std::atomic` with explicit `memory_order_acquire`/`release` for every lock-free ring, seqlock, and telemetry buffer — never plain `volatile` or compiler-only barriers.
6. **Strict Thin-Host Boundary** — Single `wasm3` & DSP/sequencer implementation exclusively inside Core; zero duplicated DSP/AI-fallback synthesis in Android Kotlin or C++ glue.
7. **Schema-Validated Serialization & Fuel-Metered Sandbox** — Explicit little-endian field encoders/decoders with bounds, enum, and `isfinite()` checks (no raw struct `memcpy`); instruction/fuel-metered WASM execution with capped `memory.grow`.
8. **Android MVVM + Unified Runtime** — `ViewModel` + `SavedStateHandle` (rotation-safe), dedicated `protocol/` package (zero raw `0xF0` bytes in UI), single `LiteRtRuntimeManager` with `onTrimMemory()`, structured coroutine scopes, and strict `CancellationException`/`Error` propagation (never blind `catch (_: Throwable)`).
9. **Performance-First Jetpack Compose** — `@Immutable` state models, `derivedStateOf` for narrow reads, `drawWithCache` for every animated `Canvas`, and 100% theme tokens (no hardcoded hex literals).
10. **Hardened JNI Boundary** — Opaque typed handle wrapper with null guards, explicit lifetime synchronization (no unlocked `core.reset()`), zero cross-TU offset-0 type punning, checked array lengths, and escaped JSON.
11. **Zero Warning Suppression & Shrunk Builds** — `-Wall -Wextra -Werror` across all Core/DAW/JNI targets, `detekt` + `ktlint` + Android Lint, and R8 (`isMinifyEnabled = true`) with minimal explicit keep rules from Day 1.
12. **Continuous Sanitizers, Fuzzing & Multi-Repo CI** — GitHub Actions runs Core + DAW + **ASan + UBSan + TSan** + parser fuzzers (state, `.mid`, `.sf2`, `.wav`, `.wasm`) + Android `testDebugUnitTest`/Lint on every push/PR.

---

## 4. Phased Remediation Strategy

| Wave | Scope | Risk / Cost | Status |
|---|---|---|---|
| **Wave 1 (P0)** | Surgical RT-safety, ARM64 barriers, DAW LV2/CLAP/VST3/X11/Win32 bugs, JNI null-checks/locks, BLE MIDI, `MainActivity` lifecycle/I/O, parser & `userdsp_wasm` bounds. | Low / `1×` | **Shipped (`v5.60` / `5.5.14`, `code 85`)** |
| **Wave 2 (P1)** | Unified LiteRT + `onTrimMemory()`, Compose `drawWithCache`/`derivedStateOf`/`@Immutable`, single `wasm3`, ASan/UBSan CI (`5` suites), Android CI (`0` lint errors), R8 (`22.2 MB`, `-57%`). | Low–Med / `1.5–2×` | **Shipped (`v5.61`–`v5.62` / `5.5.15`–`5.5.17 LTS`, `code 86–88`)** |
| **Wave 3A (P2)** | Incremental splits of `FaceplateState.kt` / `ed_crv_handle()` & `fl_orig/` kernel isolation. | Medium / `2–3×` | **Tier 1 (`R1–R3`), Tier 2A (`R4c` + 13), Tier 2B (`+24` → `59`) & `Ola R5` Shipped (`v5.63–v5.65` / `5.5.18–5.5.20`)** |
| **Wave 3B (Total Core Refactor)** | Remove unity-build & encapsulate `~844` globals into `fl_core_t*`. | Very High / `8–15×` | **Deferred to Clean-Room V2** |

### Tier 1 Provenance & Kernel Isolation Results (`v5.63` / `Studio 5.5.18`, `code = 89`)

Measured by `python tools/audit_provenance.py --strict --report` (`0` missing SPDX headers, `0` `fl_orig/` GPL header leaks):

| Repo | Total | Bucket A (Permissive) | Bucket B (Adapter on GPL) | Bucket B (Isolated Zero-GPL) | Bucket C (LGPL Optional) | Bucket C (Third-Party GPL) |
|---|---:|---:|---:|---:|---:|---:|
| **Core** | `736` files / `390,416` LOC | `293` / `103,033` (`26.4%`) | `163` / `108,164` (`27.7%`) | **`16` / `5,644` (`1.4%`)** | `1` / `272` (`0.1%`) | `263` / `173,303` (`44.4%`) |
| **Studio** | `209` files / `98,977` LOC | `2` / `1,497` (`1.5%`) | `54` / `28,176` (`28.5%`) | **`18` / `10,677` (`10.8%`)** | — | `135` / `58,627` (`59.2%`) |

- **Ola R1:** `PROVENANCE_MANIFEST.json` in both repos + `audit_provenance.py --strict` in Layer-0 `audit_static_invariants.py` + `270` Core & `2` `mts_esp` SPDX headers + dual-license `MPL-2.0 OR GPL-3.0-only` on `fl_simd.h`, `fl_hal.h`, `fl_mc_posix.{h,c}`.
- **Ola R2:** Split `FaceplateState.kt` (`6,782 → 1,783` LOC, `-73.7%`) into `protocol/WorkstationSysEx.kt`, `protocol/WorkstationSysExReplies.kt`, `state/WorkstationDeckModels.kt`, and `state/WorkstationEngineCatalog.kt`; eliminated raw `0xF0`/`0x7D` SysEx builders across 9 UI files; added `ProtocolBoundaryTest`.
- **Ola R3:** Extracted 10 pure C11 zero-GPL kernels under `firmware/src/fl_orig/kernels/` (`ITER-MOD`, `WASSERSTEIN`, `PHISEM`, `PORT-HAM`, `QUANTUM`, `MORPHO-RD`, `TZFM-LPG`, `WIND-BOW`, `TEXTURA`, `RAVE-AI`), fixed 3 file-scope globals in `eng_wasserstein.c`, fixed `flm_fold_F2` periodicity and double-precision `flm_tanh_adaa1`, and wired `tests/test_fl_orig_kernels_standalone.c` into both `arm64-sbc-cross-compile` and `linux-x64-asan-ubsan` CI (`6th` suite).

### Tier 2A Provenance & Kernel Isolation Results (`v5.64` / `Studio 5.5.19`, `code = 90`)

Measured by `python tools/audit_provenance.py --strict --report` (`0` missing SPDX headers, `0` `fl_orig/` GPL header leaks):

| Repo | Total | Bucket A (Permissive) | Bucket B (Adapter on GPL) | Bucket B (Isolated Zero-GPL) | Bucket C (LGPL Optional) | Bucket C (Third-Party GPL) |
|---|---:|---:|---:|---:|---:|---:|
| **Core (`v5.63`)** | `736` files / `390,416` LOC | `293` / `103,033` (`26.4%`) | `163` / `108,164` (`27.7%`) | `16` / `5,644` (`1.4%`) | `1` / `272` (`0.1%`) | `263` / `173,303` (`44.4%`) |
| **Core (`v5.64`)** | `762` files / `390,271` LOC | `293` / `103,033` (`26.4%`) | `163` / `101,678` (`26.1%`) | **`42` / `13,374` (`3.4%`)** | `1` / `272` (`0.1%`) | `263` / `171,914` (`44.0%`) |
| **Studio (`5.5.19`)** | `209` files / `98,977` LOC | `2` / `1,497` (`1.5%`) | `54` / `28,176` (`28.5%`) | **`18` / `10,677` (`10.8%`)** | — | `135` / `58,627` (`59.2%`) |

- **Added in Tier 2A (`+26` isolated files, `+7,730` LOC vs `v5.63` release):** `fl_orig_wdf.h`, `5` FX kernels (`DISPR`, `DYNEQ`, `EBU R128 4× FIR TP`, `TUBE RACK`, `FEM 3D`), `6` sequencer primitives (`Aksak`, `FL-PAT v2`, `Symbolic Groove`, `Canon`, `ChordCond`, `Polyrhythm`), and `13` flagship engines + `ADD512` NEON (`ADDITIVE-64`, `PIANO-PM`, `COLLIDE-NL`, `CHEBYSHEV`, `SUBHARM`, `LPC-BEND`, `GENDYN`, `GLISSON`, `BRASS-LIP`, `BYTEBEAT` compiler+VM, `GRIMM`, `FRODHES`, `NOISE PRO`).
- **Remaining Tier 2B Backlog (Optional):** Extract remaining `15` flagship original engines + `seq_gen_acad`/`seq_gen_frontier`/`ul_gen_editor` into `fl_orig/` when desired.

### Tier 2B & `Ola R5` Provenance & Protocol Dispatch Results (`v5.65` / `Studio 5.5.20`, `code = 91`)

Measured by `python tools/audit_provenance.py --strict --report` (`0` missing SPDX headers, `0` `fl_orig/` GPL header leaks; Studio now scans `native/rfmcore/`):

| Repo | Total | Bucket A (Permissive) | Bucket B (Adapter on GPL) | Bucket B (Isolated Zero-GPL) | Bucket C (LGPL Optional) | Bucket C (Third-Party GPL) |
|---|---:|---:|---:|---:|---:|---:|
| **Core (`v5.64`)** | `762` files / `390,271` LOC | `293` / `103,033` (`26.4%`) | `163` / `101,678` (`26.1%`) | `42` / `13,374` (`3.4%`) | `1` / `272` (`0.1%`) | `263` / `171,914` (`44.0%`) |
| **Core (`v5.65`)** | `788` files / `394,005` LOC | `293` / `103,083` (`26.2%`) | `160` / `86,415` (`21.9%`) | **`66` / `30,003` (`7.6%`)** | `1` / `272` (`0.1%`) | `268` / `174,232` (`44.2%`) |
| **Studio (`5.5.20`, incl. `native/rfmcore/`)** | `254` files / `116,940` LOC | `6` / `4,650` (`4.0%`) | `55` / `28,616` (`24.5%`) | **`19` / `10,950` (`9.4%`)** | — | `174` / `72,724` (`62.2%`) |

- **Added in Tier 2B (`+24` isolated files, `+16,629` LOC vs `v5.64`):** `4` FX/spatial (`ambi_vbap`, `mosaic_embed`, `spfrz`, `htune`), `3` generative sequencer modules (`seq_gen_acad`, `seq_gen_frontier`, `gen_editor`), and `16` flagship engines (`17` headers: `wavelet`, `tapetron`, `plate_2d`, `phase_voc`, `pulsar`, `scanned`, `neural`, `spectra_sms`, `attractor`, `bs2`, `seeds`, `swarm_3d`, `wguide`, `voxpro`, `mosaic`, `voxsing_g2p`, `voxsing`) → **`59` standalone zero-GPL modules**.
- **`Ola R5`:** `ed_crv_op94_v5.c` + `ed_crv_fx_perf.c` + `ed_crv_dispatch_fn()` (`-763` LOC in `editor_crv.c`); explicit `BUCKET_C_THIRD_PARTY_GPL` manifest overrides (`ul_vapro_wdf.h`, `eng_surge.c`, `eng_hex.c`); `SymbolicGrooveEngine.cpp` wired to `fl_sg_snap_mask()`; `V548ParitySysEx.kt` moved to `ui/faceplate/protocol/`. Documented in Tutorials `41` & `42` (`v5.66` / `5.5.21` also gated `do_fade` after `voice_steal_fade()` and fixed signed SAV passivity in `#86 COLLIDE-NL`).

### Tier 2C & `Ola R6` Provenance & God-File Split Results (`v5.67` / `Studio 5.5.22`, `code = 93`)

Measured by `python tools/audit_provenance.py --strict --report` (`0` missing SPDX headers, `0` `fl_orig/` GPL header leaks):

| Repo | Total | Bucket A (Permissive) | Bucket B (Adapter on GPL) | Bucket B (Isolated Zero-GPL) | Bucket C (LGPL Optional) | Bucket C (Third-Party GPL) |
|---|---:|---:|---:|---:|---:|---:|
| **Core (`v5.67`)** | `796` files / `395,616` LOC | `293` / `103,083` (`26.1%`) | `160` / `81,507` (`20.6%`) | **`71` / `36,498` (`9.2%`)** | `1` / `272` (`0.1%`) | `271` / `174,256` (`44.0%`) |
| **Studio (`5.5.22`, incl. `native/rfmcore/`)** | `254` files / `116,946` LOC | `6` / `4,650` (`4.0%`) | `55` / `28,618` (`24.5%`) | **`19` / `10,953` (`9.4%`)** | — | `174` / `72,725` (`62.2%`) |

- **Added in Tier 2C (`+5` pure C11 engine kernels, `+6,490` LOC → `100%` of original solo-authored engines isolated in `fl_orig/`):** `fauna_kernel.h` (`2,276` LOC; `eng_fauna.c` `2,475 → 357`), `vapro_kernel.h` (`313` LOC; `ul_vapro_wdf.h` kept in `eng_vapro.c`), `vitalis_spectral_kernel.h` (`1,070` LOC; `eng_vitalis.c` `2,875 → 2,064`), `grnsm_kernel.h` (`834` LOC; `eng_grnsm.c` `1,018 → 618`), and `hyper8_kernel.h` (`1,997` LOC; `eng_hyper8.c` `4,033 → 2,630`; `fmx_mipmap.h` isolated via callback). Verified `+0.00 dLUFS` drift (`0 / 73` engines flagged by `diff_engine_audio_qa.py`).
- **`Ola R6` Surgical God-File Splits (`−4,163` LOC):** `ui_graph.c` (`8,826 → 6,971`, **`−1,855`** → `ui_graph_panels_hd.c`), `project.c` (`4,697 → 2,969`, **`−1,728`** → `project_f12.c`), and `fx.c` (`3,524 → 2,944`, **`−580`** → `fx_buses.c`). Tooling (`audit_static_invariants.py`, `sync_github_about.py`) updated to read `fx_buses.c`. Documented in [Tutorial 43](tutorials/43_tier2c_full_engine_isolation_and_god_file_modularity.md).

### V1 Gold (`v5.68` / `Studio 5.5.23`, `code = 94`) Final Metrics

Measured by `python tools/audit_provenance.py --strict --report` (`0` missing SPDX headers, `0` `fl_orig/` GPL header leaks):

| Repo | Total | Bucket A (Permissive) | Bucket B (Adapter on GPL) | Bucket B (Isolated Zero-GPL) | Bucket C (LGPL Optional) | Bucket C (Third-Party GPL) |
|---|---:|---:|---:|---:|---:|---:|
| **Core (`v5.68`)** | `800` files / `397,763` LOC | `293` / `103,083` (`25.9%`) | `160` / `81,507` (`20.5%`) | **`72` / `39,165` (`9.8%`)** | `1` / `272` (`0.1%`) | `274` / `173,736` (`43.7%`) |
| **Studio (`5.5.23`, incl. `native/rfmcore/`)** | `257` files / `117,119` LOC | `6` / `4,650` (`4.0%`) | `55` / `28,618` (`24.4%`) | **`19` / `10,953` (`9.4%`)** | — | `177` / `72,898` (`62.2%`) |

- **Bloque A (`#88 MODULAR-X` + `65/65` standalone):** Isolated `modular_x_kernel.h` (`767` LOC; `eng_modular_x.c` `1,174 → 630` LOC), fixed `eng_hyper8.c:1900` `-Wpointer-sign`, and extended `test_fl_orig_kernels_standalone.c` `59 → 65` modules (`65/65 PASS` native + `-DFL_SIMD_FORCE_SCALAR=1` + ARM64 NDK clang `-Werror`).
- **Bloque B (`Ola R7`, `−8,962` LOC):** Core `editor_crv.c` (`6,504 → 2,503` → `ed_crv_ws_ops.c` + `ed_crv_ext_ops.c`, `−4,001`) & `ui_graph.c` (`6,971 → 5,913` → `ui_graph_home_hd.c`, `−1,058`); Android `SoundLabV100Panels.kt` (`3,874 → 1,121` → `SoundLabUserDspAiPanels.kt` + `SoundLabMixerSurgePanels.kt`, `−2,753`) & `WorkstationControls.kt` (`3,507 → 2,357` → `WorkstationKnobsAndRails.kt`, `−1,150`).
- **Bloque C (Top-6 SIMD `1.74×` + Fuzz CI + DAW `/W3`):** Combined Top-6 `chord4` reduced `733.36 → 420.59 µs` (`−42.6%`; `0/73` engines flagged by `diff_engine_audio_qa.py`); added `tests/test_parsers_fuzz_asan.c` (`2,404` deterministic cases, 7th CI `ASan+UBSan` suite); enabled `/W3` / `-Wall -Wextra` on `userdsp_wasm.cpp` in `daw/CMakeLists.txt` (`VERSION 5.68.0`). Documented in [Tutorial 44](tutorials/44_v1_gold_simd_top6_isolation_and_parser_fuzz_ci.md).

### V1 Gold Final (`v5.69` / `Studio 5.5.24`, `code = 95`) Metrics

Measured by `python tools/audit_provenance.py --strict --report` (`0` missing SPDX headers, `0` `fl_orig/` GPL header leaks):

| Repo | Total | Bucket A (Permissive) | Bucket B (Adapter on GPL) | Bucket B (Isolated Zero-GPL) | Bucket C (LGPL Optional) | Bucket C (Third-Party GPL) |
|---|---:|---:|---:|---:|---:|---:|
| **Core (`v5.69`)** | `806` files / `399,822` LOC | `293` / `103,083` (`25.8%`) | `160` / `81,507` (`20.4%`) | **`72` / `41,192` (`10.3%`)** | `1` / `272` (`0.1%`) | `280` / `173,768` (`43.5%`) |
| **Studio (`5.5.24`, incl. `native/rfmcore/`)** | `258` files / `114,441` LOC | `5` / `1,887` (`1.6%`) | `55` / `28,618` (`25.0%`) | **`19` / `10,953` (`9.6%`)** | — | `179` / `72,983` (`63.8%`) |

- **Bloque 1 (Single-Source `UserDspWasm.cpp`/`wasm3`, `−2,568` LOC):** Added `FL_USERDSP_API` in `userdsp_wasm.h`, moved `FL_ROOT` detection above `fl_wasm3`/`rfmcore` in `RemoteFM1Android/native/CMakeLists.txt` (fixing `FL_HAS_ORIG_SYMGROOVE=1`), deleted duplicate `native/rfmcore/UserDspWasm.cpp`, and linked both `librfmcore.so` and `libfm1core_frankenlucca.so` to `libfl_wasm3.so` (net `−49,264 B` `.so`; **`21.21 MB`** R8 APK).
- **Bloque 2 (`Ola R8`, `−6,791` LOC; `Ola R7+R8` `−15,753` LOC):** Core `ui_graph.c` (`5,913 → 4,383` → `ui_graph_roll_hd.c` + `ui_graph_right_hd.c`), `ts_ui.c` (`3,468 → 783` → `ts_ui_cards.c` + `ts_ui_draw.c`), `ui.c` (`4,185 → 3,562` → `ui_pages_ul.c`), `voice.c` (`3,005 → 2,461` → `voice_mod_lfo.c`); Android `PresetBrowserOverlay.kt` (`2,476 → 1,067` → `PresetBrowserColumns.kt` + `PresetBrowserDialogs.kt`).
- **Bloque 3 (2nd Top-6 SIMD `1.67×`; Top-12 `1.71×`):** Combined 2nd Top-6 `chord4` reduced `599.90 → 359.46 µs` (`−40.1%`; cumulative Top-12 `1,333.26 → 780.05 µs`, `−41.5%`; `72/73` engines `< 94 µs`; `0/73` engines flagged by `diff_engine_audio_qa.py`; Wasm `/demo/` `30.7% → 25.0%` RT).
- **Bloque 4 (`TSan` + `dev.detekt 2.0` CI):** Added `tests/test_mc_posix_tsan.c` under `-fsanitize=thread` in `.github/workflows/ci.yml` and `dev.detekt 2.0.0-alpha.8` (`config/detekt/detekt.yml`, `102`-entry `baseline.xml`, `0` new issues) in `.github/workflows/android-ci.yml`. Documented in [Tutorial 45](tutorials/45_v1_gold_final_userdsp_simd_top12_ola_r8_and_tsan_detekt_ci.md).

### V1 LTS Seal (`v5.70` / `Studio 5.5.25`, `code = 96`) Final Hardening (`~8.6 / 10`)
- **`TSan` strict POSIX C11 fix:** `tests/test_mc_posix_tsan.c` now defines `_POSIX_C_SOURCE 200809L` and uses `nanosleep()` instead of `usleep()`, enabling the CI `TSan` multi-core race test under `-std=c11 -Wall -Wextra -Werror`.
- **DAW RT-safety, cardinality & single-source version:** `fl_daw_process()` uses non-blocking `daw_trylock()` (outputs clean silence if UI/state holds mutex), `fl_vst3.cpp` reports honest single-instance `cardinality = 1` matching `g_daw_in_use`, and `daw/CMakeLists.txt` exports `FL_DAW_VERSION_STR` (`5.70.0`) to `fl_vst3.cpp` and `fl_clap.c`.
- **`RtNeuralInsert` deterministic reset:** triggers lock-free GRU hidden-state reset (`resetPending_`) on any model transition (`NN-TUBE ↔ NN-TAPE` as well as `→ MODEL_OFF`).
- **Android rotation/USB stability & coroutine safety:** added `android:configChanges` on `.MainActivity` and removed duplicate `.*\.syx` `<intent-filter>` in `AndroidManifest.xml`; added `util/Coroutines.kt` (`runCatchingCancellable`) applied to `NpuForgeDeckCard.kt` & `BasicPitchRunner.kt`, replaced the last silent `catch (_: Throwable)` in `BleMidiManager.kt`, and added `CoroutineSafetyTest.kt`.
- **Result:** Practical V1 engineering ceiling reached (**`6.9 → 8.3 → ~8.6 / 10`**) with `0` DSP/preset/`.f12` regressions; deeper structural changes (unity-build, `~692` globals, MVVM, Hexagon QNN) stay reserved for **Staged Clean-Room V2**.

---

## 5. Staged Clean-Room V2 Strategy (Open-Core · Day-0 Seeded)

> **Status:** **Initialized (Day-0 Seeded)** from the sealed **`v5.70` / `Studio 5.5.25` LTS (`~8.6 / 10`)** baseline in two sibling repositories:
> - **Core:** `FrankenLucca V2` (`Apache-2.0` — portable C11/C++17 Core + `CLAP`/`VST3`/`AUv2` DAW + Wasm + ARM64 SBC)
> - **Android Host:** `FrankenLucca Studio Pro` (Proprietary Commercial, `LicenseRef-FrankenLucca-Commercial`, `applicationId = org.frankenlucca.studiopro` — Kotlin/Compose MVVM + Qualcomm QNN Hexagon NPU / MediaTek NeuroPilot)

### Why a Separate Staged V2 Repo Beats In-Place Refactoring
- **You cannot incrementally "de-GPL" V1:** as long as a binary links even 1% `GPL-3.0-only` code (e.g., `felucca.c` or `RFMEngine.cpp`), 100% of the binary remains GPL-3.0 and incompatible with proprietary vendor NPU SDKs (Qualcomm QNN / MediaTek NeuroPilot).
- **V2 is ~3–4× smaller than V1:** dropping the duplicated `800×600` LCD framebuffer, `185` legacy LCD pages, `ED_CRV`/SysEx bridge, and FM-1 MCU mocks reduces scope from `~591k LOC` (V1) to **`~50–70k LOC` for a functional MVF with Hexagon NPU** (`~120–160k LOC` for full flagship parity).

### 3 License Provenance Buckets (`v5.70` Verified Inventory)
1. **Bucket A — Already Permissive (reusable directly with attribution):**
   - `third_party/` (`~279.8k LOC`): `RTNeural` (`BSD-3`), `wasm3` (`MIT`), `signalsmith-dsp/linear/stretch` (`MIT`), `chowdsp_wdf` (`BSD-3`), `libebur128` (`MIT`), `audio_decoders` (`MIT/PD`), `libMTSClient` (`0BSD`), `lzfse` (`BSD-3`), `Basic Pitch` (`Apache-2.0`), `Oboe` (`Apache-2.0`), `LiteRT` (`Apache-2.0`).
   - Permissive DSP inside `firmware/src/` (`293` files / `103,083` LOC): **Mutable Instruments** (`eurorack`/`stmlib`, `261` files / `~98k LOC`, **`MIT`**), **Dexed `msfa` (`FM6`)** (`Apache-2.0`), **Hügelton `Felucca-Engines`** (`ANALOG`/`LOFI`/`TRIO`/`WHEEL`/`NOISE`/`PHASE`, **`MIT`**), **`DaisySP` / Airwindows / `klattsch`** (`MIT`), **`Saadet` (`P5`) & `fm1-base` (`keytouch`)** (`MPL-2.0`), and `CC0`/`OFL` samples & fonts.
2. **Bucket B — Solo-Authored Isolated Zero-GPL (already extracted & verified standalone at `v5.70`):**
   - **Core (`72` files / `41,192` LOC = `10.3%`, `65/65` standalone modules verified under `-std=c11 -Wall -Wextra -Werror` on x86 SIMD, scalar, ARM64 NEON, and `ASan+UBSan`):**
     - `firmware/src/fl_orig/` (`68` files): `3` base headers (`fl_orig_math.h`, `fl_orig_dsp.h`, `fl_orig_wdf.h`) + **`47` standalone engine kernels** (`100%` of original solo-authored engines incl. `VITALIS`, `HYPER8`, `VA PRO`, `FAUNA`, `SEEDS`, `VOX PRO`, `LYRIC-VOX`, `COLLIDE-NL`, `TAPE-TRON`, `ADDITIVE-512`, `MODULAR-X`, `RAVE-AI`, `MOSAIC`, `GENDYN`, `WAVELET`, `GLISSON`, `TEXTURA`, etc.) + **`9` FX/spatial modules** (`DISPR`, `DYNEQ`, `EBU R128 4× FIR TP`, `TUBE RACK`, `FEM 3D`, `ambi_vbap`, `mosaic_embed`, `spfrz`, `htune`) + **`9` sequencer/generative modules** (`Aksak`, `FL-PAT v2`, `Symbolic Groove`, `Canon`, `ChordCond`, `Polyrhythm`, `seq_gen_acad`, `seq_gen_frontier`, `gen_editor`).
     - `4` dual-licensed (`MPL-2.0 OR GPL-3.0-only`) infrastructure files: `fl_simd.h`, `platform/fl_hal.h`, `platform/fl_mc_posix.{h,c}` (`TSan`-verified).
   - **Studio (`~25` zero-GPL / dual-licensed files in `RemoteFM1Android`):** `Coroutines.kt`, `MidiLearn.kt`, `MidiMap.kt`, `BasicPitchRunner.kt`, `HexagonAiCompanion.kt`, `HexagonQnnRunner.kt`, `RtNeuralInsert.{h,cpp}`, `RFMMidiMap.{h,cpp}`, `UserDspWasm.h`, plus clean design references (`WorkstationDeckModels.kt`, `WorkstationEngineCatalog.kt`).
3. **Bucket C — Third-Party `GPL-3.0-only` Code (strictly excluded from V2):**
   - `Felucca` core/LCD shell (`firmware/src/*.c`, `~65.9k LOC`), `RemoteFM1` Android host base (`~300` attributed files), and FM-1 community GPL ports (`Caravel`, `Stallion`, `Surge XT`/`sst-filters`, `Tessera`, `Quantum GammaWave`, `Guru-600`, `DUELL`, `Skiff`, `FuMi-1`, `KARMA/LXR-02`).
   - For desktop DAWs, use **`CLAP` (`MIT`) + `clap-wrapper` (`MIT`)** to emit **`VST3` + `AUv2` + Standalone** with **zero GPL**.

### Staged Vertical Milestones (Calibrated to `v5.70` Baseline · Multiples of Wave 1 Effort)

| Stage | Concrete Deliverable (100% GPL-free from Commit #1) | Est. LOC | Effort vs. Wave 1 | Unlocks |
|---|---|---:|---:|---|
| **Fase 0 — Core Kernel, HAL, CLAP & CI** | Multi-instance `fl_core_t*` (`0` globals), `fl_hal_host_t`, lock-free SPSC queues (`C11 _Atomic`), `fl_simd.h` + `fl_mc_posix`, voice/env/LFO/SMAT, TLV schema, **CLAP + `clap-wrapper`**, `audit_zero_gpl.py`, CI **ASan/UBSan/TSan**, BS.1770-4 gate. | `~10–14k` | **`2.5×–4×`** *(was `3×–5×`)* | True multi-instance DAW plugin + hardened CI. |
| **Fase 1 — Sound MVF (`fl_orig/` + Permissive)** | `16–20` flagship engines via `fl_engine_vtable_t` (reusing `fl_orig/kernels/` + `MI` + `Dexed` + `Hügelton MIT` + `P5`) + `fl_orig/fx/` + `UserDspWasm` (`wasm3` MIT w/ fuel metering) + `~300–400` audited presets (`BS.1770-4` / MFCC / `clarity`). | `~14–20k` *(glue + new)* | **`2×–3.5×`** *(was `4×–6×`)* | Flagship-grade sound engine, zero GPL lines. |
| **Fase 2 — Studio Pro Android + Hexagon NPU** | Clean Kotlin/Compose MVVM app (`org.frankenlucca.studiopro`), hardened typed JNI over `fl_core_t*`, `Oboe`, USB/BLE MIDI, single `LiteRtRuntimeManager` with **active Qualcomm QNN Hexagon HTP NPU / MediaTek NeuroPilot**, R8 + `detekt 2.0` from Day 1. | `~22–32k` | **`5×–8×`** *(was `6×–10×`)* | **Key milestone:** Release APK on `OPD2514` with real Hexagon NPU (side-by-side with V1). |
| **Fase 3 — Sequencing & Macro Composer** | Multi-track 1024-step sequencer + `G3:GEN LAB` (porting the `9` `fl_orig/seq/` modules) + clean-room macro composer from academic specs (zero Tessera/Skiff GPL) + `MTS-ESP` (`0BSD`). | `~8–12k` | **`2×–3×`** *(was `3×–4×`)* | Full live & composition workstation. |
| **Fase 4+ — On-Demand Expansion** | Remaining `47` `fl_orig/` kernels, Zavalishin ZDF filters, Wasm `/demo/` V2, Raspberry Pi 5 / CM5 SBC, and commercial packaging. | `~2–4k`/mod | **`1×–2×`/mod** | Modular zero-debt growth. |

- **Total to functional tablet MVF with active Hexagon NPU (Fases 0 + 1 + 2):** **`~9.5×–15.5×` Wave 1** (**~25–30% faster** than the original `v5.61` `13×–21×` estimate thanks to `v5.63–v5.70` isolation work), split into **7–10 pausable micro-iterations** (`~1.5×–2.5×` Wave 1 each).

### Clean-Room Legal Hygiene & Locked Open-Core License Model
- **Strict Clean-Room Isolation:** Develop solely in the two clean V2 repositories using Bucket A permissive code, solo-authored Bucket B `fl_orig/`/`platform/` code, functional specs, and peer-reviewed academic references ([`docs/ENGINE_ACADEMIC_REFERENCES.md`](ENGINE_ACADEMIC_REFERENCES.md), [`docs/ENV_LFO_FX_ACADEMIC_AUDIT.md`](ENV_LFO_FX_ACADEMIC_AUDIT.md), [`docs/SEQUENCER_ACADEMIC_REFERENCES.md`](SEQUENCER_ACADEMIC_REFERENCES.md)) — never translate third-party GPL code line-by-line. Enforce `tools/audit_zero_gpl.py` (`0%` GPL/AGPL/LGPL) in CI from Commit #1.
- **Locked License Model — Open-Core:**
  - `FrankenLucca V2` (Core DSP, HAL, DAW wrappers, Wasm, SBC): **`Apache-2.0`**
  - `FrankenLucca Studio Pro` (Android MVVM app, Qualcomm QNN Hexagon NPU / MediaTek NeuroPilot integration, commercial packs): **Proprietary Commercial (`LicenseRef-FrankenLucca-Commercial`, All Rights Reserved)**
  - *(Confirm final commercial licensing terms and EULA with an IP/software attorney prior to public commercial distribution.)*

*Cross-references:* [`docs/ROADMAP.md`](ROADMAP.md) · [`docs/ENGINE_ACADEMIC_REFERENCES.md`](ENGINE_ACADEMIC_REFERENCES.md) · [`docs/ENV_LFO_FX_ACADEMIC_AUDIT.md`](ENV_LFO_FX_ACADEMIC_AUDIT.md) · [`docs/SEQUENCER_ACADEMIC_REFERENCES.md`](SEQUENCER_ACADEMIC_REFERENCES.md)

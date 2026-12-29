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
| **Wave 2 (P1)** | Unified LiteRT + `onTrimMemory()`, Compose `drawWithCache`/`derivedStateOf`/`@Immutable`, single `wasm3`, ASan/UBSan CI, Android CI, R8. | Low–Med / `1.5–2×` | Planned (Stage 2) |
| **Wave 3A (P2)** | Incremental splits of `FaceplateState.kt` / `ed_crv_handle()` when modified. | Medium / `2–3×` | Opportunistic |
| **Wave 3B (Total Core Refactor)** | Remove unity-build & encapsulate `~844` globals into `fl_core_t*`. | Very High / `8–15×` | **Deferred to Clean-Room (Horizon 4)** |

*Cross-references:* [`docs/ROADMAP.md`](ROADMAP.md) · [`docs/ENGINE_ACADEMIC_REFERENCES.md`](ENGINE_ACADEMIC_REFERENCES.md) · [`docs/ENV_LFO_FX_ACADEMIC_AUDIT.md`](ENV_LFO_FX_ACADEMIC_AUDIT.md) · [`docs/SEQUENCER_ACADEMIC_REFERENCES.md`](SEQUENCER_ACADEMIC_REFERENCES.md)

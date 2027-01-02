# FrankenLucca Unleashed `v5.71` (V1 Maintenance LTS Patch) — Release Notes

**Release Pairing:** `FrankenLucca Unleashed v5.71` + `FrankenLucca Studio 5.5.26` (`versionCode = 97`)  
**Scope:** Targeted Maintenance LTS bug-fix patch resolving confirmed P0/P1/P2 defects across Core DSP/State, Multi-Core, WASM sandbox, Native DAW (VST3/CLAP/LV2/GUI), and WebAssembly `/demo/` with **zero** intentional preset tonal drift (`#73 TEXTURA` cutoff and `m->fine` intentionally unchanged) and **zero** `.f12` format changes.

## What's Fixed
- **WASM Sandbox Bounds & Arithmetic Safety (`userdsp_wasm.cpp`, `bytebeat_kernel.h`):** Added `uint64_t` overflow wrap checks for `__heap_base` and all `process()` audio/scratch buffer offsets; clamped `FL_BB_OP_MOD` (preventing `INT32_MIN % -1` SIGFPE) and converted `FL_BB_OP_ABS` to unsigned arithmetic.
- **POSIX / Android Multi-Core & ADPF Lifecycle (`platform/fl_mc_posix.c`):** Added `fl_mc_wait_all()` inside `fl_mc_shutdown()`, prevented workers from overwriting `FL_ST_STOP` back to `FL_ST_IDLE`, treated `FL_ST_STOP` as terminal in `fl_mc_wait_all()`, added bounded worker TID publish wait in POSIX `fl_mc_init()` (with `<time.h>` for strict `-std=c11 -Werror`), and guarded ADPF lifecycle calls with `_Atomic int fl_adpf_active`.
- **Voice, Preset & Protocol Dispatch (`editor_crv.c`, `ul_modpro.c`, `voice.c`, `upreset.c`, `ui_graph*.c`, `drum808.c`, `dx_units.h`, `voice_mod_lfo.c`):**
  - Fixed `op 95` (Internal Resampling), `op 96` (MORPHO-RD), and `[94, 0]` transport query routing conflicts.
  - Fixed `rel_trig` stuck-note hang in `env_tick()` and `env2_tick()`.
  - Added missing `proj_steps(t->step)` after `ARPP` step copy in `ulp3_apply()`.
  - Added missing `case GR_FLAV_LOCK:` handlers in `ul_v548_ui_graph_left` / `right`.
  - Fixed unsigned shift UB before `<< 23` in `drum808.c` and `dx_units.h`, and hoisted `ti` scope in `voice_mod_lfo.c`.
- **Multi-Core WaveScan & Ambisonics Data-Race Fixes (`ul_wavescan.h`, `eng_hyper8.c`, `eng_vitalis.c`, `ul_ambi_vbap.h`, `eng_swarm_3d.c`, `fx.c`):** Added read-only `ul_ws_sample_pos()`, moved `ul_h8_ws` update to `h8_block()`, updated `ul_vtl_ws` strictly on `vi == 0`, fixed `eng_vitalis.c` `q_flags` 4-bit truncation → 5-bit `usr_sel`, and switched Ambisonics FOA summing to per-track `ul_foa_trk_bus[8][4][UL_FOA_BUS_MAX]` merged after `MC_WAIT_ALL()`.
- **Native DAW & GUI Fixes (`vst3_abi.h`, `fl_vst3.cpp`, `moduleinfo.json`, `fl_clap.c`, `fl_daw_core.h/.c`, `fl_daw_gui_*.cpp/.hpp`, `fl_lv2.c`, `frankenlucca.ttl`):**
  - VST3 Linux `IRunLoop`/`ITimerHandler` implemented via nested `TimerBridge` (avoiding `FUnknown` diamond inheritance), `classFlags = 0`, `getControllerClassId` → `kNoInterface`, `moduleinfo.json` (`5.71.0`, `Cardinality: 1`), `initCount_` & `owner_->addRef()`, `streamWriteAll` loop, `kSample64` null checks & FOA/HOA2 mapping.
  - CLAP `clap_write_all`, Win32 `!is_floating`, `fl_clap_gui_destroy` in `fl_clap_destroy`.
  - Host BPM change caching in VST3 and CLAP so manual BPM changes aren't overwritten every block.
  - DAW core `ambi_out[9][4096]` sizing, clean zeroing on inactive/trylock fail, `daw_trylock` + vocoder input activation in `fl_daw_push_audio_in_f32`, and `fl_daw_peek_sysex_len` guard in LV2.
  - Win32 Direct2D module `HMODULE` + 96 DPI + `WM_CAPTURECHANGED`/`WM_NCDESTROY`, X11 `XFlush`/`ConfigureNotify`/`KeyPress`/`KeyRelease`/wheel release ignore, LV2 UI idle singleton guard, `rectDeckModRow` row indexing, and `frankenlucca.ttl` ranges (`track` max `7.0`, `engine` max `96.0`).
- **WebAssembly `/demo/` (`web/emu/worklet.js`, `web/emu/felucca_web.c`):** Replaced `TextEncoder` in AudioWorklet with ASCII loop, cloned `sentWs`, and wired `ul_voc_ext_active_frames` + `ul_ain_ring_f32`.

## Verification
- Core QA: `audit`, `quick`, `sbc`, `dsp`, `diff_engine_audio_qa.py` vs pre-`v5.71` snapshot (`0` unintended engine/preset regressions), `test_parsers_fuzz_asan`, `test_mc_posix_tsan`.
- Native DAW Release (`5.71.0`): **`CTest 4/4 PASS`**, packaged `FrankenLucca-Unleashed-v5.71-native-daw-bundle.zip`.
- WebAssembly `/demo/`: **`emu: all ok`**.
- Paired Android Host (`5.5.26`, `code = 97`): `testDebugUnitTest`, `lintDebug`, `detekt`, and `OPD2514` physical tablet `smoke` + `full` QA with signed Release APK restored.

# Release Notes — FrankenLucca Unleashed `v5.60`

**Release Pairing:** `FrankenLucca Unleashed v5.60` + `FrankenLucca Studio 5.5.14` (`versionCode = 85`).

**Wave 1 (P0) Hardening — Real-Time Audio Safety, DAW Plugin Fixes, ARM64 Atomics & Parser/WASM Bounds:**

- **Real-Time Audio Safety & ARM64 Memory Ordering:**
  - `ul_rt_telem.h`: Replaced raw `volatile` index toggles with C11 `_Atomic uint32_t` / `__atomic_load_n` / `__atomic_store_n` (`acquire`/`release`) for lock-free double-buffered 60 fps modulation telemetry and active-notes snapshots.
  - `eng_rave_ai.c`: Replaced compiler-only `RING_PUBLISH()` with hardware `RAVE_FENCE_REL()` and atomic `seq` loads/stores across `ul_rave_inject_spectral64()`, `ul_rave_inject_latent()`, and `ul_rave_read_latent()`.
  - Global FTZ/DAZ denormal protection: enabled `fl_audio_ftz_enter()` at `mix_block()` entry (covering all `97` engines, not just `5`) and once at startup in both POSIX and Win32 worker threads (`platform/fl_mc_posix.c`).
  - `mi_fx.cc`: Eagerly initializes `W3FdnReverb` and `W3ConvolverBank` (factory IRs + all track states) inside `mi_w3_bind_fx()` — zero lazy heap allocation on the audio thread.
  - `fl_android_native.c` / `platform/fl_mc_posix.c`: Moved `dlopen("libandroid.so")` ADPF probing out of the first RT audio callback into `fl_adpf_init(128u)` during startup.
- **DAW Plugins (`VST3` / `CLAP` / `LV2` / GUI) — Conservative Hardening:**
  - `fl_vst3.cpp`: Pre-allocated member `kSample64` scratch vectors in `setupProcessing()` (`0` `malloc`/`free` inside `process()`); version synced to `5.60.0`.
  - `fl_lv2.c`: Fixed 8-byte output Atom sequence capacity check (`pos > cap || need > cap - pos`); moved `sx_buf[8192]` off the RT stack into `fl_lv2_t`.
  - `fl_clap.c`: Added persistent `sx_tx_buf[8][8192]` slots inside `fl_clap_t` (fixing dangling/overwritten stack SysEx pointers), wired Linux `CLAP_EXT_TIMER_SUPPORT` (33 ms GUI tick), version synced to `5.60.0`.
  - `fl_daw_core.c`: Atomic `g_daw_in_use`, locked `state_save/load_f11`, `preset_save/load_u1p`, `reset`, `pop_sysex`, `get_param`, `activate/deactivate`, and `userdsp_load/load_bytes/unload`; fixed double-clocked `fm1_ms`/`daw_ticks` when Win32 editor `WM_TIMER` is open; version synced to `v5.60` / `daw/CMakeLists.txt` `5.60.0`.
  - `fl_daw_gui_win32.cpp`: Registers window class with plugin DLL `HINSTANCE` (`GetModuleHandleExW(FROM_ADDRESS)`); skips redundant `Resize()` in `WM_PAINT` when pixel dimensions match.
- **Parsers & `UserDspWasm` Sandbox Hardening:**
  - `ul_usr_smp.h` & `ul_multisample.c`: Guarded float32 WAV import against `NaN` → `int32_t` UB; fixed `uint32_t` underflow in `ul_usr_export_wav()` when `64 <= cap < 112` with `smpl` chunk.
  - `upreset.c`: Initialized `vals[j] = defs[j]` before `params_by_count()` when `np < 8`.
  - `project.c`: Stop parsing `SEQP` subfields cleanly when `off + sz > slen`.
  - `userdsp_wasm.cpp` (both Core and Android copies): 8-byte alignment & 64-bit bounds check on `fl_dsp_alloc`; 64-bit arithmetic + 16 MiB DSP / 64 MiB sandbox cap in Faust init; `applyInitAndParamsLocked()` executed inside `mu_` lock to eliminate hot-reload race; Heavy inline multi-channel output bounds check.
- **Tests Added:** `tests/test_p0_hardening_unit.c` (`8/8 PASS`).

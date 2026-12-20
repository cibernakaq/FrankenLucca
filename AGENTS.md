---
description: Core invariants for FrankenLucca Unleashed (portable C/C++ synth core), Release-only Android tablet deployment, and pointers to modular devkit skills.
---

# FrankenLucca Unleashed — Root Rules

## Architecture & Ownership Boundary (Core-First)
- **FrankenLucca Unleashed (`Felucca Unleashed`) is the synthesizer brain:** ALL synthesis engines (`72` selectable), DSP/FX (`50` inserts + 20-band vocoder), envelopes/LFOs/SMAT 40, sequencers (`1024`-step `SEQ`, `Tessera`, `GEN LAB`, `LINEAR MIDI`, `AI SEQ`), presets, meta-presets, and project state live here in portable C11/C++17.
- **FrankenLucca Studio (`RemoteFM1Android`) is a thin Android host:** Kotlin/Jetpack Compose handles only flagship hardware-inspired UI, touch surfaces, system USB/MIDI/Audio routing, SAF, and the JNI bridge. Never duplicate DSP or sequencing logic in Kotlin.
- **Portability Golden Rule:** Zero Android-, JNI-, or Windows-specific headers or logic inside `firmware/src/`. All platform access goes through `platform/` (`fl_hal.h`, `fl_mc_posix.h`) so the same core builds for Android `arm64-v8a`, Linux ARM64 SBCs (Raspberry Pi 5 / Cortex-A76 with NEON), native DAW plugins (`VST3`/`CLAP`/`LV2`), and WebAssembly `/demo/`.

## Physical Test Tablet Deployment Policy (Release-Only)
Whenever work or `connectedDebugAndroidTest` finishes on a connected physical tablet (e.g. `OPD2514` / `1b0f0788`):
0. **Always bump local version labels before building a new milestone test APK** (`versions.lock.json` in both repos, `firmware/src/felucca.c`, `firmware/src/generated/about_meta.h` via `python tools/sync_github_about.py --sync-in-app --local-only`, top `README.md` badges, and `RemoteFM1Android/app/build.gradle.kts` `versionName`/`versionCode`), so the core UI and Android APK unmistakably display the milestone under test (never confuse users with the previous version label).
1. Remove all `debug` and `.test` packages (`org.frankenlucca.studio.test` and any debug-signed `org.frankenlucca.studio`).
2. Install the signed Release APK (`.\gradlew.bat releaseApk` -> `build/release/FrankenLuccaStudio-<versionName>.apk`) and verify `dumpsys package org.frankenlucca.studio` shows target `versionName`/`versionCode` with **no** `DEBUGGABLE` flag.
3. Push shipped companion Data Packs (`felucca_unleashed-surge_data_pack.zip`, `felucca_unleashed-soundfont_pack.zip`, and any expansion packs/demo `.mid` files) to `/sdcard/Documents/felucca_unleashed/` and `/sdcard/Download/` **without deleting** `States/` or `RemoteFM1/`.

## Quality Gates & Modular Skills (`frankenlucca-devkit`)
Run deterministic verification via `python tools/run_qa.py --profile <quick|dsp|bench|sbc|all|realism|tablet-smoke|tablet-full>` whenever changing core, DSP, or platform code. Detailed runbooks live in `.agents/plugins/frankenlucca-devkit/skills/` (load on demand):
- **`dsp-neon-engineering`**: C/C++ RT-audio rules, `fl_simd.h` (ARM64 NEON/SSE2/scalar), CPU benchmarking, and all mandatory audio audits.
- **`sbc-portability-gate`**: ARM64 Linux SBC cross-compilation (`linux-arm64-sbc`), `fl_hal.h`, header-leak checks, and DAW/Wasm parity.
- **`studio-flagship-ui`**: Kotlin/Compose flagship hardware UI craft, light/dark contrast, 4:3 unobstructed display, `compose-preview`, and `UiControlsExhaustiveTest`.
- **`tablet-release-deploy`**: Automated Release-only deployment script and checks for `OPD2514`.
- **`dual-repo-release`**: Complete 6-step release checklist (`full` vs `patch` mode), Zero-Stale Screenshots, `sync_github_about.py`, `check_versions.py`, GitHub Pages, and `publish_releases.py`.
- **`promo-flyers-bilingual`**: 5-flyer `1080×1350` layout split (`4` Core/Flagship Comparison + `1` Latest Highlights) and EN/ES social copy.

## Permanent Reminders & Roadmap State
- **Immediate Next Milestone (`v5.23` Queue):**
  1. **Fix `ul_showcase.c` Dual-Engine B state leak:** In `firmware/src/unleashed/lote04/ul_showcase.c` (`is_sx_pack` block, ~line 97), set `ul_showcase_active[ti] = 1u;` before `return;`, clear `ul_dual_cfg` / `ul_ar_cfg` / `ul_ins3` in test harnesses' `reset_all()`, and recalibrate `firmware/src/generated/preset_trim_lut.h` via `tools/calibrate_preset_loudness.py`.
  2. **ARM64 NEON (`fl_simd.h`) Vectorization — Top-5 Heaviest Engines:** Vectorize hot loops and verify via `python tools/run_qa.py --profile bench` + `--profile dsp` on `#83 WAVELET` (`92.60 µs`), `#55 HYPER8` (`58.70 µs`), `#82 PLATE-2D` (`54.82 µs`), `#77 CHEBYSHEV` (`48.82 µs`), and `#87 SWARM-3D` (`46.49 µs`).
- **Pending Author External Setup:** `Polar.sh` (`https://polar.sh/cibernakaq`, HTTP `404`) and `Ko-fi` (`https://ko-fi.com/cibernakaq`, HTTP `403`) must be created/verified by the author before uncommenting `.github/FUNDING.yml` and enabling `KOFI_ACTIVE`/`POLAR_ACTIVE` in `SupportCommunity.kt`.
- **UserDspWasm (`wasm3` v0.5.0):** 3-ABI sandbox (`fl_dsp_*`, Heavy `hvcc`, Faust `-lang wasm`) ships in core, DAW, and Android; ongoing expansion covers SAF `.wasm` scanning + MIDI/MPE CC UI polish in `Sound Lab › DSP/AI`.
- **Deferred Hardware Port:** Physical Raspberry Pi 5 / CM5 SBC deployment remains deferred until test hardware is available; keep `linux-arm64-sbc` cross-compilation green in the meantime.

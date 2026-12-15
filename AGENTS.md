---
description: Post-test deployment policy for physical Android test tablets (Release-only native host APK and companion Data Packs)
---

# Physical Test Tablet Deployment Policy

Whenever any work or `connectedDebugAndroidTest` run finishes on a connected physical test tablet (e.g., `OPD2514` / `1b0f0788`):

1. **Remove all `debug` and `.test` Android packages** (`org.frankenlucca.studio.test` and any `debug`-signed `org.frankenlucca.studio`) before ending the task so no `DEBUGGABLE` build remains installed.
2. **Install the signed Release APK** (`.\gradlew.bat releaseApk` -> `build/release/FrankenLuccaStudio-<versionName>.apk`) on the test tablet — which embeds the native `arm64-v8a` `fm1core_frankenlucca` float32 engine directly — and verify `dumpsys package org.frankenlucca.studio` shows the target `versionName` / `versionCode` without `DEBUGGABLE`.
3. **Push all companion Data Packs shipped with the bundle** (`felucca_unleashed-surge_data_pack.zip`, `felucca_unleashed-soundfont_pack.zip`, and any future sample/expansion packs or demo `.mid` files — no `.rfm1` cartridges) to `/sdcard/Documents/felucca_unleashed/` and `/sdcard/Download/` on the tablet without deleting user state folders (`States/`, `RemoteFM1/`), so manual testing always runs on the final Release stack.

# Manuals, Tutorials & Showcase Website Sync Policy

1. **Plan Before Writing:** Outline structure, reading scope, and visual assets before editing manuals or tutorials.
2. **Concise, Engaging & Modular:** Write engaging, scannable prose focused on real current capabilities (zero internal batch/lot history). Keep each tutorial concise (~60–140 lines per part); when broad topics require depth, split them cleanly into ordered, cross-linked parts/chapters with clear progression and high-quality screenshots.
3. **Mandatory Docs & Website Sync on Every Firmware/Host Update:** Every firmware (`Felucca-Unleashed`) or host (`RemoteFM1Android`) update **must** also update:
   - Affected **documentation** across both repositories (`README.md`, `docs/MANUAL.md`, `docs/WORKSTATION-MANUAL.md`, relevant tutorials/cookbooks in `docs/tutorials/`, `docs/RELEASE-NOTES-v<ver>.md`, and refreshed screenshots in `docs/images/` verified to match the surrounding text),
   - **Zero-Stale-Screenshot Full Showcase Refresh (`docs/images/` + `site/assets/img/`):** Never refresh only `tablet_ws_home.png` and `800×600` renders (`render_fb800.c`). On every release/update, recapture and visually verify **all** showcase surfaces against the newly built binary/APK/Wasm — including every tablet view (`tablet_ws_home.png`, `tablet_sound_lab.png`, `tablet_pads_4x4.png`, `tablet_vitalis_wt.png`, `tablet_studio_deck.png`), native desktop DAW GUI (`daw_gui_studio.png`), **and** `web_demo_ws_studio.png` from the latest built `build/emu/` WebAssembly `/demo/` via headless Chrome/CDP — mirror all updated PNGs to `site/assets/img/` and `RemoteFM1Android/docs/images/`, and verify timestamps/content so zero images from prior versions remain on `site/`, and
   - The **GitHub Pages showcase website** in `site/` (`site/index.html`, `site/styles.css`, `site/app.js`, and mirrored `site/assets/img/*.png`), deployed cleanly via `.github/workflows/pages.yml` (`https://cibernakaq.github.io/FrankenLucca/`).

# Release Workflow & Metadata Sync Checklist

When the user asks to prepare or publish a release (or says to proceed with commits/releases across the project), execute **all six steps** in order across **both** `cibernakaq/FrankenLucca` and `cibernakaq/FrankenLucca-Studio` — **never stop after commit/push without updating docs + website, cutting both GitHub Releases, and creating the promo flyers**:

1. **Update Documentation, Tutorials & Showcase Website (`site/`):** Reflect every core and host change in `README.md`, `docs/` manuals/tutorials/release notes, verified screenshots (`docs/images/`), and the `site/` GitHub Pages showcase + `site/assets/img/`.
2. **Synchronize In-App & Dual-Repo `About` Metadata:** Run `python tools/sync_github_about.py --target all --sync-in-app` (or `--local-only` when offline/without `gh` auth) so `firmware/src/generated/about_meta.h` (consumed by `firmware/src/ui_menu.c` and `daw/src/fl_android_native.c`) and the GitHub `About` descriptions for both `cibernakaq/FrankenLucca` and `cibernakaq/FrankenLucca-Studio` stay synchronized with `versions.lock.json` and `core.h`/`fx.c`/`seq.c`.
3. **Verify Monotonic Version Locks:** Run `python tools/check_versions.py --target all` (or `--target felucca`) to confirm `versions.lock.json`, `firmware/src/felucca.c`, `app/build.gradle.kts`, and `README.md` match or advance monotonically.
4. **Commit, Push & Verify GitHub Pages:** Commit and push clean changes to `origin/main` in **both** repositories, and confirm the `site/` showcase deploys cleanly via `.github/workflows/pages.yml` (`https://cibernakaq.github.io/FrankenLucca/`).
5. **Publish Both GitHub Releases (Mandatory):** Run `python tools/publish_releases.py --target all` (preview first with `--dry-run` if needed) to generate `build/SHA256SUMS.txt` and `FrankenLuccaStudio-<ver>.apk.sha256`, create & push tags `v<fw_ver>` and `v<host_ver>`, and create GitHub Releases on **both**:
   - `cibernakaq/FrankenLucca` (`v<fw_ver>` with `FrankenLucca-Unleashed-v<fw_ver>-native-daw-bundle.zip`, `felucca_unleashed-surge_data_pack.zip`, `felucca_unleashed-soundfont_pack.zip`, `demo_sine.wasm`, `SHA256SUMS.txt`, and `docs/RELEASE-NOTES-v<fw_ver>.md`)
   - `cibernakaq/FrankenLucca-Studio` (`v<host_ver>` with `FrankenLuccaStudio-<host_ver>.apk`, `FrankenLuccaStudio-<host_ver>.apk.sha256`, and `docs/RELEASE-NOTES-v<host_ver>.md`)
6. **5 Promo Flyers (`4` core/flagship-comparison + `1` latest highlights) & Bilingual Social Copy (`EN` / `ES`):** Composite `5` updated `1080×1350` promotional flyers using the latest screenshots and write `promo_flyers_and_social_copy.md` with platform-ready Reddit, Facebook, and WhatsApp/X posts in Spanish and English.

# Social Promo Flyers & Bilingual Copy Policy

Whenever publishing or updating either project (`FrankenLucca` or `FrankenLucca-Studio`):

1. **5 Structured High-Resolution Promo Flyers (`1080×1350` PNG — 4 Core & Flagship Comparison + 1 Latest Highlights):** Generate a cohesive batch of **5** sharp promotional flyers (`1080×1350` portrait cards composited cleanly with docked non-overlapping captions from real latest `800×600` firmware/DAW screenshots and tablet captures, saved in the conversation artifact `flyers/` folder and presented in a carousel using forward-slash `/` paths) with the following mandatory split:
   - **Flyers 1–4 (Core Capabilities & Flagship Comparison across `FrankenLucca` Bundle + `FrankenLucca-Studio`):**
     - **Flyer 1 — Synthesis Engines (`69` across `8` families):** Consolidated flagship engines (`SURGE v2`, `HYPER8 v2`, `SEEDS`, `VOX PRO v2` `AUTO-SATB`, `VITALIS`, `FAUNA + MYTHOS`, Afro-Peruvian `#82 PLATE-2D`/`#10 DRUM`, `#84 RAVE-AI`, and `UserDspWasm` `wasm3`).
     - **Flyer 2 — Deep Sculpting, Envelopes, LFOs & FX:** Dual ZDF/WDF filters + `DRAW FLT` 16-band EQ, `DAHDSR` / `13`-env `HYPER8 v2` / `MSEG`, `LFO Chaos` (`PATH 2D` + `STEP8`), `SMAT 40` matrix, `50` FX + `20`-Band Vocoder, and Zero-THD `PRESET FX = AUTHENTIC`.
     - **Flyer 3 — Sequencers, Arpeggiators, Tactile Surfaces & Cross-Platform Ecosystem:** `1024`-step `SEQ` + `ARP -> STEP` + `LINEAR MIDI` + `Tessera` + `GEN LAB` + `AI SEQ`, playing surfaces (`KEYS`/`2ROW`/`4×4 RGB Pads`/`SKIFF`/`XYZ 3D`), Android `NATIVE MC` `float32`, native C++ `VST3`/`CLAP`/`LV2` DAW GUI, ARM64 SBC SDK, and browser `/demo/` Wasm.
     - **Flyer 4 — Comparison vs. Flagship Hardware Synthesizers:** Clear technical comparison against boutique hardware flagships (architecture, modulation depth, `32v/8p` polyphony, offline AI & `.wasm` extensibility) highlighting the Open-Source **"Accessible Flagship"** advantage on an Android tablet + MIDI controller.
   - **Flyer 5 (Latest Iteration Highlights Only):** Highlight exclusively the newest UI, engine, DSP, and workflow breakthroughs shipped in the latest `v<fw_ver>` / `<host_ver>` iterations.
2. **Feature Descriptions + Concise Bilingual Social Copy (`ES` & `EN`):** Deliver `promo_flyers_and_social_copy.md` with concise flyer descriptions plus ready-to-paste, attractive, persuasive social posts in **Spanish (`Español`)** and **English** (Reddit, Facebook, WhatsApp/X) pointing to `https://github.com/cibernakaq/FrankenLucca`, `https://github.com/cibernakaq/FrankenLucca-Studio`, and `https://cibernakaq.github.io/FrankenLucca/demo/`.

# Audio Loudness & RMS Balance Policy

Whenever any synthesis engine, preset, or audio DSP gain path is added or modified:

1. **Mandatory All-Engine RMS Audit:** Compile and run `tests/test_all64_rms_audit.c` (linked against `build/host/mi_obj/mi_dsp.lib`) across all selectable engines (`NENG_SHOWN`) and all built-in presets.
2. **Mandatory Complex-Preset Melody & Polyphonic Stress Audit:** Compile and run `tests/test_all_engines_melody_poly_audit.c` (linked against `build/host/mi_obj/mi_dsp.lib`) testing every engine (`0..NENG_SHOWN-1`) on `1–2` of its heaviest/most complex presets with a single-note legato melody + rapid staccato retriggers + 4-note chord + 6-note cluster + parameter sweep, asserting `0` NaNs, `0` clipping, balanced solo/poly RMS, and click-free sustain/sweep derivative stability.
3. **Loudness & Headroom Targets:** Every engine's average RMS must stay balanced within the `~0.10–0.28` target pocket (no engine `< 0.08` or `> 0.35` avg RMS), with `peak < 0.90`, `0` silent engines, `0` NaNs, and `0` clipping (`>= 0.98` / `> 32767`). Re-run affected engine unit tests after any gain adjustment.

# Audio Quality, Spectral Brightness, Distortion & Dry/Wet Fidelity Policy

Whenever any synthesis engine, preset, or audio DSP bus/FX path is added or modified:

1. **Mandatory Master Quality Control Audit:** Compile and run `tests/test_audio_quality_master_qc.c` across all `NENG_SHOWN` (`69`) selectable engines and all built-in presets on every DSP, preset, or audio bus change.
2. **Distortion, Headroom & Integrity Thresholds:** Verify balanced LUFS/RMS, `0%` unrequested soft-clip/distortion on single notes (`< 0.5%` on 4-note chords), `0` clipping, `0` NaN, and DC offset `< 0.005`.
3. **Spectral Brightness & Dry/Wet Fidelity:** Verify healthy spectral centroid (Hz) and 4-band energy distribution (catching dullness/opacity or harshness regressions) alongside authentic Dry/Wet fidelity on classic engines under `PRESET FX = AUTHENTIC`.
4. **Mandatory All-69 Preset Distinctness Audit:** Compile and run `tests/test_all69_preset_distinctness.c` across all `69` engines (sampling up to `8` presets/engine) verifying every preset renders non-silent, distinct audio (`failed_engines=0`, avoiding silent/duplicate collapse such as `#12 FM6` envelope regression).
5. **Mandatory All-69 No-Click, Legato, Staccato & Chord-Steal Audit:** Compile and run `tests/test_all69_noclick_poly_seq.c` across all `69` engines exercising clean onset, legato overlap, rapid staccato retriggers, and 6+ note chord/steal phases (`0` NaNs, `0` clipping, click-free sustain & block boundaries).

# FrankenLucca Studio Exhaustive UI Controls Test Policy

Whenever Studio UI (`RemoteFM1Android`) or host controls change:

1. **Mandatory Exhaustive UI Regression Run:** Maintain and run `UiControlsExhaustiveTest` covering every interactive control across sole `WS` workstation (`1.50×` default display scale, `DECK` button, auto-enabling `T1..T8`), `PADS`, `LAB` (6-tab edge-to-edge animated hardware Studio Deck), Pitch/Mod wheels, `MUTATE` configurator popover/tab, `ARP->STEP`, `Linear MIDI Track Player`, and `Settings` (`800×600` Diagnostics).
2. **Mod Wheel Non-Return Contract:** Explicitly verify that the Mod Wheel has **no** auto-return on finger release and resets strictly on `RST`, engine change, or preset change.

# Pending Author External Setup (Permanent Reminder)

- `Polar.sh` (`https://polar.sh/cibernakaq`) returned HTTP `404` and `Ko-fi` (`https://ko-fi.com/cibernakaq`) returned HTTP `403`. The author/user still needs to create and verify those external creator accounts before uncommenting `.github/FUNDING.yml` and flipping `KOFI_ACTIVE` / `POLAR_ACTIVE` to `true` in `SupportCommunity.kt`.

# Implemented Milestone Record & Future Roadmap Notes

- **Compiled Plugdata (`hvcc`) & Faust (`.dsp` → `.wasm`) 3-ABI `UserDspWasm` Runtime (`wasm3` v0.5.0):** Shipped inside core (`ENG_USERDSP`), native DAW plugins (`fl_daw_userdsp_*`), and Android host — executes pre-compiled `.wasm` (`fl_dsp_*`, Heavy `hvcc`, Faust `-lang wasm`) safely in `wasm3` with zero on-device `.pd`/`.dsp`/C compilation. Ongoing host expansion covers full SAF `.wasm` scanning + MIDI/MPE CC UI polish in `Sound Lab › DSP/AI`.
- **Deferred Hardware Port:** Physical ARM64 SBC deployment (e.g., Raspberry Pi CM4/5) remains deferred until target test hardware is available.

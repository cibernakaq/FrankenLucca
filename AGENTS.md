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
   - **Zero-Stale-Screenshot Full Showcase Refresh (`docs/images/` + `site/assets/img/`):** Never refresh only `tablet_ws_home.png` and `480×360` renders (`render_fb480.c`). On every release/update, recapture and visually verify **all** showcase surfaces against the newly built binary/APK/Wasm — including every tablet view (`tablet_ws_home.png`, `tablet_sound_lab.png`, `tablet_pads_4x4.png`, `tablet_vitalis_wt.png`, `tablet_ctrl_view.png`) on the physical tablet **and** `web_demo_ws_studio.png` from the latest built `build/emu/` WebAssembly `/demo/` via headless Chrome/CDP — mirror all updated PNGs to `site/assets/img/` and `RemoteFM1Android/docs/images/`, and verify timestamps/content so zero images from prior versions remain on `site/`, and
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
6. **5 Promo Flyers (`3` mature + `2` release highlights) & Bilingual Social Copy (`EN` / `ES`):** Composite `5` updated `1080×1350` promotional flyers using the latest screenshots and write `promo_flyers_and_social_copy.md` with platform-ready Reddit, Facebook, and WhatsApp/X posts in Spanish and English.

# Social Promo Flyers & Bilingual Copy Policy

Whenever publishing or updating either project (`FrankenLucca` or `FrankenLucca-Studio`):

1. **5 Structured High-Resolution Promo Flyers (`1080×1350` PNG — 3 Mature + 2 Release Highlights):** Generate a cohesive batch of **5** sharp promotional flyers (`1080×1350` portrait cards composited cleanly with docked non-overlapping captions from real latest `480×360` screenshots and tablet captures, saved in the conversation artifact `flyers/` folder and presented in a carousel using forward-slash `/` paths) with the following mandatory split:
   - **Flyers 1–3 (Core & Mature Capabilities across `FrankenLucca` Bundle + `FrankenLucca-Studio`):** Present the consolidated, battle-tested flagship architecture (Android tablet `NATIVE MC` `float32` 32v/4p workstation + playing surfaces + MIDI auto-mapping; 70 engines + 50 FX + 20-Band Vocoder + Hexagon NPU AI + Plugdata/Faust `.wasm`; native `VST3`/`CLAP`/`LV2` DAW plugins + ARM64 SBC SDK + browser WebAssembly `/demo/`).
   - **Flyers 4–5 (Latest Release Highlights Only):** Highlight exclusively the newest features, engine upgrades, and workflow breakthroughs introduced in the current `v<fw_ver>` / `<host_ver>` release.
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

# FrankenLucca Studio Exhaustive UI Controls Test Policy

Whenever Studio UI (`RemoteFM1Android`) or host controls change:

1. **Mandatory Exhaustive UI Regression Run:** Maintain and run `UiControlsExhaustiveTest` covering every interactive control across `WS`, `CTRL`, `PADS`, `LAB` (Studio Deck), Pitch/Mod wheels, `MUTATE` configurator popover/tab, `ARP->STEP`, `Linear MIDI Track Player`, and `Settings`.
2. **Mod Wheel Non-Return Contract:** Explicitly verify that the Mod Wheel has **no** auto-return on finger release and resets strictly on `RST`, engine change, or preset change.

# Pending Author External Setup (Permanent Reminder)

- `Polar.sh` (`https://polar.sh/cibernakaq`) returned HTTP `404` and `Ko-fi` (`https://ko-fi.com/cibernakaq`) returned HTTP `403`. The author/user still needs to create and verify those external creator accounts before uncommenting `.github/FUNDING.yml` and flipping `KOFI_ACTIVE` / `POLAR_ACTIVE` to `true` in `SupportCommunity.kt`.

# Future Roadmap Backlog (Permanent Reminder)

- **Compiled Plugdata (`hvcc`) & Faust (`.dsp` → `.wasm`) Full MIDI/MPE Runtime Host (`docs/USER-DSP-PLUGDATA-FAUST-ROADMAP.md`):**
  - Keep **zero on-device `.pd` / `.dsp` / C compilation** in the app: only execute pre-compiled `.wasm` binaries inside `UserDspWasm` (`wasm3`).
  - Connect a lock-free MIDI/MPE/Clock ringbuffer (`Note On/Off`, `Velocity`, `Pitch Bend`, `CC`, `Channel/Poly AT`, `MPE`, `RibbonStrip`, `Macros`, auto-mapped controllers, `MIDI Learn`) into `UserDspWasm`.
  - Auto-detect 3 `.wasm` ABIs inside `wasm3`: extended `fl_dsp_*` (`+ fl_dsp_midi`), standard Heavy (`hvcc` receivers `__hv_notein`/`__hv_ctlin`/`__hv_bendin`/`__hv_touchin`/`__hv_polytouchin` + `@hv_param`), and official Faust `-lang wasm` (`freq`/`gain`/`gate`, `[midi:ctrl]`, JSON params + `env.*` math imports), plus add SAF Import `.wasm` and `/sdcard/Documents/felucca_unleashed/dsp/` scanning in **Sound Lab › `DSP/AI`**.

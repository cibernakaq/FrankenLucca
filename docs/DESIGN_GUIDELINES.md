# FrankenLucca Unleashed & FrankenLucca Studio — Golden Engineering & UX Design Guidelines

This document is the authoritative architectural and user-experience specification for **FrankenLucca Unleashed** (native C/C++ `float32` DSP & UI engine, `daw/` plugins, ARM64 SBC targets, and Browser Wasm `/demo/`) and **FrankenLucca Studio** (`org.frankenlucca.studio` Android workstation host). Every rule below is normative for new features, refactors, presets, host UI changes, and release packaging.

---

## 1. Audio Signal-Flow Rule

All UI page groups MUST strictly follow natural audio and control signal-flow order so sound designers can traverse synthesis, modulation, and effects left-to-right without mental context switching:

```text
Osc / Source ─▶ Sub / Dual ─▶ Mix ─▶ Filter / ZDF / AudioFM ─▶ Envelopes ─▶ LFO / Matrices ─▶ Sends / Inserts ─▶ Chorus / Delay / Reverb / After ─▶ Master ─▶ Out
```

- **Group Ordering (`PAGES[]` in `firmware/src/ui.c`):**
  - **`EDIT`:** `EDIT 1` → `EDIT 2` → engine-specific pages (`FILTER` Bode curve, `VA PRO+`, `WAVE+`, `H8 MACRO`, `PLAITS+`, `BRAIDS+`, `OPERATOR`, `LANES`, `SLICES`) → `DUAL ENG` → `DUAL MOD` → `SUB OSC` → `AUDIO FM` (`DIGI FRM`) → `TWIN FLT` → `TWIN 2/2` → `VOICE` → `VOICE PRO`.
  - **`ENV`:** `ENV` → `ENV DEST` → `CYCLE` → `CYCLE 2` → `ENV 2` → `TIDES 2` → `MSEG`.
  - **`LFO`:** `LFO` → `LFO 2` → `LFO DEST` → `LFO 2A` → `LFO 2B` → `SHAPER` → `CORDS` → `TIDE SWM` → `MOD` → `MOD 40` → `KOMPLEX` → `NOTE LOCK` → `LFO STEP`.
  - **`FX`:** `FX` → `SLICER` → `INSERT` → `INSRT 1M` → `INSERT 2` → `INSRT 2M` → `INSERT 3` → `INSRT 3M` → `DLY` → `DLY 2` → `DLY 3` → `REVERB` (`LOCUT`) → `CHORUS` (`BBD`/`HISS`) → `MI FX` → `VOCODER` → `MASTER` → `MASTER 2` → `AFTER`.
  - **`HOME`:** `HOME` → `MIXER` → `CLOCK` → `PARTS` → `PARTS 2`.
- **Unambiguous Page & Slot Naming:** Never reuse identical page titles for adjacent wet/dry or secondary pages (e.g., Slot 1 insert mix is `INSRT 1M`, Slot 2 is `INSRT 2M`, Slot 3 is `INSRT 3M`).
- **One-Handed Navigation vs. Tempo Safety:** Turning `SELECT` steps through pages inside the active button group. Tempo (`G_BPM`, `40..240`) is adjusted via `GLO + SELECT` or `HOME > CLOCK`, never by an unguarded turn of `SELECT`.

---

## 2. Preset Quality & Zero Default `"INIT"` Policy

Every boot state and every engine switch (`set_engine_of` in `firmware/src/ui.c`) MUST immediately load a musical, playable, high-headroom showcase preset.

- **Zero Default `"INIT"` Policy:**
  - `set_engine_of` and clean boot MUST NEVER load an `"INIT"` patch by default.
  - Neutral `"INIT"` patches belong strictly in `CAT_INIT` (`firmware/src/category.c`) at the end of each engine's preset list and are recalled only on explicit user action (`SAVE` hold / `clean_engine_of` / `LIST = INIT` filter).
- **Mandatory Audio Headroom & Stability Targets:**
  - **Audible Presence:** Nominal chord/note RMS `>= 0.04` (never silent or buried below `-28 dBFS`).
  - **Clip-Free Headroom:** Peak magnitude `< 0.90` (`0` digital clips, `0` `NaN`/`Inf`, `0` denormal stalls).
  - **Clean Note-Off Decay:** Voices release cleanly after note-off with no stuck sustain drones or DC offsets.
  - **Timbral & Spectral Alignment:** Patch character (bass, lead, pad, brass, vocal, drum) must match its category and preset name.
- **Glitch-Free Transitions:**
  - Rapid preset loads, track switches, and `Compare A/B` swaps must use audio-side parameter snapshot crossfades (`xf_snap`) and stolen-voice fade-outs (`voice_steal_fade`) with soft-knee saturation on hot FX buses.

---

## 3. `480×360` Widescreen Native UI Rule

The canonical display geometry is native **`480×360` (4:3)** over the `fb1` framebuffer (`UL_NATIVE_W = 480`, `UL_NATIVE_H = 360` in `firmware/src/unleashed/lote13/ul_view.h`).

- **Zero Legacy `240×240` Leftovers:** Every screen page, modal dialog, quick layer (`HOLD = FX`, `SCL`, `EDIT`, `SEQ`, `GLO`, `REC` in `firmware/src/ui_layer.c`), Bode/FFT graph, and FX meter bar MUST render across the full `480×360` canvas. Centered `240×240` boxes, orphaned right-half blank space, and half-height meters are forbidden.
- **Standard Dual-Pane `480×360` Geometry (`ul_lay`):**
  - **Header (`y = 0..23`, `480 px`):** Track badge, engine/preset title, BPM, octave, and status telemetry spanning the full width.
  - **Top Parameter Strip (`y = 28..72`, `44 px`):** Left zone (`x = 0..238`) renders Row 1 (`K1..K4`); right zone (`x = 240..478`) renders companion Row 2 (`[ARP] + K1..K4`) or track overview cards.
  - **Lower Stage (`y = 78..318`, `240 px` tall):** Either split dual-pane (`x = 0..238` live visualizer/scope/Bode + `x = 239` divider + `x = 240..478` `T1..T4` live mixer/telemetry) or full-width `480 px` canvas (`ul_view_full_panel_graph()` for dense editors, 13-row `GR_BROWSE`, `STEP` piano roll, `PARTS`, `MOD 40`, `FFT SPEC`, `VA PRO+`, `WAVE+`, `WAYPNTS`, `TAPE MOT`).
  - **Footer (`y = 322..359`, `480 px`):** Family-colored indicator stripe and 16 wide sequencer step LEDs across the full width.
- **Visual Quality Gates:** Text and icons must stay inside their rounded cells without overlapping dividers or ellipsising static parameter labels; 3D visualizers must use precomputed integer scaling (`Q10`) with zero per-pixel 64-bit divisions.

---

## 4. Host Ergonomics & Visibility Rule

**FrankenLucca Studio** targets a tablet-first workstation workflow where hardware-immediate controls stay visible and responsive on the main faceplate:

- **Proportional Keybed Budget:** The on-screen playing surface / keybed MUST occupy **`<= 40%`** of total screen height so the `480×360` display and hardware-style control strip remain large and legible.
- **Tactile Expression Strip:** Provide a thick, directly draggable `RibbonStrip` (Pitch Bend, Mod Wheel, and assignable expression) paired with responsive touch acceleration.
- **High-Contrast Typography & Contextual LEDs:** Parameter, button, and surface labels MUST be crisp, bold (`>= 10–12 sp`), and WCAG-verified against dark/spectrum themes (`PRISM` default), backed by illuminated contextual LED indicators showing active track (`T1..T4`), quick-layer state, and sequencer steps.
- **Direct Faceplate Access (Zero Settings Burial):** Performance pads, playing surfaces, `8` under-LCD knobs (`KN1..K8` via `ED_CRV op 112` + live `op 113` telemetry), `< ENG | ENGINE | ENG >` + engine picker, `T1..T4` selectors, `LATCH`, `TAP`, `MUTATE`, `UNDO`, `Compare A/B` (`op 114`), `PANIC` (`CC 123`), and `HELP` (`GLO + EDIT`) MUST sit directly on the main workstation surface rather than hidden inside Settings drawers.
- **Direct Canvas Touch (`touch1`):** Knob cards, mixer faders, `FILTER` Bode curve, `SHAPER`/`MSEG` nodes, `XYZ PAD`, `WAYPNTS`, `WAVE+`, `STEP` lanes, lists, and menus respond directly to `rfm1_touch(kind, x, y, pointer_id)`.

---

## 5. Track Routing & Controller Parity

Track switching MUST be unified across the host UI, touchscreen mixer, hardware buttons, and external MIDI controllers:

- **Single-Track Focus Parity:** Switching the active track (`T1..T4` / `song.sel` via host `ED_CRV op 112`, `ED_TRACK`, canvas tap, or panel buttons) MUST immediately route both the host playing surface (keybed/pads/ribbon) and external MIDI Channel 1 controllers to the newly selected track (`SEL`-equivalent active focus) unless an explicit multi-channel mode (`CH1-4`, `CH5-8`, `CH9-12`, `CH13-16`, `TRACK`, or `MPE`) is selected in `MENU > MIDI > MIDI IN` (`G_ROUTE`).
- **Multitimbral `PARTS` Ownership:** When `PARTS` (`MONO` / `LAYER` / `SPLIT` / `PART OFF`) is active, incoming base-channel notes fan out cleanly across active layers/split zones using 4-bit `(channel, note)` ownership (`midi_notes[ch][note]`).
- **Zero Stuck Notes:** Changing `song.sel`, `PARTS MODE`, `SPLIT` point, or `PART OFF` while keys or sustain pedals are held MUST cleanly release prior track ownership without hanging notes.

---

## 6. Verification & Release-Only Tablet Policy

Every firmware, DSP, UI, and Android host change MUST pass a two-stage verification workflow before completion:

1. **PC-First Verification (Mandatory Before Device Runs):**
   - Run firmware host C/audio/UI/layout tests (`tests/`).
   - Verify the Turbo Browser Wasm `/demo/` build (`python tools/build_web_emu.py`, `node web/emu/emu_test.mjs`, and headless Chrome CDP `0` errors).
   - Build and test native DAW plugins (`cmake -S daw -B build/daw && cmake --build build/daw && ctest --test-dir build/daw --output-on-failure`).
2. **Physical Tablet Instrumentation Verification (`OPD2514` / `1b0f0788`):**
   - Run `connectedDebugAndroidTest` on the connected physical test tablet.
3. **Mandatory Post-Test Release-Only Tablet Policy (per `AGENTS.md`):**
   - **Uninstall all `debug` and `.test` packages** (`org.frankenlucca.studio.test` and any `debug`-signed `org.frankenlucca.studio`) so no `DEBUGGABLE` build remains on the tablet.
   - **Install the signed Release APK** (`.\gradlew.bat releaseApk` → `build/release/FrankenLuccaStudio-<versionName>.apk` — which embeds the native `arm64-v8a` `fm1core_frankenlucca` float32 engine directly) and verify via `dumpsys package org.frankenlucca.studio` that the target `versionName` / `versionCode` is installed without `DEBUGGABLE`.
   - **Deploy all companion Data Packs shipped with the bundle** (`felucca_unleashed-surge_data_pack.zip`, `felucca_unleashed-soundfont_pack.zip`, and any expansion/sample packs — zero `.rfm1` cartridges) to **both** `/sdcard/Documents/FrankenLuccaWorkspace/data/` (legacy `/sdcard/Documents/felucca_unleashed/` fallback) and `/sdcard/Download/` on the tablet.
   - **Preserve User State:** Never delete user state folders (`States/`, `RemoteFM1/`) during deployment.

---

## 7. Documentation Before Release & Current-State Writing Rule

Documentation is a release gate, not an afterthought:

- **Update Docs + Live Screenshots Before Commit/Tag/Release:**
  - Before any release commit, tag, or package publish, regenerate live screenshots into `docs/images/` using [`tools/render_manual_screens.py`](../tools/render_manual_screens.py) (plus tablet UI captures where applicable) and update `docs/MANUAL.md` and `docs/tutorials/` to match the current UI and capabilities.
- **Current-State Evergreen Writing Style:**
  - User-facing manuals, tutorials, READMEs, and design guidelines describe the **current shipped product** (anchored by `versions.lock.json`) strictly in the present tense.
  - **Never** narrate internal engineering history (sprint numbers, batches, lots, waves, or incremental changelog prose) inside evergreen architecture or user documentation; keep release-to-release deltas in dedicated release notes (`docs/RELEASE-NOTES-*.md`).
- **Engaging, Concise & Modular Part Structure:**
  - Keep every manual chapter and tutorial scannable, practical, and lively (~60–140 lines per tutorial part), always planning the outline and screenshots before drafting.
  - When a subject covers broad ground (e.g., all 62 synthesis engines), split it cleanly into ordered, cross-linked parts (`Part A` / `Part B` or numbered chapters with `Prev | Index | Next` navigation) rather than creating monolithic walls of text.

---

## 8. Clean-Room & Open-Source IP Hygiene

FrankenLucca Unleashed and FrankenLucca Studio are strictly open-source software:

- **Permitted Source Licenses:** All code contributions and ported DSP must be compatible with **`GPL-3.0-only`**, **`MIT`**, **`ISC`**, **`MPL-2.0`**, or **`Apache-2.0`** (with `CC0 1.0` / `SIL OFL 1.1` permitted for bundled public-domain samples and fonts as cataloged in [`LICENSING.md`](../LICENSING.md) and [`CREDITS.md`](../CREDITS.md)). Every source file must carry an accurate `SPDX-License-Identifier` header.
- **Zero Proprietary IP:**
  - Never include, extract, or redistribute proprietary hardware ROMs (e.g., Yamaha DX7 ROMs, Sequential `prophet5-v1.03.syx`, proprietary PPG Wave ROM dumps), proprietary SDK headers, trademarked logos, or copied commercial preset banks.
  - All wavetables, samples, presets, DAW ABI headers (`clap_abi.h`, `lv2_abi.h`, `vst3_abi.h`), and synth models must be original clean-room implementations or verified open-source ports.
- **Mandatory Version & Repository Metadata Gates:**
  - Verify synchronized version monotonicity across firmware, Android host, and documentation before every release:
    ```sh
    python tools/check_versions.py --target all
    ```
  - Regenerate and sync the GitHub Repository `About` capability summary directly from live firmware sources and `versions.lock.json`:
    ```sh
    python tools/sync_github_about.py --dry-run
    python tools/sync_github_about.py --repo cibernakaq/Felucca-Unleashed
    ```

# FrankenLucca Studio Workstation Manual (`5.5.24 V1 Gold Final`)

**FrankenLucca Studio** (`5.5.24`, `versionCode = 95`, **V1 Gold Final**, `21.21 MB` R8 APK, `0` lint errors, `0` new `dev.detekt 2.0` issues, unified single-source `UserDspWasm.cpp`/`wasm3` `−2,568` LOC, `protocol/` + `state/` boundary incl. `V548ParitySysEx.kt`, **`Ola R7+R8` Kotlin splits `−5,312` LOC** across `SoundLabUserDspAiPanels.kt`, `SoundLabMixerSurgePanels.kt`, `WorkstationKnobsAndRails.kt`, `PresetBrowserColumns.kt`, and `PresetBrowserDialogs.kt`) transforms an Android 10+ (`arm64-v8a`) tablet and any USB/BLE MIDI controller into a dedicated **`8`-track** synthesizer workstation embedding **FrankenLucca Unleashed (`v5.69` — V1 Gold Final)** + **`72` isolated zero-GPL Core files (`41,192` LOC, `10.3%` — `65/65` standalone proof incl. `#88 MODULAR-X`)** + **portable `fl_simd.h` Top-12 CPU optimization (`1.71×` combined `chord4`, `−41.5%`: Wave 1 Top-6 `1.74×` + Wave 2 Top-6 `1.67×` — `#65 PULSAR 2.02×`, `#52 VOX PRO 1.87×`, `#86 COLLIDE-NL 1.83×`)** + **`Ola R7+R8` Core splits (`−10,441` LOC incl. `ed_crv_ws_ops.c`, `ed_crv_ext_ops.c`, `ui_graph_home_hd.c`, `ui_graph_roll_hd.c`, `ui_graph_right_hd.c`, `ts_ui_cards.c`, `ts_ui_draw.c`, `ui_pages_ul.c`, `voice_mod_lfo.c`)** + **`7` CI `ASan+UBSan` suites (incl. `2,404`-case parser fuzzing) + `TSan` multi-core pool** + **`73` engines (`97` total)** + **`3,473` factory presets** + **`420` Showcase rigs** + **Unified `GEN LAB PRO` (`40` generative engines, 6 categories, `PRINT`/`LIVE`/`AUTO-S`)** + **`TESSERA ARCHITECT & CORDS` (`15` exact styles `AUTUMN..WILD`, `4` meter modes, `SPEAC+ITPRA`, `SWAP`, `CMT 1..64B/UNDO`, `32` live RK4/$\varphi$ cords)** + **`FL-GEN-EDIT` universal editor (`FL-CODE` / `FL-GRID` / `FL-TABLE`)** + **`DX7 BANK` (`FM6`)** + **`MICRO 77`** + **`61` active insert FX (`62` slots incl. `IT_OFF`, `#60 IT_DISPR`, `#61 IT_DYNEQ`, ITU-R BS.1770-4 49-tap 4× FIR True-Peak Master Limiter)** + **`187` total LCD pages / `159` `GR_*`**.

See also **[Tutorial 45 (V1 Gold Final: Single-Source UserDspWasm, Top-12 SIMD `1.71×`, Ola R8 & TSan/detekt CI)](tutorials/45_v1_gold_final_userdsp_simd_top12_ola_r8_and_tsan_detekt_ci.md)**, **[Tutorial 44 (V1 Gold: Portable SIMD Optimization, 65/65 Isolation & Parser Fuzz CI)](tutorials/44_v1_gold_simd_top6_isolation_and_parser_fuzz_ci.md)**, **[Tutorial 43 (Complete Engine Kernel Isolation, Callback Injection & Modular Core Splits)](tutorials/43_tier2c_full_engine_isolation_and_god_file_modularity.md)**, **[Tutorial 42 (Core Protocol Dispatch Table, Thin-Host Boundary & Native Provenance)](tutorials/42_core_protocol_dispatch_thin_host_and_native_provenance.md)**, **[Tutorial 41 (Provenance, `fl_orig/` Kernels & `protocol/` Boundary)](tutorials/41_provenance_fl_orig_kernels_and_protocol_architecture.md)**, **[Tutorial 40 (`Live Performance Quad`, `JUMP`, `PROBE SILICON` & LTS Stack)](tutorials/40_live_performance_quad_quick_jump_silicon_probe_and_lts_guide.md)**, **[Tutorials 39a–39c (`GEN LAB PRO 40`, `TESSERA ARCHITECT`, `FL-GEN-EDIT`)](tutorials/39a_unified_gen_lab_pro_40_engines_guide.md)**, **[Tutorials 35a–35c (`SSS`, `UPOLS` IRs, `FLAVOUR`, `Mod Rings`, `Tap-to-Map` & Touch `MSEG`)](tutorials/35a_seamless_sound_switching_and_convolution_ir.md)**, **[Tutorials 34a–34d (`HOME` 8-Control, `WaveScan`, Engine Parity, `MOSAIC` 16D, `NPU Forge v2` & `HOA2`)](tutorials/34a_home_8control_surface_and_scopes.md)**, the **[Workstation Fundamentals Series (`00a..00d`)](tutorials/00a_workstation_fundamentals_signal_flow.md)**, **[Zero-to-Expert Sequencer Guide (`seq_01..seq_04`)](tutorials/seq_01_step_fundamentals.md)**, **[`800×600` `/demo/`](https://cibernakaq.github.io/FrankenLucca/demo/)**, and **[Online Manuals Hub](https://cibernakaq.github.io/FrankenLucca/#docs)**.

---

## 1. Unified `WS`-Only Workstation, `DECK` Toggle, `XYZ 3D` & `8`-Track Controls

FrankenLucca Studio adapts automatically to four form factors (`PAD_LANDSCAPE`, `PAD_PORTRAIT`, `PHONE_LANDSCAPE`, `PHONE_PORTRAIT`) around a single unified **`WS` (Workstation) faceplate**:

- **`WS` (Sole Workstation View, `1.50×` Default Scale):** The complete studio faceplate. Displays the centered **`800×600` (`4:3`) HD** LCD at **`1.50×` default scale** flanked by active **Left/Right OLED Side Rails** (`PAGE -/+`, `PRST -/+` strict in-engine step, `FAV ★`, `XYZ 3D`, `MUTE`, `CLICK`, `CMP A/B`, `VOC` popover; long-press any slot to rebind across `17` actions), **Live Performance Quad (`MASTER · BPM · CUTOFF · RESO`, `ED_CRV op 112 sub 15`)**, 8 under-LCD parameter/macro knobs, separated **`MST %` / `RST`** & **`2×3` utility deck**, `< ENG | ENGINE | ENG >` (`73` Flagship-First engines), **banked `T1..T4 / 5-8` (`T5..T8`)** track buttons (**tapping any disabled `T5..T8` track auto-enables it**, and long-press toggles ON/OFF via `ED_CRV op 87 ns=4 sub=1` with `0%` idle DSP cost when disabled), slimmed transport + prominent **`PRST`** button, unified `OCT -/+`, left-side Pitch Bend & Modulation wheels (synced to external MIDI; `CC 1` defaults to Vibrato under `MW DEFAULT` and **holds its position on finger release**, resetting strictly on `RST`, engine change, or preset change), horizontal `RibbonStrip` (`PITCH | MOD | MORPH | SPICE`), and the bottom performance bay with **`KEYS | 2ROW | PADS | SKIFF | XYZ`**, **`HIDE KB` / `SHOW KB`**, and the 1-tap **`DECK`** pill.
- **`DECK` Toggle Beside `HIDE KB`:** On tablet landscape (`PAD_LANDSCAPE`), the 1-tap **`DECK`** pill sits directly beside **`HIDE KB`** above the **`KEYS | 2ROW | PADS | SKIFF | XYZ`** surface switcher to open or close the **Geometry A Exact `4:3` Center-LCD 6-Tab Studio Deck**.

| Workstation View (`WS`, `1.50×` Default) | Geometry A `4:3` Center-LCD Studio Deck (`DECK`) | `4×4 RGB Pads` Pro (`PADS`) |
| :---: | :---: | :---: |
| ![Workstation view](images/tablet_ws_home.png) | ![Geometry A 4:3 Center-LCD Studio Deck](images/tablet_studio_deck.png) | ![4x4 RGB Pads Pro](images/tablet_pads_4x4.png) |

| Universal Multi-Column Preset Browser (`3,473` Factory + Surge + `.F12`) | Capacitive `XYZ 3D` Surface (`XYZ`) | `VITALIS` Floating Popup Drawer |
| :---: | :---: | :---: |
| ![Preset Browser](images/tablet_preset_browser.png) | ![XYZ 3D Surface](images/tablet_xyz_3d.png) | ![Vitalis Floating Popup Drawer](images/tablet_vitalis_wt.png) |

---

## 2. Faceplate Controls Reference

### Top Status Row
- **Link / Mode Chip:** Displays the active host mode (`NATIVE MC` or `NATIVE <N>C` when running adaptive multi-core native ARM64 `float32`, or `FM-1 linked` / `FM-1 in use` over USB) with a live status dot.
- **Stereo VU & Proportional `Cxx% Ryy%` Health Pill (`VuHealthPill`) + In-App Update Pill (`⬆ v<ver>`):** Displays vertical `L|R` stereo output meters alongside two strictly proportional horizontal resource bars (**`CPU`** and process **`RAM`**) and crisp percentage readout (`C14% R08%`, never inflated past the bar edge), plus audio underrun alerts. When a newer release exists on GitHub Releases, an automatic launch dialog notifies the user immediately and a clickable amber **`⬆ v<ver>`** pill remains beside `VuHealthPill` whenever dismissed for later.
- **Sheet Grabber:** Tap or swipe down on the centered handle to open the pull-down **Controls / Firmware / MIDI & audio / Settings** sheet.
- **Knob Precision Pill (`1×` / `FINE` / `SFINE` / `STEP-1`):** Tap to cycle rotary precision (`1×`, `FINE`, `SFINE`, **`STEP-1`**); long-press to toggle directly. **`STEP-1`** locks rotary drags into crisp single-step increments (`1-by-1` BPM, cutoff/reso, and parameter adjustments) alongside hold-to-repeat **`PAGE -/+`** and **`PRST -/+`** OLED rail buttons.
- **Firmware Wordmark:** Shows the active core name (e.g., `FRANKENLUCCA`). Tap to jump straight to the **Firmware** page.

### `4:3` (`800×600`) HD Interactive LCD (`touch1`)
- Renders the paired core's native **`800×600` (`4:3`) HD** RGB565 framebuffer (`AF_S=16`, `AF_M=21`, `AF_L=38` fonts, simultaneous 8-track `T1..T8` HOME console, 32-char preset names) with nearest-neighbor integer pixel snapping, clean unobstructed bezel edges (no protective film sticker overlay), and a **`1.50×` default display scale** (configurable across `1×`, `1.25×`, `1.50×`, `1.75×`, `2×` in **Settings › Display**).
- **Display Tone Calibration (`Vivid 100%` Default) & Hardware-Inspired Chassis Themes:** GPU-accelerated `ColorMatrix` calibration boots in crisp **`Vivid 100%`** (`100%` saturation/brightness/contrast), with instant presets (**`Vivid 100%`**, **`Soft Studio`**, **`Night Dim`**, **`Warm Amber`**) plus manual **Saturation** and **Brightness** sliders in **Settings › Display**. Choose from **14 built-in chassis themes** in **Settings › Theme**:
  - **`Stellar Freak`** *(new default)*: Matte charcoal faceplate (`#17191D`) with signal orange pointers (`#FF7028`) and cyan LEDs (`#2CE6FF`), paired with firmware palette **`FREAK`**.
  - **`Leviathan Teal`**: Deep titanium-slate chassis (`#1A262B`) with luminous turquoise (`#24E8D8`) and amber (`#FFB636`) LEDs, paired with firmware palette **`LEVIA`**.
  - **`Titanium MK2`**: Medium satin gray chassis (`#828A96`) with deep slate wells (`#181C22`) and amber/silver accents (`#FF7224` / `#FFA82B`), paired with firmware palette **`TITAN`**.
  - Preserves all classic and low-glare themes (`Dark Slate`, `Warm Graphite`, `Nocturne Ash`, `Tangerine`, `Midnight`, `Mint`, `Lilac`, `Cream`, `Studio Gray`, `High Contrast Dark`, `High Contrast Light`).

| Home & Quad-Track Mixer | Twin Filter & ADAA | Master & Insert FX Rack | Hold FX Performance |
| :---: | :---: | :---: | :---: |
| ![Home screen](images/fw_home.png) | ![Edit filter view](images/fw_edit_filter.png) | ![FX view](images/fw_fx.png) | ![Hold FX view](images/fw_hold_fx.png) |

- Supports direct `touch1` (`rfm1_touch`) canvas interaction: tap tabs, drag sliders, scrub waveforms, draw `VITALIS` curves/harmonics directly on the LCD, and trigger controls across every engine view.

### Live Performance Quad (`MASTER` · `BPM` · `CUTOFF` · `RESO`, `ED_CRV op 112 sub 15`)
Positioned beside the LCD in the `WS` faceplate (`2×2` on tablets, `row4` on compact viewports) so core live performance controls stay immediately reachable regardless of the under-LCD knob bank:
- **`MASTER`:** Global output level (`0..1023`). Also syncs cleanly with learned hardware pots (with soft-pickup indicator).
- **`BPM`:** Direct global tempo (`40..240 BPM`) displaying the live value (`BPM 120` or `BPM 🔒` when `PREF_BPM_LOCK` is enabled).
- **`CUTOFF`:** Per-track live filter cutoff with outer cyan modulation arc; targets the active engine's native `CUT`/`LPF`/`FILT` slot (`P_E0..P_E7`) and automatically falls back to the real per-track DJ filter (`crv_filt`) on engines without a native cutoff (e.g. `#12 FM6`).
- **`RESO`:** Per-track live filter resonance (`RES`/`RESO`/`Q`/`EMPH`) with outer cyan modulation arc. *(Legacy `SELECT`, `PRESETS`, and `ALGORITHM` MIDI targets remain intact in the background for external physical MIDI controllers.)*

### Enlarged Stepper Bar, `2×3` Utility Deck & Active OLED Side Rails
- **Enlarged `SEL -/+` & `VAL -/+` (`QuickNav`):** Dedicated full-height, wide touch-target steppers positioned cleanly over the Live Performance Quad bay for comfortable `1-by-1` page and preset navigation without knob overshoot.
- **`2×3` Utility Deck (`MST %`, `CMP`, `MOD`, `RST`, `LAB`):** Placed cleanly below `SEL`/`SAVE`/`GLO` alongside a compact **`OCT -/+`** pair:
  - **`MST %`:** Drag pill for `MASTER` level (`0..1023`).
  - **`CMP` (`ED_CRV op 114`):** Hardware Compare A/B toggle (long-press to capture fresh Snapshot A).
  - **`MOD` (`ED_CRV op 115`):** Opens the visual **`SMAT 40` Mod Matrix Grid** overlay.
- **Active OLED Left & Right Flank Rails (`leftBayRail` / `rightBayRail` — Curated & Customizable):** Ten ergonomic thumb buttons flanking the `4:3` display; **long-press any slot** to rebind it across `17` actions saved in `SharedPreferences("rfm1")`:
  - **Left Rail (defaults):** **`PAGE −`**, **`PAGE +`**, **`PRST −`**, **`PRST +`**, **`FAV ★`**.
  - **Right Rail (defaults):** **`XYZ 3D`**, **`MUTE`**, **`CLICK`**, **`CMP A/B`**, and **`VOC`** (compact popover housing **`VOC MIC`** & **`VOC FILE`**).
- **`RST` (`ED_CRV op 116`):**
  - **1-Tap `RST`:** Resets the active UI page's parameters (`Reset Page`).
  - **Long-Press `RST`:** Opens the **`RESET (TRACK T1..T4)`** modal with **`Reset Page`**, **`Reset Group`**, and **`Reset Track Sound`** options.
- **`LAB` (`STUDIO DECK` — `ED_CRV op 70 / 88..92 / 106 / 118..124`):** Opens **`STUDIO DECK`** (the 6-tab signal-flow evolution of `Sound Lab`) with live mini-scope, collapsible mini-keyboard, `#52 VOX PRO v2`, `#55 HYPER8 v2`, `#57 SEEDS`, `VA PRO TRI-VCO`, `VITALIS`, `SURGE v2`, `DRAW FLT`, `13`-Env `DAHDSR`, `3D XYZ` + `PATH 2D` + `STEP8`, `PRESET FX = AUTHENTIC`, Smart `MUTATE`, `ARP -> STEP ×1..×8 / FILL`, `LINEAR MIDI TRACK PLAYER`, `SCENES`, `DSP/AI`, `AUDIO→MIDI`, and `AI SEQ`.

### 8 Under-LCD Knobs (`WorkstationParamDeck`) & `PARAM 8 | MACROS 1–8`
Directly below the `4:3` display sit 8 simultaneous rotary knobs controlled by the **`PARAM 8 | MACROS 1–8`** bank pill:

- **`PARAM 8` Bank:**
  - **`KN1..KN4` (Knobs 1–4):** Drive Row 1 synthesis parameters (`PanelKnob.KN`).
  - **`K5..K8` (Knobs 5–8):** Drive Row 2 synthesis parameters (`WorkstationSysEx.knobRow2`, `ED_CRV op 112`).
  - **Live Telemetry, Modulation Arcs & `JOIN` Catch Badges (`ED_CRV op 113 & 118`):** The workstation continuously polls real-time 6-character parameter labels and `0..127` values into bold `KnobLabelBadge` pills with illuminated LED halos. When a parameter is modulated by an LFO or envelope, an **outer cyan modulation arc** animates around the knob collar in real time. When **`Takeover = JOIN`** is active and a physical or panel control has not yet matched the stored patch value, an **amber `▲` / `▼` `JOIN` directional catch arc and badge** shows which way to turn to pick up the parameter smoothly without jumps.
- **`MACROS 1–8` Bank (`CC 56..63`):**
  - Dedicated real-time performance macros: **`TIMB`** (`CC 56`), **`ENV`** (`CC 57`), **`FILT`** (`CC 58`), **`CHAR`** (`CC 59`), **`MOTN`** (`CC 60`), **`SPAC`** (`CC 61`), **`DRIV`** (`CC 62`), and **`PTCH`** (`CC 63`).
  - Each macro encoder features a bipolar 12-o'clock LED ring and a slim latching **`M1..M8`** toggle button directly beneath (toggles `0` ↔ `127`).

**Knob Touch Modes & Precision (**Settings › Knobs**):**
- **`Relative`:** Vertical drag turns incrementally from the touch point.
- **`Direct`:** Tracks angular dial rotation around the knob center (or fast vertical sweep).
- **Two-Finger Precision Modifier:** Touch a second finger anywhere on screen while turning a knob to temporarily engage **`FINE`** (from `1×`) or **`SFINE`** (from `FINE`/`SFINE`).

### Engine Switcher, Track Routing (`T1..T4`), Performance & Console Strips
- **`< ENG | ENGINE | ENG >` (`WorkstationEngineSwitcher`):** Step backward or forward across all **73 consolidated Flagship-First engines** (`NENGINES = 97` binary project compatibility), or tap the center engine pill to open the 8-family **73-Engine Modal Picker**.
- **`T1`, `T2`, `T3`, `T4` / `5-8` (`WorkstationPartStrip`):** Selects the active track immediately (`WorkstationSysEx.partSelect` + `FaceplateUi.optimisticPartSelect`). **Tapping any disabled `T5..T8` track automatically enables it**, and long-pressing toggles ON/OFF. When **Ch1 Active-Track Follower (`ROUTE_FOLW`)** is active, selecting `T1..T8` automatically routes incoming Channel 1 controller MIDI and on-screen playing surfaces to that track.
- **Performance Strip:**
  - **`LATCH`:** Toggles Arpeggiator Hold/Latch (with live LED indicator synced to firmware state).
  - **`TAP`:** Sends Tap Tempo pulses (`WorkstationSysEx.tapTempo()`).
  - **`MUTATE` (`⚙` Configurator Badge / Long-Press `MutateConfigPopover`):** Tap `MUTATE` to trigger Smart Mutate (`ED_CRV op 91`) on the active track; long-press `MUTATE` (or tap its **`⚙`** badge) to open **`MutateConfigPopover`** (`8` target groups `OSC|FLT|ENV|MOD|FX|ARP|DEEP|SPACE`, `5..100%` Intensity, `KEEP PLAYABLE` / `LOCK PITCH` / `LOCK FX` guardrails, 4-step `UNDO`, `A/B` Compare, and `REVERT`).
  - **`UNDO`:** Reverts the last mutation (`WorkstationSysEx.undo()`).
- **Console Buttons & 1-Tap Utilities:**
  - Mode/page buttons: **`EDIT`**, **`ENV`**, **`LFO`**, **`FX`**, **`ARP`**, **`SEQ`**, **`SEL`**, **`SAVE`**, **`GLO`**, **`HOME`**.
  - Transport: **`PLAY`**, **`REC`**.
  - **`HELP`:** Sends the firmware `[GLO + EDIT]` chord in one tap to open the context-sensitive Help overlay.
  - **`PANIC`:** Releases all held screen touches and sends MIDI `CC 123` (All Notes Off) across all 16 MIDI channels.
  - **`OCT - / +`:** Shifts the hardware keyboard octave (`OctWell`).

### Slimmed Pitch/Mod Wheels & Adaptive `RibbonStrip`
- **Pitch Bend & Modulation Wheels (`PitchModWheels`):** Compact, ribbed touch wheels in the bottom-left bay. **`PB`** is spring-return 14-bit Pitch Bend (`-8192..+8191`, exact center `0x2000` with center-crossing haptic); **`MOD`** is a hardware-faithful **non-return Modulation Wheel** (`CC 1`, `0..127`) that holds its value on finger release and resets strictly on **`RST`**, **engine change**, or **preset change**. The Pitch/Mod wheels remain active and unobstructed on the left across all bottom surfaces (`KEYS`, `2ROW`, `PADS`, `SKIFF`, `XYZ`).
- **External MIDI `HIDE KB` / `SHOW KB` Toggle & Preserved Utility Side Rails:** Beside **`DECK`**, **`HIDE KB`** hides the on-screen touch keys and Pitch/Mod wheels while keeping **customizable Left & Right OLED utility rails** accessible and expanding the `RibbonStrip` full-width. External MIDI Pitch Bend, Mod Wheel, Notes, and Octave shifts mirror cleanly onto the UI wheels and unified **`OCT -/+`** strip.
- **Horizontal `RibbonStrip` (`WorkstationRibbonStrip`) & `Always show touch strip`:** Sits above `KEYS` and `2ROW` keybeds for expressive sliding (`PITCH`, `MOD`, `MORPH`, `SPICE / DICE`). When **`PADS`** (`4×4 RGB Pads`) or **`SKIFF`** (`16-Step Skiff`) is selected, the ribbon strip hides automatically by default so the pad/step grid expands vertically into the freed space; enable **Settings › Keys › `Always show touch strip`** to keep the ribbon visible above `PADS` and `SKIFF`. Tap the left mode pill to cycle four modes:
  1. **`PITCH`:** Spring-back bipolar 14-bit Pitch Bend (`-8192..+8191`, center deadzone `CTR 0`).
  2. **`MOD`:** Sticky Modulation ribbon (`CC 1`, `0..127`).
  3. **`MORPH`:** Sticky inline morph slider (`ED_CRV op 94 sub 53`) controlling **`CROSS-MORPH` (`Track A ↔ B`)** when active, or **`WaveScan` position** on `#55 HYPER8` / `#61 VITALIS`.
  4. **`SPICE`:** Sticky Spice intensity bar (**`ED_CRV op 59`**, `0..100%`) driving `SEQ`, `ARP`, and live expressive notes on the **active track**, paired with a right-side **`DICE`** pill (tap to trigger a variation — auto-enabling `35%` spice if zero — long-press to revert).

### Visual `SMAT 40` Mod Matrix Grid (`ModMatrixOverlay`)
Opened via **`MOD`** in the quick-nav bar (`ED_CRV op 115`):
- Displays all **`40` modulation slots** (`0..39`) for the selected track (`T1..T4`).
- Filter between **`ALL 40`** and **`ACTIVE ONLY`**, switch directly between **`T1..T4`**, **`REFRESH`** from the core, or **`CLEAR TRACK`**.
- Each slot lets you pick from **`60` modulation sources** (`OFF` through `FLAV`), **`111` modulation destinations** (filtered by `ALL`, `VOICE/ENV`, `ENGINE`, `FX/INS`, `M1-40`), **`5` curves** (`LIN`, `EXP`, `LOG`, `S-CRV`, `STEP`), **`4` polarities** (`BI`, `UNI`, `ABS`, `GATE`), a **`-100..+100`** depth slider (tap readout to zero), **`ON`/`BYP`** bypass toggle, and **`CLR`**.

---

## 3. Geometry A `4:3` Center-LCD Hardware `STUDIO DECK` (`DECK` / `LAB`, `ED_CRV op 70 / 88..92 / 106 / 118..124`)

Tap **`DECK`** beside `HIDE KB` (or **`LAB`** in the quick-nav bar, or **Controls › Sound Lab** in the sheet) to launch the **Geometry A Center-LCD `STUDIO DECK`** (1:1 SBC / Hardware DIY symmetry + `C++ DAW GUI` parity), dynamically synced to all `14` active **`WS`** hardware themes (`Opción A` high-contrast silkscreen ink on light/metallic chassis + bright LED accents). Its top bar provides **`DeckMiniScope`**, **`LCD SYNC` / `LCD FREE`** auto-page lock (`1·OSC..6·SEQ` ↔ `EDIT..SEQ`), collapsible **`KEYS`** audition strip, **`T1..T8`** track selector, **`◀` / `▶`** preset steppers, and **`WS`** return. The upper cockpit flanks an **exact `4:3` full-bleed interactive `800×600` Unleashed LCD** (zero interior controls or black sidebars) with **`FIXED CORE NAV`** (`MASTER`, `SELECT`, `PRESETS`, `ALGO`, `PG-/PG+/PR-/PR+`) and symmetrical `Bank A / B1 / B2` modules, an externalized lower utility strip (`LCD: <page>`, **`DRAWERS ↗`**, **`MANUAL`**, **`Q1..Q4`**, **`SAVE`**, **`RST`**), clean bottom bays (`Scope`, `Smart Mutate`, `ARP -> Step`), full-width **`E1..E8` Context / `PARAM 8` / `MACROS`**, and a unified **`90% × 86%` Floating Popup Deep Studio Drawer Modal** accessible from any tab via **`DRAWERS ↗`** (`VOX PRO`, `HYPER8`, `SEEDS`, `VITALIS`, `SURGE XT`, `VA / JN-80`, `PARAM 8`, `LINEAR MIDI`, `SCENES`, `DSP/AI`, `AUDIO→MIDI`, `AI SEQ`, with both **`✕ HARDWARE`** and **`✕ CLOSE`** buttons):

### Tab 1 — `1 · SRC / OSC` (`VOX PRO v2`, `HYPER8 v2`, `SEEDS`, `VITALIS`, `SURGE`, `JN-80 / VA PRO`, `PARAM 8`)
- **`AUTO` Engine-Aware Sub-View + Manual Override:** Automatically surfaces the deep editor for the active engine (or lets you switch between `AUTO`, `VOX PRO`, `HYPER8`, `SEEDS`, `VITALIS`, `SURGE`, `VOICE / JN-80`, and `PARAM 8`), always paired with live **`PARAM 8` (`KN1..KN8`)** sliders:
  - **`#52 VOX PRO v2 · SINGING & SATB` (`ED_CRV op 89`):** Sculpt `Register` (`AUTO`, `CHEST`, `MIXED`, `HEAD`, `FALS`, `FRY`), `Consonant` VOT onset (`NONE`, `M/N`, `L`, `S/SH`, `P/T/K`, `B/D/G`, `H`), `Diphthong` (`OFF`, `AI`, `EI`, `OI`, `AU`, `OU`, `IA`, `UA`), `Melisma In` / `Melisma Out` + `Melisma Amt`, **`AUTO-SATB` (`SOLO` | `SATB` | `SATB+OCT`)**, `Stage Pan`, `Vib Delay` / `Rate` / `Depth`, and `Humanize`.
  - **`#55 HYPER8 v2 · 8-OP KERNEL` (`op 90 sub 4` + `op 75`):** Edit `OP1..OP8` independently across **`96` band-limited waveforms (`0..95`)**, `7` `Mod Mode`s (`PM`, `FM`, `PW`, `SYNC`, `PD1..PD3`), `Coarse` (`0..31x`), `Fine` (`0..99`), `Op Level`, `Key Scale` (`-64..+63`), `ADAA2 FB`, and `Op Pan`, plus `32`-algorithm `MORPH` badge.
  - **`#57 SEEDS` (`E1..E8`):** Direct tactile sliders for `MORPH`, `TOPO`, `SCATTR`, `DUST`, `TONE`, `RES`, `FEEDB`, and `WAVE` (see [Tutorials 20a–20d](https://github.com/cibernakaq/FrankenLucca/blob/main/docs/tutorials/20a-seeds-granular-foundations.md)).
  - **`VITALIS` (`Wave Lines`, `Harmonics`, `Audio → WT` + `Dual-Warp` `op 119`):** Draw 32-node `Wave Lines`, sculpt 64-bar `Harmonics`, extract `Audio -> USR1..4`, and configure `Warp B` (16 modes), `Cubic Interpolation`, and `A -> B` / `B -> A` chain order.
  - **`SURGE XT v2 · DUAL SCENE` (`op 84`):** Switch `Single` / `Dual` / `KeySplit` / `ChSplit`, `Scene A/B` 3-oscillator modes, filters, and waveshapers.
  - **`VA PRO TRI-VCO` & `JN-80 / VOICE` (`op 106 sub 4/5` & `op 118`):** `VCO2` shape/link, `VCO3` (`FREE`/`SUB -1`/`SUB -2`), Noise & FM/RM X-Mod, `Voice Alloc` (`STEAL`/`ACTIVE`), `Takeover` (`JUMP`/`JOIN`), `Voice Spread`, `LCD Tone`, and Juno `VCA`/`VCF Inv`/`Chorus`/`LFO Delay`.

### Tab 2 — `2 · FLT / EQ` (`Dual Filter` + `DRAW FLT 16-Band EQ`)
- **`FILTER 1 · MULTIMODE` & `FILTER 2 · ZDF LADDER` (`op 90 sub 1`):** Choose `FLT1` across `12` modes (`BYPASS`, `LP12`, `BP12`, `HP12`, `NOTCH`, `LP24`, `HP24`, `PEAK`, `COMB+`, `COMB-`, `FORMNT`, `MORPH`), pair with `FLT2` (`OFF`, `LP24`, `LP12`, `HP24`, `BP24` + `ADAA2 Drive`), and route via `SERIES`, `PAR`, `FLT1`, or `SPLIT` (`Ops 1–4 | 5–8`).
- **`DRAW FLT 16-BAND EQ` (`op 121`):** Swipe across 16 peaking EQ bands, dial `Filter Q`, or load `Flat`, `Tilt+`, `Scoop`, and `Vocal` presets.

### Tab 3 — `3 · ENV` (`DAHDSR` + `HYPER8 v2` `13`-Env)
- **Unified `DAHDSR` Envelope Canvas:** Select `AMP ENV`, `MOD ENV`, `MSEG`, or any of `HYPER8 v2`'s `13` per-voice envelopes (**`H8 OP1..8`** + **`H8 GRP1..5`**) to sculpt `Delay`, `Attack`, `Hold`, `Decay`, `Sustain`, and `Release` visually (plus `Loop` `OFF/STAGE/FULL`, `Quantize`, and Group targets `FLT1`, `FLT2`, `PTCH`, `FM`, `FOLD`, `PAN`).

### Tab 4 — `4 · MOD / LFO + XYZ` (`3D XYZ Pad`, `PATH 2D`, `STEP8` Step-LFO & `SMAT 40`)
- **`3D XYZ MORPH PAD`:** Spacious `216 dp` touch surface supporting `9` targets (`VECTOR`, `GRIDS`, `WAYPNTS`, `MOSAIC`, `CC 85-88`, `MPE/AT`, `TONNETZ`, `BOIDS`, `PLATE-2D`).
- **`LFO CHAOS & PATH 2D` (`op 120`):** Pick `Lorenz`, `Rossler`, `Fig-8`, or `Spiral` orbits or drag 16 XY spline nodes.
- **`HYPER8 3-LFO & 8-STEP PROGRAMMABLE LFO` (`op 90 sub 3`):** Configure `LFO 1..3` (`SIN..STEP8`, `FREE`/`KEY SYNC`, `Rate`, `Depth`, `Fade In`) and drag the 8 bipolar **`STEP8`** bars directly.

### Tab 5 — `5 · FX / BUS` (`PRESET FX`, `62`-Insert Rack `#60 DISPR`/`#61 DYNEQ`, Sends & `8`-Track + `GM Bus` Mixer)
- **`PRESET FX GLOBAL MODE` (`ED_CRV op 88`):** Switch globally between **`AUTHENTIC`** *(default: preserves original dry/wet fidelity on classic engines while keeping modern flagship FX intact)*, **`FULL`**, and **`DRY`**.
- **`FX RACK`, Live Visualizers & `62`-Insert Selector (`INS 1..3`, `0..61`):** Quick-load buttons for **`#55 SPRNG`**, **`#56 NWDF`**, **`#57 SHFDN`**, **`#58 SPFRZ`**, **`#59 HTUNE`**, **`#60 DISPR`** (with live analytical **group-delay curve** $\tau(\omega)$), and **`#61 DYNEQ`** (with live **8-band hanging GR meter**), plus a persistent **`4× FIR TRUE-PEAK`** (`dBTP` / `LUFS M` / `GR`) strip (`op 112 sub 13`). The **Native C++ DAW GUI** (`VST3`/`CLAP`/`LV2`) mirrors this with `#60 DISPR`, `#61 DYNEQ` (live GR dB), and `TP4x` badges in its `FX` tab alongside the **Live Performance Quad** (`MASTER · BPM · CUTOFF · RESO` via `ED_CRV op 112 sub 15`, replacing legacy FM-1 `SELECT`/`PRESETS`/`ALGORITHM` knobs). Use **`JUMP`** in the `DECK` header (or the automatic contextual engine chips) to jump straight to any FX, drawer, or Core `800×600` page (`op 112 sub 14`), and **`PROBE SILICON`** inside `DECK › DSP/AI` to verify real `NPU`/`GPU`/`CPU` delegate status.
  - *Signal-flow tip:* Chain `#60 DISPR` (`INS 1`, punch/chirp) → `#61 DYNEQ` (`INS 2`, zero-latency resonance control) → Track Color (`TUBE RACK` / `DUELL VA` / `FEM 3D`) → Sends → **ITU-R BS.1770-4 49-tap 4× FIR True-Peak Master Limiter (`-1.0 dBTP`)**. See [Tutorial 36](tutorials/36_phase_dispersion_dynamic_eq_and_true_peak_mastering.md).
- **Track & Global Sends + `MB-SPLT / CONVL / NN-AMP` (`op 122`):** Dial `Drive/Dist`, `Chorus`, `Delay`, `Reverb`, `2-BAND`/`3-BAND` crossover, `8` convolution IRs (plus `USR1..USR4` `.wav` IR picker), and `NN-TUBE` / `NN-TAPE` neural preamp.
- **`MIXING CONSOLE` & `GM BUS MIXER`:** Per-track `T1..T8` `ON/OFF` DSP power, `M`/`S`, levels, `SER/PAR/SPLIT` topology, and 16-channel `GM Bus` mixer.

### Tab 6 — `6 · MUTATE / SEQ / MIDI` (Smart `MUTATE`, `ARP -> STEP`, `LINEAR MIDI`, `SCENES`, `DSP/AI`, `AUDIO→MIDI`, `AI SEQ`)
- **`SMART MUTATE` (`op 91`):** Inline `SmartMutateControlsBody` (identical to `MutateConfigPopover`) with 8-group mask (`OSC`, `FLT`, `ENV`, `MOD`, `FX`, `ARP`, `DEEP`, `SPACE`), `5..100%` Intensity, `KEEP PLAYABLE` / `LOCK PITCH` / `LOCK FX` guardrails, **`MUTATE NOW`**, **`UNDO` (`4`-step)**, **`A/B`**, and **`REVERT`**.
- **`ARP → STEP MULTI-COPY` (`op 70`, `NSTEP = 1024`):** Capture arpeggiated phrases straight into `Skiff` steps with **`×1`, `×2`, `×3`, `×4`, `×8`, or `FILL`**, toggle **`MODE: OVERWRITE` / `MODE: APPEND`**, tap **`COPY TO STEP`**, or **`UNDO`**, with live `LEN / NSTEP=1024` capacity readout.
- **`LINEAR MIDI TRACK PLAYER` (`op 92`):** Pick any `.mid` (`SMF 0/1`) via **`LOAD .MID`** for unlimited-length streaming playback (zero step truncation, sample-accurate Tempo/TimeSig maps, Sustain `CC 64` tracking), scrub with **`Seek`**, control **`▶ PLAY` / `⏸ PAUSE` / `⏹ STOP`**, set **`LOOP A-B`** (`A:` / `B:` bar markers), route up to **16 sources** individually to `T1..T8`, `GM BUS`, or `OFF` with `M`/`S`/Transpose, and tap **`EXTRACT A–B → STEP`** (`1/4`, `1/8`, `1/16`, `1/32` quantize) to import any bar range into the active track's `Skiff` sequencer.
- **`SEQ STUDIO` (`SEQ > UTIL` via `OCT+`, `ED_CRV op 94 sub 30..35, 55..56`) & Global Transport Bar:** Persistent `DECK` transport bar (`PLAY/PAUSE/RESUME`, `STOP`, `REC`, `BPM · Bar:Beat:Step`, `GPU AI / CPU CORE` badge, `SEQ STUDIO` toggle) paired with a unified 5-tab sequencing workspace (`STEP & P-LOCK` non-destructive 1024-step pager w/ `17` Elektron conditions, per-step gate override, `Motion` `64` pg + slew; `PIANO ROLL`; `DRUM & GROOVE` non-destructive 8-lane toggle, **Friberg–Sundström (2002) swing**, **Aksak meters**, **Metric Modulation**, **MIDI Clock/Note Out**; `SONG & MIDI`; and `GEN / FL-PAT v2`). Also includes **`DECK → TESSERA`** (`13` live generators + `15` long-form styles), **`31`-mode `GEN LAB`** (`ALL 31 / CLASSIC / THEORY / ACADEMIC / FRONTIER` + `6×6` `MAP-Elites` grid), **`P7` Symbolic Groove AI** (LiteRT GPU/CPU; Hexagon NPU deferred), and **`0BSD` ODDSound `MTS-ESP` DAW client** (`VST3`/`CLAP`/`LV2`). See [Tutorial 37](tutorials/37_modern_sequencing_ux_flpat_v2_midi_out_and_mts_esp.md) & [Tutorial 38](tutorials/38_academic_algorithmic_and_frontier_sequencing_guide.md).
- **`SCENES`, `DSP/AI` (`STUDIO FORGE (AI · GPU/NPU)`), `AUDIO→MIDI` & `AI SEQ`:** Quick sub-tabs for `SCENE MATRIX 4×8`, `#63 USER DSP` `.wasm` (`wasm3`) + `#84 RAVE-AI`, **`STUDIO FORGE (AI · GPU/NPU)`** (user-supplied SAF `.zip`/folder model packs under `data/ai_models/`, `P5` `2–8` step one-shots & `P6` sequential neural singing running on **Adreno GPU [Snapdragon] / Mali–Immortalis GPU [MediaTek] + XNNPACK CPU** with **hardware NPU inactive by default** under `GPL-3.0-only`, thermal/RAM guardrails & playback auto-pause, `-1.5 dBFS` `44.1 kHz` PCM16 WAV export + **`ED_CRV op 94 sub 54`** atomic auto-load into **`#4 SAMPLE PRO`**, **`#50 GRNSM`**, **`#13 SLICE`**, or **`#68 MOSAIC v2`**), `Basic Pitch` + `pYIN` Audio-to-MIDI, and portable C11 `AI SEQ` (`op 94 sub 35`).

---

## 4. Bottom Performance Surfaces (`KEYS | 2ROW | PADS | SKIFF`)

Switch surfaces in one tap using the bottom-right **`KEYS | 2ROW | PADS | SKIFF`** pill or in **Settings › Keys**:

1. **`KEYS` — `Compact Test`:** Slim single-row audition keybed (`F3..G5` default, octave-shiftable `±2` octaves) with optional `HOLD` latch and `1–16` step numbers. Ideal when playing primarily from an external 3+ octave MIDI keyboard.
2. **`2ROW` — `2-Row 8-Oct`:** Dual stacked keyboard rows spanning **`C0..C8`** (`57` natural keys) with an interactive overview pan bar, `HOLD` latch, and adjustable horizontal zoom (**`8–28` natural keys per row** via pinch/header or **Settings › Keys › Keys per row**).
3. **`PADS` — `4×4 RGB Pads` Pro:** Velocity-sensitive (`56..127` by vertical strike position) 16-pad multi-touch matrix with **taller expanded vertical height** (when `RibbonStrip` is hidden by default), **enlarged pad spacing**, **6 sub-modes**, and **3 RGB LED styles** (`LED:RNB` Rainbow, `LED:FAM` Family, `LED:PLS` Beat Pulse):
   - **`SCALE` (`Scale & Chords`):** Top two rows play diatonic triads (`I..VIII`) with chord quality badges; bottom two rows play single scale notes. Tap the header pills to cycle **Root (`C..B`)**, **Scale (`Major`, `Minor`, `Dorian`, `Phrygian`, `Lydian`, `Mixolydian`, `Harm Min`, `Min Pent`)**, and **Octave (`1..5`)**.
   - **`DRUM` (`GM Drums`):** 16 GM percussion pads (`36 KICK`..`51 RIDE`). Toggle **`ACT`** (active track) vs **`CH 10`** channel routing, cycle beat-synced **Note Repeat (`RPT OFF`, `RPT 1/8`, `RPT 1/16`, `RPT 1/32`)**, and use built-in **Hi-Hat Choke** (`42` CHH / `44` PHH / `46` OHH automatically mute each other with **`HH CHK*`** feedback).
   - **`SMPL` (`Samples & SFZ`):** Top 8 pads trigger or save sample slots (`SMPL 1..8`, `CC 80..87` with **`SAVE`** arming); bottom 8 pads play `.sfz` multi-sample bank notes across **`BANK 1..4`** (MIDI notes `36..99`).
   - **`FX` (`Punch-In FX`):** 16 instant performance FX triggers (`RPT 1/8`, `RPT 1/16`, `RPT 1/32`, `REV+`, `LPF SWP`, `HPF SWP`, `TAPE STP`, `FREEZE`, `OCT UP`, `OCT DN`, `FLANGE`, `PHASER`, `RPT THR`, `ECH THR`, `VIBRATO`, `DIVE`) via `ED_CRV op 117`. Switch between **`MOM`** (momentary) and **`LATCH`**, and tap **`CLR FX`** to release all latched FX.
   - **`ARP` (`Arp Snaps & Favs`):** Top 8 pads recall/save Arp Snapshots (`CC 90`, `0..7` recall / `64..71` save when **`SAVE`** is armed); bottom 8 pads recall/save Waypoints Favs (`ED_CRV op 108` + `CC 80..87`).
   - **`WP` (`Waypoints Favs`):** Top 8 pads recall/save Waypoints Favs (`WP 1..8`); Row 3 captures or morphs Corners (`CRN A..D`); Row 4 sets Orbit LFO modes (`ORB OFF`, `CIRCLE`, `FIG 8`, `WANDER`).
4. **`SKIFF` — `16-Step Skiff`:** 16 illuminated sequencer step pads across **`64` pages (`PG 1..64`, `1024` steps)** with **taller vertical step buttons** when `RibbonStrip` is hidden, live playhead LED sync, and selectable **`STEP`**, **`TOUCH`** (`rfm1_touch` LCD footer sync), or **`MIDI`** dispatch modes.

**Keyboard Themes, Touch Strip & Velocity (**Settings › Keys**):**
- Choose from 5 independent **`KeybedTheme`**s: **`Classic Ivory`** *(default)*, **`Match Chassis`**, **`Dark Obsidian`**, **`Warm Amber`**, and **`High Contrast`**.
- Toggle **`Always show touch strip`** (`KeybedSettingsStore.alwaysShowRibbon`, off by default) to keep the horizontal `RibbonStrip` visible above `PADS` and `SKIFF` instead of expanding those surfaces vertically into the ribbon bay.
- Toggle **Expressive touch velocity** (`36..127` vertical position mapping on keys; `56..127` on pads/skiff).

---

## 5. Controller Setup, 8 Auto-Detected Profiles & Learn Mode

### Connecting a Budget 3+ Octave USB or BLE MIDI Controller
1. Plug in your USB-C / USB-OTG MIDI keyboard or pair a BLE-MIDI device via **MIDI & audio › Bluetooth MIDI devices**.
2. In **MIDI & audio › MIDI input**, choose **`All`** (default) or select your specific controller by name.
3. Set **Keys from MIDI** (`Any`, a specific channel `1..16`, or `Off`), **Transpose** (`-2..+2` octaves), and whether unmapped notes/CCs pass **...and reach the firmware's MIDI in**.

### `T1..T4` Ch1 Active-Track Follower Routing (`ROUTE_FOLW`)
In Workstation setups with a single 3+ octave controller transmitting on MIDI Channel 1:
- **FrankenLucca Unleashed (`ROUTE_FOLW`)** and **FrankenLucca Studio (`AppMidi.activeTrack`)** work together so tapping **`T1`**, **`T2`**, **`T3`**, or **`T4`** immediately focuses incoming Channel 1 notes, Pitch Bend, Mod Wheel, Sustain (`CC 64`), and Macros onto that track (`Ch 1..4`).
- Messages already sent on Channels `2..16` (including dedicated `Ch 10` drum pads) preserve their explicit channel so split setups and finger drumming keep working simultaneously.

### 8 Auto-Detected Plug & Play Profiles (`Connected Controller Profile`)
FrankenLucca Studio automatically detects your connected hardware (or lets you pick a profile manually in **MIDI & audio › Connected Controller Profile**):

| Profile | Auto-Detect Keywords | Encoders → `K1..K8` | Faders / Macros | Pads & Transport |
| :--- | :--- | :--- | :--- | :--- |
| **Novation Launchkey MK4** (`37/49/61/Mini`) | `launchkey`, `lkmk4` | `CC 21..28` (`REL2C` / Abs; 3 Banks) | `CC 5` Master Vol; `CC 6..9` `T1..T4`; `CC 10..13` Rev/Dly/Mix/BPM | 64 Virtual Pads (4 banks w/ Poly-AT), `CC 37..45` Btn LEDs, Transport & OLED |
| **Novation Launchpad X / Mini MK3** | `launchpad`, `lpx`, `lpminimk3` | — | `CC 21..28` → Macros 1–8 | `8×8` Grid (`11..88`); Ch10 Pads (`36..51`); `CC 19/29/39/49/59/69` Transport |
| **Arturia MiniLab 37 / MiniLab 3** | `minilab` | `CC 74, 71, 76, 77, 93, 18, 19, 16` (Abs/Rel) | `CC 82, 83, 85, 17` → `T1..T4` Vol | Ch10 Pads (`36..51`); Pitch/Mod strips; `CC 114..118` Transport |
| **Arturia KeyLab Essential MK3 / KeyStep 37** | `keylab`, `keystep` | KeyLab `CC 14..21` → `K1..K8`; KeyStep `CC 74, 71, 76, 77` → `K1..K4` | KeyLab `CC 23..30` → Macros 1–8 | Pitch/Mod/Sustain; `CC 114..118` Transport |
| **Akai MPK Mini MK3 / Plus / MPK249** | `mpk` | `CC 70..77` → `K1..K8` | — | Ch10 Pads (`36..51`); Pitch/Mod; `CC 114..118` Transport |
| **M-Audio Oxygen Pro 49 / Mini** | `oxygen` | `CC 71..78` → `K1..K8` | `CC 12..15` → `T1..T4` Vol; `CC 16..19` → Macros 1–4 | Ch10 Pads (`36..51`); `CC 114..118` Transport |
| **Nektar Impact LX49+ / LX61+** | `impact`, `nektar` | `CC 71..78` → `K1..K8` | `CC 12..15` / `41..44` → `T1..T4` Vol; `CC 16..19` / `45..48` → Macros | Ch10 Pads (`36..51`); `CC 114..118` Transport |
| **Generic Class-Compliant (`Generic CC`)** | Fallback | Auto-Learn ready | `CC 56..63` → Macros 1–8; `CC 80..83` / `CC 7` → `T1..T4` Vol | GM Notes, Pitch, Mod (`CC 1`), Sustain (`CC 64`), Panic (`CC 120`/`123`) |

> **Soft Pickup & Relative Encoders:** `ControllerTranslationState` supports soft-pickup (`PickupPending` prevents parameter jumps when switching banks or patches with absolute pots) and relative detent formats (`REL64`, `REL2C`, `RELSIGN`). Direct `CC 56..63` (Macros 1–8), `CC 80..83` (Track Volumes), and `CC 90` (`0..7` Arp Snapshots) also work across profiles.

- **Conservative Class-Compliant Controller Support & Universal MIDI Learn:** Connects USB/BLE MIDI controllers (including **Novation Launchkey MK4**, `Launchpad X`, `Arturia`, `Akai`, `M-Audio`, `Nektar`, and `Generic CC`) in clean, zero-conflict Class-Compliant mode, while **Universal MIDI Learn** lets you bind any standard Studio UI control directly.
- **Audio Output, Buffer & Firmware Configuration:** USB headphones and external USB speaker audio routing live cleanly under **Settings › Audio Output** using Android system audio routing + automatic Oboe stream rebuild; all firmware toggles live together under **`Firmware Configuration`**; **`Audio Buffer (Latency vs Stability)`** displays live millisecond latency estimates alongside **`Reset Studio Settings`**.

### MIDI Learn Mode (`Knobs from MIDI › Learn`)
1. Open **MIDI & audio › Knobs from MIDI › Learn**. The sheet closes and outlines all 22 learnable faceplate controls (7 encoders, `MASTER`, 14 buttons).
2. Tap any outlined control on the faceplate, then move a knob, slider, or pad on your MIDI controller to bind it immediately (`midi-map.json`).
3. Tap **Forget** to clear bindings on the selected control, or **Done** to exit Learn Mode.
4. Fine-tune individual encoder polarity/scaling (`Absolute`, `Relative 64`, `Relative 2's comp`, `Relative sign`) via **MIDI & audio › How it turns**, toggle **Use learned knobs**, or adjust **Knob speed**.

### Pro Audio, MIDI Settings, Live Concert Mode & Microphone Input
Open **Settings › MIDI & audio** (`MidiSheet` / `SheetPages.kt`) to tune expressive response, stage latency, and live Vocoder mic capture:
- **`Live Concert Mode`:** Locks CPU awake (`PARTIAL_WAKE_LOCK`), keeps the faceplate lit (`FLAG_KEEP_SCREEN_ON`), enables Android **`setSustainedPerformanceMode(true)`**, claims **`AUDIOFOCUS_GAIN`**, and tightens ADPF target duration (`70%`) while preserving core Android system processes for glitch-free stage sets.
- **Audio Engine Tuning:** Switch **`Audio driver`** between **`Exclusive`** (lowest latency, single-stream Oboe) and **`Shared`** (mixable with other apps), and adjust **`Buffer bursts`** across **`2`–`6`** bursts (`default = 2`).
- **Expressive MIDI Tuning:** Choose **`Velocity curve`** (**`Soft`**, **`Linear`**, or **`Hard`**, applied identically on both touch surfaces and native C++ MIDI input), toggle **`MPE mode`**, and set **`Pitch bend`** range (**`±2`**, **`±7`**, **`±12`** default, **`±24`**, or **`±48`** semitones via RPN `0/0` + `G_ROUTE`).
- **`Microphone (Vocoder input)`:** Select the hardware mic **`Device`**, choose Android **`Input preset`** (**`Mic`**, **`VoiceRecognition`**, **`Unprocessed`**, **`Default`**), dial **`Sensitivity`** preamp gain (**`0.5×..8.0×`**, default **`2.5×`**) with real-time linear RMS/peak metering bar, and monitor **`VOC MIC`** sync directly with the `800×600` `FX > VOCODER` screen (`ED_CRV op 126 sub 2`). Also note anti-silence Vocoder fail-safe: `VOC_EXT` / unloaded `VOC_FILE` stay passively transparent until live audio arrives!

### MIDI Files (`.mid`) Studio (`SheetPageId.MIDI_FILES`, `ED_CRV op 125`)
Open **Controls › MIDI Files (.mid)** or **MIDI & audio › MIDI Files (.mid)** (or open any `.mid` / `.midi` file directly from an Android file manager via `ACTION_VIEW`) to import and export Standard MIDI Files:
- **1 / 4 / 7+ Track Import Planner & Hybrid `4 Synth + 12 GM Bus`:** Uses **`Quick 1-Tap Import`** (`Auto` or `T1..T4`) for 1-track files, `1:1` assignment for `2–4` tracks, **`4 Synth + GM Bus`** (**Hybrid `4 Synth + 12 GM Bus`**, keeping your top 4 parts on flagship `T1..T4` synth engines while routing up to 16 companion channels to the **32-voice `ul_gm_bus` SoundFont Backing Bus**), **`Smart 4-Track`**, **`Multi-Map`**, **`Merge Roles`** (Bass/Chords/Lead/Drums), or **`Long Song (>512)`** (splitting `>512`-step songs into sequential pattern slots + `SONG Chain`).
- **`GM Backing Bus` Controls:** Toggle **`Bus ON` / `Bus OFF`**, **`Mute GM`**, set **`Backing Vol`** (`30%` / `60%` / `80%` / `100%`), mute individual **`GM`** channels (`GM SF2` / `GM MUTE`), and monitor live GM Backing Bus polyphony (`v`).
- **Options & Live Preview:** Choose **`Step Quantize`** (`Auto`, `1/16`, `1/8`, `1/4`), toggle **`Assign GM → Synth Engines`** vs **`Keep track sound`** and **`Clear unused tracks`**, and inspect **`Resulting T1–T4 Preview`** (`kept notes`, `+N GM Bus ch`, `>4v cap` thinning, `chain slots`) before tapping **`Import into Firmware`**.
- **Pattern & `SONG Chain` Export:** Select **`Type 1 (4 Tracks + Tempo)`** or **`Type 0 (Single Track)`**, tap **`Export Pattern (.mid)`** or **`Export Song Chain`**, then persist via **`Save .mid File…`**, **`Share .mid…`**, or **`Save to Firmware /data/midi/`**.

---

## 6. Consolidated 73 Flagship-First Engines Across 8 Families (`NENGINES = 97` Project Compatibility)

Tap `< ENG` / `ENG >` or open the center engine modal (`WorkstationEnginePickerOverlay`) or **Preset Browser (`PRST`, incl. `FACTORY (73)`, `META (.F12)` & `SAVE .F12`)** to choose any of the **73 consolidated Flagship-First FrankenLucca Unleashed engines** across **8 families** (**`3,473` calibrated built-in factory presets across `3,540` audited slots w/ `32`-char names + `641` embedded Surge Factory / up to `3,563` Expansion `.fxp` patches**):

| Family | Count | Selectable Engines (Name & Firmware ID) |
| :--- | :---: | :--- |
| **Flagship Hybrid & Wavetable** | 11 | **`SURGE`** (53 · `v2` Dual-Scene), **`VITALIS`** (61 · 256-pt IFFT + Surge `.wt`), **`WAVE`** (29 · unified w/ `.wt`), `SPECTRA` (70), `MOSAIC v2` (68 · 32 presets), `HYBRID` (47), `WSEQ` (17), `VECTOR` (22), `SEEDS` (57 · granular particle clouds), `VPS` (15), `TERRAIN` (21) |
| **Virtual Analog & Classics** | 13 | **`VA PRO`** (56 · Tri-VCO / 36 presets), **`P5`** (32), **`POLY-600`** (48 · 16v), `RODEO` (44), `MARE` (45), **`J-106`** (26), `SEM` (41), `HADES` (42), **`CS-POLY`** (18), **`BS-MONO`** (59), **`BASS-DRIVE`** (28), **`SVF-ANALOG`** (0), `STRINGS` (16) |
| **FM, Phase & Chaos** | 8 | **`CHEBYSHEV`** (77 · $T_n(x)$ polynomial shaper), **`TZFM-LPG`** (71 · Through-Zero PM + LPG), `ATTRACTOR` (69 · Lorenz/Chua/Rossler), **`HYPER8`** (55 · **`v2`** `96` waves / Dual Filter / `13` `DAHDSR` / `STEP8` / `48` presets), `FM6` (12), `FMX` (46), `TONE` (31), `CZ` (27) *(+ `PHASE` alias)* |
| **Physical Modeling, Winds & Organs** | 11 | **`BRASS-LIP`** (74 · lip-reed ODE + bell flare, `34` presets), **`PLATE-2D`** (82 · 2D FDTD plate + **`WOODBX` Cajon & `RATTLE` Quijada** + `XYZ 3D` + Note 2+ clarity, `44` presets incl. Pre-Columbian & Afro-Peruvian), **`COLLIDE-NL`** (86 · nonlinear collisions + sidechain, `32` presets), **`WIND-BOW`** (72 · waveguide winds incl. Quena/Siku & bowed strings, `40` presets), **`FRODHES`** (58 · Mk1/Suitcase/Wurli/Vibes/Marimba), **`TONEWHEEL`** (7 · B3 Organ), **`PHYS 2`** (51 · 16v + 2-stage breath curve + Andean winds + `OCARNA`, `70` presets), `ELEM` (36), `RINGS` (37), `SCANNED` (66), `PRISM` (35) |
| **Granular, Sampler & Vocoder** | 10 | **`TAPE-TRON`** (85 · dual-bank analog tape replay w/ capstan wow/flutter, `32` presets), **`LPC-BEND`** (79 · LPC formant + bent excitation, `30` presets), **`SAMPLE`** (4 · `SAMPLE PRO` `.sf2`/`.sfz` + absorbed `ADPCM`/`SLICE`), `GRNSM` (50 · + absorbed `STRETCH`), `BEADS` (39), `VOX SING` (54), **`VOX PRO`** (52 · **`v2`** `16v float32` + `AUTO-SATB` / `5` registers / `74` presets), `GRIMM` (60), `DRONE` (19), **`NOISE PRO`** (64 · `64` presets incl. atmospheric textures) |
| **Bio-Acoustic, Organic & Percussion** | 6 | **`TEXTURA`** (73 · Procedural Biome & Ambience, `44` presets), **`FAUNA`** (62 · `FAUNA v2` `47` species + `MYTHOS` + cosmic entities, `86` presets), **`DRUM`** (10 · `58` kits incl. **`AFROPR`** 8-lane Afro-Peruvian physical kit + absorbed `DRUM-X`), `HEX` (40), `SID` (23), `LOFI` (3) |
| **Modular, AI & User WASM** | 5 | **`RAVE-AI`** (84 · `v2` LiteRT 16-D latent timbre space + sidechain + SAF `.tflite`, `32` presets), `NEURAL` (67 · `RTNeural` DDSP + GPU/CPU Latent Bridge), `USER DSP` (63 · `UserDspWasm` `wasm3` v0.5.0 3-ABI MIDI/MPE/Clock), `ADDTV` (33), `PULSAR` (65 · `40` presets) |
| **Spectral & Experimental** | 8 | **`SUBHARM`** (75 · Trautonium undertones), **`GENDYN`** (76 · Xenakis stochastic walk), **`GLISSON`** (78 · Roads microsound), **`BYTEBEAT`** (80 · bitwise algo synth), **`PHASE-VOC`** (81 · `v2` 128-pt FFT freeze + sidechain + Note 2+ clarity, `33` presets), **`WAVELET`** (83 · Haar/D4 packets), **`SWARM-3D`** (87 · binaural HRTF spatial swarm, `40` presets), **`PLAITS`** (35) |

### Highlighted Engines

| `#62 FAUNA` — Bio-Acoustic Creature & Vocal Tract (16 Species) | `#61 VITALIS` — Spectral Warping Wavetable (256-pt IFFT) | `#58 FRODHES` — Physical-Modeling Electric Piano & Mallet |
| :---: | :---: | :---: |
| ![Fauna screen](images/fw_fauna.png) | ![Vitalis screen](images/fw_vitalis.png) | ![Frodhes screen](images/fw_frodhes.png) |

| `#59 BS-MONO` — Mono/Paraphonic Bass & Acid + K-WASUB | `#60 GRIMM` — Dark Ambient / Ghost-Choir / Cavernous FDN | `#64 NOISE PRO` — Procedural Noise (`VELVET` / `PERLIN` / `RESO-3`) |
| :---: | :---: | :---: |
| ![BS-Mono screen](images/fw_bsmono.png) | ![Grimm screen](images/fw_grimm.png) | ![Noise Pro screen](images/fw_noisepro.png) |

---

## 7. Virtual Carts & SAF Storage (`Documents/FrankenLuccaWorkspace/data/`)

FrankenLucca Studio maps Virtual Carts (`fs1`) to your shared Android Storage Access Framework (SAF) folder (`Documents/FrankenLuccaWorkspace/data/`, with legacy `RemoteFM1/data/felucca_unleashed/` migration supported) via **Settings › Your data › Folder for backups…** or **Firmware › Data folder**.

```text
<Selected_Folder>/data/
  ├── ai_models/    <-- User-imported SAF NPU Studio Forge packs (manifest.json v1 + .tflite)
  ├── presets/      <-- Surge XT banks (SX_*.u1p) & saved user presets (.u1p)
  ├── wavetables/   <-- Surge XT "vawt" multi-frame .wt wavetables (#49 DWAVE)
  ├── tunings/      <-- Scala .scl microtunings & .kbm keyboard maps
  ├── soundfonts/   <-- Data Pack 2: 19 CC0 .sf2 SoundFont 2.04 banks (#12 SAMPLE PRO)
  ├── samples/      <-- Data Pack 2 .sfz + .wav banks, user .wav samples & Forge forge_*.wav exports
  ├── text/         <-- User & bundled EN/ES .txt singing phrases (#54 VOX SING, 14 in pack)
  ├── midi/         <-- Standard MIDI Files (.mid / .midi) for MIDI Files Studio & SAVE > FILES > MIDI
  ├── projects/     <-- Saved .f11 / .f12 projects
  ├── patterns/     <-- Saved .fpt patterns
  ├── songs/        <-- Saved .fsg song chains
  └── p600/         <-- Prophet-600 .syx patches
```

### Universal Preset Browser, Embedded Surge Base Pack, Full Expansion & SoundFont Pack
- **Dual Data Pack Naming Support:** Studio accepts both **`frankenlucca-*.zip`** (primary) and **`felucca_unleashed-*.zip`** (legacy fallback) seamlessly across bundled and imported Data Packs.
- **Bundled Surge Base Pack (`assets/packs/felucca_unleashed-surge_data_pack.zip`):** Pre-embedded in Studio and updated cleanly over prior installs (**`641`** Surge XT Factory `.u2p` patches, **`221`** `"vawt"` `.wt` tables, **`3,473`** calibrated factory presets across **`3,540` audited slots** w/ **32-char names** across all `73` engines, `9` `.scl` + `77` scales, `14` lyric files).
- **Optional Full Expansion Pack (`felucca_unleashed-surge_full_expansion_pack.zip`, `29.04 MiB`) & Folder Mount:** Inside **Preset Browser**, tap **`Download Full Pack`**, import a local `.zip`, or **`Mount Original Surge Folder`** (`resources/data` via SAF) to unlock all **`3,563`** patches + **`1,097`** `.wt` + **`200`** tunings and stream arbitrary `.fxp` / `.wt` files over `ED_CRV ops 83 & 84`.
- **SoundFont `CC0 1.0` Pack (`felucca_unleashed-soundfont_pack.zip`) & Optional `gm_default.sf2`:** Copy the `19` `CC0 1.0` `.sf2` banks (`soundfonts/*.sf2`) into **`/data/soundfonts/`** (`/sdcard/Documents/FrankenLuccaWorkspace/data/soundfonts/`, legacy `felucca_unleashed/` read fallback supported), and optionally copy `samples/*` (`GrandPiano.sfz`, `ChamberStrings.sfz`, `Ocarina.sfz` + `.wav` audio) into **`/data/samples/`**. Selecting presets `12..63` on **`#4 SAMPLE PRO`** (`SET = SF2/Z`) auto-loads the matching `.sf2` directly from `/data/soundfonts/` (or load any `.sf2`/`.sfz` manually in **`SAVE > FILES > SAMP`**). For full 128-program accompaniment in **Hybrid `4 Synth + 12 GM Bus`** mode, drop a custom GM SoundFont named **`/data/soundfonts/gm_default.sf2`** into `soundfonts/`; when absent, both `#4 SAMPLE PRO` and the GM Backing Bus fall back seamlessly to Data Pack 2 `.sf2` banks + built-in CC0 waveforms. See **[Tutorial 11 — Ordered Installation & Setup Guide](https://github.com/cibernakaq/FrankenLucca/blob/main/docs/tutorials/11_installation_setup_order_guide.md)**.

---

## 8. Native Execution (`NATIVE MC` ARM64 + `float32` + ADPF), LiteRT GPU/NPU & `#63 USER DSP`

In the **Core** sheet (**Status Row Wordmark** or **Sheet › Core**):

- **Native ARM64 Multi-Core (`libfm1core_frankenlucca.so`, `float32`):** Runs natively on `arm64-v8a` with end-to-end `float32` audio (`fm1core_audio_f32`), adaptive worker scaling (`mc_cores`, `mc_workers`), Big/Prime cluster pinning (`mc_big_cores`, `mc_big_pinned`), **Seamless Sound Switching (`SSS`)** with live-voice gating (`ui.c:2353`, zero ghost tails when switching idle tracks), compact **`4 · MOD`** `SignalChainRibbon` tab bar in `DECK`, and Android **ADPF `PerformanceHintManager`** (`APerformanceHint_createSession` / `APerformanceHint_reportActualWorkDuration` on Android 13+, plus core-internal ADPF telemetry `mc_adpf`) to hit sustained `32+` voice polyphony across bandlimited DSP engines and full FX chains with zero xruns. External `.rfm1` firmware cartridges remain retired.
- **LiteRT 2.4.1 GPU-First Runtime (`litert-gpu:2.4.1`):** Uses **ML Drift GPU** (**Qualcomm Adreno GPU** on Snapdragon tablets and **ARM Mali / Immortalis GPU** on MediaTek tablets; `1–2 ms` verified on `SM8850P`) + **XNNPACK CPU** (`0–1 ms`) as the default `GPL-3.0-only`-compliant hardware path in both `NpuForgeRunner` and `MosaicEmbeddingIndexer` (default order: `GPU → opportunistic NPU → CPU`). **Hardware NPU execution is inactive by default:** direct QNN HTP NPU requires proprietary `com.qualcomm.qti:qnn-runtime` binaries (`~50 MB`), which are intentionally excluded to preserve `GPL-3.0-only` redistribution and avoid Android Bionic `/vendor/lib64/` namespace blocks. Opportunistic NPU probing remains active inside **`PROBE SILICON`** for devices/OS builds exposing public vendor dispatch libs.
- **User DSP `.wasm` Modules (`files/dsp/` & `/sdcard/Documents/FrankenLuccaWorkspace/data/dsp/`):** **`UserDspWasm` (`wasm3` v0.5.0)** auto-detects **Extended Felucca (`fl_dsp_*`)**, **Plugdata (`hvcc`)**, and **Faust (`-lang wasm`)** `.wasm` modules (+ optional Faust `.json`) via SAF **Import `.wasm`** or `/sdcard/Documents/FrankenLuccaWorkspace/data/dsp/` (legacy fallback supported), or audition the 12 bundled procedural `.wasm` instruments inside **`DECK` › `DSP/AI`** (`1V/2V/4V` Faust voices, `8 ms` watchdog).
- **States & Safety Copies:** Your `frankenlucca.bin` memory and snapshots live cleanly under **States / Safety copies**.

---

## 9. Reset Flows

FrankenLucca Studio provides two distinct levels of reset so you never erase work accidentally:

1. **Patch / Parameter Reset (`RST` in Quick-Nav Bar — `ED_CRV op 116`):**
   - **Tap `RST`:** Resets only the currently visible firmware LCD page parameters to defaults (`Reset active page`).
   - **Long-Press `RST`:** Opens **`RESET (TRACK T1..T4)`** with three scoped choices:
     - **`Reset Page`:** Resets active page parameters.
     - **`Reset Group`:** Resets the active parameter group.
     - **`Reset Track Sound`:** Initializes the active track's sound (`T1..T4`) while leaving other tracks untouched.
2. **Firmware Memory Reset (**Controls / Firmware › Reset firmware…**):**
   - Wipes the running firmware's flash memory back to factory clean state.
   - Automatically saves a **Safety Copy** first so you can restore your previous memory at any time from **Safety copies**.

---

## 10. Dedicated 3-Tier Tablet Stress Benchmark & Audio Diagnostics

Open **Controls › Tablet Stress Benchmark** (its own dedicated screen via `StressBenchmarkScreen.kt`) and choose **`Quick`**, **`Detailed`**, or **`Maximum`** to run the Core C `ul_stress_bench` (`rfm1_stress_bench_run`) 32-voice DSP stress suite directly against your active hardware:

- **3 Selectable Stress Tiers:** Tests progressive voice stacking up to **32 sustained voices** across heavy multi-engine / FX workloads, charting real-time `core_load_pct`, block `p50` / `p99` microseconds, `xruns`, and maximum safe polyphony verdicts.
- **`800×600` HD Diagnostics Preview:** Open **Controls › Settings › Diagnostics** to inspect Oboe USB/Audio routing stats and view the crisp hardware-scaled **`800×600` HD** live LCD preview inside the Diagnostics panel.

---

## 11. Open-Source Sustainability & Support (`Settings › Support & Community`)

FrankenLucca Studio keeps **100% of its `GPL-3.0-only` codebase, all `69` synthesis engines, MIDI controller profiles, `STUDIO DECK` (incl. `LINEAR MIDI`, `AUDIO→MIDI` & `DSP/AI`), `XYZ 3D` surface, and `NATIVE MC` backend completely unlocked**—with zero subscriptions, zero paywalls, and zero nag modals during playing (`SupportCommunity.kt`).

Inside **Settings › Support & Community** (and on the project showcase **[`#support`](https://cibernakaq.github.io/FrankenLucca/#support)**), the project documents **4 transparent funding modes**:

1. **Direct Patronage (GitHub Sponsors):** Monthly or one-time backing via [GitHub Sponsors](https://github.com/sponsors/cibernakaq) *(verified active channel)*.
2. **Community Feature Bounties:** Transparent roadmap goals and community feature priorities in [GitHub Discussions](https://github.com/cibernakaq/FrankenLucca/discussions).
3. **Optional Studio Sound Packs:** Curated artist presets and expansions while keeping 100% of core source code `GPL-3.0-only`.
4. **Corporate / Hardware Sponsorship:** Bronze, Silver, and Gold tiers for audio hardware and open-source studio partners (`Ko-fi` and `Polar.sh` links remain gated in the UI until creator accounts are verified).

On post-v1.0 builds, a discreet card inside the pull-down sheet appears at most every 15 days (never over the playing faceplate) with **`Support / Donate`**, **`Remind in 15 days`**, and **`Don't show again`** actions.

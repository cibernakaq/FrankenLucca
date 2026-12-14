# FrankenLucca Unleashed `v5.00` Release Notes

**Release date:** 2026-12-14  
**Paired host:** [FrankenLucca Studio `5.0.0`](https://github.com/cibernakaq/FrankenLucca-Studio) (`versionCode = 37`, `NATIVE MC` `float32`, `WS`-only + `DECK`)  
**Browser Demo:** [FrankenLucca WebAssembly Studio (`/demo/`)](https://cibernakaq.github.io/FrankenLucca/demo/)

---

## Highlights in `v5.00` — Native `800×600` HD UI, Pure Native C++ DAW GUI, `UserDspWasm` 3-ABI, Afro-Peruvian Percussion & `WS`-Only Studio

`v5.00` marks a major architectural leap across visual fidelity, desktop DAW usability, programmable WebAssembly DSP, cultural acoustic modeling, and unified cross-platform ergonomics:

### 1. Native `800×600` HD Widescreen UI & 32-Char Readable Long Preset Names
- **Full `800×600` (`4:3`) HD Framebuffer (`UL_NATIVE_W = 800`, `UL_NATIVE_H = 600`):** Upgrades the entire firmware UI canvas with crisp anti-aliased **Inter Tight HD fonts (`AF_S = 16`, `AF_M = 21`, `AF_L = 38`)**, expanded **dual-pane visualizers**, and a simultaneous **8-track `T1..T8` `HOME` console** showing live track engines and mixer levels at a glance.
- **Readable Long Preset & User Names:** Expands built-in factory preset labels to **32 characters (`UL_PNAME_MAX = 32`)** across all `69` selectable engines and **`2,460` calibrated presets**, plus **24-character user preset names (`NM_USER_LEN = 24`)** in `SAVE > USER`.

### 2. Pure Native C++ Shared DAW Plugin GUI (`VST3` / `CLAP` / `LV2`)
- **Zero-SDK, Zero-Dependency Hardware-Accelerated Desktop UI:** Ships a shared C++17 DAW plugin GUI (`daw/gui/`) powered by **Direct2D / DirectWrite / WIC on Windows 11** and **X11 / Cairo on Linux (`x86_64` & `aarch64`)**, bundled directly inside `FrankenLucca.vst3`, `FrankenLucca.clap`, and `frankenlucca.lv2`.
- **1:1 `WS`-Only FrankenLucca Studio Parity:** Exposes the `800×600` interactive `touch1` LCD, 4 navigation encoders, 8 `PARAM 8` / `MACROS 1–8` knobs, **1-tap `DECK` (6-Tab Studio Deck)**, **4-Column Universal Preset Browser**, **`T1..T8`** track selector (`T5..T8` tap auto-enable), **`MUTATE` (`⚙`)**, Pitch/Mod wheels (hardware non-return Mod Wheel), and bottom `KEYS` / `PADS` surfaces (`daw_gui_studio.png`, `daw_gui_deck.png`).

### 3. Embedded `UserDspWasm` (`wasm3` v0.5.0) 3-ABI Runtime
- **Unified Sandbox Across Core, DAW & Android:** Embeds **`wasm3` v0.5.0** inside Core (`#63 USER DSP`), native DAW plugins (`fl_daw_core`), and FrankenLucca Studio (`UserDspNative`) with a unified **3-ABI auto-detector**:
  1. **Extended Felucca ABI (`fl_dsp_*` + `.felucca_meta`)**
  2. **Heavy / Plugdata WASM (`hv_*`, MIDI/CC/Bend/Aftertouch + `@hv_param`)**
  3. **Official Faust (`faust -lang wasm`, `1V`/`2V`/`4V` polyphony + `[midi:ctrl]`)**
- Enforces bounded linear memory checks, `8 ms` per-block watchdog auto-bypass, and 3-stage NaN/soft-clip/DC output safety.

### 4. Afro-Peruvian Physical Percussion (`#82 PLATE-2D` & `#10 DRUM` `AFROPR`)
- **`#82 PLATE-2D` Expanded (`34` Presets):** Adds two clean-room physical materials — **`WOODBX`** (wooden Peruvian Cajón faceplate + rear Helmholtz bass-port resonance + nonlinear *bordón* wire buzz) and **`RATTLE`** (hollow *Quijada de Mula* jawbone + stochastic PhISEM loose-teeth rattle & tooth scrape impulses) — alongside **8 Afro-Peruvian presets** (*Peruvian Cajon Dry*, *Peruvian Cajon Bordon*, *Quijada de Mula Golpe*, *Quijada de Mula Scrape*, *Cajita Afroperuana*, *Checo Gourd Bass*, *Campana Peruana Cowbell*, *Zapateo Criollo Wood*).
- **`#10 DRUM` `AFROPR` Kit (`58` Kits Total):** Adds a dedicated 8-lane `float32` physical-acoustic Afro-Peruvian kit (`CAJON`, `BORDO`, `QUIJG`, `QUIJR`, `CAJIT`, `CHECO`, `CAMPA`, `ZAPAT`) tailored for *Festejo*, *Landó*, and *Marinera* grooves.

### 5. `WS`-Only FrankenLucca Studio (`5.0.0`), `800×600` `/demo/` & Audio QC v5
- **Unified `WS`-Only Tablet Workstation (`5.0.0`, `versionCode = 37`):** Retires the legacy split `CTRL` view in favor of a single, spacious **`WS`** faceplate with **`1.50×` default display scale** (filling the center display bay cleanly), a **1-tap `DECK` toggle** beside `HIDE KB`, an **Edge-to-Edge 6-Tab Animated Hardware Studio Deck** (`tablet_studio_deck.png`), **tap-to-auto-enable `T5..T8`**, and **`800×600` Diagnostics LCD preview**.
- **Turbo `800×600` Browser Wasm `/demo/`:** Updates `web/emu/` to native `800×600` HD rendering (`web_demo_ws_studio.png`) with SIMD `-O3 -msimd128`, live Mic-In, and drag-and-drop `.mid`/`.sf2`/`.wav`/`.wt`.

---

## Verification (`v5.00` / `5.0.0`)
- **Audio QC v5 Master Audit (`test_audio_quality_master_qc --strict`):** **`69` selectable engines**, **`2,460` audited factory presets**, **`0` single-note/chord saturations**, **`0` clipping**, and **`0` NaNs**, with Zero-THD Master Bus linearity (`<= -0.5 dBTP`) and `PRESET FX = AUTHENTIC` default.
- **Firmware `800×600` UI & Layout Verification (`test_v100_ui_480_fx_arp`):** **`134/134` passing checks (`ink=0, oob=0, ovl=0`)** + **`UiControlsExhaustiveTest` (`4/4` end-to-end Android instrumentation test suites passing)** covering `WS`-only layout, `1.50×` default display scale, `DECK` toggle, 6-tab Studio Deck, `T5..T8` auto-enable, `MUTATE` configurator, `PADS`, `LINEAR MIDI`, and non-return Mod Wheel contract.
- **Obsidian Hardware Cockpit Studio Deck (`Android` + `C++ DAW GUI`):** Redesigns the 6-tab Studio Deck across both FrankenLucca Studio and the shared C++ DAW plugin GUI (`VST3`/`CLAP`/`LV2`) with a matte Obsidian chassis, subtle per-section color coding (`OSC`/`FLT`/`ENV`/`MOD`/`FX`/`SEQ`), 25-segment LED ring encoders, pitch-black OLED visualizers, and direct-touch Bode filter & DAHDSR envelope canvases (`tablet_studio_deck.png`, `daw_gui_deck.png`).
- **Visual Showcase Refresh:** Full **`800×600`** capture refresh across firmware renders, native DAW GUI (`daw_gui_studio.png`, `daw_gui_deck.png`), WebAssembly `/demo/` (`web_demo_ws_studio.png`), and Android tablet views (`tablet_ws_home.png`, `tablet_studio_deck.png`, `tablet_sound_lab.png`, `tablet_pads_4x4.png`, `tablet_vitalis_wt.png`).

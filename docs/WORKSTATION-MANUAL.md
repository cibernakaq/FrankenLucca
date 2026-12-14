# FrankenLucca Unleashed `v5.00` — Workstation & `STUDIO DECK` Reference

**Paired Host:** **FrankenLucca Studio `5.0.0`** (`org.frankenlucca.studio`, `versionCode = 37`, `NATIVE MC` `float32`, `WS`-only + `DECK`)  
**Complete Core Reference:** [User Manual (`docs/MANUAL.md`)](MANUAL.md) · [Release Notes (`v5.00`)](RELEASE-NOTES-v5.00.md) · [Android Workstation Manual](https://github.com/cibernakaq/FrankenLucca-Studio/blob/main/docs/WORKSTATION-MANUAL.md)

---

## 1. Workstation Architecture (`WS`-Only, `DECK` & Pure Native C++ DAW GUI)

FrankenLucca Unleashed (`v5.00`) pairs its portable `float32` Core C/C++ DSP engine (**native `800×600` HD UI** w/ `AF_S=16` / `AF_M=21` / `AF_L=38` fonts, `32`-char long preset names, `24`-char `UPNM` user presets, `69` consolidated engines across `8` families, **`2,460` Audio QC v5 calibrated presets**, and embedded **`UserDspWasm` `wasm3` v0.5.0 3-ABI runtime**) directly with **FrankenLucca Studio `5.0.0`** on Android tablets, **Pure Native C++ DAW plugins (`VST3`/`CLAP`/`LV2`)**, and the **`800×600` WebAssembly `/demo/`**:

- **Unified `WS`-Only Faceplate (`1.50×` Default Scale) + `DECK` Toggle:** Replaces the legacy split `WS | CTRL` switcher with a single `WS` faceplate (`800×600` LCD at `1.50×` default scale to fill the bay cleanly, **`T5..T8` auto-enable on tap**, and 1-tap **`DECK`** pill directly beside `HIDE KB`).
- **Edge-to-Edge 6-Tab Animated Hardware `STUDIO DECK` (`LAB` / `DECK`):** A hardware-styled, edge-to-edge 6-tab signal-flow deck featuring a live **`DeckMiniScope`** waveform/spectrum monitor, **`T1..T8`** track switcher, preset **`◀` / `▶`** steppers, **`MANUAL`**, **`Q1..Q4` Quick Recall**, and a collapsible audition **`KEYS`** mini-keyboard:
  1. **`1 · SRC / OSC`:** Adaptive engine-aware deep editors for **`#52 VOX PRO v2`**, **`#55 HYPER8 v2`**, **`#57 SEEDS`**, **`#61 VITALIS`**, **`#53 SURGE XT v2`**, **`#56 VA PRO` / `JN-80`**, plus universal **`PARAM 8` (`KN1..KN8`)** sliders.
  2. **`2 · FLT / EQ`:** `HYPER8 v2` Dual Filter (`FLT1` `12` modes + `FLT2` ZDF `24 dB` Ladder w/ `ADAA2` drive across `SERIES` / `PAR` / `FLT1` / `SPLIT`) and `16`-band **`DRAW FLT`** drawable EQ.
  3. **`3 · ENV`:** Interactive `DAHDSR` envelope canvas covering `AMP ENV`, `MOD ENV`, `MSEG`, and all `13` `HYPER8 v2` envelopes (`H8 OP1..8` + `H8 GRP1..5`).
  4. **`4 · MOD / LFO + XYZ`:** Spacious `3D XYZ Morph Pad` (`9` targets incl. `PLATE-2D`), `LFO Chaos` + `16`-node `PATH 2D` canvas, `HYPER8 v2` `3`-LFO + `8`-step **`STEP8`** Step-LFO bars, and `SMAT 40` quick summary.
  5. **`5 · FX / BUS`:** Global **`PRESET FX`** mode (**`AUTHENTIC`** default / **`FULL`** / **`DRY`**), track/global sends, **`MB-SPLT`** / **`CONVL`** / **`NN-TUBE`**, and the **`8`-track + `16`-ch `GM Bus`** console.
  6. **`6 · MUTATE / SEQ / MIDI`:** Inline **Smart `MUTATE`**, **`ARP -> STEP ×1..×8 / FILL`**, **`LINEAR MIDI TRACK PLAYER`**, **`SCENES` (`4×4`/`4×8`)**, **`DSP/AI` (`UserDspWasm` 3-ABI)**, **`AUDIO→MIDI`**, and **`AI SEQ`**.
- **Pure Native C++ Shared DAW GUI (`daw/gui/`):** Hardware-accelerated **Win32 Direct2D / DirectWrite** and **Linux X11 / Cairo** interfaces providing 1:1 `WS`-only FrankenLucca Studio parity (`daw_gui_studio.png`, `daw_gui_deck.png`).

---

## 2. Flagship Engines, Afro-Peruvian Physical Percussion & Mixing Fidelity

- **`#82 PLATE-2D` (`WOODBX` Cajon & `RATTLE` Quijada, `34` Presets):** Expands the 2D FDTD Kirchhoff plate resonator with **`WOODBX`** (Peruvian Cajon box + rear Helmholtz resonance + *bordón* wire buzz) and **`RATTLE`** (hollow *Quijada de Mula* jawbone + stochastic PhISEM teeth rattle) across `8` Afro-Peruvian presets (`fw_plate2d.png`).
- **`#10 DRUM` `AFROPR` (`58` Kits):** Adds a dedicated 8-lane `float32` physical-acoustic Afro-Peruvian kit (`CAJON`, `BORDO`, `QUIJG`, `QUIJR`, `CAJIT`, `CHECO`, `CAMPA`, `ZAPAT`) tailored for *Festejo*, *Landó*, and *Marinera* (`fw_drum_afropr.png`).
- **`#52 VOX PRO v2` (`16` voices `float32`, `74` presets):** Adds **`AUTO-SATB` / `SATB+OCT`** polyphonic choral voice allocation, **5 vocal registers**, **7 consonant VOT onset articulations**, **7 diphthong vowel morphs**, and **onset/release melismas** across 11 vocal tracts.
- **`#55 HYPER8 v2` (`16` voices `float32`, `48` presets):** Expands to **`96` band-limited waveforms**, `32` algorithms with `8`-slot continuous `MORPH` + `8×8` Custom Matrix, `7` operator modulation modes, Dual Voice Filter (`FLT1` + `FLT2` ZDF `24 dB` Ladder), `13` per-voice `DAHDSR` envelopes, and `3` per-voice LFOs (`STEP8`).
- **`PRESET FX = AUTHENTIC`, `UserDspWasm` 3-ABI & Audio QC v5 (`2,460` Presets):** `MENU > AUDIO > PRESET FX` defaults to **`AUTHENTIC`**, the master bus stays **100% strictly linear (`0` THD)** for signals `<= -0.5 dBTP`, **`UserDspWasm` (`wasm3` v0.5.0)** runs Extended Felucca / Plugdata / Faust `.wasm` across core/DAW/Android, and all **`2,460` presets** pass Audio QC v5 with `0` saturations, NaNs, or clips.

---

## 3. Expressive Mod Wheel, `1024`-Step Sequencer, Smart `MUTATE` & `LINEAR MIDI`

- **Non-Return Mod Wheel Contract (`MENU > MIDI > MW DEFAULT`):** `MW DEFAULT` supports `AUTO` / `VIBRATO` (default), `TREMOLO`, `CUTOFF`, and `OFF`. In FrankenLucca Studio, the Mod Wheel **never auto-returns on finger release**, holding your modulation setting until moved or reset strictly on **`RST`**, **engine change**, or **preset change**.
- **`1024`-Step Sequencer & `ARP -> STEP ×1..×8 / FILL` (`ED_CRV op 70`):** Each track holds up to **`1024` steps (`64` pages × `16` steps, `NSTEP = 1024`)**. Capture live arpeggiated phrases straight into `Skiff` steps with **`×1`, `×2`, `×3`, `×4`, `×8`, or `FILL`**, choose **`OVERWRITE`** or **`APPEND`**, and revert cleanly via **`UNDO`**.
- **Configurable Smart `MUTATE` (`MutateConfigPopover` & `ED_CRV op 91`):** Tap `MUTATE` for instant variation or long-press / tap `⚙` to configure **`8` target groups** (`OSC`, `FLT`, `ENV`, `MOD`, `FX`, `ARP`, `DEEP`, `SPACE`), **`5..100%` Intensity**, **`KEEP PLAYABLE` / `LOCK PITCH` / `LOCK FX` guardrails**, **`4`-step `UNDO`**, **`A/B` Compare**, and **`REVERT`**.
- **`LINEAR MIDI TRACK ENGINE` (`ED_CRV op 92`):** Stream unlimited-length **SMF Type 0 / Type 1** songs directly in Core C with sample-accurate Tempo/TimeSig maps, Sustain (`CC 64`) tracking, bar **Seek**, **Loop `A–B`**, **16-source routing** (`T1..T8`, `GM BUS`, `OFF`, Mute/Solo/Transpose), and **`EXTRACT A–B -> STEP`** quantized bar capture (`1/4`..`1/32`).

---

## 4. Progressive Tutorial Series (`19a–21d`)

- **Series 19 — `HYPER8 v2`:** [19a Foundations](tutorials/19a-hyper8-foundations.md) · [19b Dual Filter & `13` Envelopes](tutorials/19b-hyper8-dual-filter-envelopes.md) · [19c LFOs, Step-LFO & Studio Deck](tutorials/19c-hyper8-lfo-modulation-depth.md) · [19d Flagship Patches & FX Staging](tutorials/19d-hyper8-flagship-presets.md)
- **Series 20 — `SEEDS`:** [20a Granular Foundations](tutorials/20a-seeds-granular-foundations.md) · [20b Formant, Pitch & Texture](tutorials/20b-seeds-formant-pitch-texture.md) · [20c Modulation & Motion](tutorials/20c-seeds-modulation-motion.md) · [20d Cinematic Soundscapes](tutorials/20d-seeds-cinematic-soundscapes.md)
- **Series 21 — Meta-Presets (`.f12` & `ULP3`):** [21a `.f12` & `ULP3` Basics](tutorials/21a-metapresets-f12-basics.md) · [21b Multi-Part Layers & Splits](tutorials/21b-metapresets-multi-part-layers.md) · [21c Macros, Mod Wheel, Smart `MUTATE` & `Compare A/B`](tutorials/21c-metapresets-routing-macros-fx.md) · [21d Live Sets, Studio Browser & DAW Export](tutorials/21d-metapresets-live-sets-export.md)

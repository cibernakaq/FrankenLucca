# FrankenLucca Unleashed — Strategic Architecture & Release Roadmap

## 1. Mission & Core Philosophy

**FrankenLucca Unleashed** exists to **democratize flagship hardware-class music synthesis** through clean, auditable, GPL-3.0 open-source software. Every synthesis engine, modulation matrix, generative sequencer, and mastering processor runs from a single portable C/C++ DSP core (`firmware/src/`) with zero proprietary black-box blobs.

### Core-First & SBC / DIY Hardware Mandate
- **Single Source of Truth (`firmware/src/`):** All DSP, preset structures, sequencing, and protocol state live in the portable Core. Android (`FrankenLucca Studio`), desktop DAW plugins (`VST3`, `CLAP`, `LV2`), browser WebAssembly (`/demo/`), and embedded targets share the exact same audio rendering behavior.
- **SBC & DIY Ready (`docs/SBC-ARM64-PORT-2027.md`):** The engine architecture is explicitly designed to break free from legacy MCU memory ceilings and scale cleanly onto affordable 64-bit ARM64 Single-Board Computers (Raspberry Pi 5 / CM5, RK3588, Rockchip/Allwinner Linux RT targets) for DIY standalone hardware grooveboxes and open-hardware stage instruments.
- **Zero-Breakage Compatibility:** Legacy `.f11` projects, `.ulp2` / `.u1p` presets, user preset slots, and SysEx dumps targeting retired engine IDs resolve transparently via `ul_engine_resolve_alias()` (`firmware/src/core.h`) without altering binary IDs `0..70`.

---

## 2. 10-Pillar Pro Workstation Scorecard

| # | Pillar | Current Status (v3.0 Baseline) |
|---|---|---|
| 1 | **Engine Breadth & Focus** | **55 consolidated engines** in 7 Flagship-First families (15 redundant engines folded with 0 compatibility loss) |
| 2 | **Circuit & Analog Modeling** | `REV-5` (SSM/CEM + Poly-Mod), `POLY-600` (16-voice lift), `J-106` (Dual-BBD), `VA PRO` (7 WDF/ZDF models), `SVF-ANALOG`, `BASS-DRIVE`, `BS-MONO` (OTA/Diode + poly) |
| 3 | **Spectral & Wavetable Synthesis** | `SURGE` (XT + `.u1p`/`.wt`), `VITALIS` (256-pt Real IFFT + Dual-Warp + Audio->WT), `SPECTRA` (24-partial SMS + additive), `WAVE` (WT+), `HYPER8` (8-op PM/FM + K-FOLD/HYPR) |
| 4 | **Physical & Bio-Acoustic Modeling** | `FRODHES` (tines/mallets), `TONEWHEEL` (B3 + key-click de-click + Leslie), `RINGS`, `ELEM`, `PHYS 2` (waveguide), `SCANNED`, `PULSAR`, `FAUNA` (bird/frog/cicada/wolf/whale ODEs) |
| 5 | **Granular, Sampling & Vocal DSP** | `GRNSM` (WSOLA/cloud/freeze/live-in + `SFZ1`), `BEADS`, `SAMPLE` (`SF2` streaming + 12-bit/lo-fi crush), `SLICE`, `GRIMM`, `VOX PRO` (7 tracts), `VOX SING` (ES/EN G2P), 20-band Vocoder |
| 6 | **Serial FX & Mastering Chain** | 50 serial inserts (3 slots/track) + Dual BBD Chorus + `TAPE ECHO 3H` (3-head echo) + Shimmer/Cloud/Afterburner Reverbs + Master Glue Compressor & Lookahead Limiter |
| 7 | **Modulation & Expressive Surfaces** | 40-slot Mod Matrix, MSEG, audio-rate `Tides2`, `KOMPLEX` LFO Shaper, Dual-Engine `ENG B` (`Warps` XMOD), `MPE` (±96 st) + Poly-AT, Android 4×4 RGB Pads, Dual Keys, RibbonStrip |
| 8 | **Sequencing & Generative Lab** | 3-Group workflow: `Skiff` (512 steps, flam/nudge/ties/ratchet), `Tessera` (13 generative engines, 61 microtonal scales), `GEN` / `SCENE MATRIX 4×4` |
| 9 | **Open User Extensibility** | `USER DSP` (`wasm3` pre-compiled `.wasm` for Faust `.dsp` & Plugdata `hvcc`), `NEURAL` DDSP & Hexagon NPU acceleration |
| 10 | **Cross-Platform Workstation Parity** | Android `NATIVE MC` (`arm64-v8a` multi-core), `VST3`/`CLAP`/`LV2`, WebAssembly `/demo/`, 1:1 Android roster & SysEx parity |

---

## 3. Phased Release Roadmap

### v3.0 — Consolidation, Legal Hardening & Quality Milestone *(Current)*
- **Engine Consolidation (`70 -> 55` selectable engines):** Retired 15 redundant/overlapping engines (`PHASE`, `VOICE`, `TRIO`, `GRAIN`, `PHYS`, `NOISE`, `ADPCM`, `SUPER`, `PROPHET`, `PL:LIT`, `ACID`, `STRETCH`, `ADDTV`, `ENSEMB`, `DWAVE`) while folding their standout presets and synthesis modes into their Flagship/Pro parents (`<= 128` presets/engine).
- **Flagship-First 7-Family Ordering:** Identical ordering across firmware (`engines.c`, `ui.c`), `480×360` touch/layer UI (`ui_layer.c`, `ul_touch.c`), and Android (`FaceplateState.kt`, `PresetCatalog.kt`, `factory_catalog.json`).
- **Tier-1 Trademark Hygiene:** Renamed commercial references to clean descriptive equivalents (`REV-5`, `POLY-600`, `J-106`, `CS-POLY`, `SVF-ANALOG`, `BASS-DRIVE`, `TONEWHEEL`, `TAPE ECHO 3H`) while preserving all open-source upstream engine names (`FRODHES`, `SURGE`, `VITALIS`, `PLAITS`, `BRAIDS`, `RINGS`, `ELEM`, `BEADS`, etc.).
- **Hardware Cap Lifts:** Lifted artificial `.rfm1` voice limits (`POLY-600` expanded from `6/8` up to `16` voices with selectable `16 / 6 / 8` poly modes; `BS-MONO` includes polyphonic presets).

### v3.1 & v3.2 — Shipped in `v3.20 / Studio 3.2.0`
- **End-to-End `float32` DSP Bus (`ul_f32_bus.h`):** Direct voice-to-insert-to-master IEEE-754 `float32` path across voices, summing, Chorus/Delay/RE-201 sends, and `mc_part_slot` (`test_float32_bus_parity`: `12/12`).
- **Dedicated `XYZ 3D` Surface (`Xyz3dSurface.kt`):** Generalized capacitive XY+Z touchscreen matrix in FrankenLucca Studio mapping cleanly to `VECTOR`, `GRIDS`, `WAYPNTS`, `MOSAIC`, `CC 85-88`, and `MPE/AT` while automatically hiding the 1D ribbon.
- **3-Group `SEQ` (`G1:STEP | G2:TESSERA | G3:GEN LAB`):** 22 contiguous `FAM_SEQ` pages, unified `1..4` octave range & continuous animation across all 13 Tessera engines, and `GEN LAB` Cellular Automata / Markov / Counterpoint generators with non-destructive `PREVIEW` + `PRINT TO STEP` (`test_seq_all3_groups_exhaustive`: `59/59`).
- **`.f12` TLV Projects, `ULP3` Meta-Presets & `NOTE LOCK v2`:** Extensible `.f12` (`"F12T"`) & `ULP3` containers (`test_f12_ulp3_roundtrip`: `64/64`) plus `16`-variation per-note parameter/engine delegation (`test_nlock_v2`: `969/969`).
- **Offline Audio-to-MIDI (`Basic Pitch` LiteRT + `pYIN`):** Embedded Apache-2.0 Spotify `basic_pitch.tflite` (`204,448` B) + native C++ `pYIN` HMM tracker in **Sound Lab › `AUDIO→MIDI`**.
- **Full `.wasm` MIDI/MPE/Clock Host (`docs/USER-DSP-PLUGDATA-FAUST-ROADMAP.md`):** SPSC lock-free MIDI/MPE/Clock ringbuffer + `setPolyVoices(1/2/4)` auto-detecting `fl_dsp_*`, Heavy (`hvcc`), and Faust `-lang wasm` inside `Sound Lab › DSP/AI`.
- **Wave 5 Synthesis Engines (`55 -> 58` Engines, `NENGINES = 74`):** `#71 TZFM-LPG` (`24` presets), `#72 WIND-BOW` (`28` presets), and `#73 TEXTURA` (`32` presets), RMS- and melody/poly-audited across all `58` engines (`2,104` presets, `0` failures).
- **Disableable 8-Track Scaling (`NTRK = 8`, `0%` Idle DSP Cost):** Boots with `T1..T4` ON and `T5..T8` OFF (`0xF0u`), toggling live over `ED_CRV op 87 ns=4 sub=1` and banked `4+4` track controls (`test_ntrk8_scaling`: `44/44`, Tier 2 peak `32.5%`, `0` xruns).

### v4.0 — Frontier Synthesis, Global Calibration, 18-Mode `GEN LAB` & Neural Groove/Timbre *(Current — `v4.00 / Studio 4.0.0`)*
- **Global Loudness Calibration & DC-Free Bus (`preset_trim_lut.h`):** Standardized master preset trims and 2-pole stereo DC rejection audited across all `69` selectable engines (`2,401` preset slots, `0` NaNs, `0` clipping, `0` chord saturation).
- **Wave 6 (`#74..#80`) & Wave 7 (`#81..#84`) Synthesis (`58 -> 69` Engines / `8` Families, `NENGINES = 85`):** Adds **`#74 BRASS-LIP`**, **`#75 SUBHARM`**, **`#76 GENDYN`**, **`#77 CHEBYSHEV`**, **`#78 GLISSON`**, **`#79 LPC-BEND`**, **`#80 BYTEBEAT`**, **`#81 PHASE-VOC`**, **`#82 PLATE-2D`**, **`#83 WAVELET`**, and **`#84 RAVE-AI`** (with live 16-D `LiteRT` latent injection & SAF `.tflite` import in `Sound Lab › DSP/AI`).
- **Deep `G3:GEN LAB` (`18` Modes Across `4` `FAM_SEQ` Pages + `.f12` `"GENL"`):** Adds `TONNETZ`, `L-SYSTEM`, `TINTIN`, `SIEVES`, `MESSIAEN`, `VOICELDR`, `LIFE 2D`, `PENDULUM`, `BOIDS`, `RUNGLER`, and `GENETIC`, paired with Android interactive `GenLabInteractiveCard` and extended `9`-target `XYZ 3D` (`TONNETZ`/`BOIDS`/`PLATE-2D`).
- **Neural Symbolic Sequencer (`Sound Lab › AI SEQ`):** `SymbolicGrooveEngine` (`GROOVE2G` humanization & `INPAINT` masked filler) backed by quantized `symbolic_groove_int8.tflite` (`LiteRT`, `72 µs` on OPD2514).

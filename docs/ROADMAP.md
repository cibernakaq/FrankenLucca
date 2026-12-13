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

### v3.1 — Float32 End-to-End Bus, Expressive Surfaces & Intelligent Runtime
- **End-to-End `float32` DSP Bus:** Upgrade the remaining fixed-point voice-to-insert-to-master mixer path on native/SBC/Android targets to full 32-bit floating-point headroom and noise-floor parity.
- **Dedicated `XYZ 3D` Surface:** Elevate the 3-axis XY+Z matrix into a first-class performance surface on tablet and touch displays while keeping the optional `RibbonStrip`.
- **3-Group `SEQ` + Tessera Pro + `GEN LAB` Frontier:** Unify Step, Generative, and Clip/Scene workflows into a dedicated composition lab with expanded cross-track harmony and Euclidean/Markov evolution.
- **`.f12` TLV & `ULP3` Meta-Presets:** Extensible Type-Length-Value project container (`.f12`) and unified multi-engine meta-preset container (`ULP3`) with embedded wavetable/sample references and zero positional fragility.
- **Audio-to-MIDI (`Basic Pitch` LiteRT + `pYIN`):** Offline/live polyphonic (LiteRT) and low-latency monophonic (`pYIN`) Audio-to-MIDI capture into step lanes and `.mid` export.
- **Full `.wasm` MIDI/MPE/Clock Ringbuffer (`docs/USER-DSP-PLUGDATA-FAUST-ROADMAP.md`):** Zero on-device compilation; auto-detect `fl_dsp_*`, Heavy (`hvcc`), and Faust `-lang wasm` ABIs inside `wasm3` with full Note/MPE/CC/Macro/Learn routing and Android SAF `.wasm` import.

### v3.2 — Wave 5 DSP Frontier & Benchmark-Driven Track Scaling
- **Wave 5 Synthesis Engines:**
  - **West Coast `TZFM + LPG`:** Linear/exponential Through-Zero FM complex oscillator paired with vactrol-modeled Low Pass Gate dynamics and Buchla-style wavefolding.
  - **Coupled `Waveguide Winds & Bowed Strings`:** Breath-pressure reed/flute bore and Helmholtz bowed-string physical models with sympathetic bridge coupling.
  - **`TEXTURA` Biome & Foley Engine:** Procedural multi-layer nature, rain, fire, wind, crowd, and organic texture generator built for soundscapes and live ambience.
- **Benchmark-Driven `NTRK` `4 -> 6/8` Decision:** Expand active multi-timbral track count from `4` to `6` or `8` on native/ARM64/Android targets strictly gated by multi-core RT budget benchmarks (`< 55%` load at 8 voices/track).

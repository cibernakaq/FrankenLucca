<img src="docs/assets/frankenlucca-icon.svg" width="96" align="right" alt="FrankenLucca Unleashed icon" />

# FrankenLucca Unleashed

[![Version: v5.21](https://img.shields.io/badge/version-v5.21-brightgreen.svg)](#development-status)
[![License: GPL-3.0-only](https://img.shields.io/badge/license-GPL--3.0--only-blue.svg)](LICENSE)
[![Target: FrankenLucca Studio 5.2.1+ (Android)](https://img.shields.io/badge/target-FrankenLucca%20Studio%205.2.1%2B%20(Android)-brightgreen.svg)](#target-platform--requirements)

**FrankenLucca Unleashed** (`v5.21`) is an **Open Source multi-engine workstation synthesizer** forked from [Felucca 1.8.4](https://github.com/hugelton/Felucca) by Leo Kuroshita (Hügelton Instruments). Built around a native **`800×600` HD Widescreen UI** (`AF_S=16`, `AF_M=21`, `AF_L=38` fonts, simultaneous 8-track `T1..T8` HOME console, dual-pane visualizers), **32-char readable long preset names** (`24`-char `UPNM` user presets), an **end-to-end `float32` Native Bundle** (`libfm1core_frankenlucca.so` ARM64 Multi-Core + **Audio QC Master Calibration (`3,197` factory presets across `3,260` audited slots, `0` sat/clip/NaN)** + **Zero-THD Master Bus `<= -0.5 dBTP`** + **`PRESET FX = AUTHENTIC`**), **Geometry A Exact `4:3` Full-Bleed Center-LCD Studio Deck** (`LCD SYNC` auto-page tracking, externalized `LCD`/`Q1..Q4`/`MUTATE`/`UNDO`/`RST` utility strip, `FIXED CORE NAV`, symmetrical `Bank A / B1 / B2` wings, `E1..E8` Context strip & **spacious `90% × 86%` Floating Popup Deep Drawers** for `VOX PRO v2`, `HYPER8 v2`, `SEEDS`, `VITALIS`, `SURGE XT`, `PARAM 8`, `LINEAR MIDI` & `DSP/AI`), **Pure Native C++ Shared DAW Plugin GUI** (`VST3` / `CLAP` / `LV2` on Windows Direct2D/DirectWrite + Linux X11/Cairo with 1:1 `WS`-only Studio & Geometry A `DECK v5.21` parity + `UserDspWasm` live telemetry), **Embedded `UserDspWasm` (`wasm3` v0.5.0) 3-ABI Runtime (`1V–16V` polyphony, configurable `MPE Bend`, direct `CC`/`LRN`, `UserDspSafScanner`, `8` bundled Faust `.wasm` examples & zero-fork decoupled `ENG_LOFI_UL`)** across core (`#63 USER DSP`), DAW plugins, and Android, **Andean Pre-Columbian, Contemporary Andean & Afro-Peruvian Acoustics** (`#82 PLATE-2D` `WOODBX`/`RATTLE` w/ 44 presets + `#10 DRUM` `AFROPR` + `#72 WIND-BOW` + `#51 PHYS 2` 2-stage breath curve), and **72 Consolidated Flagship-First Engines across 8 Families** (`NENGINES = 88`, featuring **`#85 TAPE-TRON`**, **`#86 COLLIDE-NL`**, **`#87 SWARM-3D`**, **`#62 FAUNA v2`** `47` species / `86` presets, **`#52 VOX PRO v2`**, **`#55 HYPER8 v2`**, **`#61 VITALIS`**, **`#84 RAVE-AI v2`**, **`#68 MOSAIC v2`**, **`#81 PHASE-VOC v2`** w/ multi-core Note 2+ clarity + live inter-track sidechain bus) + **Disableable `8`-Track Scaling (`T5..T8` auto-enable on tap)** + **`1024`-Step Sequencer** + **`ARP -> STEP ×1..×8 / FILL`** + **Configurable Smart `MUTATE` + Core Genopatch Evolver** + **`LINEAR MIDI TRACK ENGINE`** (`EXTRACT A–B -> STEP`) + **`.f12` / `ULP3` Meta-Presets & `NOTE LOCK v2`** + **`18`-Mode 3-Group `SEQ`** + **`XYZ 3D` & `AI SEQ` LiteRT** + **`Basic Pitch` & `pYIN` Audio-to-MIDI**, alongside a turbo **`800×600` WebAssembly Workstation `/demo/`** (`-O3 -msimd128`, live Mic-In, drag-and-drop `.mid`/`.sf2`/`.wav`/`.wt`), and the **Surge XT Ecosystem** (`641` Base + `221` `.wt` embedded, or **`3,563` patches + `1,097` `.wt` + `200` tunings** via the optional Full Expansion Pack).

> **Mission — The "Accessible Flagship" / Poor Man's Dream Workstation:**
> Not every musician has the budget for multi-thousand-dollar boutique hardware flagships. **FrankenLucca Unleashed + FrankenLucca Studio** proves that anyone can build a deeply expressive, stage- and studio-ready multi-engine workstation using a capable **Android tablet** paired with a **value 3+ octave MIDI controller** (plug-and-play auto-mapping for **Novation Launchkey MK4**, **Arturia MiniLab 37 / KeyLab Essential**, **Akai MPK**, **M-Audio Oxygen Pro**, **Nektar Impact**, and **Launchpad X**), powered 100% by **Open Source DSP** (`GPL-3.0-only` / `MIT` / `BSD-3` / `MPL-2.0` / `Apache-2.0`) and AI-assisted DSP engineering.

> **Documentation, Live Browser Demo & Showcase:**
> - Try the **[Live `800×600` WebAssembly Workstation Demo (`/demo/`)](https://cibernakaq.github.io/FrankenLucca/demo/)**, explore the **[Online Manuals & Tutorials Hub (`#docs`)](https://cibernakaq.github.io/FrankenLucca/#docs)**, **[Showcase (`site/`)](site/index.html)**, **[Open-Source Sustainability & 4 Funding Modes (`#support`)](https://cibernakaq.github.io/FrankenLucca/#support)**, **[User Manual](docs/MANUAL.md)**, **[Workstation Manual](docs/WORKSTATION-MANUAL.md)**, **[`v5.21` Release Notes](docs/RELEASE-NOTES-v5.21.md)**, **[ARM64 SBC 2027+ Roadmap](docs/SBC-ARM64-PORT-2027.md)**, and **[Sound Design Cookbook Hub](docs/tutorials/cookbook/00_sound_design_cookbook_hub.md)**
> - Step-by-step **Tutorials (English)**:
>   - [Tutorial 01 — Getting Started, General Controls, Navigation & DAW Plugins](docs/tutorials/01_getting_started_controls.md)
>   - [Tutorial 02 — Synthesis Engines (Part 1): Classic Analog, FM/Organ & Wavetable](docs/tutorials/02_synthesis_engines_guide.md)
>   - [Tutorial 02b — Synthesis Engines (Part 2): Physical, Bioacoustic, Sample/Vocal & Drums](docs/tutorials/02b_synthesis_engines_physical_vocal_drums.md)
>   - [Tutorial 03 — Sound Sculpting: ZDF Filters, Envelopes, LFOs & Super-Matrix](docs/tutorials/03_sound_sculpting_filters_mod.md)
>   - [Tutorial 04 — Effects Chain (`FX`): Triple Inserts 1→2→3, Dual-BBD, Reverbs & Master Limiter](docs/tutorials/04_effects_audio_chain.md)
>   - [Tutorial 05 — Hybrid `Skiff + Tessera` Sequencer, Modern Arpeggiator & Live Performance](docs/tutorials/05_hybrid_sequencer_arp_live.md)
>   - [Tutorial 06 — Loading & Using the Surge XT & SoundFont `CC0 1.0` Data Packs on Android](docs/tutorials/06_surge_data_pack_guide.md)
>   - [Tutorial 07 — Spectral Wavetables, Bioacoustics, Physical Keys, Bass/Acid & Dark Ambient (`VITALIS`, `FAUNA`, `FRODHES`, `BS-MONO`, `GRIMM`, `B3`, `P600`)](docs/tutorials/07_spectral_wavetables_physical_dark_engines.md)
>   - [Tutorial 08 — Workstation Surfaces, MIDI Controllers, 4×4 RGB Pads, 1-Tap Reset & Tablet Benchmark](docs/tutorials/08_workstation_controllers_pads_reset_benchmark.md)
>   - [Tutorial 09 — Sound Lab, `VITALIS` Wavetable Creation, `FAUNA` & Live Workstation Workflow](docs/tutorials/09_sound_lab_vitalis_fauna_live_workflow.md)
>   - [Tutorial 10 — Bidirectional Standard MIDI File (`.mid`) Import & Export (`1 / 4 / 7+` Tracks & `16`-Ch GM Bus)](docs/tutorials/10_midi_file_import_export_guide.md)
>   - [Tutorial 11 — Ordered Installation, Setup & Verified Tablet Specs (`APK → Data Folder → Data Packs`)](docs/tutorials/11_installation_setup_order_guide.md)
>   - [Tutorial 12 — Complete 20-Band Vocoder Guide (`WAV` / `MP3` / `FLAC` / `OGG`, Live Tablet Mic & DAW Sidechain)](docs/tutorials/12_vocoder_wav_mp3_mic_sidechain_guide.md)
>   - [Tutorial 13 — Hexagon NPU AI, `Neural-INR` Wavetables & `NN-AMP`](docs/tutorials/13_hexagon_npu_neural_inr_ai_guide.md)
>   - [Tutorial 14 — `#68 MOSAIC`, `#69 ATTRACTOR`, `#70 SPECTRA` & Visual Renovation](docs/tutorials/14_mosaic_attractor_spectra_engines_guide.md)
>   - [Tutorial 15 — Pre-Compiled Plugdata (`hvcc`) & Faust (`.wasm`) MIDI Instruments](docs/tutorials/15_plugdata_hvcc_faust_wasm_guide.md)
>   - [Tutorial 16 — West Coast, Physical Brass/Plate, Chebyshev, Biome & LPC Engines (`#71..#82`)](docs/tutorials/16_west_coast_physical_biomes_engines_guide.md)
>   - [Tutorial 17 — Spectral, Stochastic & Neural Engines (`#75..#84`, `RAVE-AI`)](docs/tutorials/17_spectral_stochastic_neural_engines_guide.md)
>   - [Tutorial 18 — `G3:GEN LAB` (`18` Algorithmic Modes) & `Sound Lab › AI SEQ`](docs/tutorials/18_genlab_18_modes_and_ai_seq_guide.md)
>   - [Tutorial 19a–19d — `HYPER8 v2` Series (`96` Waves, Dual Filter, `13` Envelopes, Step-LFO & Flagship Patches)](docs/tutorials/19a-hyper8-foundations.md) ([19b](docs/tutorials/19b-hyper8-dual-filter-envelopes.md) · [19c](docs/tutorials/19c-hyper8-lfo-modulation-depth.md) · [19d](docs/tutorials/19d-hyper8-flagship-presets.md))
>   - [Tutorial 20a–20d — `SEEDS` Granular Particle Cloud Series (Foundations, Formant, Motion & Cinematic Soundscapes)](docs/tutorials/20a-seeds-granular-foundations.md) ([20b](docs/tutorials/20b-seeds-formant-pitch-texture.md) · [20c](docs/tutorials/20c-seeds-modulation-motion.md) · [20d](docs/tutorials/20d-seeds-cinematic-soundscapes.md))
>   - [Tutorial 21a–21d — Meta-Presets (`.f12` & `ULP3`) Series (Full-State Snapshots, Layers/Splits, Smart `MUTATE` & Live Sets)](docs/tutorials/21a-metapresets-f12-basics.md) ([21b](docs/tutorials/21b-metapresets-multi-part-layers.md) · [21c](docs/tutorials/21c-metapresets-routing-macros-fx.md) · [21d](docs/tutorials/21d-metapresets-live-sets-export.md))
>   - [Tutorial 22a–22c — `FAUNA v2` Bioacoustics & Deep Bio-Lab Series (Avian Syrinx, Mammals/Primates/Marine & Mythical Hybrids)](docs/tutorials/22a-fauna-bioacoustics-avian.md) ([22b](docs/tutorials/22b-fauna-mammals-primates-marine.md) · [22c](docs/tutorials/22c-fauna-mythical-hybrids-biolab.md))
>   - [Tutorial 23a–23c — Frontier Engines Series (`#85 TAPE-TRON`, `#86 COLLIDE-NL` & `#87 SWARM-3D`)](docs/tutorials/23a-tapetron-analog-tape-replay.md) ([23b](docs/tutorials/23b-collide-nl-nonlinear-physics.md) · [23c](docs/tutorials/23c-swarm3d-binaural-spatial.md))
>   - [Tutorial 24a–24c — Sidechain Morph, Acoustic Modeling & Atmospheric Soundscapes (`RAVE-AI v2`, `PHASE-VOC v2`, `PLATE-2D`, `PHYS 2`, `PULSAR v2`, `NOISE PRO`, `TEXTURA` & `MOSAIC v2`)](docs/tutorials/24a-rave-ai-phase-voc-sidechain.md) ([24b](docs/tutorials/24b-plate2d-phys2-pulsar-acoustics.md) · [24c](docs/tutorials/24c-atmospheric-soundscapes-noisepro-textura-mosaic.md))

---

## Visual Tour (`800×600` HD Dual-Pane UI, Pure Native DAW GUI & Android Tablet Workstation)

| FrankenLucca Studio Workstation (`WS`, `1.50×` Default) | Geometry A `4:3` Center-LCD Studio Deck (`DECK`) | `4×4 RGB Pads` Pro Surface |
| :---: | :---: | :---: |
| ![Workstation view](docs/images/tablet_ws_home.png) | ![Geometry A 4:3 Center-LCD Studio Deck](docs/images/tablet_studio_deck.png) | ![4x4 RGB Pads Pro](docs/images/tablet_pads_4x4.png) |

| Geometry A Filter & Topology Studio Deck (`2·FLT`) | `VITALIS` Floating Popup Deep Studio Drawer | Android-Parity `800×600` Browser Wasm Workstation (`/demo/`) |
| :---: | :---: | :---: |
| ![Tablet Sound Lab Geometry A](docs/images/tablet_sound_lab.png) | ![Tablet Vitalis Floating Drawer](docs/images/tablet_vitalis_wt.png) | ![Android-Parity Browser Wasm Workstation](docs/images/web_demo_ws_studio.png) |

| Pure Native C++ DAW GUI (`WS`-Only Parity) | Native C++ DAW GUI (`4:3` Geometry A `DECK v5.21`) | Universal 4-Column Preset Browser (`72` Engines + `.f12`) |
| :---: | :---: | :---: |
| ![Pure Native C++ DAW GUI WS](docs/images/daw_gui_studio.png) | ![Pure Native C++ DAW GUI Studio Deck](docs/images/daw_gui_deck.png) | ![Universal Preset Browser](docs/images/tablet_preset_browser.png) |

| `#85 TAPE-TRON` Dual-Bank Tape Sampler | `#86 COLLIDE-NL` Nonlinear Collision Physics | `#87 SWARM-3D` Binaural HRTF Spatial Swarm |
| :---: | :---: | :---: |
| ![Engine #85 TAPE-TRON](docs/images/fw_tapetron.png) | ![Engine #86 COLLIDE-NL](docs/images/fw_collide_nl.png) | ![Engine #87 SWARM-3D](docs/images/fw_swarm3d.png) |

| Capacitive `XYZ 3D` Surface (`KEYS/2ROW/PADS/SKIFF/XYZ`) | `#82 PLATE-2D` (`WOODBX` Cajon / `RATTLE` Quijada) | `#10 DRUM` `AFROPR` 8-Lane Afro-Peruvian Kit |
| :---: | :---: | :---: |
| ![XYZ 3D Surface](docs/images/tablet_xyz_3d.png) | ![Engine #82 PLATE-2D Afro-Peruvian](docs/images/fw_plate2d.png) | ![Engine #10 DRUM AFROPR Kit](docs/images/fw_drum_afropr.png) |

![Home Overview](docs/images/fw_home.png)
![4-Track Mixer](docs/images/fw_mixer.png)
![4-Timbral PARTS Performance](docs/images/fw_parts.png)
![EDIT FILTER Live Bode Curve](docs/images/fw_edit_filter.png)
![ENV Shaded Envelope](docs/images/fw_env.png)
![LFO 3D Lissajous & Routing](docs/images/fw_lfo.png)
![FX Vertical LED Faders & Signal Chain](docs/images/fw_fx.png)
![HOLD=FX 4x4 Punch-In FX & Track Sends](docs/images/fw_hold_fx.png)
![SEQ STEP Piano Roll & Velocity/Ratchet Lane](docs/images/fw_seq_step.png)
![SAVE PRESETS 800x600 Browser](docs/images/fw_save_presets.png)
![SAVE WAYPNTS 4-Corner Bilinear Morph](docs/images/fw_save_waypoints.png)
![Engine #58 FRODHES Physical Electric Piano](docs/images/fw_frodhes.png)
![Engine #59 BS-MONO Bass & Acid](docs/images/fw_bsmono.png)
![Engine #60 GRIMM Dark Ambient & Ghost Choir](docs/images/fw_grimm.png)
![Engine #61 VITALIS 800x600 Live Spectrum, Wave Lines, Harmonic Editor & Audio->WT](docs/images/fw_vitalis.png)
![Engine #61 VITALIS 3D-WT Waterfall & [W|3D|SP|XY]](docs/images/vitalis_3d_480.png)
![Engine #61 VITALIS Dual-Warp & Cubic Smooth](docs/images/vitalis_dual_480.png)
![Engine #67 NEURAL RTNeural DDSP & Hexagon Neural-INR](docs/images/fw_neural.png)
![Engine #68 MOSAIC Corpus Concatenative Scatter Map](docs/images/fw_mosaic.png)
![Engine #69 ATTRACTOR Chaotic ODE & CA Lattice](docs/images/fw_attractor.png)
![Engine #70 SPECTRA Sinusoidal + Bark Noise + Transient SMS](docs/images/fw_spectra.png)
![Engine #62 FAUNA Bioacoustic Syrinx & Vocal-Tract Physical Modeling](docs/images/fw_fauna.png)
![Engine #63 USER DSP Programmable Micro-DSP & Faust/Plugdata WASM](docs/images/userdsp_480.png)
![Engine #64 NOISE PRO Procedural Noise Synthesis (VELVET / PERLIN / RESO-3)](docs/images/fw_noisepro.png)
![FX DLY 3 RE-201 Space Echo](docs/images/fx_dly3_480.png)
![FX 20-Band Vocoder](docs/images/fx_vocod_480.png)
![FX MI FX Clouds/Beads](docs/images/fx_mifx_480.png)
![FX Master Warm Sat, BMONO & Peak-Hold Limiter](docs/images/fx_master_480.png)
![ARP 3 Oroshi & Ka-ta](docs/images/arp3_480.png)
![MENU 800x600 System & Display](docs/images/menu_480.png)
![NAME 800x600 QWERTY Touch Editor](docs/images/name_480.png)

---

## Open Source Workstation vs. Commercial Flagships

| Capability | Commercial Flagships (MiniFreak 49 / ASM Leviasynth / Iridium MK2) | FrankenLucca Unleashed (`Studio` + `DAW`, Open Source) |
| --- | --- | --- |
| **Polyphony & Multitimbrality** | 6–16 voices, mono/bi-timbral | **32 shared `float32` voices** (`23 ms` soft voice steal + per-voice DC clamp, `VOICE ALLOC` `STEAL`/`ACTIVE`, `VOICE SPREAD`), **8 disableable independent parts** (`T1..T4` ON / `T5..T8` OFF by default w/ `0%` idle DSP cost, `MONO` / `LAYER` / `SPLIT` / `XFADE` / `DUEL` / `R-RBN` / `RND-R`) |
| **Sound Engines** | ~22 oscillator types (VA, FM, Karplus, speech, granular/kernel) | **72 consolidated Flagship-First engines (`NENGINES = 88` project compatibility w/ `ul_engine_resolve_alias()`)** across **8 families**: Frontier **`#85 TAPE-TRON`**, **`#86 COLLIDE-NL`**, **`#87 SWARM-3D`**, upgraded **`#84 RAVE-AI v2`**, **`#68 MOSAIC v2`**, **`#81 PHASE-VOC v2`** w/ live sidechain bus & Note 2+ clarity, **`#62 FAUNA v2`** (`47` species / `86` presets + cosmic entities), Wave 5–7 **`#71..#83`**, **`#69 ATTRACTOR`**, **`#70 SPECTRA`**, **`#56 VA PRO` Tri-VCO**, **`#53 SURGE v2` Dual-Scene**, **`#61 VITALIS`**, **`#63 USER DSP`** (`.wasm`), + **Dual-Engine `ENG A + ENG B`** |
| **Preset Library** | ~256–512 slots | **`3,197` calibrated factory presets (`3,260` audited slots)** across **`72` engines** (`32`-char long preset names + `24`-char `UPNM` user presets; **`0` sat/NaN/clip under Audio QC `--strict`**) + **3,563 Surge XT presets (`641` Base + optional Expansion)** + **`.f12` / `ULP3` multi-engine meta-presets** + **World, Andean Pre-Columbian & Afro-Peruvian Packs (`WOODBX`, `RATTLE`, `AFROPR`, `NOISE PRO`/`TEXTURA`/`SWARM-3D` Atmospheres)** + **Cosmic & Vintage Emulations** + **SoundFont Data Pack 2 (`19` `.sf2` + `3` `.sfz`)** + **`OCT STACK`** + Universal `FAV ★` (`op 86`) & `PRST+/-` in-engine lock |
| **Filters & Audio-Rate Mod** | Analog/digital SVF + basic FM | **8 `VA PRO` filters (`WDF-LAD`/`DIODE`/`K35-SK`/`OB-OTA`/`WDF-LP12`/`COMB`/`FORMNT`/`ST-MRPH`)**, **`HYPER8 v2` Dual Filter (`FLT1` 12 modes + `FLT2` ZDF 24 dB Ladder `ADAA2` drive `SERIES`/`PARALLEL`/`FLT1`/`SPLIT`)**, **19-mode ZDF/Z-Plane `Twin Filter`**, **`DRAW FLT` 16-band drawable peaking EQ**, **`AUDIO FM` + 6-curve `DIGI FRM` (`FolderADAA`)**, **`VITALIS` Dual-Warp + `FM_OSC`/`RM_OSC`**, **`VOX PRO v2`** |
| **Envelopes, LFOs & Matrix** | 1–6 ADSR/DAHDSR + Cycling Env + 2–6 LFO + 7–40 slot Matrix | **`ENV` + `#55 HYPER8 v2` `13` `DAHDSR` (8 op + 5 group) & `3` LFOs incl. `STEP8` + `ENV 2` + `CYCLE` + `Tides2` (kHz) + 8-pt `MSEG` + `64-Step LFO` (`NOTE LOCK v2` 16 keys/track) + `PERLIN` + `LORENZ` / `ROSSLER` Chaos + `PATH 2D` + `KOMPLEX` 4D + `SMAT 40` + `WAYPNTS` + `H8 MACRO` + Configurable Smart `MUTATE` (8 groups, `5..100%`, guardrails, 4-step Undo, A/B) + `Compare A/B` + `MW DEFAULT` (`VIBRATO`, hardware non-return) + MPE & Poly-AT** |
| **Effects & Sampling** | 3-slot insert FX + basic WAV playback | **`PRESET FX = AUTHENTIC` default (`FULL`/`DRY`) + Zero-THD Master Bus strictly linear `<= -0.5 dBTP`** · **3 serial float32 Inserts (`50` FX incl. `CONVL`, `MBSPLT`, `NNTUBE`, `USER`, `ORBIT360`, `TAPE+`/`ROTRY`/`EXCIT`/`OTT`/`WARPS`/`FREQS`) + `DLY` + `DLY 3` (`TAPE ECHO 3H`) + `17` Reverbs + `FFT SPEC` + `Dual-BBD` + `20-Band Vocoder` + Master `peak-hold -2 dBFS` C1 soft-sat limiter + 16 `HOLD=FX` Pads + `#50 GRNSM` `.sfz` (`32` zones)** |
| **Sequencer, DAW & Runtime** | 64-step seq + hardware-only or proprietary editor | **`800×600` HD UI + End-to-End `float32` `NATIVE MC` + `WS`-Only Faceplate (`1.50×` default, 1-tap `DECK`, Edge-to-Edge 6-Tab Animated Hardware Studio Deck) + Pure Native C++ DAW GUI (`VST3`/`CLAP`/`LV2` Win32 Direct2D & Linux X11/Cairo) + `UserDspWasm` (`wasm3` v0.5.0) 3-ABI Runtime + `1024`-step `SEQ` + `ARP -> STEP ×1..×8 / FILL` + `LINEAR MIDI TRACK ENGINE` (`EXTRACT A–B -> STEP`) + Embedded `Basic Pitch` & `AI SEQ` LiteRT + `pYIN` + `9`-Target `XYZ 3D` + `800×600` `/demo/` Wasm + `2027+` ARM64 SBC** |

---

## Core Architecture & Highlights

### 72 Consolidated Selectable Engines Across 8 Flagship-First Families (`NENGINES = 88` w/ Alias Compatibility)
Every boot and every engine switch loads an expressive, clip-free, loudness-calibrated showcase preset (`first_showcase_preset()`, zero `"INIT"` default patches; neutral `"INIT"` patches live cleanly in `CAT_INIT` / `LIST = INIT`), and `ul_engine_resolve_alias()` transparently migrates all 15 consolidated engines from legacy `.f11`/`.f12` projects. See [`docs/ENGINE-SPEC-GUIDE.md`](docs/ENGINE-SPEC-GUIDE.md) and [`docs/ROADMAP.md`](docs/ROADMAP.md).

1. **Family 1 — Flagship Hybrid & Wavetable (`11` engines):** `#53 SURGE` (**Dual-Scene XT v2** w/ `.fxp`/`.wt` LRU cache), **`#61 VITALIS`** (256-pt Real IFFT, Dual-Warp, Surge `.wt` compatibility, `[W|3D|SP|XY]`), `#29 WAVE` (unified w/ absorbed `DWAVE` tables & `/data/wavetables/*.wt` streaming), `#47 HYBRID`, `#17 WSEQ` (Duell wave-sequencer w/ crossfade & probability), `#22 VECTOR` (live 4-corner diamond trajectory visualizer), `#57 SEEDS` (4-seed morph), `#15 VPS`, `#21 TERRAIN`, **`#68 MOSAIC v2`** (64-atom concatenative swarm w/ `LIVE AIN` & `32` presets), **`#70 SPECTRA`**.
2. **Family 2 — Virtual Analog & Classics (`14` engines):** **`#56 VA PRO` Tri-VCO** (`8` WDF/TPT models, `36` presets), **`#32 P5`** (2× OS Rev 1/2 & 3/4 switchable), **`#48 POLY-600`** (`16` voices, `12/24 dB` slope & `PM D2`), `#44 RODEO`, `#45 MARE`, **`#26 J-106`** (`IR3109` self-osc + dual-BBD chorus), `#41 SEM`, `#42 HADES`, **`#18 CS-POLY`**, **`#59 BS-MONO`** (`K-WASUB` + anti-stuck-note guard), **`#28 BASS-DRIVE`**, **`#0 SVF-ANALOG`** (absorbs `ANALOG`), `#20 HYPER-SAW`, `#6 TRIO`.
3. **Family 3 — FM, Phase & Chaos (`7` engines):** **`#77 CHEBYSHEV`** (Le Brun Chebyshev $T_n(x)$ harmonic shaping), **`#71 TZFM-LPG`** (West Coast Through-Zero PM + Bessel Wavefolder + Vactrol LPG), **`#55 HYPER8 v2`** (`float32` 8-op w/ `96` waves, `7` mod modes incl. `K-FOLD`/`K-HYPR`, Dual Filter `FLT1` 12 modes + `FLT2` ZDF 24 dB Ladder `ADAA2` drive `SERIES`/`PARALLEL`/`FLT1`/`SPLIT`, `13` `DAHDSR` envelopes, `3` LFOs incl. `STEP8`, `48` presets), `#12 FM6`, `#46 FMX`, `#31 TONE`, `#27 CZ`, `#69 ATTRACTOR`.
4. **Family 4 — Physical Modeling, Keys & Organs (`11` engines):** **`#74 BRASS-LIP`** (bidirectional lip-reed ODE + conical bell waveguide, `34` presets), **`#82 PLATE-2D`** (2D FDTD Kirchhoff plate resonator + **`WOODBX` Cajon & `RATTLE` Quijada** + smooth Note 2+ handoff, `44` presets incl. Pre-Columbian & Afro-Peruvian patches), **`#72 WIND-BOW`** (coupled conical/cylindrical bore wind, reed & Helmholtz bowed string waveguide, `40` presets), **`#58 FRODHES`** (`MK1 TINE`/`DYNO`/`WURLI`/`VIBES`/`MARIMBA` differentiated Hertzian exciter models), **`#7 TONEWHEEL`** (32 B3 drawbar registrations, key-click de-clicked, Leslie), **`#51 PHYS 2`** (`70` presets w/ natural 2-stage breath curve & Andean winds/strings), **`#86 COLLIDE-NL`** (`32` presets w/ nonlinear collisions + `ul_trk_sc_ring` sidechain), `#36 ELEM`, `#37 RINGS`, `#66 SCANNED`, `#35 PRISM`, `#65 PULSAR` (`40` presets).
5. **Family 5 — Granular, Sampler, Vocal & SFX (`10` engines):** **`#79 LPC-BEND`** (Linear Predictive Coding formant filter + bent excitation, `30` presets), **`#4 SAMPLE PRO`** (`.sf2` 2.04 + Data Pack 2 + absorbed `ADPCM`/`SLICE`), `#50 GRNSM` (8 modes + `.sfz` 32 zones + absorbed `STRETCH`), `#85 TAPE-TRON` (dual-bank analog tape replay w/ capstan wow/flutter, `32` presets), `#39 BEADS`, `#54 VOX SING`, **`#52 VOX PRO v2`** (`16`-voice `float32` + `AUTO-SATB` / `SATB+OCT` polyphonic choral singing, `11` vocal tracts, `5` physiological vocal registers, `7` consonant VOT articulations, `7` diphthongs, onset/release melismas, `74` presets), `#60 GRIMM`, `#19 DRONE` (`8v` Caravel `CELL`), `#64 NOISE PRO` (`8` procedural noise engines, **`64` presets** incl. atmospheric weather/biome soundscapes).
6. **Family 6 — Bio-Acoustic, Organic & Percussion (`6` engines):** **`#73 TEXTURA`** (Wave 5 procedural multi-layer nature & environmental biome synthesizer, **`44` presets**), **`#62 FAUNA` + `MYTHOS`** (`FAUNA_TRACHEA_MAX=192`, `F3`, click-train, subglottal chaos across **`86` presets (`47` species)**: macaws, toucans, sirens, whales, dolphins, insects, primates, birds, canines + `MYTHOS` folklore & cosmic entities), **`#10 DRUM`** (`58` kits incl. **`AFROPR`** 8-lane Afro-Peruvian physical kit `CAJON`/`BORDO`/`QUIJG`/`QUIJR`/`CAJIT`/`CHECO`/`CAMPA`/`ZAPAT` for *Festejo*/*Landó*/*Marinera*, unified w/ `DRUM-X`), `#40 HEX`, `#23 SID`, `#3 LOFI`.
7. **Family 7 — Modular, AI & User WASM (`4` engines):** **`#84 RAVE-AI v2`** (`32` presets — Neural Audio Variational Timbre Space w/ live 16-D `LiteRT` latent injection & sidechain timbre transfer), `#67 NEURAL` (`RTNeural::ModelT` + Hexagon NPU), **`#63 USER DSP`** (embedded `UserDspWasm` `wasm3` v0.5.0 3-ABI runtime for Extended Felucca, Plugdata `hvcc`, and Faust `.wasm` w/ full MIDI/MPE/Clock), `#35 PLAITS`.
8. **Family 8 — Spectral & Experimental (`6` engines):** **`#75 SUBHARM`** (4-subharmonic Mixtur-Trautonium undertone), **`#76 GENDYN`** (Xenakis stochastic dynamic synthesis), **`#78 GLISSON`** (Roads microsound glisson grains), **`#80 BYTEBEAT`** (bitwise algorithmic synthesis), **`#81 PHASE-VOC v2`** (128-pt real FFT analysis-resynthesis freeze + sidechain morph + Note 2+ clarity, **`33` presets**), **`#83 WAVELET`** (6-level Haar/Daubechies-4 discrete wavelet packet synthesis), alongside **`#87 SWARM-3D`** (binaural HRTF spherical spatial swarm, **`40` presets**).

### Signal-Flow UI, `Sound Lab`, Hardware Palettes & Workstation Controls
- **Strict Left-to-Right Signal-Flow Navigation:** Turning `SELECT` steps cleanly across pages within each button group (`EDIT`, `ENV`, `LFO`, `FX`), while `GLO + SELECT` adjusts global `BPM` (`40..240`).
- **21 Hardware-Inspired Palettes (`UI_PALETTES`) & `MENU > DISPLAY > TONE`:** Switch LCD intensity between **`VIVID` (`FULL`, Studio `3.0` default)**, `SOFT`, and `NIGHT`, with **`FREAK`** (`UI_DEFAULT_INDEX`: matte charcoal + signal orange/cyan), **`LEVIA`**, **`TITAN`**, and **`SOFT SLATE`** (`UI_SLATE_INDEX = 17`), paired with `Stellar Freak`, `Leviathan Teal`, and `Titanium MK2` chassis themes in FrankenLucca Studio.
### Exhaustive DSP Audits (`880+` Checks), Core Stress Bench & Live Browser Wasm Workstation
- **Voice, Modulation & Master Dynamics:** `23 ms` (`1024`-sample) soft voice steal crossfade + per-voice DC clamp, `VOICE ALLOC` (`STEAL` / `ACTIVE`), `VOICE SPREAD` (`0..100%`), **Constant-Power Stereo Panning (`ul_pan_q12`, `-3 dB` center, `L²+R²` constant)**, continuous smooth **`PERLIN`** LFO gradient noise, and a **`peak-hold -2 dBFS`** C1 soft-saturation output limiter.
- **55-Engine Wave 3/4 Frontier DSP + Exhaustive Suites:** **`Signalsmith DSP`** (`8×8` Hadamard/Householder FDN Reverb & `RealFFT` Partitioned Convolution `IT_CONVL`, spectral `STFT`), **`chowdsp_wdf`** 12AX7 Triode NR Wave-Digital (`IT_NNTUBE`) + NR2 ZDF filters, **Vicanek/Orfanidis** `DRAW FLT`, **ITU-R BS.1770-4 LUFS + `-1.0 dBTP` Limiter**, **Jiles-Atherton** `TAPE+`, **NE570** BBD, and **Core C 3-Tier 32-Voice Stress Benchmark (`ul_stress_bench`)**. Verified by `test_fx_all50_exhaustive` (`783/783`), `test_env_lfo_mod_exhaustive` (`56/56`), `test_seq_all3_groups_exhaustive` (`41/41`), and `test_surge_wheel_declick` (`29/29`).
- **All-72-Engine (`3,197` Calibrated Presets / `3,260` Slots) Audio QC, RMS & Multi-Core Voice Safety:** `test_audio_quality_master_qc --strict` (`3,260` audited slots across `72` engines: `0` single-note/chord sat, `0` NaN, `0` clip), `test_all64_rms_audit` (`0` silent/NaN/clip), `test_all_engines_melody_poly_audit` (`0` clicks/NaN/clip), and `test_multicore_voice_safety` (`14/14` multi-core race-freedom checks), paired with a **Zero-THD Master Bus** strictly linear `<= -0.5 dBTP` and **`PRESET FX = AUTHENTIC`** default (`FULL`/`DRY` options).
- **Turbo `800×600` HD WebAssembly Workstation Demo (`web/emu/`):** Built with Emscripten (`-O3 -msimd128 -fno-math-errno`, `128 MiB` heap, decoupled AudioWorklet & UI thread, `Lagrange4` 44.1 kHz resampling), running cleanly at **[`https://cibernakaq.github.io/FrankenLucca/demo/`](https://cibernakaq.github.io/FrankenLucca/demo/)** with live **Mic / Line-In**, **Drag-and-Drop (`.mid`, `.sf2`, `.wav`, `.wt`)**, interactive `800×600` `touch1` LCD, **`KN1..K8`**, and **`KEYS | 2ROW | PADS | SKIFF`**.
- **Stage & Studio Control:** `Bank Select (CC 0/32) + Program Change (30 ms debounce)`, bidirectional **`14-bit NRPN`** (`CC 99/98/6/38`), **`TAKEOVER`** (`JOIN` / `JUMP`), **`MANUAL`** live-knob snapshot, **`Quick Recall 1–4`**, Universal persistent **`FAV ★` (`op 86`)**, **`ROUTE_FOLW`** default MIDI routing, and 1-tap preset reset (`[ENV] + [HOME]` / `ED_CRV op 116`).
- **Full-Canvas `FX > FX` & `HOLD = FX` (`800×600` HD):**
  - **`FX > FX`:** Left pane renders 4 tall 24-segment vertical backlit LED faders (`DIST`, `CHOR`, `DLY`, `REV`) with touch drag; right pane displays the live **`FX SIGNAL CHAIN`** block diagram (`OSC -> INS1 -> INS2 -> INS3 -> SL/VC -> CHOR -> DLY -> REV -> AFTER -> MST`).
  - **`HOLD = FX`:** Left pane houses 16 **`PUNCH-IN FX`** touch pads (`F3 REPEAT 1/8` .. `G5 PITCH DIVE`) + `HOLD`/`LATCH`; right pane provides `T1..T4` `MUTE`/`SOLO`, live `D/C/E/R` send meters, `ALL FX OFF` panic, and intensity telemetry (`ED_CRV op 117` sync).
- **Multi-Head Tape Curve (`FX > DLY 3` `TAPE ECHO 3H` / `TAPE3H`):** Physical 3-head spacing ratios (`1.00 : 1.94 : 2.91`), `12` head/spring combinations (`H1`..`ALL`), normalized multi-head gains, asymmetric tape saturation, and dual-rate flutter.

### Native ARM64 Multi-Core (`NATIVE MC`) + Pure Native C++ DAW GUI + ARM64 SBC (`2027+`)
- **Android Workstation (`FrankenLucca Studio 5.2.1`, `org.frankenlucca.studio`, `versionCode = 42`):** Embeds the **`NATIVE MC` `float32` ARM64 Multi-Core engine (`libfm1core_frankenlucca.so`)** directly (up to 6 futex workers + Big/Prime core pinning + ADPF) inside a unified **`WS`-only faceplate** (`1.50×` default scale, **1-tap `DECK` toggle** beside `HIDE KB`, **Geometry A Exact `4:3` 6-Tab Studio Deck w/ WS-Synced Hardware Silkscreen Themes**, always-visible **`DRAWERS ↗` 12-Panel Floating Popup Modal**, **In-App GitHub Update Notifier + WS `⬆ v<ver>` pill**, **`T5..T8` auto-enable on tap**, **`800×600` HD LCD & Diagnostics**) with **Channel Aftertouch keybed (`DualKeybed`)**, **Configurable Smart `MUTATE` + Core Genopatch Evolver**, **`1024`-step SEQ + `ARP -> STEP ×1..×8 / FILL`**, **`LINEAR MIDI TRACK PLAYER`** (`EXTRACT A–B -> STEP`), **`PRESET FX = AUTHENTIC`**, non-return Mod Wheel (`MW DEFAULT`), interactive **`GEN LAB` (`18` modes)** + **`AI SEQ` LiteRT** + **`#84 RAVE-AI v2`**, **`9`-target `XYZ 3D` capacitive surface**, **`.f12` / `ULP3` meta-presets**, embedded **Spotify `Basic Pitch` `.tflite` + native `pYIN` Audio-to-MIDI**, **`UserDspWasm` (`wasm3` v0.5.0) 3-ABI Host + `8` Faust `.wasm` examples**, **System-Native Android USB Headphones/Speakers Oboe Audio Routing**, **Universal MIDI Learn**, and **Universal Preset Browser (`72` engines, `3,197` calibrated factory presets w/ 32-char enlarged typography + `3,563` Surge XT)** (`testDebugUnitTest` + Release APK verified on `OPD2514`).
- **Native DAW & SBC Bundle (`daw/` & `platform/`):** Clean-room, zero-SDK-dependency C/C++ builds (`FrankenLucca-Unleashed-v5.21-native-daw-bundle.zip`) for **`FrankenLucca.vst3`**, **`FrankenLucca.clap`**, **`frankenlucca.lv2`** — now featuring a **Pure Native C++ Shared DAW Plugin GUI** (`Win32 Direct2D/DirectWrite` & `Linux X11/Cairo`) with 1:1 `WS`-only FrankenLucca Studio parity + `DECK v5.21` + `UserDspWasm` 3-ABI runtime — and standalone POSIX ARM64 (`CMakePresets.json` `sbc-arm64-release` for 2027+ **Raspberry Pi 5** & SBC targets — see [`docs/SBC-ARM64-PORT-2027.md`](docs/SBC-ARM64-PORT-2027.md) and [`daw/README.md`](daw/README.md)).

---

## Custom Firmware Lineage & Open Source Debt

FrankenLucca Unleashed curates, harmonizes, and builds atop breakthroughs pioneered by the open-source M-VAVE FM-1 community and open-source DSP ecosystem (complete source attributions and licences are preserved in [CREDITS.md](CREDITS.md), [LICENSING.md](LICENSING.md), and [`LICENSES/`](LICENSES/)):

- **Core Architecture:** **[Felucca 1.8.4](https://github.com/hugelton/Felucca)** (Leo Kuroshita / Hügelton Instruments) provides the 4-track OS, audio/UI framework, and foundational engines; **Fune** & **FMini-1** explored the FM-1 community toolchain.
- **Deep Sequencer, Generative Suite & UI:** **Skiff (`v2.7.2`, `illuminus5`)** (`512`-step sequencer, ties, `FLAM`, `NUDGE`, `FREE TAKE`, `LANE MIX`, `SONG SND`, `T_TRK` colors), **Tessera (`v3.7.x`, `Rastapopolix`)** (`13` algorithmic generators, `61` scales, `CORDS` `TIDE`/`SWARM`, `LONG-FORM`, `TWID`/`TDRV`), **OPQuencer (`andrixb`)**, and **NanoFreak** (signal-flow UI ergonomics).
- **Synthesizers, Effects & Calibration:** **Mindlin-Laje syrinx ODEs (`birdsongs`) / Faust `physmodels.lib` / Andy Farnell bioacoustics** (`#62 FAUNA` clean-room inspiration), **Vital** (`mtytel/vital`, spectral wavetable morphing & visual editor concepts for `#61 VITALIS`), **Frodhes** (`leonardoMirabal/frodhes`, electric piano & mallet inspiration), **Bass-Something-2 / K-WASUB** (`imijes`, `Guizmoh`, bass/acid & anti-stuck-note concepts), **GRiMM** (`GRiMMBIENT/grimm`, dark ambient / ghost choir / FDN inspiration), **OrganVave B3** (drawbar/scanner/Leslie modeling), **DUELL (`v1.5.1`, `OSCILL/R`)**, **Guru-600 (`v1.4.2`/`1.5`, `MarcGoudy`)**, **Stallion (`v1.1`, `EberonLtd` / `zvenson` / `anonymousacademe`)**, **Saadet (`v1.1.0`, `keremimo`)** & clean-room **JN-80** concepts, **Caravel (`bonszaimusic`)**, **FuMi-1 (`cartesive`)**, **Quantum [GammaWave](https://github.com/Guillel51/Quantum-GammaWave)** (`Guillel51` / `fvalente` / `JIANT FM`), **Mutable Instruments (`Émilie Gillet` + `KARMA`)**, **Erica Synths `LXR-02` DSP**, **Surge XT (`sst-filters` / `sst-waveshapers` / `.wt` / Factory patches)**, and **Airwindows (`Chris Johnson`)**.

---

## Target Platform & Requirements

> [!IMPORTANT]
> **Fantasy Custom Firmware — NOT for physical M-VAVE FM-1 hardware.**
>
> FrankenLucca Unleashed exceeds physical M-VAVE FM-1 microcontroller RAM/flash limits (`32 MiB` memory space, 32-voice pool, `1024`-step sequencer, 4096-pt FFT, and stereo FDN/spectral DSP). For physical M-VAVE FM-1 hardware, use upstream [Felucca](https://github.com/hugelton/Felucca) or [Fune](https://github.com/hugelton/Fune).

- **Android Workstation Host:** **FrankenLucca Studio `5.2.1`** (`org.frankenlucca.studio`, `versionCode = 42`) bundling `libfm1core_frankenlucca.so` (`fm1core_audio_f32` native ARM64 Multi-Core engine, `fb1` `800×600` HD, `touch1`, `ain1`, `fs1` `/data/frankenlucca_unleashed/`, `ED_CRV 70..126`, `UserDspWasm` `wasm3` v0.5.0).
- **Desktop & SBC DAW Plugins (`daw/` & `platform/`):** Build **`FrankenLucca.vst3`**, **`FrankenLucca.clap`**, **`frankenlucca.lv2`** (with **Pure Native C++ Shared DAW GUI** on Win32 Direct2D/DirectWrite and Linux X11/Cairo), and standalone ARM64 SBC targets via `cmake --preset sbc-arm64-release` for **Windows 11 (`x86_64`)** and **Linux (`x86_64` / `aarch64` Raspberry Pi 5)**.
- **Medium/Long-Term SBC Roadmap:** Native Linux ARM64 **Raspberry Pi 5** audio workstation and community open-hardware **DIY MIDI Hardware Synthesizer**.

---

## Development Status

**FrankenLucca Unleashed `v5.21`** ships with **Native `800×600` HD UI** (`AF_S=16`, `AF_M=21`, `AF_L=38` fonts, simultaneous 8-track `T1..T8` HOME console, dual-pane visualizers), **32-char long preset names** (`24`-char `UPNM` user presets), **Pure Native C++ Shared DAW GUI** (`VST3`/`CLAP`/`LV2` 1:1 `WS`-only Studio + `DECK v5.21` parity), **Embedded `UserDspWasm` (`wasm3` v0.5.0) 3-ABI Runtime + `8` Faust `.wasm` examples**, **Andean Pre-Columbian, Modern Andean & Afro-Peruvian Acoustics (`#82 PLATE-2D` `WOODBX`/`RATTLE` 44 presets + `#10 DRUM` `AFROPR` 8-lane kit + `#72 WIND-BOW` 40 presets + `#51 PHYS 2` 2-stage breath curve & 70 presets)**, **72 consolidated Flagship-First engines across 8 families** (`NENGINES = 88` project compatibility w/ `ul_engine_resolve_alias()`, featuring **`#85 TAPE-TRON`**, **`#86 COLLIDE-NL`**, **`#87 SWARM-3D`**, **`#62 FAUNA v2`** `47` species / `86` presets + Tutorials `22a–22c`, **`#84 RAVE-AI v2`**, **`#68 MOSAIC v2`**, **`#81 PHASE-VOC v2`** w/ live sidechain bus & multi-core Note 2+ clarity, plus Tutorials **`23a–24c`**), **`3,197` audited factory presets (`3,260` audited slots)** (`0` single-note/chord sat, `0` NaN/clip under Audio QC `--strict`) (+ **3,563** Surge XT patches, **`#52 VOX PRO v2`** 74 presets & `AUTO-SATB`, **`#55 HYPER8 v2`** 96 waves & Dual Filter & 13 `DAHDSR`, **World + Andean + Cosmic + Natural Atmospheres + Vintage Emulation Presets**, **19** `CC0 1.0` `.sf2` + **3** `.sfz` banks, **`73`** scales + **`9`** `.scl`), **End-to-End `float32` Bus + Zero-THD Master Limiter (`<= -0.5 dBTP`) + `PRESET FX = AUTHENTIC`**, **`8` Disableable Tracks (`T5..T8` tap auto-enable)**, **`1024`-Step Sequencer + `ARP -> STEP ×1..×8 / FILL`**, **Configurable Smart `MUTATE` + Core Genopatch Evolver**, **`LINEAR MIDI TRACK ENGINE` (`EXTRACT A–B -> STEP`)**, **`.f12` TLV / `ULP3` Meta-Presets**, **`NOTE LOCK v2` (`16` keys/track)**, **`18`-Mode 3-Group `SEQ`**, **Turbo `800×600` `/demo/` WebAssembly**, and **Native DAW & 2027+ ARM64 SBC Bundle**.

See the **[Live `800×600` Wasm Demo (`/demo/`)](https://cibernakaq.github.io/FrankenLucca/demo/)**, **[Online Manuals & Tutorials Hub (`#docs`)](https://cibernakaq.github.io/FrankenLucca/#docs)**, [site/index.html](site/index.html) (GitHub Pages showcase), [docs/MANUAL.md](docs/MANUAL.md), [docs/WORKSTATION-MANUAL.md](docs/WORKSTATION-MANUAL.md), [docs/RELEASE-NOTES-v5.21.md](docs/RELEASE-NOTES-v5.21.md), [docs/ENGINE-SPEC-GUIDE.md](docs/ENGINE-SPEC-GUIDE.md), [docs/ROADMAP.md](docs/ROADMAP.md), [docs/SBC-ARM64-PORT-2027.md](docs/SBC-ARM64-PORT-2027.md), [Cookbook Hub](docs/tutorials/cookbook/00_sound_design_cookbook_hub.md), [daw/README.md](daw/README.md), and [`docs/tutorials/`](docs/tutorials/) for full user documentation.

---

## Open-Source Sustainability & Credits

FrankenLucca Unleashed is free software licensed under **[GPL-3.0-only](LICENSE)** — 100% of firmware, Android Studio, and DAW code remains unlocked with zero paywalls or subscriptions. Support ongoing DSP work via the **[4 Funding Modes (`#support`)](https://cibernakaq.github.io/FrankenLucca/#support)**:

1. **Direct Patronage:** Monthly or one-time backing via [GitHub Sponsors](https://github.com/sponsors/cibernakaq).
2. **Community Feature Bounties:** Transparent roadmap goals in [GitHub Discussions](https://github.com/cibernakaq/FrankenLucca/discussions).
3. **Optional Studio Sound Packs:** Curated banks & preset packs while keeping 100% of core code `GPL-3.0-only`.
4. **Corporate / Hardware Sponsorship:** Bronze, Silver & Gold partner tiers (`Ko-fi` and `Polar.sh` remain gated until creator accounts are verified).

Complete third-party notices, clean-room attributions, and licence texts are maintained in [CREDITS.md](CREDITS.md), [LICENSING.md](LICENSING.md), and [`LICENSES/`](LICENSES/).

M-VAVE and FM-1 are trademarks of their respective owners. FrankenLucca Unleashed is an independent open-source project and is not affiliated with, endorsed by, or supported by M-VAVE or Hügelton Instruments.

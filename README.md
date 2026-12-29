<img src="docs/assets/frankenlucca-icon.svg" width="96" align="right" alt="FrankenLucca Unleashed icon" />

# FrankenLucca Unleashed

[![Version: v5.53](https://img.shields.io/badge/version-v5.53-brightgreen.svg)](#development-status)
[![License: GPL-3.0-only](https://img.shields.io/badge/license-GPL--3.0--only-blue.svg)](LICENSE)
[![Target: FrankenLucca Studio 5.5.6+ (Android)](https://img.shields.io/badge/target-FrankenLucca%20Studio%205.5.6%2B%20(Android)-brightgreen.svg)](#target-platform--requirements)

**FrankenLucca Unleashed** (`v5.53`) is an **Open Source multi-engine workstation synthesizer** forked from [Felucca 1.8.4](https://github.com/hugelton/Felucca) by Leo Kuroshita (Hügelton Instruments). Built around a native **`800×600` HD Widescreen UI (`185` pages / `157` `GR_*` incl. `GR_FLAV_LOCK` + `8 ENG | 4+4 | MIX` flagship `HOME`)**, **ARM64 NEON `fl_simd.h`**, **end-to-end `float32` DSP**, **`73` consolidated Flagship-First engines (`97` total across `8` families)**, **`61` active Insert FX (`62` slots incl. `IT_OFF`, upgraded `UPOLS` NEON `IT_CONVL` w/ `USR1..USR4` `.wav` IRs, `#60 IT_DISPR`, `#61 IT_DYNEQ`, ITU-R BS.1770-4 49-tap 4× FIR True-Peak limiter)**, **Seamless Sound Switching (`SSS` 250 ms tails)**, **Global Voice `FLAVOUR` + `Per-Note Parameter Locks`**, **live Modulation Rings (`op 112 sub 12..15`)**, **stereo post-insert Track Color (`TUBE RACK`, `DUELL VA`, 6 3D FEM cavities)**, **float32 `SERIAL/PARALLEL/M-S/SPLIT` FX Routing**, **`FDN8` Walsh-Hadamard `8→4` Ambisonics projection + 9-ch `HOA2` DAW aux buses**, **`SMAT 40` (`117` destinations `0..116`)**, **`#54 LYRIC-VOX` `72`-harmonic Fant-LF/5F overhaul + `--profile vocal` 14-gate QA**, **engine-aware `XYZ 3D` (`op 62 act=2/3`) + `Z:BAR`**, **`MORPH`/`SPICE`/`DICE` ribbon (`op 94 sub 53`)**, **complete `.f12` persistence (`FXRT`/`XMRP`/`ELPR 200B`/`SMX4`/`TUBR`/`DLVA`/`SPAT`/`FEM3`/sparse `SEQP`/`ARPS`/`ARPP`/`SART`/`WSH8`/`WSVT`/`ADD5`/`WSEQ`/`SLCF`/`SEED`/`VEC4`/`B3CW`/`SHDV`/`IRCV`/`FLVK`)**, **`NPU Studio Forge v2` + downloadable official `P4`/`P5`/`P6` `.tflite` packs**, **`72` Pattern Phrases + Custom `USR`**, **`3,473` calibrated ALL-CAPS EN factory presets** + **`420` Showcase rigs**, **`77` microtonal scales**, and **FrankenLucca Studio `5.5.6`** (`versionCode = 77`). See [Tutorial 36 (`DISPR`, `DYNEQ` & 4× FIR True-Peak)](docs/tutorials/36_phase_dispersion_dynamic_eq_and_true_peak_mastering.md).

> **Mission — The "Accessible Flagship" / Poor Man's Dream Workstation:**
> Not every musician has the budget for multi-thousand-dollar boutique hardware flagships. **FrankenLucca Unleashed + FrankenLucca Studio** proves that anyone can build a deeply expressive, stage- and studio-ready multi-engine workstation using a capable **Android tablet** paired with a **value 3+ octave MIDI controller** (plug-and-play auto-mapping for **Novation Launchkey MK4**, **Arturia MiniLab 37 / KeyLab Essential**, **Akai MPK**, **M-Audio Oxygen Pro**, **Nektar Impact**, and **Launchpad X**), powered 100% by **Open Source DSP** (`GPL-3.0-only` / `MIT` / `BSD-3` / `MPL-2.0` / `Apache-2.0`) and AI-assisted DSP engineering.

> **Documentation, Live Browser Demo & Showcase:**
> - Try the **[Live `800×600` WebAssembly Workstation Demo (`/demo/`)](https://cibernakaq.github.io/FrankenLucca/demo/)**, explore the **[Online Manuals & Tutorials Hub (`#docs`)](https://cibernakaq.github.io/FrankenLucca/#docs)**, **[Showcase (`site/`)](site/index.html)**, **[Open-Source Sustainability & 4 Funding Modes (`#support`)](https://cibernakaq.github.io/FrankenLucca/#support)**, **[User Manual](docs/MANUAL.md)**, **[Workstation Manual](docs/WORKSTATION-MANUAL.md)**, **[Engine Academic References](docs/ENGINE_ACADEMIC_REFERENCES.md)**, **[ENV/LFO/FX Academic Audit](docs/ENV_LFO_FX_ACADEMIC_AUDIT.md)**, **[ARM64 SBC 2027+ Roadmap](docs/SBC-ARM64-PORT-2027.md)**, and **[Sound Design Cookbook Hub](docs/tutorials/cookbook/00_sound_design_cookbook_hub.md)**
> - Step-by-step **Tutorials (English)**:
>   - [Fundamentals 00a–00d — Signal Flow, Engines/Presets, Modulation/FX & Sequencing/Live](docs/tutorials/00a_workstation_fundamentals_signal_flow.md) ([00b](docs/tutorials/00b_workstation_fundamentals_engines_presets.md) · [00c](docs/tutorials/00c_workstation_fundamentals_modulation_fx.md) · [00d](docs/tutorials/00d_workstation_fundamentals_sequencing_live.md))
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
>   - [Tutorial 25a–25c — `LYRIC-VOX`, `MODULAR-X`/`914FB`, `PIANO-PM` & `ADDITIVE-64`](docs/tutorials/25a_lyric_vox_hnm6f_singing.md) ([25b](docs/tutorials/25b_modular_x_and_914_filter_bank.md) · [25c](docs/tutorials/25c_piano_pm_additive64_and_stage_keys.md))
>   - [Tutorial 26a–26c — Frontier 2026 Engines (`WASSERSTEIN`, `PHISEM`, `ITER-MOD`, `QUANTUM`, `PORT-HAM` & True 2D `MORPHO-RD`)](docs/tutorials/26a_wasserstein_and_phisem.md) ([26b](docs/tutorials/26b_iter_mod_and_quantum.md) · [26c](docs/tutorials/26c_port_ham_and_morpho_rd_2d.md))
>   - [Tutorial 27a — `GENO-DNA` Interactive Genetic Evolution & `MATCH WAV`](docs/tutorials/27a_geno_dna_genetic_evolution_and_match_wav.md)
>   - [Tutorial 27b–27e — Algorithmic Patch & DSP Languages (`FL-SCRIPT`, `SYNTH-DSL` & Faust/PlugData `wasm3`)](docs/tutorials/27b_algorithmic_dsl_fl_script_basics.md) ([27c](docs/tutorials/27c_algorithmic_dsl_fl_script_73_engines.md) · [27d](docs/tutorials/27d_algorithmic_dsl_synth_dsl_live_coding.md) · [27e](docs/tutorials/27e_algorithmic_dsl_faust_plugdata_workflow.md))
>   - [Zero-to-Expert Sequencer Guide (Parts 1–4)](docs/tutorials/seq_01_step_fundamentals.md) ([Part 2](docs/tutorials/seq_02_phrases_linear_midi_song_chain.md) · [Part 3](docs/tutorials/seq_03_generative_tessera_flpat_ai_seq.md) · [Part 4](docs/tutorials/seq_04_fl_auto_live_performance_mastery.md))
>   - [Tutorial 31 — `FL-AUTO`, WaveScan, `TUBE RACK`, `DUELL VA`, `ADDITIVE-512`, `FOA/VBAP`, 3D FEM & `MOSAIC` Embeddings](docs/tutorials/31_fl_auto_wavescan_tuberack_spatial_fem.md)
  - [Tutorial 32a–32c — Engine-Aware `XYZ 3D` & `Z:BAR`, `MORPH`/`SPICE`/`DICE` Ribbon & Smart `MUTATE`, Customizable OLED Side Rails & Bluetooth Live Setup](docs/tutorials/32a_xyz_3d_engine_aware_and_zbar.md) ([32b](docs/tutorials/32b_ribbon_morph_spice_dice_and_mutate.md) · [32c](docs/tutorials/32c_oled_side_rails_and_bluetooth_live_setup.md))
  - [Tutorial 33a–33c — Native `800×600` LCD Pages & `SMAT 40` Bridges, `NPU Studio Forge` Offline AI Packs, Spatial `FOA`/`VBAP` & `FDN8` DAW Bus](docs/tutorials/33a_core_800x600_lcd_pages_and_smat_bridges.md) ([33b](docs/tutorials/33b_npu_studio_forge_offline_ai_packs.md) · [33c](docs/tutorials/33c_spatial_foa_vbap_and_daw_bus.md))
  - [Tutorial 34a–34d — `HOME` 8-Control Surface & `CORE PAGES`, `WaveScan` & `ADDITIVE-512`, Deep Engine Parity (`B3`/`SUBHARM`/`WSEQ`/`SLICE`/`SEEDS`/`VECTOR`), `MOSAIC` 16D, `NPU Forge v2` & `HOA2` DAW Buses](docs/tutorials/34a_home_8control_surface_and_scopes.md) ([34b](docs/tutorials/34b_wavescan_hyper8_vitalis_and_additive512.md) · [34c](docs/tutorials/34c_engine_deep_parity_b3_subharm_wseq_slice_seeds_vector.md) · [34d](docs/tutorials/34d_mosaic_perceptual_npu_forge_v2_and_hoa2_daw.md))
  - [Tutorial 35a–35c — Seamless Sound Switching (`SSS`) & `UPOLS` Convolution IRs, Global Voice `FLAVOUR` & Per-Note Locks, Live `Mod Rings`, `Tap-to-Map` & Touch `MSEG`](docs/tutorials/35a_seamless_sound_switching_and_convolution_ir.md) ([35b](docs/tutorials/35b_voice_flavour_and_per_note_locks.md) · [35c](docs/tutorials/35c_live_mod_rings_tap_to_map_and_mseg_touch.md))

---

## Visual Tour (`800×600` HD Dual-Pane UI, Pure Native DAW GUI & Android Tablet Workstation)

| FrankenLucca Studio Workstation (`WS`, `1.50×` Default) | Geometry A `4:3` Center-LCD Studio Deck (`DECK`) | `4×4 RGB Pads` Pro Surface |
| :---: | :---: | :---: |
| ![Workstation view](docs/images/tablet_ws_home.png) | ![Geometry A 4:3 Center-LCD Studio Deck](docs/images/tablet_studio_deck.png) | ![4x4 RGB Pads Pro](docs/images/tablet_pads_4x4.png) |

| Geometry A Filter & Topology Studio Deck (`2·FLT`) | `VITALIS` Floating Popup Deep Studio Drawer | Android-Parity `800×600` Browser Wasm Workstation (`/demo/`) |
| :---: | :---: | :---: |
| ![Tablet Sound Lab Geometry A](docs/images/tablet_sound_lab.png) | ![Tablet Vitalis Floating Drawer](docs/images/tablet_vitalis_wt.png) | ![Android-Parity Browser Wasm Workstation](docs/images/web_demo_ws_studio.png) |

| Pure Native C++ DAW GUI (`WS`-Only Parity) | Native C++ DAW GUI (`4:3` Geometry A `DECK v5.53`) | Universal 4-Column Preset Browser (`73` Engines + `ENG|ALL`) |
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
| **Sound Engines** | ~22 oscillator types (VA, FM, Karplus, speech, granular/kernel) | **73 consolidated Flagship-First engines (`NENGINES = 97` project compatibility w/ `ul_engine_resolve_alias()`)** across **8 families**: Frontier **`#85 TAPE-TRON`**, **`#86 COLLIDE-NL`**, **`#87 SWARM-3D`**, upgraded **`#84 RAVE-AI v2`**, **`#68 MOSAIC v2`**, **`#81 PHASE-VOC v2`** w/ live sidechain bus & Note 2+ clarity, **`#62 FAUNA v2`** (`47` species / `86` presets + cosmic entities), **`#71..#83`**, **`#69 ATTRACTOR`**, **`#70 SPECTRA`**, **`#56 VA PRO` Tri-VCO**, **`#53 SURGE v2` Dual-Scene**, **`#61 VITALIS`**, **`#63 USER DSP`** (`.wasm`), + **Dual-Engine `ENG A + ENG B`** |
| **Preset Library** | ~256–512 slots | **`3,473` calibrated ALL-CAPS EN factory presets** across **`73` consolidated engines (`97` total)** + **`420` Showcase rigs** (`0` sat/NaN/clip under Audio QC `--strict`) + **641 embedded Surge XT Base (`4,114` in-app)** + optional Expansion (`3,563` Surge XT) + **`.f12` / `ULP3` meta-presets** + **`GENO-DNA` + `MATCH WAV`** + **`FL-SCRIPT` / `SYNTH-DSL`** |
| **Filters & Audio-Rate Mod** | Analog/digital SVF + basic FM | **8 `VA PRO` filters (`WDF-LAD`/`DIODE`/`K35-SK`/`OB-OTA`/`WDF-LP12`/`COMB`/`FORMNT`/`ST-MRPH`)**, **`HYPER8 v2` Dual Filter (`FLT1` 12 modes + `FLT2` ZDF 24 dB Ladder `ADAA2` drive `SERIES`/`PARALLEL`/`FLT1`/`SPLIT`)**, **19-mode ZDF/Z-Plane `Twin Filter`**, **`DRAW FLT` 16-band drawable peaking EQ**, **`AUDIO FM` + 6-curve `DIGI FRM` (`FolderADAA`)**, **`VITALIS` Dual-Warp + `FM_OSC`/`RM_OSC`**, **`VOX PRO v2`** |
| **Envelopes, LFOs & Matrix** | 1–6 ADSR/DAHDSR + Cycling Env + 2–6 LFO + 7–40 slot Matrix | **`ENV` + `#55 HYPER8 v2` `13` `DAHDSR` (8 op + 5 group) & `3` LFOs incl. `STEP8` + `ENV 2` + `CYCLE` + `Tides2` (kHz) + 8-pt `MSEG` + `64-Step LFO` (`NOTE LOCK v2` 16 keys/track) + `PERLIN` + `LORENZ` / `ROSSLER` Chaos + `PATH 2D` + `KOMPLEX` 4D + `SMAT 40` + `WAYPNTS` + `H8 MACRO` + Configurable Smart `MUTATE` (8 groups, `5..100%`, guardrails, 4-step Undo, A/B) + `Compare A/B` + `MW DEFAULT` (`VIBRATO`, hardware non-return) + MPE & Poly-AT** |
| **Effects & Sampling** | 3-slot insert FX + basic WAV playback | **`PRESET FX = AUTHENTIC` default (`FULL`/`DRY`) + Zero-THD Master Bus strictly linear `<= -0.5 dBTP`** · **3 flexible float32 Inserts (`SERIAL`/`PARALLEL`/`M-S`/`SPLIT`, `61` active / `62` slots incl. `UPOLS` NEON `CONVL` w/ `USR1..USR4` IRs, `MBSPLT`, `NNTUBE`, `TUBE RACK`, `USER`, `ORBIT360`, `TAPE+`/`ROTRY`/`EXCIT`/`OTT3B`/`WARPS`/`FREQS`/`SHFDN`/`SPFRZ`/`HTUNE`, `#60 DISPR`, `#61 DYNEQ` + live group-delay & 8-band GR meters) + `DLY` + `DLY 3` (`TAPE ECHO 3H`) + `17` Reverbs + `FFT SPEC` + `Dual-BBD` + `20-Band Vocoder` + `ITU-R BS.1770-4` 49-tap 4× FIR True-Peak `-1.0 dBTP` Master Limiter + 16 `HOLD=FX` Pads + `#50 GRNSM` `.sfz` (`32` zones)** |
| **Sequencer, DAW & Runtime** | 64-step seq + hardware-only or proprietary editor | **`800×600` HD UI + End-to-End `float32` `NATIVE MC` + `WS`-Only Faceplate (`1.50×` default, 1-tap `DECK`, Edge-to-Edge 6-Tab Animated Hardware Studio Deck) + Pure Native C++ DAW GUI (`VST3`/`CLAP`/`LV2` Win32 Direct2D & Linux X11/Cairo) + `UserDspWasm` (`wasm3` v0.5.0) 3-ABI Runtime + `1024`-step `SEQ` + `ARP -> STEP ×1..×8 / FILL` + `LINEAR MIDI TRACK ENGINE` (`EXTRACT A–B -> STEP`) + Embedded `Basic Pitch` & `AI SEQ` LiteRT + Official `P4`/`P5`/`P6` AI packs (`P4` 16D MOSAIC embedder · `P5` Micro-Rectified-Flow one-shots · `P6` EN/ES singing starter, DiffSinger-swappable) + `pYIN` + `9`-Target `XYZ 3D` + `800×600` `/demo/` Wasm + `2027+` ARM64 SBC** |

---

## Core Architecture & Highlights

### 73 Consolidated Selectable Engines Across 8 Flagship-First Families (`NENGINES = 97` w/ Alias Compatibility)
Every boot and every engine switch loads an expressive, clip-free, loudness-calibrated showcase preset (`first_showcase_preset()`, zero `"INIT"` default patches; neutral `"INIT"` patches live cleanly in `CAT_INIT` / `LIST = INIT`), and `ul_engine_resolve_alias()` transparently migrates all 15 consolidated engines from legacy `.f11`/`.f12` projects. See [`docs/ENGINE-SPEC-GUIDE.md`](docs/ENGINE-SPEC-GUIDE.md) and [`docs/ROADMAP.md`](docs/ROADMAP.md).

1. **Family 1 — Flagship Hybrid & Wavetable (`11` engines):** `#53 SURGE` (**Dual-Scene XT v2** w/ `.fxp`/`.wt` LRU cache), **`#61 VITALIS`** (256-pt Real IFFT, Dual-Warp, Surge `.wt` compatibility, `[W|3D|SP|XY]`), `#29 WAVE` (unified w/ absorbed `DWAVE` tables & `/data/wavetables/*.wt` streaming), `#47 HYBRID`, `#17 WSEQ` (Duell wave-sequencer w/ crossfade & probability), `#22 VECTOR` (live 4-corner diamond trajectory visualizer), `#57 SEEDS` (4-seed morph), `#15 VPS`, `#21 TERRAIN`, **`#68 MOSAIC v2`** (64-atom concatenative swarm w/ `LIVE AIN` & `32` presets), **`#70 SPECTRA`**.
2. **Family 2 — Virtual Analog & Classics (`14` engines):** **`#56 VA PRO` Tri-VCO** (`8` WDF/TPT models, `36` presets), **`#32 P5`** (2× OS Rev 1/2 & 3/4 switchable), **`#48 POLY-600`** (`16` voices, `12/24 dB` slope & `PM D2`), `#44 RODEO`, `#45 MARE`, **`#26 J-106`** (`IR3109` self-osc + dual-BBD chorus), `#41 SEM`, `#42 HADES`, **`#18 CS-POLY`**, **`#59 BS-MONO`** (`K-WASUB` + anti-stuck-note guard), **`#28 BASS-DRIVE`**, **`#0 SVF-ANALOG`** (absorbs `ANALOG`), `#20 HYPER-SAW`, `#6 TRIO`.
3. **Family 3 — FM, Phase & Chaos (`7` engines):** **`#77 CHEBYSHEV`** (Le Brun Chebyshev $T_n(x)$ harmonic shaping), **`#71 TZFM-LPG`** (West Coast Through-Zero PM + Bessel Wavefolder + Vactrol LPG), **`#55 HYPER8 v2`** (`float32` 8-op w/ `96` waves, `7` mod modes incl. `K-FOLD`/`K-HYPR`, Dual Filter `FLT1` 12 modes + `FLT2` ZDF 24 dB Ladder `ADAA2` drive `SERIES`/`PARALLEL`/`FLT1`/`SPLIT`, `13` `DAHDSR` envelopes, `3` LFOs incl. `STEP8`, `48` presets), `#12 FM6`, `#46 FMX`, `#31 TONE`, `#27 CZ`, `#69 ATTRACTOR`.
4. **Family 4 — Physical Modeling, Keys & Organs (`11` engines):** **`#74 BRASS-LIP`** (bidirectional lip-reed ODE + conical bell waveguide, `34` presets), **`#82 PLATE-2D`** (2D FDTD Kirchhoff plate resonator + **`WOODBX` Cajon & `RATTLE` Quijada** + smooth Note 2+ handoff, `44` presets incl. Pre-Columbian & Afro-Peruvian patches), **`#72 WIND-BOW`** (coupled conical/cylindrical bore wind, reed & Helmholtz bowed string waveguide, `40` presets), **`#58 FRODHES`** (`MK1 TINE`/`DYNO`/`WURLI`/`VIBES`/`MARIMBA` differentiated Hertzian exciter models), **`#7 TONEWHEEL`** (32 B3 drawbar registrations, key-click de-clicked, Leslie), **`#51 PHYS 2`** (`70` presets w/ natural 2-stage breath curve & Andean winds/strings), **`#86 COLLIDE-NL`** (`32` presets w/ nonlinear collisions + `ul_trk_sc_ring` sidechain), `#36 ELEM`, `#37 RINGS`, `#66 SCANNED`, `#35 PRISM`, `#65 PULSAR` (`40` presets).
5. **Family 5 — Granular, Sampler, Vocal & SFX (`10` engines):** **`#79 LPC-BEND`** (Linear Predictive Coding formant filter + bent excitation, `30` presets), **`#4 SAMPLE PRO`** (`.sf2` 2.04 + Data Pack 2 + absorbed `ADPCM`/`SLICE`), `#50 GRNSM` (8 modes + `.sfz` 32 zones + absorbed `STRETCH`), `#85 TAPE-TRON` (dual-bank analog tape replay w/ capstan wow/flutter, `32` presets), `#39 BEADS`, `#54 VOX SING`, **`#52 VOX PRO v2`** (`16`-voice `float32` + `AUTO-SATB` / `SATB+OCT` polyphonic choral singing, `11` vocal tracts, `5` physiological vocal registers, `7` consonant VOT articulations, `7` diphthongs, onset/release melismas, `74` presets), `#60 GRIMM`, `#19 DRONE` (`8v` Caravel `CELL`), `#64 NOISE PRO` (`8` procedural noise engines, **`64` presets** incl. atmospheric weather/biome soundscapes).
6. **Family 6 — Bio-Acoustic, Organic & Percussion (`6` engines):** **`#73 TEXTURA`** (procedural multi-layer nature & environmental biome synthesizer, **`44` presets**), **`#62 FAUNA` + `MYTHOS`** (`FAUNA_TRACHEA_MAX=192`, `F3`, click-train, subglottal chaos across **`86` presets (`47` species)**: macaws, toucans, sirens, whales, dolphins, insects, primates, birds, canines + `MYTHOS` folklore & cosmic entities), **`#10 DRUM`** (`58` kits incl. **`AFROPR`** 8-lane Afro-Peruvian physical kit `CAJON`/`BORDO`/`QUIJG`/`QUIJR`/`CAJIT`/`CHECO`/`CAMPA`/`ZAPAT` for *Festejo*/*Landó*/*Marinera*, unified w/ `DRUM-X`), `#40 HEX`, `#23 SID`, `#3 LOFI`.
7. **Family 7 — Modular, AI & User WASM (`4` engines):** **`#84 RAVE-AI v2`** (`32` presets — Neural Audio Variational Timbre Space w/ live 16-D `LiteRT` latent injection & sidechain timbre transfer), `#67 NEURAL` (`RTNeural::ModelT` + Hexagon NPU), **`#63 USER DSP`** (embedded `UserDspWasm` `wasm3` v0.5.0 3-ABI runtime for Extended Felucca, Plugdata `hvcc`, and Faust `.wasm` w/ full MIDI/MPE/Clock), `#35 PLAITS`.
8. **Family 8 — Spectral & Experimental (`6` engines):** **`#75 SUBHARM`** (4-subharmonic Mixtur-Trautonium undertone), **`#76 GENDYN`** (Xenakis stochastic dynamic synthesis), **`#78 GLISSON`** (Roads microsound glisson grains), **`#80 BYTEBEAT`** (bitwise algorithmic synthesis), **`#81 PHASE-VOC v2`** (128-pt real FFT analysis-resynthesis freeze + sidechain morph + Note 2+ clarity, **`33` presets**), **`#83 WAVELET`** (6-level Haar/Daubechies-4 discrete wavelet packet synthesis), alongside **`#87 SWARM-3D`** (binaural HRTF spherical spatial swarm, **`40` presets**).

### Signal-Flow UI, `Sound Lab`, Hardware Palettes & Workstation Controls
- **Strict Left-to-Right Signal-Flow Navigation:** Turning `SELECT` steps cleanly across pages within each button group (`EDIT`, `ENV`, `LFO`, `FX`), while `GLO + SELECT` adjusts global `BPM` (`40..240`).
- **21 Hardware-Inspired Palettes (`UI_PALETTES`) & `MENU > DISPLAY > TONE`:** Switch LCD intensity between **`VIVID` (`FULL`, Studio `3.0` default)**, `SOFT`, and `NIGHT`, with **`FREAK`** (`UI_DEFAULT_INDEX`: matte charcoal + signal orange/cyan), **`LEVIA`**, **`TITAN`**, and **`SOFT SLATE`** (`UI_SLATE_INDEX = 17`), paired with `Stellar Freak`, `Leviathan Teal`, and `Titanium MK2` chassis themes in FrankenLucca Studio.
### Exhaustive DSP Audits (`880+` Checks), Core Stress Bench & Live Browser Wasm Workstation
- **Voice, Modulation & Master Dynamics:** `23 ms` (`1024`-sample) soft voice steal crossfade + per-voice DC clamp, `VOICE ALLOC` (`STEAL` / `ACTIVE`), `VOICE SPREAD` (`0..100%`), **Constant-Power Stereo Panning (`ul_pan_q12`, `-3 dB` center, `L²+R²` constant)**, continuous smooth **`PERLIN`** LFO gradient noise, and a **`peak-hold -2 dBFS`** C1 soft-saturation output limiter.
- **Frontier DSP & Exhaustive Suites:** **`Signalsmith DSP`** (`8×8` Hadamard/Householder FDN Reverb & `UPOLS` NEON `RealFFT` Partitioned Convolution `IT_CONVL` w/ `USR1..USR4` `.wav` IRs, spectral `STFT`), **`chowdsp_wdf`** 12AX7 Triode NR Wave-Digital (`IT_NNTUBE`) + NR2 ZDF filters, **Vicanek/Orfanidis** `DRAW FLT`, **ITU-R BS.1770-4 LUFS + `-1.0 dBTP` Limiter**, **Jiles-Atherton** `TAPE+`, **NE570** BBD, and **Core C 3-Tier 32-Voice Stress Benchmark (`ul_stress_bench`)**. Verified by `--profile audit` (`12/12`), `--profile quick` (`11/11`, `P5 57/57`), `--profile sbc` (`6/6`), `--profile vocal` (`3/3`), `--profile speech` (`3/3`), `--profile clarity` (`73/73 flagged=0`), and **`--profile dsp` (`28/28 PASS`)**.
- **All-73-Engine (`3,473` Calibrated Presets / `3,540` Slots) Audio QC, RMS & Multi-Core Voice Safety:** `test_audio_quality_master_qc --strict` (`3,540` audited slots across `73` engines: `0` single-note/chord sat, `0` NaN, `0` clip), `test_all64_rms_audit`, `test_all_engines_melody_poly_audit`, `test_v525_anti_whine_poly_qa` (Gates `2..9J`, `0` failures), `eval_instrument_realism.py` (`126` presets / `9` families), and `test_multicore_voice_safety`, paired with a **Zero-THD Master Bus** strictly linear `<= -0.5 dBTP` and **`PRESET FX = AUTHENTIC`** default (`FULL`/`DRY` options).
- **Turbo `800×600` HD WebAssembly Workstation Demo (`web/emu/`):** Built with Emscripten (`-O3 -msimd128 -fno-math-errno`, `128 MiB` heap, decoupled AudioWorklet & UI thread, `Lagrange4` 44.1 kHz resampling), running cleanly at **[`https://cibernakaq.github.io/FrankenLucca/demo/`](https://cibernakaq.github.io/FrankenLucca/demo/)** with live **Mic / Line-In**, **Drag-and-Drop (`.mid`, `.sf2`, `.wav`, `.wt`)**, interactive `800×600` `touch1` LCD, **`KN1..K8`**, and **`KEYS | 2ROW | PADS | SKIFF`**.
- **Stage & Studio Control:** `Bank Select (CC 0/32) + Program Change (30 ms debounce)`, bidirectional **`14-bit NRPN`** (`CC 99/98/6/38`), **`TAKEOVER`** (`JOIN` / `JUMP`), **`MANUAL`** live-knob snapshot, **`Quick Recall 1–4`**, Universal persistent **`FAV ★` (`op 86`)**, **`ROUTE_FOLW`** default MIDI routing, and 1-tap preset reset (`[ENV] + [HOME]` / `ED_CRV op 116`).
- **Full-Canvas `FX > FX` & `HOLD = FX` (`800×600` HD):**
  - **`FX > FX`:** Left pane renders 4 tall 24-segment vertical backlit LED faders (`DIST`, `CHOR`, `DLY`, `REV`) with touch drag; right pane displays the live **`FX SIGNAL CHAIN`** block diagram (`OSC -> INS1 -> INS2 -> INS3 -> SL/VC -> CHOR -> DLY -> REV -> AFTER -> MST`).
  - **`HOLD = FX`:** Left pane houses 16 **`PUNCH-IN FX`** touch pads (`F3 REPEAT 1/8` .. `G5 PITCH DIVE`) + `HOLD`/`LATCH`; right pane provides `T1..T4` `MUTE`/`SOLO`, live `D/C/E/R` send meters, `ALL FX OFF` panic, and intensity telemetry (`ED_CRV op 117` sync).
- **Multi-Head Tape Curve (`FX > DLY 3` `TAPE ECHO 3H` / `TAPE3H`):** Physical 3-head spacing ratios (`1.00 : 1.94 : 2.91`), `12` head/spring combinations (`H1`..`ALL`), normalized multi-head gains, asymmetric tape saturation, and dual-rate flutter.

### Native ARM64 Multi-Core (`NATIVE MC`) + Pure Native C++ DAW GUI + ARM64 SBC (`2027+`)
- **Android Workstation (`FrankenLucca Studio 5.5.6`, `org.frankenlucca.studio`, `versionCode = 77`):** Embeds the **`NATIVE MC` `float32` ARM64 Multi-Core engine (`libfm1core_frankenlucca.so`)** directly (up to 6 futex workers + Big/Prime core pinning + ADPF + **LiteRT 2.4.1 ML Drift GPU `litert-gpu` + Dual-Vendor Hexagon/NeuroPilot NPU** runtimes w/ explicit `DispatchLibraryDir`/`CompilerPluginLibraryDir` & 1-tap **`PROBE SILICON`**) inside a unified **`WS`-only faceplate** (`1.50×` default scale, **`DECK`** w/ `EQ4 + SPECTRUM`, `OSC CORE` 4×2, **`CORE PAGES`** dynamic `FAM_EDIT` mirror, embedded **`WaveScan`**, `B3 BARS`/`SUBHARM`/`WSEQ`/`SLICE`/`SEEDS`/`VECTOR` cards, **`MOSAIC` 16D perceptual indexer**, **`NPU Studio Forge v2`** offline AI pack runner w/ 1-tap GitHub downloads & `op 94 sub 54` auto-load — **`P4`** `MOSAIC 16D Embedder` (`Apache-2.0`, spectral-DCT perceptual grain indexer for `#68 MOSAIC v2`), **`P5`** `Micro-Rectified-Flow One-Shot` (`MIT`, 2–8 step Euler ODE starter; swap in custom `.tflite` flow/diffusion models via SAF), **`P6`** `Micro-Singing EN/ES` (`Apache-2.0`, sequential `acoustic` + `vocoder` vocal starter; swap in external DiffSinger ONNX→TFLite voicebanks via SAF) — **Seamless Sound Switching (`SSS`) w/ live-voice gate**, **Bluetooth A2DP/BLE auto-routing**, **curated & customizable 10-slot OLED Side Rails**, **engine-aware `XYZ 3D` + `Z:BAR` slider**, **`MORPH`/`SPICE`/`DICE` ribbon**, **`GENO-DNA` + `MATCH WAV`**, **`SCRIPT` DSL Drawer**, **Full Linear MIDI Player + `IMPORT -> STEP` + `SPLIT -> SONG`**, **Native `GR_PATS` 50/50 `PREVIEW` + `USR` phrases**, **`CLEAN ALL`**, **Surge XT-style Taxonomy v2**, **`73` engines / `3,473` factory + `641` Surge Base**).
- **Native DAW & SBC Bundle (`daw/` & `platform/`):** Clean-room, zero-SDK-dependency C/C++ builds (`FrankenLucca-Unleashed-v5.53-native-daw-bundle.zip`) for **`FrankenLucca.vst3`**, **`FrankenLucca.clap`**, **`frankenlucca.lv2`** — featuring a **Pure Native C++ Shared DAW Plugin GUI** (`Win32 Direct2D/DirectWrite` & `Linux X11/Cairo`) with 1:1 `WS`-only FrankenLucca Studio parity + `DECK` + **`FOA` 4-ch & `HOA2` 9-ch ACN/SN3D auxiliary buses** (incl. `FDN8` Walsh-Hadamard reverb) + `UserDspWasm` 3-ABI runtime — and standalone POSIX ARM64 (`CMakePresets.json` `sbc-arm64-release` for 2027+ **Raspberry Pi 5** & SBC targets — see [`docs/SBC-ARM64-PORT-2027.md`](docs/SBC-ARM64-PORT-2027.md) and [`daw/README.md`](daw/README.md)).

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

- **Android Workstation Host:** **FrankenLucca Studio `5.5.6`** (`org.frankenlucca.studio`, `versionCode = 77`) bundling `libfm1core_frankenlucca.so` (`fm1core_audio_f32` native ARM64 Multi-Core engine, `fb1` `800×600` HD, `touch1`, `ain1`, `fs1` `/data/`, `ED_CRV 70..126`, `NPU Studio Forge v2` w/ LiteRT `litert-gpu` + NPU lib dirs, `UserDspWasm` `wasm3` v0.5.0).
- **Desktop & SBC DAW Plugins (`daw/` & `platform/`):** Build **`FrankenLucca.vst3`**, **`FrankenLucca.clap`**, **`frankenlucca.lv2`** (with **Pure Native C++ Shared DAW GUI** on Win32 Direct2D/DirectWrite and Linux X11/Cairo), and standalone ARM64 SBC targets via `cmake --preset sbc-arm64-release` for **Windows 11 (`x86_64`)** and **Linux (`x86_64` / `aarch64` Raspberry Pi 5)**.
- **Medium/Long-Term SBC Roadmap:** Native Linux ARM64 **Raspberry Pi 5** audio workstation and community open-hardware **DIY MIDI Hardware Synthesizer**.

---

## Development Status

**FrankenLucca Unleashed `v5.53`** ships with **Native `800×600` HD UI (`185` pages / `157` `GR_*` incl. `HOME` `8 ENG | 4+4 | MIX` & `GR_FLAV_LOCK`)**, **`73` consolidated Flagship-First engines (`97` total)** across 8 families, **`61` active insert FX (`62` slots incl. `IT_OFF`, `UPOLS` NEON `IT_CONVL` w/ `USR1..USR4` `.wav` IRs, `#60 IT_DISPR`, `#61 IT_DYNEQ`, ITU-R BS.1770-4 49-tap 4× FIR True-Peak Master Limiter)**, **Seamless Sound Switching (`SSS` w/ live-voice gate)**, **Global Voice `FLAVOUR` + `Per-Note Parameter Locks`**, **live Modulation Rings (`op 112 sub 12..15`) + `Tap-to-Map` + Touch `MSEG`**, **`#7 TONEWHEEL` 9 drawbars + C/V + Leslie**, **`#75 SUBHARM` 4 independent dividers**, **unlocked `#17 WSEQ`/`#13 SLICE`/`#57 SEEDS`/`#22 VECTOR`**, **`ADDITIVE-512` NEON (`GR_ADD_PRO`)**, **`SMAT 40` (`117` destinations `0..116`)**, **`FOA` 4-ch & `HOA2` 9-ch ACN/SN3D DAW auxiliary buses**, **`FEM 3D` & `TUBE RACK` stereo isolation**, **`MOSAIC v2` aligned 16D top-k embeddings**, **`NPU Studio Forge v2` (`op 94 sub 54`) w/ official `P4`/`P5`/`P6` `.tflite` packs**, **complete `.f12` persistence (`IRCV`/`FLVK`/`ADD5`/`WSEQ`/`SLCF`/`SEED`/`VEC4`/`B3CW`/`SHDV`)**, **`3,473` audited ALL-CAPS EN factory presets (`3,540` slots incl. INIT) + `420` Showcase rigs**, **`--profile dsp` `28/28 PASS`**, **Linux CI `master_qc --strict` `hot_pre=0`**, and **full English tutorials `00a..36` + `seq_01..seq_04` + `ENGINE_ACADEMIC_REFERENCES.md`**.

See the **[Live `800×600` Wasm Demo (`/demo/`)](https://cibernakaq.github.io/FrankenLucca/demo/)**, **[Online Manuals & Tutorials Hub (`#docs`)](https://cibernakaq.github.io/FrankenLucca/#docs)**, [site/index.html](site/index.html) (GitHub Pages showcase), [docs/MANUAL.md](docs/MANUAL.md), [docs/WORKSTATION-MANUAL.md](docs/WORKSTATION-MANUAL.md), [docs/ENV_LFO_FX_ACADEMIC_AUDIT.md](docs/ENV_LFO_FX_ACADEMIC_AUDIT.md), [docs/NPU_STUDIO_FORGE_GO_NOGO.md](docs/NPU_STUDIO_FORGE_GO_NOGO.md), [Zero-to-Expert Sequencer Guide (Parts 1–4)](docs/tutorials/seq_01_step_fundamentals.md), [docs/RELEASE-NOTES-v5.53.md](docs/RELEASE-NOTES-v5.53.md), [docs/RELEASE-NOTES-v5.49.md](docs/RELEASE-NOTES-v5.49.md), [docs/ENGINE-SPEC-GUIDE.md](docs/ENGINE-SPEC-GUIDE.md), [docs/ROADMAP.md](docs/ROADMAP.md), [docs/SBC-ARM64-PORT-2027.md](docs/SBC-ARM64-PORT-2027.md), [Cookbook Hub](docs/tutorials/cookbook/00_sound_design_cookbook_hub.md), [daw/README.md](daw/README.md), and [`docs/tutorials/`](docs/tutorials/) for full user documentation.

---

## Open-Source Sustainability & Credits

FrankenLucca Unleashed is free software licensed under **[GPL-3.0-only](LICENSE)** — 100% of firmware, Android Studio, and DAW code remains unlocked with zero paywalls or subscriptions. Support ongoing DSP work via the **[4 Funding Modes (`#support`)](https://cibernakaq.github.io/FrankenLucca/#support)**:

1. **Direct Patronage:** Monthly or one-time backing via [GitHub Sponsors](https://github.com/sponsors/cibernakaq).
2. **Community Feature Bounties:** Transparent roadmap goals in [GitHub Discussions](https://github.com/cibernakaq/FrankenLucca/discussions).
3. **Optional Studio Sound Packs:** Curated banks & preset packs while keeping 100% of core code `GPL-3.0-only`.
4. **Corporate / Hardware Sponsorship:** Bronze, Silver & Gold partner tiers (`Ko-fi` and `Polar.sh` remain gated until creator accounts are verified).

Complete third-party notices, clean-room attributions, and licence texts are maintained in [CREDITS.md](CREDITS.md), [LICENSING.md](LICENSING.md), and [`LICENSES/`](LICENSES/).

M-VAVE and FM-1 are trademarks of their respective owners. FrankenLucca Unleashed is an independent open-source project and is not affiliated with, endorsed by, or supported by M-VAVE or Hügelton Instruments.

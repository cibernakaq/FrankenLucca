# FrankenLucca Unleashed `v5.69` (V1 Gold Final) — Complete User & Workstation Manual

> **V1 Gold Final (`v5.69` / Studio `5.5.24`, `versionCode = 95`):** **FrankenLucca Unleashed** (`v5.69`) is an open-source multi-engine workstation synthesizer (`GPL-3.0-only` LTS; clean-room V2 & Hexagon NPU work moves to a separate horizon) featuring **`72` isolated zero-GPL pure C11 Core files (`41,192` LOC `10.3%`, `65/65` standalone proof incl. `#88 MODULAR-X`, `0` NO_SPDX, `0` leaks)**, **single-source `UserDspWasm.cpp`/`wasm3` unification (`−2,568` LOC duplicate C++ removed; `FL_USERDSP_API` exported from `libfl_wasm3.so`)**, **`Ola R7+R8` modular splits (`−15,753` LOC across Core `ed_crv_ws_ops.c`/`ed_crv_ext_ops.c`/`ui_graph_home_hd.c`/`ui_graph_roll_hd.c`/`ui_graph_right_hd.c`/`ts_ui_cards.c`/`ts_ui_draw.c`/`ui_pages_ul.c`/`voice_mod_lfo.c` & Android `SoundLabUserDspAiPanels.kt`/`SoundLabMixerSurgePanels.kt`/`WorkstationKnobsAndRails.kt`/`PresetBrowserColumns.kt`/`PresetBrowserDialogs.kt`)**, **portable `fl_simd.h` Top-12 CPU optimization (`1.71×` combined `chord4`, `−41.5%`: Wave 1 Top-6 `1.74×` + Wave 2 Top-6 `1.67×` — `#65 PULSAR 2.02×`, `#52 VOX PRO 1.87×`, `#86 COLLIDE-NL 1.83×`, `#57 SEEDS 1.63×`, `#73 TEXTURA 1.62×`, `#87 SWARM-3D 1.25×`; `72/73` engines `< 94 µs`)**, **`7` CI `ASan+UBSan` suites (incl. `test_parsers_fuzz_asan`, `2,404` deterministic cases) + `TSan` multi-core pool (`test_mc_posix_tsan.c`) + Android `dev.detekt 2.0`**, a modular **`ED_CRV` O(1) dispatch table** (`editor_crv.c` → `ed_crv_op94_v5.c`, `ed_crv_fx_perf.c`, `ed_crv_ws_ops.c`, `ed_crv_ext_ops.c`), a native **`800×600` HD Widescreen UI (`187` pages / `159` `GR_*` incl. `GR_FLAV_LOCK`, `GR_FM6_DX7` `DX7 BANK`, `GR_GEN_EDIT` `GEN EDIT`, flagship `8 ENG | 4+4 | MIX` `HOME` & `CORE PAGES` mirror)**, **`73` consolidated selectable engines across `8` families** (`97` total slots), **Unified `GEN LAB PRO` (`40` generative engines = `31` block/academic/frontier + `9` live Tessera stream engines across `6` categories with `PRINT` / `LIVE` / `AUTO-S` run modes)**, **`TESSERA ARCHITECT` (8-track full-song generator, `15` styles `AUTUMN..WILD`, `4` meter modes, HSMM+SPEAC+ITPRA `auto_fill`, `< 256 B` stack `SWAP`, and `32` live RK4/$\varphi$ organic cords)**, **`FL-GEN-EDIT` universal zero-`malloc` formal-language/grid/table editor (`FL-CODE` Sieves/CA1D/Life2D/L-Sys/PCFG/FORM, `FL-GRID`, `FL-TABLE`)**, **`--profile seq-full` Master Sequencer Battery (`9/9 PASS`)**, **`MICRO 77`**, **Seamless Sound Switching (`SSS`, `250 ms` cosine² tails)**, **upgraded `UPOLS` NEON `IT_CONVL` (`USR1..USR4` `.wav` IRs)**, **Global Voice `FLAVOUR` + `Per-Note Parameter Locks` (`GR_FLAV_LOCK`)**, **live Modulation Rings (`ED_CRV op 112 sub 12`) + `Tap-to-Map` + Touch `MSEG`**, **Live Performance Quad (`MASTER · BPM · CUTOFF · RESO`, `op 112 sub 15`, on Android & Native DAW GUI)**, **Universal `JUMP` (`op 112 sub 14`)**, **official GitHub-hosted open-source `.tflite` AI packs (`P4`/`P5`/`P6`/`P7`) w/ 1-tap Studio download (LiteRT 2.4.1 ML Drift GPU on Adreno/Mali + XNNPACK CPU; NPU inactive under `GPL-3.0-only`, verified via `PROBE SILICON`)**, **`#7 TONEWHEEL` 9 drawbars + C/V + Leslie**, **`#75 SUBHARM` 4 independent dividers (`1..16`)**, **unlocked `#17 WSEQ`/`#13 SLICE`/`#57 SEEDS`/`#22 VECTOR`**, **`ADDITIVE-512` NEON (`GR_ADD_PRO`)**, **`#54 LYRIC-VOX` `72`-harmonic Fant-LF/parallel-5F overhaul + `--profile vocal`**, **`CROSS-MORPH`**, **10 physical Guitar & String Articulations**, **`3,473` calibrated ALL-CAPS EN factory presets** + **`420` Showcase rigs**, **`61` active insert FX (`62` slots incl. `IT_OFF`, `#60 IT_DISPR`, `#61 IT_DYNEQ`, ITU-R BS.1770-4 49-tap 4× FIR True-Peak limiter)**, **`SMAT 40` (`117` destinations)**, **complete `.f12` persistence (`TSV2`/`GLAB`/`IRCV`/`FLVK`/`ADD5`...)**, **`OVERDRIVE_UNINTENDED = 0`**, **`73/73` diversity (`near_dup_pairs = 0`)**, **`test_v539_targeted_fixes_qa` `5/5 PASS`**, **`21.21 MB` R8 Android APK (`0` lint errors, `0` new `detekt 2.0` issues, `560/560` tests)**, and **end-to-end `float32` DSP**. See [Tutorial 45 (V1 Gold Final: Single-Source UserDspWasm, Top-12 SIMD `1.71×`, Ola R8 & TSan/detekt CI)](tutorials/45_v1_gold_final_userdsp_simd_top12_ola_r8_and_tsan_detekt_ci.md), [Tutorial 44 (V1 Gold: Portable SIMD Top-6 Optimization, 65/65 Isolation & Parser Fuzz CI)](tutorials/44_v1_gold_simd_top6_isolation_and_parser_fuzz_ci.md), [Tutorial 43 (Complete Engine Kernel Isolation, Callback Injection & Modular Core Splits)](tutorials/43_tier2c_full_engine_isolation_and_god_file_modularity.md), [Tutorial 42 (Core Protocol Dispatch Table, Thin-Host Boundary & Native Provenance)](tutorials/42_core_protocol_dispatch_thin_host_and_native_provenance.md), [Tutorial 41 (Provenance, `fl_orig/` Kernels & `protocol/` Boundary)](tutorials/41_provenance_fl_orig_kernels_and_protocol_architecture.md), [Tutorial 40 (`Live Performance Quad`, `JUMP`, `PROBE SILICON` & LTS Stack)](tutorials/40_live_performance_quad_quick_jump_silicon_probe_and_lts_guide.md), [Tutorials 39a–39c (`GEN LAB PRO 40`, `TESSERA ARCHITECT & 32 Cords`, `FL-GEN-EDIT`)](tutorials/39a_unified_gen_lab_pro_40_engines_guide.md), [Sequencer Academic References](SEQUENCER_ACADEMIC_REFERENCES.md), [Tutorial 38](tutorials/38_academic_algorithmic_and_frontier_sequencing_guide.md), and [Tutorial 37](tutorials/37_modern_sequencing_ux_flpat_v2_midi_out_and_mts_esp.md).

> **Step-by-Step Tutorials & Cookbook (`docs/tutorials/`):**
> - **[Live `800×600` Browser Wasm Demo (`/demo/`)](https://cibernakaq.github.io/FrankenLucca/demo/)** | **[Online Manuals & Tutorials Hub (`#docs`)](https://cibernakaq.github.io/FrankenLucca/#docs)** | **[Workstation Manual](WORKSTATION-MANUAL.md)** | **[Sound Design Cookbook Hub](tutorials/cookbook/00_sound_design_cookbook_hub.md)** | **[`v5.54` Engine Spec Guide](ENGINE-SPEC-GUIDE.md)** | **[Tutorials 35a–35c (`SSS`, `UPOLS` IRs, `FLAVOUR`, `Mod Rings` & Touch `MSEG`)](tutorials/35a_seamless_sound_switching_and_convolution_ir.md)** | **[Tutorials 34a–34d](tutorials/34a_home_8control_surface_and_scopes.md)**
> - **[Tutorial 28a — `CROSS-MORPH` & `#96 MORPHO-RD` Impact / `A↔B`](tutorials/28a_cross_engine_morphing_and_morpho_rd.md)** | **[Tutorial 28b — Rock Workstation (`+40`) & 10 Guitar Articulations](tutorials/28b_rock_workstation_and_guitar_articulations.md)**
> 0a. [Fundamentals 1/4 — Signal Flow, Interface & 8-Track Architecture](tutorials/00a_workstation_fundamentals_signal_flow.md)
> 0b. [Fundamentals 2/4 — Exploring the 73 Engines & 3,473 Presets](tutorials/00b_workstation_fundamentals_engines_presets.md)
> 0c. [Fundamentals 3/4 — Filters, Envelopes, LFOs, `SMAT 40` & 61 Active FX](tutorials/00c_workstation_fundamentals_modulation_fx.md)
> 0d. [Fundamentals 4/4 — Sequencing, Arpeggiator, Live Controls & Saves](tutorials/00d_workstation_fundamentals_sequencing_live.md)
> 1. [Tutorial 01 — Getting Started, General Controls, Navigation & DAW Plugins](tutorials/01_getting_started_controls.md)
> 2. [Tutorial 02 — Synthesis Engines (Part 1): Classic Analog, FM/Organ & Wavetable](tutorials/02_synthesis_engines_guide.md)
> 2b. [Tutorial 02b — Synthesis Engines (Part 2): Physical, Bioacoustic, Sample/Vocal & Drums](tutorials/02b_synthesis_engines_physical_vocal_drums.md)
> 3. [Tutorial 03 — Sound Sculpting: ZDF Filters, Envelopes, LFOs & Super-Matrix](tutorials/03_sound_sculpting_filters_mod.md)
> 4. [Tutorial 04 — Effects Chain (`FX`): Triple Inserts 1→2→3, Dual-BBD, Reverbs & Master Limiter](tutorials/04_effects_audio_chain.md)
> 5. [Tutorial 05 — Hybrid `Skiff + Tessera` Sequencer, Modern Arpeggiator & Live Performance](tutorials/05_hybrid_sequencer_arp_live.md)
> 6. [Tutorial 06 — Loading & Using the Surge XT Data Pack on FrankenLucca Studio (Android)](tutorials/06_surge_data_pack_guide.md)
> 7. [Tutorial 07 — Spectral Wavetables, Bioacoustics, Physical Keys, Bass/Acid & Dark Ambient (`VITALIS`, `FAUNA`, `FRODHES`, `BS-MONO`, `GRIMM`, `B3`, `P600`)](tutorials/07_spectral_wavetables_physical_dark_engines.md)
> 8. [Tutorial 08 — Workstation Surfaces, MIDI Controllers, 4×4 RGB Pads, 1-Tap Reset & Tablet Benchmark](tutorials/08_workstation_controllers_pads_reset_benchmark.md)
> 9. [Tutorial 09 — Sound Lab, `VITALIS` Wavetable Creation, `FAUNA` & Live Workstation Workflow](tutorials/09_sound_lab_vitalis_fauna_live_workflow.md)
> 10. [Tutorial 10 — Bidirectional Standard MIDI File (`.mid`) Import & Export (`1 / 4 / 7+` Tracks & `16`-Ch GM Bus)](tutorials/10_midi_file_import_export_guide.md)
> 11. [Tutorial 11 — Ordered Installation, Setup & Verified Tablet Specs (`APK → Data Folder → Data Packs`)](tutorials/11_installation_setup_order_guide.md)
> 12. [Tutorial 12 — Complete 20-Band Vocoder Guide (`WAV` / `MP3` / `FLAC` / `OGG`, Live Tablet Mic & DAW Sidechain)](tutorials/12_vocoder_wav_mp3_mic_sidechain_guide.md)
> 13. [Tutorial 13 — On-Device AI (GPU/CPU), `Neural-INR` Wavetables & `NN-AMP`](tutorials/13_hexagon_npu_neural_inr_ai_guide.md)
> 14. [Tutorial 14 — `#68 MOSAIC`, `#69 ATTRACTOR`, `#70 SPECTRA` & Visual Renovation](tutorials/14_mosaic_attractor_spectra_engines_guide.md)
> 15. [Tutorial 15 — Pre-Compiled Plugdata (`hvcc`) & Faust (`.wasm`) MIDI Instruments](tutorials/15_plugdata_hvcc_faust_wasm_guide.md)
> 16. [Tutorial 16 — West Coast, Physical Brass/Plate, Chebyshev, Biome & LPC Engines (`#71..#82`)](tutorials/16_west_coast_physical_biomes_engines_guide.md)
> 17. [Tutorial 17 — Spectral, Stochastic & Neural Engines (`#75..#84`, `RAVE-AI`)](tutorials/17_spectral_stochastic_neural_engines_guide.md)
> 18. [Tutorial 18 — `G3:GEN LAB` (`18` Algorithmic Modes) & `Sound Lab › AI SEQ`](tutorials/18_genlab_18_modes_and_ai_seq_guide.md)
> 19a. [Tutorial 19a — `HYPER8 v2` Foundations: Signal Flow, `96` Waveforms & `32` Morphable Algorithms](tutorials/19a-hyper8-foundations.md)
> 19b. [Tutorial 19b — `HYPER8 v2` Dual Voice Filter & `13` Per-Voice `DAHDSR` Envelopes](tutorials/19b-hyper8-dual-filter-envelopes.md)
> 19c. [Tutorial 19c — `HYPER8 v2` LFOs, Step-LFO, Mod Modes & Studio Deck Editing](tutorials/19c-hyper8-lfo-modulation-depth.md)
> 19d. [Tutorial 19d — `HYPER8 v2` Flagship Patches & FX Staging](tutorials/19d-hyper8-flagship-presets.md)
> 20a. [Tutorial 20a — `SEEDS` Foundations: Particle Cloud Architecture, Scatter & Stereo Spread](tutorials/20a-seeds-granular-foundations.md)
> 20b. [Tutorial 20b — `SEEDS` Formant Shifting, Pitch Structure & Shimmer Resonators](tutorials/20b-seeds-formant-pitch-texture.md)
> 20c. [Tutorial 20c — `SEEDS` Modulation & Artifact-Free Motion (`LFO`, `SMAT 40`, `XYZ`, `AT`)](tutorials/20c-seeds-modulation-motion.md)
> 20d. [Tutorial 20d — `SEEDS` Cinematic Soundscapes: `4` Step-by-Step Patches](tutorials/20d-seeds-cinematic-soundscapes.md)
> 21a. [Tutorial 21a — Meta-Presets (`.f12`) & `ULP3` Basics: Full-State Multi-Part Snapshots](tutorials/21a-metapresets-f12-basics.md)
> 21b. [Tutorial 21b — Building Multi-Part Layered & Key-Split `.f12` Meta-Presets (`T1..T8`)](tutorials/21b-metapresets-multi-part-layers.md)
> 21c. [Tutorial 21c — Performance Macros, Mod Wheel, Smart `MUTATE` & `Compare A/B`](tutorials/21c-metapresets-routing-macros-fx.md)
> 21d. [Tutorial 21d — Live Sets, Studio Preset Browser, DAW Bundle & Portable Export](tutorials/21d-metapresets-live-sets-export.md)
> 22a. [Tutorial 22a — `FAUNA v2` Bioacoustics: Avian Syrinx Physics & Distinct Bird Calls](tutorials/22a-fauna-bioacoustics-avian.md)
> 22b. [Tutorial 22b — `FAUNA v2` Mammals, Primates & Marine Bioacoustics](tutorials/22b-fauna-mammals-primates-marine.md)
> 22c. [Tutorial 22c — `FAUNA v2` Deep Bio-Lab: Dual-Species Morphing & Mythical Creatures](tutorials/22c-fauna-mythical-hybrids-biolab.md)
> 23a. [Tutorial 23a — `#85 TAPE-TRON`: Dual-Bank Tape Sampling & Vintage Mechanical Replay](tutorials/23a-tapetron-analog-tape-replay.md)
> 23b. [Tutorial 23b — `#86 COLLIDE-NL`: Nonlinear Collision Physics & Live Sidechain Excitation](tutorials/23b-collide-nl-nonlinear-physics.md)
> 23c. [Tutorial 23c — `#87 SWARM-3D`: Binaural HRTF Spherical Swarms & Space Textures](tutorials/23c-swarm3d-binaural-spatial.md)
> 24a. [Tutorial 24a — `#84 RAVE-AI v2` & `#81 PHASE-VOC v2`: Live Sidechain Timbre Transfer & Morph](tutorials/24a-rave-ai-phase-voc-sidechain.md)
> 24b. [Tutorial 24b — `#82 PLATE-2D`, `#51 PHYS 2` & `#65 PULSAR v2`: Andean/Afro-Peruvian Acoustics & Breath](tutorials/24b-plate2d-phys2-pulsar-acoustics.md)
> 24c. [Tutorial 24c — `#64 NOISE PRO`, `#73 TEXTURA` & `#68 MOSAIC v2`: Atmospheric Soundscapes & Granular](tutorials/24c-atmospheric-soundscapes-noisepro-textura-mosaic.md)
> 25a. [Tutorial 25a — `#54 LYRIC-VOX`: `72`-Harmonic Fant-LF & Parallel 5-Formant Singing](tutorials/25a_lyric_vox_hnm6f_singing.md)
> 25b. [Tutorial 25b — `#88 MODULAR-X` & `#54 914FB` Fixed Filter Bank](tutorials/25b_modular_x_and_914_filter_bank.md)
> 25c. [Tutorial 25c — `#89 PIANO-PM`, `#90 ADDITIVE-64` & Stage Keys](tutorials/25c_piano_pm_additive64_and_stage_keys.md)
> 26a. [Tutorial 26a — `#91 WASSERSTEIN` & `#92 PHISEM` Physical Percussion](tutorials/26a_wasserstein_and_phisem.md)
> 26b. [Tutorial 26b — `#93 ITER-MOD` & `#94 QUANTUM` Harmonic Engines](tutorials/26b_iter_mod_and_quantum.md)
> 26c. [Tutorial 26c — `#95 PORT-HAM` & True 2D `#96 MORPHO-RD`](tutorials/26c_port_ham_and_morpho_rd_2d.md)
> 27a. [Tutorial 27a — `GENO-DNA`: Interactive Genetic Evolution & `MATCH WAV`](tutorials/27a_geno_dna_genetic_evolution_and_match_wav.md)
> 27b. [Tutorial 27b — `FL-SCRIPT` Basics: Declarative Patch Programming](tutorials/27b_algorithmic_dsl_fl_script_basics.md)
> 27c. [Tutorial 27c — `FL-SCRIPT` Recipes Across All 73 Selectable Engines](tutorials/27c_algorithmic_dsl_fl_script_73_engines.md)
> 27d. [Tutorial 27d — `SYNTH-DSL`: Live-Coding Float32 DSP Graphs (`UDSP_SCRIPT = 8`)](tutorials/27d_algorithmic_dsl_synth_dsl_live_coding.md)
> 27e. [Tutorial 27e — Faust, PlugData / Heavy & `wasm3` Sandbox Workflow](tutorials/27e_algorithmic_dsl_faust_plugdata_workflow.md)
> 28c. [Tutorial 28c — Microtonal Scales, Isomorphic Grid & Experimental FX](tutorials/28c_microtonal_isomorphic_and_experimental_fx.md)
> 28d. [Tutorial 28d — MIDI Library & Unified Workspace Storage](tutorials/28d_midi_library_and_unified_workspace.md)
> 28e. [Tutorial 28e — Hip-Hop Beatmaking, Sampling & Live MC Bus](tutorials/28e_hiphop_beatmaking_sampling_and_live_mc.md)
> 28f. [Tutorial 28f — Electro-Charango, City Pop & Nu-Metal](tutorials/28f_electro_charango_city_pop_and_nu_metal.md)
> 29. [Tutorial 29 — Flagship Sequencing, Polyrhythm, Canon & `FL-PAT`](tutorials/29_flagship_sequencing_polyrhythm_canon_and_flpat.md)
> 30. [Tutorial 30 — FX Routing, `DAHDSR + BOUNCE`, Poly LFO & Flagship ARP Pro](tutorials/30_fx_routing_mseg_poly_lfo_and_flagship_arp.md)
> 31. [Tutorial 31 — `FL-AUTO`, WaveScan, `TUBE RACK`, `DUELL VA`, `ADDITIVE-512`, `FOA/VBAP` & 3D FEM](tutorials/31_fl_auto_wavescan_tuberack_spatial_fem.md)
> 32a. [Tutorial 32a — Engine-Aware `XYZ 3D` Matrix & Interactive `Z:BAR` Slider](tutorials/32a_xyz_3d_engine_aware_and_zbar.md)
> 32b. [Tutorial 32b — Inline `MORPH` Ribbon, Live `SPICE`/`DICE` & Smart `MUTATE`](tutorials/32b_ribbon_morph_spice_dice_and_mutate.md)
> 32c. [Tutorial 32c — Customizable OLED Side Rails & Bluetooth Live Setup](tutorials/32c_oled_side_rails_and_bluetooth_live_setup.md)
> 33a. [Tutorial 33a — Native `800×600` Core LCD Pages, `SMAT 40` Bridges & `.f12` Persistence](tutorials/33a_core_800x600_lcd_pages_and_smat_bridges.md)
> 33b. [Tutorial 33b — `NPU Studio Forge`: Offline AI One-Shots & Neural Singing Packs](tutorials/33b_npu_studio_forge_offline_ai_packs.md)
> 33c. [Tutorial 33c — Spatial Audio: `FOA` / `VBAP`, `FDN8` Ambisonic Reverb & DAW Bus](tutorials/33c_spatial_foa_vbap_and_daw_bus.md)
> 34a. [Tutorial 34a — Flagship `HOME` 8-Control Surface & Scopes](tutorials/34a_home_8control_surface_and_scopes.md)
> 34b. [Tutorial 34b — `WaveScan` (`HYPER8` / `VITALIS`) & `ADDITIVE-512` NEON](tutorials/34b_wavescan_hyper8_vitalis_and_additive512.md)
> 34c. [Tutorial 34c — Deep Engine Parity (`B3`, `SUBHARM`, `WSEQ`, `SLICE`, `SEEDS`, `VECTOR`)](tutorials/34c_engine_deep_parity_b3_subharm_wseq_slice_seeds_vector.md)
> 34d. [Tutorial 34d — `MOSAIC` 16D Perceptual Indexer, `NPU Forge v2` & `HOA2` DAW Buses](tutorials/34d_mosaic_perceptual_npu_forge_v2_and_hoa2_daw.md)
> 35a. [Tutorial 35a — Seamless Sound Switching (`SSS`) & `UPOLS` Convolution IRs (`USR1..USR4`)](tutorials/35a_seamless_sound_switching_and_convolution_ir.md)
> 35b. [Tutorial 35b — Global Voice `FLAVOUR` & Iridium-Style `Per-Note Parameter Locks`](tutorials/35b_voice_flavour_and_per_note_locks.md)
> 35c. [Tutorial 35c — Live Modulation Rings, `Tap-to-Map` & Touch `MSEG` Canvas](tutorials/35c_live_mod_rings_tap_to_map_and_mseg_touch.md)
> 36. [Tutorial 36 — `DISPR`, `DYNEQ` & 4× FIR True-Peak Mastering](tutorials/36_phase_dispersion_dynamic_eq_and_true_peak_mastering.md)
> 37. [Tutorial 37 — Modern Sequencing UX, `FL-PAT v2`, MIDI Out & `MTS-ESP`](tutorials/37_modern_sequencing_ux_flpat_v2_midi_out_and_mts_esp.md)
> 38. [Tutorial 38 — Academic, Algorithmic & Frontier Sequencing (`GEN LAB` + `Tessera` + `P7` AI)](tutorials/38_academic_algorithmic_and_frontier_sequencing_guide.md)
> 39a–39c. [Tutorial 39a — `GEN LAB PRO` (40 Engines)](tutorials/39a_unified_gen_lab_pro_40_engines_guide.md) | [39b — `TESSERA ARCHITECT` & 32 Cords](tutorials/39b_tessera_architect_full_song_composition_and_cords.md) | [39c — `FL-GEN-EDIT`](tutorials/39c_universal_gen_editor_fl_code_grid_table.md)
> 40. [Tutorial 40 — Live Performance Quad, `JUMP`, `PROBE SILICON` & V1 Maintenance LTS Stack](tutorials/40_live_performance_quad_quick_jump_silicon_probe_and_lts_guide.md)
> 41. [Tutorial 41 — Provenance Manifests, Pure C11 `fl_orig/` Kernels & Studio `protocol/` Boundary](tutorials/41_provenance_fl_orig_kernels_and_protocol_architecture.md)
> 42. [Tutorial 42 — Core Protocol Dispatch Table, Thin-Host Boundary & Native Provenance](tutorials/42_core_protocol_dispatch_thin_host_and_native_provenance.md)
> 43. [Tutorial 43 — Complete Engine Kernel Isolation (`fl_orig/`), Callback Injection & Modular Core Splits](tutorials/43_tier2c_full_engine_isolation_and_god_file_modularity.md)
> 44. [Tutorial 44 — V1 Gold: Portable SIMD Top-6 Optimization, 65/65 Isolation & Parser Fuzz CI](tutorials/44_v1_gold_simd_top6_isolation_and_parser_fuzz_ci.md)
> 45. [Tutorial 45 — V1 Gold Final: Single-Source UserDspWasm, Top-12 SIMD (`1.71×`), Ola R8 & TSan/detekt CI](tutorials/45_v1_gold_final_userdsp_simd_top12_ola_r8_and_tsan_detekt_ci.md)
> Seq: [Zero-to-Expert Sequencer Guide (Parts 1–4)](tutorials/seq_01_step_fundamentals.md) | [Phrases & Linear MIDI](tutorials/seq_02_phrases_linear_midi_song_chain.md) | [Tessera, FL-PAT & AI SEQ](tutorials/seq_03_generative_tessera_flpat_ai_seq.md) | [FL-AUTO Live Mastery](tutorials/seq_04_fl_auto_live_performance_mastery.md)
> Refs: [Engine Academic References](ENGINE_ACADEMIC_REFERENCES.md) | [Strategic North Star Roadmap](ROADMAP.md)

---

## Table of Contents

1. [Platform Architecture, Native Float32 Core & Virtual Cart `fs1`](#1-platform-architecture-native-float32-core--virtual-cart-fs1)
2. [`800×600` HD Widescreen UI, Signal-Flow Navigation & Workstation Controls](#2-800600-hd-widescreen-ui-signal-flow-navigation--workstation-controls)
3. [Android Studio Host: `WS`-Only Workstation, `DECK`, Playing Surfaces & Tablet Benchmark](#3-android-studio-host-ws-only-workstation-deck-playing-surfaces--tablet-benchmark)
4. [32-Voice Shared Polyphony & 8-Track Disableable `PARTS` / `PARTS 2`](#4-32-voice-shared-polyphony--8-track-disableable-parts--parts-2)
5. [MIDI Routing (`ROUTE_FOLW`), Safeguards, MPE & CC Reference](#5-midi-routing-route_folw-safeguards-mpe--cc-reference)
6. [Consolidated 73 Flagship-First Synthesis Engines Across 8 Families (`NENGINES = 97` w/ Alias Compatibility) + Dual-Engine `ENG B`](#6-consolidated-73-flagship-first-synthesis-engines-across-8-families-nengines--97-w-alias-compatibility--dual-engine-eng-b)
7. [Preset Library, Zero `"INIT"` Default Policy, Search, `Compare A/B` & 1-Tap Reset](#7-preset-library-zero-init-default-policy-search-compare-ab--1-tap-reset)
8. [Sound Sculpting: Filters, `DRAW FLT`, Envelopes, LFOs (`LORENZ`/`ROSSLER`/`PATH 2D`), `SMAT 40` & `WAYPNTS`](#8-sound-sculpting-filters-draw-flt-envelopes-lfos-lorenzrosslerpath-2d-smat-40--waypnts)
9. [Effects Signal Chain (`FX`), `HOLD = FX`, `TAPE ECHO 3H` & Master Bus](#9-effects-signal-chain-fx-hold--fx-tape-echo-3h--master-bus)
10. [Hybrid `Skiff + Tessera` Sequencer, `SCENE MATRIX 4×4`, `30`-Mode Arpeggiator & Microtuning](#10-hybrid-skiff--tessera-sequencer-scene-matrix-44-30-mode-arpeggiator--microtuning)
11. [Native Cross-Platform DAW Plugins (`VST3` / `CLAP` / `LV2`) + Pure Native C++ GUI](#11-native-cross-platform-daw-plugins-vst3--clap--lv2--pure-native-c-gui)

---

## 1. Platform Architecture, Native Float32 Core & Virtual Cart `fs1`

1. **Native ARM64 Multi-Core Runtime (`NATIVE MC`) & Live Browser Wasm Workstation (`/demo/`):**
   - **Native ARM64 Multi-Core (`NATIVE MC` `libfm1core_frankenlucca.so` `float32`):** Compiles the full C/C++ synthesis, bandlimited antialiasing DSP, filter, MI DSP, and UI engine natively for `arm64-v8a` with end-to-end `float32` audio (`fm1core_audio_f32`), a persistent lock-free/futex worker pool (up to 6 workers), Big/Prime core affinity pinning, **LiteRT 2.4.1 ML Drift GPU (`Adreno` on Snapdragon, `Mali`/`Immortalis` on MediaTek) + `XNNPACK CPU`** (hardware NPU inactive by default under `GPL-3.0-only`), and Android ADPF hints.
   - **Embedded `UserDspWasm` (`wasm3` v0.5.0) 3-ABI `#63 USER DSP` Host:** `wasm3` v0.5.0 (`-O3 -ffast-math -fno-math-errno`) runs identically across Core (`#63 USER DSP`), native DAW plugins (`fl_daw_core` w/ live `WASM · VOICES <av>/<pv>` Deck telemetry), and Android Studio (`UserDspNative` + `UserDspSafScanner`), auto-detecting **Extended Felucca (`fl_dsp_*` + `.felucca_meta`)**, **Heavy / Plugdata (`hvcc`)**, and **Official Faust (`faust -lang wasm`)** `.wasm` modules offline-built via `tools/dsp2felucca.py`, Faust IDE, or Plugdata, with lock-free MIDI/MPE/Bend/CC routing, **`1V / 2V / 4V / 8V / 16V`** Faust voice allocation, configurable **`MPE Bend` (`±2/±12/±24/±48 st`)**, direct **`LRN` / `CC`** mapping (`P1..P8`), `8 ms` watchdog safety + `RESET TRAP`, and **`12` embedded Faust & PlugData `hvcc` `.wasm` instruments (`#63 USER DSP` presets `22..33`)** (+ `demo_sine.wasm`) inside **FrankenLucca Studio › `DECK` › `DSP/AI`** — while external `.rfm1` firmware cartridges remain retired.
   - **Turbo `800×600` HD Browser Workstation Emulator (`web/emu/` → [`/demo/`](https://cibernakaq.github.io/FrankenLucca/demo/)):** Built with Emscripten (`-O3 -msimd128`, `128 MiB` heap, decoupled AudioWorklet & UI thread + `Lagrange4` resampling), mirroring the **FrankenLucca Studio `WS`** faceplate directly in WebAudio + WebAssembly with **`800×600` `touch1`** LCD, **`KN1..K8`** (`PARAM 8 | MACROS 1–8`), **`KEYS | 2ROW | PADS | SKIFF`** playing surfaces, **`Stellar Freak` / `Leviathan Teal` / `Titanium MK2`** themes, **drag-and-drop / file loading** (`.mid`, `.sf2`, `.wav`, `.wt`), **live Mic / Line-In monitoring** (`Mic In`), `TONE` switching, ITU-R BS.1770-4 LUFS metering, and quick engine buttons (**`#56 VA PRO`**, **`#61 VITALIS`**, **`#62 FAUNA`**, **`#64 NOISE PRO`**).
     ![Android Workstation Web Demo](images/web_demo_ws_studio.png)
2. **Virtual Cart `fs1` Persistent Storage (`/sdcard/Documents/FrankenLuccaWorkspace/data/`):**
   - Granting FrankenLucca Studio access to the shared workspace folder maps `/data/` to **`/sdcard/Documents/FrankenLuccaWorkspace/data/`** (with non-destructive legacy read fallback for `States/` and `RemoteFM1/`).
   - On boot, the core initializes categorized directories accessible in **`SAVE > FILES`**:
     - `presets/` (`*.u1p` single `ULP1` & multi-preset `ULB1` banks, auto-synced with strict dedup)
     - `wavetables/` (`*.wt` `"vawt"` & `*.wav` wavetables, up to 192 extended slots)
     - `tunings/` (Scala `*.scl` & `*.kbm` microtunings)
     - `samples/` (`*.wav` user samples for `USR1..USR4` + clean-room `*.sfz` multi-sample instruments for `#4 SAMPLE PRO` & `#50 GRNSM` `SFZ1`)
     - `soundfonts/` (`*.sf2` SoundFont 2.04 banks for `#4 SAMPLE PRO` Data Pack 2 `felucca_unleashed-soundfont_pack.zip` + optional `gm_default.sf2` for the 16-channel GM Backing Bus)
     - `ir/` (user `.wav` impulse responses for `USR1..USR4` inside `UPOLS` NEON `IT_CONVL`)
     - `dsp/` (user `.wasm` + optional `.json` sidecars for `#63 USER DSP`)
     - `ai_models/` (official GitHub `P4`/`P5`/`P6` `.tflite` packs for `NPU Studio Forge v2`)
     - `text/` (`*.txt` bilingual singing lyrics for `#54 VOX SING`, incl. `14` EN/ES lyric presets in `data_pack/text/`)
     - `midi/` (`*.mid` / `*.midi` Standard MIDI Files for `MIDI LIB` & `SAVE > FILES > MIDI` import/export)
     - `projects/` (`*.f12` 8-part TLV projects + legacy `*.f11`), `patterns/` (`*.fpt`), `songs/` (`*.fsg`), and `p600/` (`*.syx` Prophet-600 dumps)
3. **Standalone SBC Roadmap:** The C/C++ core also builds cleanly on Linux `aarch64` (**Raspberry Pi 5** + USB/I2S DAC + USB/UART DIN MIDI) toward an open-hardware **DIY MIDI Hardware Synthesizer**.

---

## 2. `800×600` HD Widescreen UI, Signal-Flow Navigation & Workstation Controls

![Home Overview](images/fw_home.png)

### 2.1 Native `800×600` (4:3) HD Dual-Pane Geometry (`ul_lay`)
Every screen, modal dialog, quick layer (`HOLD = FX`, `SCL`, `EDIT`, `SEQ`, `GLO`, `REC`), Bode/FFT plot, and fader bank renders across the full **`800×600` HD** `fb1` canvas using crisp anti-aliased **Inter Tight HD fonts (`AF_S = 16`, `AF_M = 21`, `AF_L = 38`)**:
- **Header (`y = 0..37`, `38 px`):** Active track pill (`1..8`), play source (`STEP SEQ` / `LIVE GEN` / `SONG` / `CAPTURE`), transport + global `BPM` (`40..240`), and host status.
- **Top Parameter Strip (`y = 42..116`):** Left zone renders Row 1 (`K1..K4`); right zone renders companion Row 2 (`K5..K8`, hardware `[ARP] + K1..K4`), or track overview cards on full-canvas views.
- **Lower Stage (`y = 122..535`, `414 px` tall):** Either expanded dual-pane (`x = 0..399` live visualizer/scope/Bode/3D spectrum + `x = 404..793` **simultaneous 8-track `T1..T8` HOME console & live mixer/telemetry**) or full-width `800 px` canvas (`PRESETS`, `STEP` piano roll, `PARTS`, `MOD 40`, `FFT SPEC`, `VA PRO+`, `WAVE+`, `WAYPNTS`, `TAPE MOT`).
- **Footer (`y = 542..599`, `58 px`):** 16 wide sequencer step LEDs, active **32-char preset label** (`UL_PNAME_MAX = 32`), and family-colored page indicator.

### 2.2 Signal-Flow Button Groups & Page Ordering (`PAGES[]`)
Turning **`SELECT`** steps smoothly through pages inside the active button group strictly in left-to-right audio signal-flow order (`Osc / Source ─▶ Sub / Dual ─▶ Mix ─▶ Filter / ZDF / AudioFM ─▶ Envelopes ─▶ LFO / Matrices ─▶ Sends / Inserts ─▶ Chorus / Delay / Reverb / After ─▶ Master ─▶ Out`). Hold **`GLO` + turn `SELECT`** anywhere to adjust global **`BPM`** (`40..240`).

- **`HOME` cycle:** `HOME` → `MIXER` → `CLOCK` → `PARTS` → `PARTS 2`. Hold `HOME` for system **`MENU`** (`Audio`, `MIDI`, `Display`, `System`, `Info`, `About`).
- **`EDIT` cycle:** `EDIT 1` → `EDIT 2` → engine-specific pages (`FILTER` live Bode curve, `VA PRO+`, `WAVE+`, `H8 MACRO`, `VITALIS`, **`WAVESCAN`** *(gated to `#55 HYPER8` & `#61 VITALIS`)*, **`DUELL VA`**, **`FEM 3D`**, `PLAITS+`, `BRAIDS+`, `OPERATOR`, `OP ENV`, `ALL OPS`, `P5 OSC/FLT/ENV/MOD`, `OSC 2`/`MIXER`/`POLY MOD`/`EXTRAS`/`EXTRAS 2`, `LANES`, `SLICES`) → `DUAL ENG` → `DUAL MOD` → `SUB OSC` → `AUDIO FM` (`DIGI FRM`) → `TWIN FLT` → `TWIN 2/2` → `FUMI ART` → `FUMI BND` → `VOICE` → `VOICE 2..4` → `VOICE PRO`.
- **`ENV` cycle:** `ENV` → `ENV DEST` → `ENV 2` → `CYCLE` → `CYCLE 2` → `MSEG` → `TIDES 2`.
- **`LFO` cycle:** `LFO` → `LFO 2` → `LFO DEST` → `LFO 2A` → `LFO 2B` → `LFO B` (`P600`) → `SHAPER` → `LFO STEP` → `KOMPLEX` → `MOD` → `MOD 40` → `MOD ADV` → `CORDS` → `TIDE SWM` → `MATRIX` → `NOTE LOCK`.
- **`FX` cycle:** `FX` → `INSERT` → `INSRT 1M` → `INSERT 2` → `INSRT 2M` → `INSERT 3` → `INSRT 3M` → **`TUBE RACK`** → **`SPATIAL`** → `VOCODER` → `SLICER` → `CHORUS` → `MI FX` → `DLY` → `DLY 2` → `DLY 3` → `REVERB` → `AFTER` → `MASTER` → `MASTER 2` → `FFT SPEC`.
- **`SCL` cycle:** `SCL` → `CHORD` → `EXT` → `TUNING` → `MICRO` → `MICRO 61` → `KEY` → `STRUM` → `FOLLOW`.
- **`ARP` cycle:** `ARP` → `ARP 2` → `ARP 3` (`TRILL`/`OROSHI`) → `ARP PRO` → `ARP SEQ` (`SEQARP`) → `ARP TAP`.
- **`SEQ` cycle:** `STEP` → `DETAIL` → `NOTES` → `FEEL` → `TAKE` → `AUTOMATION` → `MOD LNS` → `SPICE` → `SEQ MIX` → `LIVE GEN` → `GEN MOD` → `EVOLVE` → `TWEAK` → `LOGIC` → `GEN` → `GEN 2` → `CAPTURE` → `CHNCE+TX` → `FORM` → `LENGTH` → `TIMING` → **`FL-AUTO`**.
- **`SAVE` cycle:** `USER` → `PRESETS` → `PRST FIND` → `PHRASES` → `PROJECT` → `TOOLS` → `FILES` → `MORPH` → **`XMORPH`** → `MACROS` → `MACROS 2` → `MACROS 3` → `PERF` → `XYZ PAD` → `XYZ MAP` → `WAYPNTS` → `TAPE MOT`.

### 2.3 Direct Touch (`touch1`), Contextual Help & Workstation Protocol (`ED_CRV 112–125`)
- **`touch1` Direct Canvas Interaction:** Drag vertically on any of the 8 top-row cards (`K1..K8`), drag horizontal mixer bars (`HOME` `T1..T8`), drag vertical FX send faders (`FX > FX`), draw `WaveDraw`/`SpecDraw` (`WAVE+`), draw `Wave Lines` / 32–64 harmonic bars or toggle Dual-Warp (`WARP B`, `CUBIC`, `A>B`) on `EDIT > VITALIS` (`800×600`), paint 16-band `DRAW FLT` curves on `FILTER`, drag `PATH 2D` nodes on `LFO`, launch `SCENE MATRIX 4×4` clips, drag `WAYPNTS` corners, sculpt `MSEG`/`SHAPER` nodes, tap `HOLD = FX` pads, or touch-navigate `MENU` and `NAME` (`24`-char `NM_USER_LEN` QWERTY) overlays directly on screen.
- **21 Hardware-Inspired Palettes & Display Tone (`MENU > DISPLAY > TONE`):** Switch LCD intensity between **`VIVID` (`FULL`, Studio default)**, `SOFT`, and `NIGHT`, and pick from **21 `UI_PALETTES`** led by **`FREAK`**, **`LEVIA`**, **`TITAN`**, and **`SOFT SLATE`** (`UI_SLATE_INDEX = 17`).

![MENU 800x600](images/menu_480.png)
![NAME 800x600](images/name_480.png)

- **Contextual Help (`GLO + EDIT`):** Opens a 3-tab `800×600` overlay (`1:ENGINE`, `2:FX CHAIN`, `3:PAGE & KEYS`) summarizing the active engine, FX routing, and current page controls.
- **`ED_CRV` Workstation SysEx (`cmd 99` — O(1) `ed_crv_dispatch_fn()` `tbl[128]` in `editor_crv.c`):**
  - Modular handlers: `ed_crv_op94_v5.c` (`op 94` WaveScan/Forge v2/parity hubs) and `ed_crv_fx_perf.c` (`op 37` THROW/PERFORM/beatmaking & `op 117` `4×4` punch-in FX pads). See [Tutorial 42](tutorials/42_core_protocol_dispatch_thin_host_and_native_provenance.md).
  - `op 112`: Row-2 knobs `K5..K8`, `< ENG | ENGINE | ENG >` + direct engine picker, `T1..T4` selection, `ARP LATCH`, Smart `MUTATE`/`UNDO`, `TAP TEMPO`, live Modulation Rings (`sub 12`), live FX/Master telemetry (`sub 13`: `DISPR` group delay, `DYNEQ` 8-band GR, `4× FIR` dBTP/LUFS/GR), and Universal Quick-Jump & visible Core page listing (`sub 14`), plus Live Performance Quad (`sub 15`: `BPM`, `P_CUT`, `P_RES`, modulation deltas & `PREF_BPM_LOCK`).
  - `op 113`: Bidirectional 8-slot active knob label/value telemetry + `ARP LATCH` & `Compare A/B` flags (`ul_ws_telem_t`).
  - `op 114`: Per-track `Compare A/B` snapshot save, glitch-free toggle, and discard.
  - `op 115`: Bulk `SMAT 40` read/write/clear/meta across all 40 Super-Matrix slots.
  - `op 116`: Factory/Preset Reset (`ul_reset_apply`: `mode 0` current page, `mode 1` active family, `mode 2` full track reset, `mode 3` readiness probe).
  - `op 117`: `4×4` Punch-In FX Pad trigger, latch/toggle, and per-pad configuration (`ul_fx_pad_cfg_t`).
  - `op 118`: Workstation extensions — `subop 0` live `PARAM 8` modulation-delta & `JOIN` catch-direction state, `subop 1` `MANUAL` live-knob snapshot (`param_manual_snapshot`), `subop 2` `Quick Recall 1–4` save/load, `subop 3` `Voice Alloc`, `Takeover`, `Voice Spread`, `LCD Tone`, `JUNO` & `VITALIS` Osc FM/RM config, `subop 4–5` `USR1..USR4` `Wave Lines` & `Harmonic Editor` streaming, and `subop 6` `Audio → Wavetable` import.
  - `ops 119–125`: V1.00+ DSP, Scene & MIDI File controls — `op 119` `VITALIS` Dual-Warp (`WARP B` mode/amt, `CUBIC`, `A>B`/`B>A`), `op 120` `LORENZ`/`ROSSLER` Chaos & `PATH 2D` 16-node XY spline LFO, `op 121` `DRAW FLT` 16-band peaking EQ, `op 122` `MB-SPLT`/`CONVL`/`NN-TUBE` insert config, `op 123` `SCENE MATRIX 4×4` clip/scene launch & quantization, `op 124` `#63 USER DSP` + `IT_USER` parameter/bypass/hash bridge, and **`op 125`** Bidirectional Standard MIDI File (`.mid`) chunked import/export (`sub 0` `.mid` upload + track-mapping/quantize/long-split options, `sub 1` Pattern or `SONG Chain` Type 0/1 `.mid` export + CRC-32 telemetry).

---

## 3. Android Studio Host: `WS`-Only Workstation, `DECK`, Playing Surfaces & Tablet Benchmark

| Edge-to-Edge 6-Tab Hardware Studio Deck (`DECK`) | `VITALIS` Visual Wavetable & Harmonic Studio |
| :---: | :---: |
| ![Tablet Studio Deck](images/tablet_studio_deck.png) | ![Tablet Vitalis Wavetable Editor](images/tablet_vitalis_wt.png) |

Inside **FrankenLucca Studio `5.0.0`**, the faceplate is unified around a single spacious Workstation canvas:
- **Unified `WS`-Only Faceplate (`1.50×` Default Scale) + 1-Tap `DECK` Toggle:**
  - **`WS` (Sole Workstation View):** Displays the centered `800×600` (`4:3`) display at **`1.50×` default scale** flanked by **8 under-LCD knobs (`KN1..K8`)** driven by live `op 113` telemetry (or **Macros 1–8**), `< ENG | ENGINE | ENG >` engine switcher, **`T1..T4` / `5-8` (`T5..T8` tap auto-enables disabled tracks)** selectors, `LATCH`, `TAP`, `MUTATE`, `UNDO`, `Compare A/B`, `RST` (1-tap preset reset), `HELP`, and `PANIC` (`CC 123`), leaving `<= 40%` screen height for the playing surface.
  - **`DECK` Toggle Beside `HIDE KB`:** Replaces the legacy `WS | CTRL` switcher with a 1-tap **`DECK`** pill directly beside `HIDE KB`, opening the **Edge-to-Edge 6-Tab Animated Hardware Studio Deck** (`1 · SRC / OSC`, `2 · FLT / EQ`, `3 · ENV`, `4 · MOD / LFO + XYZ`, `5 · FX / BUS`, `6 · MUTATE / SEQ / MIDI`) with a live header **`DeckMiniScope`** and collapsible audition mini-keyboard (**`KEYS`**), exposing **`#52 VOX PRO v2`**, **`#55 HYPER8 v2`**, **`#57 SEEDS`**, **`VA PRO TRI-VCO`**, **`MANUAL`**, **`Q1–Q4` Quick Recall**, **`JN-80 / VOICE`**, **`VITALIS`**, **`SCENES` (`4×4`/`4×8`)**, **`DRAW FLT`**, **`MB-SPLT` / `CONVL` / `NN-TUBE`**, **`PRESET FX`**, **Smart `MUTATE`**, **`ARP -> STEP ×1..×8 / FILL`**, **`LINEAR MIDI TRACK PLAYER` (`EXTRACT A–B -> STEP`)**, **`DSP/AI` (`UserDspWasm` 3-ABI)**, **`AUDIO→MIDI`**, and **`AI SEQ`**.
- **4 Selectable Playing Surfaces (`KEYS | 2ROW | PADS | SKIFF`):**
  - **`KEYS`:** Responsive single-row synthesizer keyboard (`<= 40%` height) paired with a tactile `RibbonStrip` (Pitch Bend, Mod Wheel, assignable expression).
  - **`2ROW`:** Dual-row 8-octave (`C0..C8`) keybed (`8..28` keys/row zoom) for two-handed chords and wide splits.
  - **`PADS` (`4×4 RGB Pads`):** 16 velocity-sensitive RGB pads operating across `SCALE`, `DRUM`, `SMPL`, `FX` (16 Punch-In FX synchronized with `ED_CRV op 117`), `ARP`, and `WP` modes. In Studio `1.1.3+`, `PADS` hides the horizontal `RibbonStrip` by default to expand vertically while keeping Pitch/Mod wheels active (or enable **Settings › Keys › `Always show touch strip`** to keep the ribbon visible).
  - **`SKIFF` (`16-Step Skiff`):** 16 illuminated sequencer step pads across 4 pages (`PG 1..4`, steps `1..64`) that likewise expand vertically when `RibbonStrip` is hidden.
- **Conservative Class-Compliant MIDI + Universal MIDI Learn:** Auto-detected plug-and-play mappings for **Novation Launchkey MK4** (safe Class-Compliant mode), **Arturia MiniLab 37 / KeyLab Essential**, **Akai MPK**, **M-Audio Oxygen Pro**, **Nektar Impact**, **Novation Launchpad X**, and **Generic MIDI**, plus **Universal MIDI Learn** across all Studio UI controls.
- **Core C 3-Tier 32-Voice Stress Benchmark (`ul_stress_bench`):** Deterministic `Quick` / `Detailed` / `Maximum` 32-voice stress suite in C core (`rfm1_stress_bench_run`) reporting sustained voice throughput, p50/p99 DSP latency, xruns, and real-time margin.
- **`MIDI Files (.mid)` Studio (`ED_CRV op 125`) & 16-Channel GM Backing Bus (`ul_gm_bus`):** Open **Controls › MIDI Files (.mid)** or **MIDI & audio › MIDI Files (.mid)** (or tap any `.mid`/`.midi` file in an Android file manager via `ACTION_VIEW`) to inspect 1-, 4-, or 7+-track Standard MIDI Files, choose `4 Synth + GM Bus` (keeping `T1..T4` live on flagship synth engines while routing up to 16 accompaniment channels to the **32-voice `ul_gm_bus` SoundFont PCM renderer** backed by `/data/soundfonts/gm_default.sf2`, Data Pack 2, or CC0 fallbacks) / `Smart 4-Track` / `Multi-Map` / `Merge Roles` / `Long Song (>512)` folding, toggle GM-to-engine auto-matching, and export Patterns or full `SONG Chain` arrangements back to Type 1 or Type 0 `.mid` files. See [Tutorial 10](tutorials/10_midi_file_import_export_guide.md).

---

## 4. 32-Voice Shared Polyphony & 8-Track Disableable `PARTS` / `PARTS 2`

![4-Track Mixer](images/fw_mixer.png)
![4-Timbral PARTS Performance](images/fw_parts.png)

### 4.1 32-Voice Dynamic Pool (`NVOICE = 32`) & `UNISON`
All 4 parts share a **32-voice dynamic pool** backed by a 34 KiB per-part engine state region (`ENG_MEM_PART = 34816`). When `VOICE = UNISON`, unison stacking caps at **`UNISON_MAX = 8`** voices with `±40 ct` detune spread, leaving 24 voices available for companion tracks.

| Polyphony Cap | Engines |
| --- | --- |
| **32 voices** | `ANALOG`, `PHASE`, `LOFI`, `SAMPLE`, `TRIO`, `WHEEL`, `NOISE`, `SLICE`, `ADPCM`, `VPS`, `STRINGS`, `WSEQ`, `SUPER`, `TERRAIN`, `VECTOR`, `CZ`, `WAVE`, `TONE`, `ADDTV`, `SEM`, `HADES`, `RODEO`, `DWAVE`, `GRNSM`, **`USER DSP`**, **`NOISE PRO`** |
| **16 voices** | `FM6`, `VOICE`, `CS80`, `JUNO`, `PROPHET`, `P5 REV4`, `ENSEMB`, `MARE`, `FMX`, `HYBRID`, `SURGE`, `HYPER8`, `VA PRO`, `SEEDS`, **`FRODHES`**, **`VITALIS`**, **`FAUNA`** |
| **12 voices** | `PLAITS`, `SID`, `PRISM` (8–12v), `MACRO`, `VOX PRO`, `VOX SING`, **`GRIMM`** |
| **8 voices** | `GRAIN` (24 grains), `STRETCH`, `ELEM`, `BEADS`, `P600` (8v / 8v Unison), **`BS-MONO`** (8v mono/paraphonic), **`DRONE`** (`8`-voice per-voice coupled/`CELL`), `DRUM`, `DRUM-X`, `HEX` |
| **6 voices** | `PHYS`, `PHYS 2` (`8v` waveguide) |
| **4 voices** | `RINGS` |
| **1 voice** | `ACID` |

### 4.2 Multitimbral `PARTS` & `PARTS 2` (`HOME → MIXER → CLOCK → PARTS → PARTS 2`)
- **`PARTS` (`MODE`):** Select **`MONO`** (single active track), **`LAYER`** (all 11 combinations of 2/3/4 layers: `1+2`, `1+3`, `1+4`, `2+3`, `2+4`, `3+4`, `123`, `124`, `134`, `234`, `ALL`), **`SPLIT`** (interactive `C1..C7` split point, default `C4`, with per-part `---`/`LOW`/`HI`/`FULL` zones), **`R-RBN`** (round-robin cycling across active tracks), or **`RND-R`** (random-robin). `MACROS 2` also supports **`XFADE`** (velocity crossfade) and **`DUEL`** (hard L/R dual-mono).
- **`PARTS 2` (`PART ON/OFF`):** Mute/bypass up to 3 tracks (`MIN 1 PART ON`) with immediate voice release and 0% DSP cost while keeping dimmed track cards visible in place.

### 4.3 Perceptual Parameter Curves (`MENU > AUDIO > CURVE`) & Constant-Power Stereo Panning (`ul_pan_q12`)
- **`PRO` (default):** Musical non-linear response across Track `LEVEL` (Audio Taper anchored at `104 = -4.0 dB`), `P_DIST`, `P_IMIX` (Equal-Power `cos`/`sin` crossfade), FX Sends, Filter `RES` (log-$Q$), `ENV ATK/DEC/REL`, and touchscreen acceleration.
- **`STOCK`:** Bit-identical linear/exponential Felucca 1.8.4 curves.
- **Constant-Power Stereo Panning (`ul_pan_q12`):** Voice, track, and `VOICE SPREAD` stereo panning uses a constant-power `-3 dB` center curve (`(2896, 2896)` Q12, preserving `L² + R²` energy within `0.5%` across the full pan field).

---

## 5. MIDI Routing (`ROUTE_FOLW`), Safeguards, MPE & CC Reference

### 5.1 `ROUTE_FOLW` Default & Multi-Channel Routing (`MENU > MIDI > MIDI IN`)

| `MIDI IN` Mode | Behavior |
| --- | --- |
| **`FOLW`** *(default)* | **MIDI Channel 1** automatically follows whichever active track (`T1..T4` / `song.sel`) or `PARTS` layer/split is selected — ideal for 1-channel USB MIDI controllers! Channels `2..4` address `T2..T4` individually; `5..16` are ignored. |
| **`CH1-4`** *(also `CH5-8`, `CH9-12`, `CH13-16`)* | Channels `1..4` trigger `T1..T4` in `MONO` mode; base channel (`CH1` / `CH5` / `CH9` / `CH13`) triggers active `PARTS` layers/splits. |
| **`SEL`** | Every MIDI channel (`1..16`) plays the active track or `PARTS` configuration. |
| **`TRACK`** | Each track listens to its own channel in `MENU > MIDI > T1..T4 CHANNEL` (or `OMNI`). |
| **`MPE`** | Per-voice MPE channel tracking with RPN 0 `±96` st pitch bend (default `±48` st), `CC74` slide, and channel pressure (`0xD0`). |

### 5.2 Anti-Stuck-Note Safeguards (`kwasub_voice_guard`)
Switching `song.sel`, `PARTS MODE`, `SPLIT` point, ARP/SEQ transpose, or toggling `P_VOICE` mid-note (`POLY`/`UNISON` → `MONO`/`LEGATO`) invokes `kwasub_voice_guard()` and 4-bit `(channel, note)` ownership release so held keys and sustain pedals (`CC64`) never leave hanging voices.

### 5.3 Standard MIDI CC Reference
- **23 ms Soft Voice Steal, Per-Voice DC Clamp & `ACTIVE` Allocation:** Stolen voices crossfade smoothly over `~23 ms` (`1024` samples) with per-voice DC clamping. Choose `STEAL` vs `ACTIVE` allocation (`MENU > CONTROL > VOICE ALLOC`) and adjust per-voice stereo spread (`VOICE SPREAD`, `0..100%`).
- **`Bank Select + Program Change (30 ms Debounce)` & `14-bit NRPN`:** Supports `CC 0` MSB / `CC 32` LSB + `0xC0` Program Change with a `30 ms` debounce timer, full bidirectional `14-bit NRPN` (`CC 99/98/6/38`) decoupled from `RPN`, `TAKEOVER` (`JUMP` vs `JOIN`), `GLOBAL > AUTOSAVE` (`MENU > SYSTEM > AUTOSAVE`), `MANUAL` live panel snapshot, and `Quick Recall 1–4`.
- **`CC1` Mod Wheel**, `CC5` Glide, `CC7` Level, `CC10` Pan, `CC11` Expression, `CC16..19` / `CC80..83` `MIDI KNOBS` (`MENU > MIDI > MIDI KNOBS`), `CC56..63` Universal Hardware Macros `1..8`, `CC64` Sustain, `CC66` Sostenuto, `CC71` Resonance, `CC72` Release, `CC73` Attack, `CC74` Cutoff/Brightness (or MPE Slide), `CC75` Decay, `CC85..88` `XYZ PAD` (`X`, `Y`, `Z`, `HOLD`), `CC89..90` Arp Snapshot Recall/Save, `CC91` Reverb, `CC93` Chorus, `CC94` Delay, `CC120`/`121`/`123` Panic/Reset All, Polyphonic Key Pressure (`0xA0`), Channel Aftertouch (`0xD0`), `14-bit NRPN` (`CC 99/98/6/38`), and `CC 0/32 + 0xC0` Bank/Program Change.

---

## 6. Consolidated 73 Flagship-First Synthesis Engines Across 8 Families (`NENGINES = 97` w/ Alias Compatibility) + Dual-Engine `ENG B`

Select any engine via `SAVE > PRESETS`, `HOLD + EDIT`, or the host `< ENG | ENGINE | ENG >` / 72-engine picker (`ENGINE_ORDER` organizes all **73 consolidated Flagship-First engines** across **8 families**, with `ul_engine_resolve_alias()` transparently migrating all 15 consolidated engines from legacy `.f11`/`.f12` projects). See [`ENGINE-SPEC-GUIDE.md`](ENGINE-SPEC-GUIDE.md) and Tutorials 14, 16, 17, 23a–24c for full per-engine details.

### 73-Engine Frontier DSP & Master Audio QC Calibration (`3,473` Factory Presets / `3,540` Slots)
Across all 73 selectable engines (**`3,473` BS.1770-4 Dual-Regime calibrated factory presets** across `3,540` audited slots with **32-char readable long preset names** `UL_PNAME_MAX = 32` + 2-pole stereo DC blocker), core synthesis primitives eliminate upper-octave aliasing, phase-step artifacts, and cross-preset loudness spikes:
- **`PolyBLAMP` (`osc_tri`) & Interpolated `sine_i`:** Sub-sample polynomial antialiasing on triangle waves and high-SFDR interpolated sine phase lookup (`>= 70 dB` SFDR at `C6`).
- **`fm_tanh_adaa1` First-Order ADAA:** Antiderivative anti-aliased `tanh` saturation for clean nonlinear overdrive across VA, bass, and User DSP stages.
- **`4-pt Cubic Hermite` (`hermite4_q15`):** Catmull-Rom cubic interpolation across wavetables, `#12 SAMPLE PRO`, and the `ul_gm_bus` SoundFont PCM engine.
- **`5-Band` Octave-Bandlimited Mipmaps (`fmx_mipmap.h`):** Pre-bandlimited raised-cosine wavetable mipmaps (`H_max = 60, 30, 15, 7, 3`) for `#46 FMX` and `#55 HYPER8`.
- **`2×` Oversampling & `VITALIS` `PADsynth`:** `2×` oversampled stages (`#32 P5 REV4`, `#38 MACRO`, `#56 VA PRO`, `#59 BS-MONO`) plus Gaussian-spread **`PADsynth`** (`VTL_SPCT_PADSNT`) spectral mode inside **`#61 VITALIS`**.

### Family 1 — `VA/PLY`: Classic & WDF Virtual Analog Polysynths / Bass (`15` engines)

| # | Engine | Poly | `EDIT 1` / `EDIT 2` Highlights | Architecture & Character |
| --- | --- | --- | --- | --- |
| **0** | **`ANALOG`** | 32 | `WAVE`, `SUB`, `DETN`, `PWM` / `CUT`, `RES`, `ENV`, `KTR` | Classic dual-osc VA with **48 OSS presets** + live `EDIT > FILTER` Bode plot. |
| **56** | **`VA PRO`** | 16 | `SHAPE`, `OSC2`, `DET/SY`, `SUB/NZ` / `CUT`, `RES`, `DRIVE`, `MODEL` | **Tri-VCO** nonlinear WDF/TPT VA (`3` PolyBLEP/BLAMP VCOs w/ independent `VCO2` shape/link, `VCO3` `-24..+24` st / `SUB-1` / `SUB-2`, simultaneous Pink/White noise, `X-MOD` FM & Ring Mod) + **8 filter models** (`WDF-LAD`, `DIODE`, `K35-SK`, `OB-OTA`, `WDF-LP12`, `COMB`, `FORMNT`, **`ST-MRPH`** 2p/4p TPT `LP->BP->HP->NOTCH`), `VA PRO+` (`GR_VAPRO_PRO`, **4 sub-pages `PG 1..4`**), **36 presets**. |
| **32** | **`P5 REV4`** | 16 | `CUT`, `RES`, `ENV`, `VINT` / `POLY`, `REV`, `REL`, `GLID` | Saadet Prophet-5 Rev 4 at 2× OS: switchable **SSI (Rev 1/2)** & **Curtis (Rev 3/4)** filters, `VINTAGE` drift, Poly-Mod, 4 deep-edit pages (`P5 OSC/FLT/ENV/MOD`), `.syx` import, 32 presets. |
| **48** | **`P600`** | 8 | `A WAV`, `A FRQ`, `B WAV`, `B FRQ` / `CUT`, `RES`, `MIX`, `FENV` | Guru-600 1.5 Prophet-600: dual CEM3340 + Curtis CEM3372 ladder with **12 dB / 24 dB slope switch** (`SLOPE` on `EXTRAS 2`), **secondary `PM D2` Poly-Mod targets** (`OFF`, `RES`, `OSC B`, `NOISE`, `RES+B`, `ALL`), `LFO B`, `HPF`/`SUB`/`NOIS`, 8 pages, **255 factory slots**, Sequential/GliGli `.syx` I/O. |
| **24** | **`PROPHET`** | 16 | `A`, `B`, `B FRQ`, `MIX` / `CUT`, `RES`, `PMOD`, `PW` | Dual-oscillator polysynth with Poly-Mod, hard sync, and Curtis 4-pole ladder. |
| **44** | **`RODEO`** | 32 | `O1 SHP`, `O2 SHP`, `DTN/SY`, `XMOD` / `CUT`, `RES`, `ENV`, `FMOD` | Stallion OB-Xa/OB-8 dual-VCO Hard Sync/X-Mod + 6-mode Simper SVF w/ self-oscillation, 32+ presets. |
| **45** | **`MARE`** | 16 | `VCO1`, `VCO2..4`, `DETUN`, `NOIS` / `CUT`, `RES`, `FMOD`, `MODE` | Stallion Matriarch 4-VCO + dual stereo TPT ladder (`STER`/`PARA`/`SERI`/`SPLT`), paraphonic chords, 32 presets. |
| **26** | **`JUNO`** | 16 | `WAVE`, `PW`, `SUB`, `NOIS` / `CUT`, `RES`, `KEY`, `HPF` | Juno-106 DCO + sub + calibrated Hz self-oscillating IR3109 OTA ladder + HPF, VCA `ENV/GATE`, VCF `INV`, `LFO Delay`, and dual-BBD stereo Chorus `I / II / I+II`. |
| **41** | **`SEM`** | 32 | `OSC1`, `OSC2`, `DTN`, `MIX` / `CUT`, `RES`, `STATE`, `VINT` | Caravel Oberheim SEM 2-BLEP osc + continuous `STATE` (`LP ↔ Notch ↔ HP`) SVF. |
| **42** | **`HADES`** | 32 | `WAVE`, `PW`, `SUB1`, `SUB2` / `CUT`, `RES`, `DRV`, `BODY` | Caravel Dreadbox Hades with `-1`/`-2` oct phase-divider subs, 3-pole 18 dB/oct LP, `120 Hz` `BODY` shelf. |
| **18** | **`CS80`** | 16 | `I`, `II`, `II FT`, `MIX` / `HPF`, `LPF`, `RES`, `RING` | Dual-channel Yamaha CS-80 style synth with series HPF+LPF and ring mod. |
| **28** | **`ACID`** | 1 | `CUT`, `RESO`, `ENV`, `DEC` / `ACC`, `WAVE`, `DRV`, `SLD` | Dedicated monophonic TB-303 bassline with diode ladder, accent, drive & slide. |
| **59** | **`BS-MONO`** | 8 | `WAVE`, `DET/O2`, `SUB`, `FLT FM` / `CUT`, `RES`, `ACID/OD`, `LFO GRD` | ![Engine #59 BS-MONO](images/fw_bsmono.png) Mono/Paraphonic Bass & Acid synth: dual PolyBLEP/BLAMP DCOs (`Tri->Saw->Pulse->PWM`, detune, intervals, hard sync), **K-WASUB** sub-osc (`OFF`, `-1`/`-2` oct `SIN`/`TRI`/`PLS`/`SAW`), audio-rate `FLT FM`, 12/24 dB OTA & Diode ladder w/ analog overdrive, tempo-synced `LFO GRD` wobble (`1/1..1/32`, triplet/dotted), 24 presets. |
| **20** | **`SUPER`** | 32 | `SUPR`, `SDTN`, `MIX`, `DRFT` / `SUB`, `CUT`, `RES`, `FTYP` | 7-saw JP-style superwave with sub and multi-mode filter. |
| **6** | **`TRIO`** | 32 | `WAVE`, `DTN`, `CHRD`, `SUB` / `CUT`, `RES`, `ENV`, `DRV` | Triple-oscillator unison chord & lead engine. |

### Family 2 — `FM/ORG`: FM, Phase-Distortion & Organ (`7` engines)

| # | Engine | Poly | `EDIT 1` / `EDIT 2` Highlights | Architecture & Character |
| --- | --- | --- | --- | --- |
| **12** | **`FM6`** | 16 | `ALG`, `FDBK`, `MOD`, `BRIG` / `ATK`, `DEC`, `RATE`, `SLOT` | DX7-compatible 6-op FM (`msfa`) with 109+ voices (incl. FuMi-1 Japanese & ZEN-1), `.syx` import, `OPERATOR`/`ALL OPS` heatmap. |
| **46** | **`FMX`** | 16 | `ALG`, `FDBK`, `RATIO`, `MOD` / `TONE`, `DEC`, `SHP`, `MIX` | Stallion 6-op multi-wave (`10` waves) `PM`/`FM`/`RING` across 40 algorithms, 32+ presets. |
| **55** | **`HYPER8`** | 16 | `MORPH`, `MOD`, `FB`, `PW/PD` / `E.LVL`, `E.TIM`, `DTN`, `KERN` | **`HYPER8 v2` (`float32` + `2×` OS + `HIIR`):** 8-op (`PM`/`FM`/`PW`/`SYNC`/`PD1..3`), **`96` band-limited waveforms**, `32` algorithms + `8`-slot continuous `MORPH` + `8×8` Custom Matrix, **`ADAA2` self-FB + `K-FOLD`/`K-HYPR`**, **Dual Voice Filter (`FLT1` `12` modes incl. `COMB+`/`FORMANT_VOW`/`MORPH_LP_HP` + `FLT2` ZDF `24 dB` Ladder w/ `ADAA2` drive in `SERIES`/`PARALLEL`/`FLT1 ONLY`/`SPLIT`)**, **`13` per-voice `DAHDSR` envelopes** (`8` op + `5` group w/ `Delay`, `Hold`, `Loop`, `Quantize`), **`3` per-voice LFOs incl. `STEP8` Step-LFO**, **`48` presets**. See [Tutorials 19a–19d](tutorials/19a-hyper8-foundations.md). |
| **31** | **`TONE`** | 32 | `ALG`, `C`, `A`, `B` / `A LEV`, `B LEV`, `FDBK`, `MIX` | Clean 3-op FM with macro carrier/modulator ratio & feedback controls. |
| **27** | **`CZ`** | 32 | `TONE`, `DCW`, `W.TIM`, `DTN` / `A.TIM`, `LINE`, `MOD`, `VIB` | Casio CZ-101 / uPD933 phase distortion with dual lines & ring/noise mod. |
| **2** | **`PHASE`** | 32 | `SHP`, `MOD`, `DETN`, `SUB` / `CUT`, `RES`, `ENV`, `DRV` | Resonant phase-shaped waveform synthesizer. |
| **7** | **`WHEEL`** | 32 | `REG`, `SUB`, `BODY`, `TOP` / `PERC`, `CLICK`, `DRV`, `ROTR` | **OrganVave B3 Tonewheel Organ:** **32 authentic 9-drawbar B3 registrations** (`16' 5 1/3' 8' 4' 2 2/3' 2' 1 3/5' 1 1/3' 1'`), `3 dB`-per-step Q15 drawbar gains, staggered multi-contact key-click, **9-stage Scanner Chorus/Vibrato (`V1..V3`, `C1..C3`)**, and **dual-rotor Leslie Horn/Drum crossover + stereo Doppler/AM simulation**, 32 B3 presets. |

### Family 3 — `WT/VEC`: Wavetable, Hybrid, Vector, Additive & Strings (`15` engines)

| # | Engine | Poly | `EDIT 1` / `EDIT 2` Highlights | Architecture & Character |
| --- | --- | --- | --- | --- |
| **29** | **`WAVE`** | 32 | `TABL`, `POS`, `DTN`, `SUB` / `CUT`, `RES`, `DRV`, `KTR` | Super-`WAVE` PPG+: 32 open-source wavetables (`8` legacy + `8` procedural PPG + `16` Surge XT), `SMOOTH`/`PPG STEP`/`ZC-MORPH`/`UPPER+SUB`, 5 spectral warps, `PPG-24dB`/`DIODE` filters, **`WAVE+`** 3D waterfall + **`WaveDraw` (32-pt)** & **`SpecDraw` (16-harm)** touchscreen editors, 61 presets. |
| **49** | **`DWAVE`** | 32 | `TBL`, `POS`, `BEND`, `SYNC` / `STEPS`, `DTN`, `CUT`, `RES` | DUELL band-limited harmonic wavetable synth: 26 tables + `USR1..USR3` + **192 extended `/data/wavetables/` `.wt`/`.wav` slots**, phase warp, PolyBLEP sync, SVF. |
| **53** | **`SURGE`** | 16 | `MODE`, `SHAPE`, `SUB`, `UNIS` / `CUT`, `RES`, `DRIVE`, `FLT` | Surge XT hybrid synth (`CLAS`, `MODRN`, `WINDW`, `ALIAS`, `FM3`, `WTBL`) + Simper ZDF SVF + **120 built-in presets**. |
| **61** | **`VITALIS`** | 16 | `FRAME`, `SPCT M`, `SPCT %`, `WARP M` / `WARP %`, `UNISON`, `CUT`, `RES` | ![Engine #61 VITALIS Dual-Warp](images/vitalis_dual_480.png) Clean-room **Spectral Warping Wavetable Synthesizer** (inspired by Vital): 8 built-in + `USR1..USR4` editable wavetable banks × 8 frames × 64 harmonics, **256-point Real IFFT**, **9 Spectral Morphs** (incl. **`PADsynth`** `VTL_SPCT_PADSNT`), **9 Time/Osc Warps + Dual-Warp (`WARP B` + `CUBIC` smooth + `A>B`/`B>A` chain)**, audio-rate `FM_OSC`/`RM_OSC`, `1..8` unison, ZDF SVF, and interactive `EDIT > VITALIS` (`480×360` `Wave Lines`, `32/64`-bar `Harmonic Editor` & `Audio → WT`), 24 presets. |
| **47** | **`HYBRID`** | 16 | `O1`, `O2`, `O3`, `MIX` / `FLT1`, `FLT2`, `RES`, `MOD` | Stallion 3-oscillator × 10 modes + dual filter + 16-slot matrix + 4 macros, 32 presets. |
| **17** | **`WSEQ`** | 32 | `SEQ`, `RATE`, `XFADE`, `LOOP` / `START`, `PITCH`, `CUT`, `RES` | Crossfading multi-step wave sequencer. |
| **22** | **`VECTOR`** | 32 | `A`, `B`, `C`, `D` / `X`, `Y`, `MOVE`, `CUT` | 4-wave vector synthesis with `X`/`Y` orbit modulation. |
| **57** | **`SEEDS`** | 16 | `MORPH`, `TOPO`, `SCATTR`, `DUST` / `TONE`, `RES`, `FEEDB`, `WAVE` | 4-seed (`S0..S3`) `A -> B -> C -> D` waypoint morph synth across `ADD`/`RM`/`FM`/`HYBRD` topologies, `SCATTR`, `DUST` sparkle, ZDF SVF, DC-blocked `FEEDB`, 4 waves (`SINE`/`TRI`/`SSAW`/`HARM`), 24 presets. |
| **15** | **`VPS`** | 32 | `D`, `V`, `VENV`, `OSC2` / `CUT`, `RES`, `DTN`, `SUB` | Vector phase-shaping oscillator with shape envelope & sub. |
| **21** | **`TERRAIN`** | 32 | `TERR`, `RAD`, `X`, `Y` / `ORB`, `DRIFT`, `CUT`, `RES` | 2D wave-terrain orbital surface scanner. |
| **16** | **`STRINGS`** | 32 | `16'`, `8'`, `4'`, `ENS` / `CUT`, `RATE`, `SHP`, `RES` | Divide-down analog string machine + ensemble chorus. |
| **43** | **`ENSEMB`** | 16 | `REG`, `MORPH`, `TONE`, `DRIFT` / `ENS`, `RATE`, `TEXT`, `MIX` | Caravel String/Choir/Dark morph + 6-tap stereo ensemble. |
| **33** | **`ADDTV`** | 32 | `SPCT`, `TILT`, `DECY`, `STRC` / `CUT`, `RES`, `DRV`, `SUB` | Quantum 8-partial additive synth with per-partial decay & inharmonic stretch. |
| **23** | **`SID`** | 12 | `WAVE`, `PW`, `MOD`, `RATIO` / `MODE`, `CUT`, `RES`, `MODEL` | reSID 6581/8580 chiptune voice with combined waves, ring/sync & SID filter. |
| **3** | **`LOFI`** | 32 | `WAVE`, `BITS`, `SR`, `MOD` / `CUT`, `RES`, `ENV`, `DRV` | Lo-fi 8-bit wavetables with sample-rate & bit-depth grit. |

### Family 4 — `MI/PHY`: Mutable Instruments & Physical Modeling (`11` engines)

| # | Engine | Poly | `EDIT 1` / `EDIT 2` Highlights | Architecture & Character |
| --- | --- | --- | --- | --- |
| **35** | **`PRISM`** | 8–12 | `MODL`, `HARM`, `TIMB`, `MRPH` / `AUX`, `ENV`, `LPG`, `SUB` | Complete **24-model Mutable Instruments Plaits** + `EDIT > PLAITS+` deep design, 24+2 presets. |
| **38** | **`MACRO`** | 12 | `SHAP`, `TIMB`, `COLR`, `ENV` / `CUT`, `RES`, `DRV`, `SUB` | Complete **48-shape Mutable Instruments Braids** at 2× OS + `EDIT > BRAIDS+` deep design, 24+2 presets. |
| **36** | **`ELEM`** | 8 | `MODL`, `STRC`, `BRIT`, `DAMP` / `POS`, `ACC`, `BOW`, `EXC` | **MI Elements** physical exciters (`BOUNC`/`PICK`/`BOW`/`BLOW`) + 8-voice Ominous Voice. |
| **37** | **`RINGS`** | 4 | `MODL`, `STRC`, `BRIT`, `DAMP` / `POS`, `POLY`, `ODD`, `GAIN` | **MI Rings** 6-mode resonator (`MODAL`, `SYMP`, `STRNG`, `FM`, `SYMPQ`, `STRRV`) + Dattorro reverb. |
| **39** | **`BEADS`** | 8 | `BANK`, `WAVE`, `GRN`, `DENS` / `SIZE`, `QUAL`, `CUT`, `VERB` | **MI Beads** 12-bank wavetable granular synth across 4 bit qualities + stereo reverb. |
| **25** | **`PLAITS`** | 12 | `MODEL`, `HARM`, `TIMB`, `MORPH` / `AUX`, `TONE`, `LPG`, `VEL` | Fast 4-model fixed-point Plaits (`PL:LIT`). |
| **9** | **`PHYS`** | 6 | `MODL`, `DAMP`, `POS`, `BRIG` / `SYMP`, `BODY`, `TONE`, `VEL` | DaisySP / Rings modal, plucked string, membrane & sympathetic strings. |
| **51** | **`PHYS 2`** | 8 | `MODEL`, `EXCT`, `DISP`, `POS` / `DAMP`, `TIMB`, `BODY`, `SYMP` | 5 waveguide & physical models (`STRBOW`, `AIRJET`, `PLUCK+`, `BARBEL`, Helmholtz **`OCARNA`** vessel flute w/ edge-tone chiff & dual chamber) + acoustic `BODY` & `SYMP`, **32 presets** (incl. `6` Ocarina presets: `ALTO C OC`, `SOPRNO OC`, `BASS C OC`, `PRECOLUMB`, `DBL OCARN`, `FAIRYWIND`). |
| **58** | **`FRODHES`** | 16 | `MODEL`, `HARD`, `BELL`, `DECAY` / `TRM RT`, `TRM DP`, `TONE`, `DRIVE` | ![Engine #58 FRODHES](images/fw_frodhes.png) Clean-room **Physical-Modeling Electric Piano & Tuned Mallet** (`MK1 TINE`, `DYNO`, `WURLI`, `VIBES`, `MARIMBA`): velocity-dependent Hertzian hammer exciter, asymmetric 4-mode complex-phasor modal resonator, magnetic/electrostatic pickup bark, key-tracked ZDF tone filter, and stereo suitcase tremolo/autopan, 24 presets. |
| **62** | **`FAUNA`** | 16 | `SPECIES`, `PLAY`, `EXCIT`, `TENSION` / `TRACHEA`, `RATE`, `SPREAD`, `DAMP` | ![Engine #62 FAUNA Bioacoustic Physical Modeling](images/fw_fauna.png) Clean-room **Bioacoustic Animal Physical Modeling** across **16 species** (`SONGBIRD`, `CICADA`, `CRICKET`, `TREEFROG`, `BULLFROG`, `WOLF HWL`, `GROWL`, `CETACEAN`, `AYAYMAMA`, `OWL HOOT`, `BARN OWL`, `LION ROAR`, `BELLOW`, `BOVINE MOO`, `CANID BARK`, `BEE BUZZ`) with `TUNED` / `BIO-CALL` modes, tracheal waveguide, dual formant resonator & **32 curated presets**. |
| **66** | **`SCANNED`** | 16 | `TOPO`, `STIFF`, `DAMP`, `EXCITE` / `SCAN-RT`, `CENTER`, `SPREAD`, `BODY` | ![Engine #66 SCANNED Membrane](images/fw_scanned.png) **Scanned Synthesis (`64`-Node 2D Mass-Spring Membrane):** Real-time modal/membrane simulation across 5 topologies (`RING`, `SHEET`, `PIPE`, `BAR`, `DRUM`), direct touchscreen **touch-to-pluck** excitation, 64-mass scanner oscilloscope, `ADAA2` body drive & **24 curated presets**. |

### Family 5 — `SMP/VX`: Samples, Granular, Vocal, Drone, Noise & User DSP (`16` engines)

| # | Engine | Poly | `EDIT 1` / `EDIT 2` Highlights | Architecture & Character |
| --- | --- | --- | --- | --- |
| **4** | **`SAMPLE`** | 32 | `SET`, `TUNE`, `BITS`, `LOOP` / `CUT`, `RES`, `DRV`, `WID` | **`SAMPLE PRO`:** 4-pt Cubic Hermite (Catmull-Rom) interpolation, TSVF multimode filter (`LP`/`BP`/`HP`), 64-sample raised-cosine loop crossfade, stereo `WID`, `USR1..3` + `SF2/Z` slot, native SoundFont 2.04 (`.sf2` `RIFF 'sfbk'`) & `.sfz` parser, **`64` curated presets** (`0..11` built-in + `12..63` acoustic/orchestral/sound-design), and 2nd Open-Source `CC0 1.0` SoundFont Data Pack (`felucca_unleashed-soundfont_pack.zip`: `19` `.sf2` + `3` `.sfz` banks under `/data/soundfonts/` & `/data/samples/`) w/ graceful built-in CC0 fallback. |
| **14** | **`ADPCM`** | 32 | `WAVE`, `NOIS`, `SR`, `ECHO` / `EDL`, `EFB`, `FIR`, `EVOL` | SNES SPC700-style 32 kHz 4-bit BRR Gaussian interpolator + 8-tap FIR echo. |
| **13** | **`SLICE`** | 32 | `SRC`, `MODE`, `STRT`, `TRNS` / `CUT`, `RES`, `LOOP`, `REV` | Beat/transient slicer (`BREAK`, `PIANO`, `USR1..3`) with `AUTO`/`MAN`/`REV`/`LOOP` & `EDIT > SLICES`. |
| **8** | **`GRAIN`** | 8 | `SRC`, `POS`, `SIZE`, `DENS` / `SPRY`, `TONE`, `SHIM`, `BLUR` | 24-grain sample cloud synthesizer. |
| **30** | **`STRETCH`** | 8 | `SRC`, `POS`, `STRCH`, `SMEAR` / `TONE`, `SUB`, `SHIM`, `BLUR` | Real-time 4096-point PaulStretch FFT spectral time-stretcher. |
| **50** | **`GRNSM`** | 32 | `MODE`, `SRC`, `START`, `SIZE` / `DENS`, `CUT`, `RES`, `FBK` | 8-mode Sample / `SCAN` / `CLOUD` / `HIT` / `FREEZE` / `SPLAT` / `STRTCH` / `LIVEIN` (`ain1`) across ROM banks, `USR1..USR4` `.wav`, and **clean-room `.sfz` (`SFZ1`) multi-sampling up to 32 key/velocity zones** (`4 MiB` `.pool`), 18 presets. |
| **5** | **`VOICE`** | 16 | `VOWL`, `FRMT`, `GLOT`, `BRTH` / `CUT`, `RES`, `VIB`, `DRV` | Calibrated 3-formant vocal synthesizer. |
| **52** | **`VOX PRO`** | 16 | `TRCT`, `VOWL`, `GLDE`, `CONS` / `NASL`, `GRWL`, `CHOR`, `BRTH` | **`VOX PRO v2` (`float32`):** Pitch-synchronous FOF + 5-formant vocal tract synthesizer across **11 vocal tracts** (`SOPRAN..SPECTR`), **`AUTO-SATB` / `SATB+OCT` polyphonic choral staging**, **5 physiological vocal registers** (`AUTO`, `CHEST`, `MIXED`, `HEAD`, `FALSETTO`, `FRY`), **7 consonant onset articulations (`VOT` + burst/frication + F2/F3 locus glide)**, **7 diphthong vowel morphs**, **onset & release melismas**, humanize, and **`74` curated presets**. |
| **54** | **`VOX SING`** | 12 | `MODE`, `TRCT`, `RATE`, `CHOR` / `CONS`, `NASL`, `BRTH`, `GLDE` | 12-voice Bilingual ES/EN Text-to-Singing synthesizer (`<= 60` chars, `14` EN/ES `data_pack/text/*.txt` presets + in-device editor). |
| **19** | **`DRONE`** | 8 | `SPREAD`, `COUPLE`, `TOPO`, `CHAR` / `DRIFT`, `TONE`, `BEAT`, `HOLD` | **`8`-voice polyphonic** per-voice coupled 4-oscillator network (`drone_pt_t` per voice) + Caravel `CELL` modes (`PAIRS`, `CHAIN`, `RING`, `CELLPR`, `CELLCH`, `CELLRG`), binaural `BEAT`, dynamic polyphony gain scaling & `HOLD`, 20 presets. |
| **60** | **`GRIMM`** | 12 | `DARKNS`, `DETUNE`, `GHOST`, `DUST` / `TONE`, `WOW/FL`, `CAVERN`, `MODE` | ![Engine #60 GRIMM](images/fw_grimm.png) Clean-room **Dark Ambient, Dungeon Synth & Deathdream** engine (`ABYSS`, `CRYPT`, `DREAM`, `CHOIR`): twin detuned dark oscillators + sub-octave shadow + thermal drift, 3-band spectral ghost-choir formants (`OO -> OH -> AH -> AE -> EE`), tape hiss/vinyl dust generator, slow wow/flutter tape saturator, and 4-line cavernous Hadamard FDN stereo tail, 24 presets. |
| **11** | **`NOISE`** | 32 | `TYPE`, `COLR`, `SWP`, `RES` / `CUT`, `MOD`, `ENV`, `DRV` | Filtered pink/white/metallic noise & sweep generator. |
| **63** | **`USER DSP`** | 32 | `ALGO`, `SHAPE`, `MOD`, `SUB` / `CUT`, `RES`, `DRIVE`, `TONE` | ![Engine #63 USER DSP](images/userdsp_480.png) Clean-room **Programmable Micro-DSP Synthesizer**: 8 built-in topologies (`VA-FOLD`, `PM-BELL`, `SUPR-WT`, `PHAS-PD`, `FORMNT`, `ADD-TLT`, `RING-FM`, `NOISRES`), ZDF SVF + `tanh` drive, `ED_CRV op 124`, 16 presets, and unified **`UserDspWasm` (`wasm3` v0.5.0) 3-ABI** pipeline across core, DAW, and Android for **Extended Felucca (`fl_dsp_*`)**, **Plugdata (`hvcc`)**, and **Faust (`.dsp` → `.wasm`)**. |
| **64** | **`NOISE PRO`** | 32 | `ALGO`, `COLOR`, `DENS`, `CUT` / `RES`, `TRK`, `TURB`, `SPACE` | ![Engine #64 NOISE PRO](images/fw_noisepro.png) Clean-room **Procedural Noise Synthesizer**: **8 algorithms** (`VELVET` decorrelated ternary impulses, `PERLIN` fBm turbulence + dual sweeping ZDF resonators, `WDF-NZ` wave-digital pink/red/violet/tube noise, `RESO-3` 3-band modal Foley bank, `SHPRD` Shepard tonal noise, `CRACKL`, `BITGLCH`, `DUST3D`) across **64 curated presets** (incl. atmospheric wind/storm/stream textures). |
| **65** | **`PULSAR`** | 16 | `MODE`, `DUTY`, `FORMANT`, `SHAPE` / `MASK`, `JITTER`, `SPREAD`, `DRIVE` | ![Engine #65 PULSAR](images/fw_pulsar.png) **Pulsar / FOF / VOSIM Synthesis:** Formant-modulated pulsar trains with 16-step `MASK` burst patterns, jitter, stereo formant spread & `ADAA2` drive across 5 pulse shapes (`SINE`, `GAUSS`, `DUAL-F`, `VOSIM`, `GLOTT`), **40 curated presets**. |
| **67** | **`NEURAL`** | 16 | `MODEL`, `MORPH`, `RESO`, `NOISE` / `BRIGHT`, `DRIVE`, `HEX-MIX`, `STEREO` | ![Engine #67 NEURAL](images/fw_neural.png) **Real-Time Neural DDSP & Timbre Waveshaper (`RTNeural::ModelT` + On-Device Latent Bridge):** Harmonic DDSP + `RTNeural` static MLP waveshaper synced with Android's on-device **GPU/CPU latent morph vector (`L0..L3`)** (hardware NPU inactive by default under `GPL-3.0-only`) across 8 instrument models, **24 curated presets**. |

### Family 6 — `DRUMS`: Drums & Percussion (`3` engines)

| # | Engine | Poly | `EDIT 1` / `EDIT 2` Highlights | Architecture & Character |
| --- | --- | --- | --- | --- |
| **10** | **`DRUM`** | 8 | `KIT`, `TUNE`, `TONE`, `DECY` / `SNAP`, `ACC`, `KICK`, `DRV` | ![Engine #10 DRUM AFROPR](images/fw_drum_afropr.png) **58 8-lane GM kits** incl. **`AFROPR`** (8-lane Afro-Peruvian physical-acoustic kit: `CAJON`, `BORDO`, `QUIJG`, `QUIJR`, `CAJIT`, `CHECO`, `CAMPA`, `ZAPAT` for *Festejo*, *Landó*, and *Marinera*), `LANES 1..2`, `LANE MIX`, & `KIT USR`. |
| **34** | **`DRUM-X`** | 8 | `MRPH`, `TUNE`, `TONE`, `DECY` / `NOIS`, `FM`, `FOLD`, `DRV` | Quantum Microtonic-style 8-lane A↔B morphable drum synth + GW-1 Trap models, 12 kits. |
| **40** | **`HEX`** | 8 | `KIT`, `TUNE`, `DECY`, `CUT` / `RES`, `DRV`, `CRSH`, `SNAP` | 8-lane digital drum synthesizer built on Erica Synths LXR-02 open-source voice DSP, 5 kits, 8 presets. |

### Frontier, Bio-Biome, Physical & Spectral/Experimental Engines (`#68..#87`, incl. Family 8)

| # | Engine | Family | `EDIT 1` / `EDIT 2` Highlights | Architecture & Character |
| --- | --- | --- | --- | --- |
| **68** | **`MOSAIC v2`** | `Hybrid & WT` | `CORPUS`, `CENT X`, `PITCH Y`, `ATOM LEN` / `DENSITY`, `K-NN RAD`, `P-LOCK`, `SPREAD` | `64`-atom corpus concatenative granular synth (`11` corpora incl. `LIVE AIN` & `USR1..4`), `32` presets. |
| **69** | **`ATTRACTOR`** | `FM / Chaos` | `SYSTEM`, `CHAOS`, `COUPLE`, `BIFURC` / `DAMP`, `SYNC`, `SPREAD`, `DRIVE` | Audio-rate RK2 Lorenz/Chua/Rossler/Halvorsen ODEs + `CA-R110` & Gray-Scott, `24` presets. |
| **70** | **`SPECTRA`** | `Hybrid & WT` | `MODEL`, `FORMANT`, `STRETCH`, `ODD/EVN` / `SMEAR`, `NOISE`, `TRANSNT`, `SPREAD` | `32`-partial sinusoidal + 4-band Bark residual noise + onset transient SMS, `30` presets. |
| **71** | **`TZFM-LPG`** | `FM / Chaos` | `RATIO`, `DETUNE`, `FM IDX`, `MORPH` / `FOLD`, `ASYM`, `LPG MOD`, `VACTROL` | West Coast Through-Zero PM + Bessel Wavefolder + Vactrol LPG (`PING`/`LPF`/`BOTH`), `24` presets. |
| **72** | **`WIND-BOW`** | `Phys / Keys` | `MODEL`, `PRESS`, `BORE`, `POS` / `DISP`, `TONE`, `BODY`, `TURB` | Coupled conical/cylindrical bore jet-flute, single-reed & Helmholtz bowed string (incl. Andean Quena/Siku/Tarka), `40` presets. |
| **73** | **`TEXTURA`** | `Bio / Perc` | `BIOME`, `DENS`, `TONETRK`, `ATMOS` / `BODY`, `RESO`, `MOTION`, `SPREAD` | Procedural multi-layer nature & environmental biome synth (weather, thunder, alpine wind, oceans), `44` presets. |
| **74** | **`BRASS-LIP`** | `Phys / Keys` | `PRESSURE`, `LIP TENS`, `BORE SHP`, `BELL FLR` / `MUTE`, `BREATH`, `OVERBLOW`, `HALL W` | Bidirectional lip-reed pressure ODE + conical brass bell flare waveguide, `34` presets. |
| **75** | **`SUBHARM`** | `Spectral / Exp` | `SUB MIX`, `DIV SET`, `FORMNT 1`, `FORMNT 2` / `RESO`, `WAVEFORM`, `DRIVE`, `SPREAD` | Mixtur-Trautonium & Subharmonicon 4-subharmonic undertone engine, `26` presets. |
| **76** | **`GENDYN`** | `Spectral / Exp` | `SEGMENTS`, `DIST`, `TIME STEP`, `AMP STEP` / `BARRIER`, `PITCH LK`, `CUTOFF`, `STEREO W` | Iannis Xenakis Dynamic Stochastic Synthesis w/ barrier random walks, `26` presets. |
| **77** | **`CHEBYSHEV`** | `FM / Chaos` | `BANK`, `MORPH`, `DRIVE`, `ODD/EVEN` / `TILT`, `ENV->DRV`, `DETUNE`, `STEREO W` | Le Brun Chebyshev $T_n(x)$ bandlimited polynomial shaper up to order 12, `26` presets. |
| **78** | **`GLISSON`** | `Spectral / Exp` | `DENSITY`, `GRAIN MS`, `GLIDEAMT`, `SPREAD` / `TIMBRE`, `DIR`, `FREEZE`, `STEREO` | Curtis Roads microsound frequency-swept glisson grain clouds, `26` presets. |
| **79** | **`LPC-BEND`** | `Gran / Vocal` | `WORD/PHN`, `SPEED`, `BEND`, `FORMANT` / `UNVOICED`, `BUZZ SHP`, `BITGLITCH`, `SPACE W` | Linear Predictive Coding vocal formant filter bank w/ bent excitation, `30` presets. |
| **80** | **`BYTEBEAT`** | `Spectral / Exp` | `FORMULA`, `RATE/DIV`, `BITMASK`, `PARAM A` / `PARAM B`, `FILTER`, `CRUSH/LP`, `STEREO W` | Antialiased integer bitwise algorithmic synthesis & Sierpinski harmonics, `26` presets. |
| **81** | **`PHASE-VOC v2`** | `Spectral / Exp` | `SOURCE`, `FREEZE`, `BLUR`, `FORMANT` / `PITCH/BIN`, `ROBOTIZE`, `SPECTILT`, `STEREO W` | 128-pt real FFT Phase Vocoder analysis-resynthesis freeze, sidechain morph & smooth Note 2+ handoff, `33` presets. |
| **82** | **`PLATE-2D`** | `Phys / Keys` | `MATERIAL`, `STIFFNESS`, `DAMPING`, `STRIKE POS` / `MALLET HRD`, `INHARMON`, `PICKUP`, `STEREO W` | ![Engine #82 PLATE-2D](images/fw_plate2d.png) Bilinear 2D FDTD Kirchhoff plate resonator (**`10` physical materials** incl. **`WOODBX` Peruvian Cajon** & **`RATTLE` Quijada de Mula** + `do_fade` click-free voice-steal handoff, linked w/ `XYZ 3D`), **`46` presets** (incl. Pre-Columbian & Afro-Peruvian percussion presets). |
| **83** | **`WAVELET`** | `Spectral / Exp` | `MOTHER`, `SCALE TILT`, `DETAIL`, `THRESHOLD` / `MORPH`, `TRANSIENT`, `PITCH/OCT`, `STEREO W` | 6-level Haar & Daubechies-4 discrete wavelet packet synthesis, `26` presets. |
| **84** | **`RAVE-AI v2`** | `Mod / AI / WASM` | `MODEL`, `LATENT X`, `LATENT Y`, `DIFFUSION` / `HARMONIC`, `NOISE EXC`, `FORMANT`, `STEREO W` | Neural Variational Timbre Space w/ lock-free 16-D `LiteRT` latent injection & live `ul_trk_sc_ring` sidechain timbre transfer, `32` presets. |
| **85** | **`TAPE-TRON`** | `Gran / Vocal` | `BANK`, `WOW/FLT`, `SAG`, `SAT` / `HEAD`, `START`, `TAPE STOP`, `STEREO W` | ![Engine #85 TAPE-TRON](images/fw_tapetron.png) Virtual analog dual-bank tape loop sampler w/ capstan wow, flutter & `TAPE MOT`, `32` presets. |
| **86** | **`COLLIDE-NL`** | `Phys / Keys` | `TOPOLOGY`, `MASS`, `STIFFNESS`, `NL SPRING` / `COLLISION`, `DAMPING`, `SC EXCITE`, `STEREO W` | ![Engine #86 COLLIDE-NL](images/fw_collide_nl.png) Nonlinear 2D multi-body collision & signed-SAV Duffing physics (**`7` topologies incl. `STK-SLP`**) + `ul_trk_sc_ring` sidechain exciter, click-free voice-steal handoff, **`37` presets**. |
| **87** | **`SWARM-3D`** | `Spectral / Exp` | `SWARM N`, `ORBIT SPD`, `ELEVATION`, `SPREAD` / `DOPPLER`, `AIR ABS`, `DISTANCE`, `BINAURAL` | ![Engine #87 SWARM-3D](images/fw_swarm3d.png) Binaural HRTF spherical spatial swarm w/ Doppler, air absorption & movable virtual mics (incl. cosmic/wind spatial clouds), `40` presets. |

### True Dual-Engine Per-Voice (`EDIT > DUAL ENG` & `DUAL MOD`)
Pair *any* of the 73 selectable engines (`ENG A`) with a polyphonic secondary engine (`ENG B`: `VA`, `WTBL`, `FM2`, `PLCK`, `PRSM`, `SAWS`, `NOIS`) per voice across **5 sample-accurate 44.1 kHz topologies**: `LYR` (parallel layer), `FLTFM` (`ENG B ->` Twin Filter audio-rate cutoff FM), `XFM` (32-sample fractional Through-Zero PM), `WRPS` (MI Warps wavefolder/diode ring/window comparator), and `VLKY` (velocity/key pitch crossfade).

---

## 7. Preset Library, Zero `"INIT"` Default Policy, Search, `Compare A/B` & 1-Tap Reset

![SAVE PRESETS 13-Row Browser](images/fw_save_presets.png)

- **`3,473` Calibrated Factory Presets (`3,540` Audited Slots) + Up to `3,563` Surge XT Presets + `19` CC0 `.sf2` SoundFont Banks + `1,097` `.wt` Wavetables:** Factory presets feature **32-char readable long names (`UL_PNAME_MAX = 32`)** and user presets support **24-char names (`NM_USER_LEN = 24`)**. `SAVE > PRESETS` renders across the full `800×600` HD canvas with `K1` scroll, `K2` engine selector, `K3` Favorite (`FAV`) toggle, `K4` category filter (`ALL`, `FAV`, `BASS`, `LEAD`, `PAD`, `PLUCK`, `KEYS`, `DRUM`, `FX`, `INIT`), and `OCT+` **`SORT: A-Z`** toggle.
- **Audio QC Master Calibration (`test_audio_quality_master_qc --strict`):** All `73` selectable engines (**`3,473` factory presets / `3,540` audited slots**) are individually trimmed and 2-pole DC-blocked (`0` single-note/chord sat, `0` silent engines, `0` NaNs, `0` clipping under `--strict`).
- **Global `PRESET FX` Mode (`MENU > AUDIO > PRESET FX` & `ED_CRV op 88`):** Defaults to **`AUTHENTIC`** (preserving full built-in FX sends on modern flagship engines like `HYPER8 v2`, `VITALIS`, and `SEEDS`, while keeping vintage & drum presets faithful to their hardware dry/wet balance); switchable anytime to **`FULL`** (full preset FX sends across all engines) or **`DRY`** (zero `DLY`/`REV` sends on preset load).
- **Zero Default `"INIT"` Policy (`first_showcase_preset()`):** Clean boot and every engine switch (`set_engine_of`) always load a musical, clip-free showcase preset (`RMS >= 0.04`, peak `< 0.90`). Neutral `"INIT"` slots (`PRESET_INIT_SLOT`) reside strictly in `CAT_INIT` (`LIST = INIT`) or explicit `SAVE > TOOLS > INIT` / `CLEAN INIT`.
- **`SAVE > PRST FIND`:** Dial up to 4 characters (`K1..K4`, `A-Z` / `0-9` / space — try **`U L`** for the `"UL ..."` showcases or **`S X`** for Surge XT showcases) and clear with `OCT-`.
- **Glitch-Free `Compare A/B` (`ED_CRV op 114`), `MANUAL` & `Quick Recall 1–4` (`op 118`):** `Compare A/B` snapshots the current track into slot `A` and toggles seamlessly against `B` edits. **`MANUAL`** snaps the active patch to your live physical/UI knob deck (`param_manual_snapshot`), while **`Quick Recall 1–4`** stores and recalls instant performance snapshots from `Sound Lab` or hardware.
- **1-Tap Factory / Preset Reset (`[ENV] + [HOME]`, host `RST`, `ED_CRV op 116`):**
  - Hardware **`[ENV] + [HOME]`** resets the active page's parameters (`mode 0`) back to the loaded preset's captured baseline (`ul_preset_base_t`).
  - SysEx `op 116` supports `mode 0` (active page reset), `mode 1` (entire active button family reset), `mode 2` (full track reset to captured preset baseline), and `mode 3` (baseline validity check), wrapped in `UNDO_SOUND` (`SAVE` hold restores your prior edits).

---

## 8. Sound Sculpting: Filters, `DRAW FLT`, Envelopes, LFOs (`LORENZ`/`ROSSLER`/`PATH 2D`), `SMAT 40` & `WAYPNTS`

![EDIT FILTER Live Bode Curve](images/fw_edit_filter.png)
![ENV Shaded Envelope](images/fw_env.png)
![LFO 3D Lissajous & Routing](images/fw_lfo.png)
![SAVE WAYPNTS 4-Corner Bilinear Morph](images/fw_save_waypoints.png)
![FLAVOUR & Per-Note Parameter Locks 800x600 LCD](images/fw_flav_lock.png)

- **`EDIT > FILTER`, `VA PRO+` (`PG 1..4`), `DRAW FLT` (`op 121`) & `TWIN FLT` (`19` Modes):** Primary engine filters render with a live interactive Bode curve plus the toggleable **`[DRAW]` 16-Band Drawable Peaking EQ (`DRAW FLT`)**, while `#56 VA PRO` adds `VA PRO+` (`GR_VAPRO_PRO` **4 sub-pages**: `1:WDF` Drive/Bias/Drift, `2:FLT` Bass/Slope, `3:VCO3`, `4:TRIO` `V2 SHP`/`NOISE`/`X-MOD`/`V3 MOD` + Bode & saturation transfer plot). `TWIN FLT` adds a second per-voice filter (`OFF`, `LP`, `BP`, `HP`, `NOTCH`, `LADDR`, `COMB`, `OBX12`, `OBX24`, `K35`, `DIODE`, `ZPLAN`, `COMBB`, `CWARP`, `RWARP`, `TRIPL`, `VOWEL`, `V.LPG`, and 8-pole 48 dB/oct **`8P-48`**) with `SERI`/`PARA` routing and `LINK`.
- **`EDIT > AUDIO FM` (`FolderADAA`):** 44.1 kHz Twin Filter cutoff FM (`OSC`, `SUB`, `TIDES`, `NOISE`) + 6 antiderivative anti-aliased waveshapers (`FOLD`, `ASYM`, `SIN`, `WEST`, `CHEB`, `SOFT`, `GLO + K3`) + Poly Ring Mod.
- **`EDIT > VOICE PRO`:** 16 dynamic per-voice Stereo Panner Maps, `VoiceMod` (`ANLG`, `SPRD`, `HARM`, `CUST`), instant DCA `SNAP`, and Sostenuto (`CC 66`).
- **Envelopes (`ENV`):** Amp `ADSR`, `ENV DEST` (`ESYNC`), **`ENV 2` (`ENV2/LFO2 Pro`)**, `CYCLE` / `CYCLE 2`, loopable 8-node `MSEG`, `Tides2` (`AD`/`AR`/`LOOP`/`AUDIO` kHz `1V/oct`), plus `#55 HYPER8` per-op `DAHDSR` (`Delay`, `Hold`, `STAGE`/`FULL` loop, `Quantize`).
- **LFOs (`LORENZ`/`ROSSLER`/`PATH 2D`) & 40-Slot Super-Matrix (`LFO`):** Dual LFOs (`LFO2 Pro`, `CHAO`, `SHAP`, **`PERLIN`** continuous smooth gradient noise, **`LORENZ`** & **`ROSSLER`** chaotic RK2 attractors, and **`PATH 2D`** 16-node Catmull-Rom XY spline LFO with 8 factory shapes + `LFO DELAY TIME` ramp + `LFO TRIG`), 16-node `SHAPER`, `64-Step LFO`, `KOMPLEX` 4D morph LFO, **`MOD 40` (`SMAT 40`: 40 per-track slots, `117` destinations `0..116` incl. `WSCAN`, `TUBE`, `FEM`, `XMORPH`, `SPATAZ` + `PATHX`, `PATHY`, and `CHAOS` sources, bulk `op 115`)**, `CORDS` (`TIDE 1..3` + `SWARM 1..8`), and `NOTE LOCK`.
- **Performance Morphing, Configurable Smart `MUTATE` (`ED_CRV op 91`) & Motion (`SAVE`):** `WAYPNTS` (4-corner A/B/C/D bilinear morph + Orbit LFO + `FAVS 1-8` instant pad bank), `TAPE MOT` (4-track `FILT`/`TIMB`/`MOD`/`FX` knob motion recorder, `1/2/4 BAR`), `MACROS 1..3` (`CC 56..63`), **`XMORPH` (`CROSS-MORPH` with equal-power pre-send weighting)**, **Inline `MORPH` Ribbon (`ED_CRV op 94 sub 53`)** driving `CROSS-MORPH` or `WaveScan` position, **Configurable Smart `MUTATE`** (`8`-group target mask `OSC|FLT|ENV|MOD|FX|ARP|DEEP|SPACE`, `5..100%` intensity, `KEEP PLAYABLE` / `LOCK PITCH` / `LOCK FX` guardrails, 4-step LIFO `UNDO`, **`A/B` Compare**, and **`REVERT`**), and **Engine-Aware `XYZ 3D` (`ED_CRV op 62 act=2/3`)** with default interactive **`Z:BAR`** vertical slider, continuous `E1..E8` schema discovery, non-destructive `GRIDS` (`op 87 ns=2`) & `PLATE-2D` (`CC 85..87`). See [Tutorial 21c](tutorials/21c-metapresets-routing-macros-fx.md), [Tutorial 32a](tutorials/32a_xyz_3d_engine_aware_and_zbar.md), [Tutorial 32b](tutorials/32b_ribbon_morph_spice_dice_and_mutate.md) & [Tutorial 33a](tutorials/33a_core_800x600_lcd_pages_and_smat_bridges.md).

---

## 9. Effects Signal Chain (`FX`), `HOLD = FX`, `TAPE ECHO 3H` & Master Bus

![FX Vertical LED Faders & Signal Chain](images/fw_fx.png)
![HOLD=FX 4x4 Punch-In FX & Track Sends](images/fw_hold_fx.png)

### 9.1 `FX > FX` Widescreen Vertical LED Faders & `FX SIGNAL CHAIN` Block Diagram
On `800×600` HD, `FX > FX` (`GR_FX`) splits cleanly into two functional halves:
- **Left Pane:** 4 tall 24-segment vertical backlit LED faders (`DIST`, `CHOR`, `DLY`, `REV`) with calibrated `0/25/50/75/100%` tick marks, glowing thumb caps, and direct touch dragging (`graph_fx_touch`).
- **Right Pane:** Live **`FX SIGNAL CHAIN`** block diagram illustrating exact audio routing:
  ```text
  OSC (Engine + Dual/Twin) ─▶ INS1 ─▶ INS2 ─▶ INS3 ─▶ SL/VC (Slicer/Vocoder) ─▶ CHOR ─▶ DLY ─▶ REV ─▶ AFTER ─▶ MST (Comp/Duck/Lim)
  ```
  Displays live stage count (`STAGES: n/8`), active insert/FX names, `DUCK GAIN %`, Punch-In FX state (`PFX`), and limiter status (`LIM`).

### 9.2 `HOLD = FX` (`800×600` HD Dual-Pane Live Performance Layer & `op 117`)
Holding **`FX`** (or double-tapping to lock) opens the `800×600` performance layer (`layer_fx_wide`):
- **Left Pane (`PUNCH-IN FX`):** 16 touchable `4×4` pads (`F3 REPEAT 1/8`, `G3 REPEAT 1/16`, `A3 REPEAT 1/32`, `B3 REVERSE`, `C4 LPF`, `D4 HPF`, `E4 TAPE STOP`, `F4 FREEZE`, `G4 OCT UP`, `A4 OCT DN`, `B4 FLANGER`, `C5 PHASER`, `D5 REV THROW`, `E5 ECHO THROW`, `F5 VIBRATO`, `G5 PITCH DIVE`) plus **`HOLD` / `LATCH`** toggle. Also triggered directly from FrankenLucca Studio's `4×4 RGB Pads` via `ED_CRV op 117`.
- **Right Pane (`TRACKS & SENDS`):** `T1..T4` cards with instant `MUTE` / `SOLO`, engine tag, live `D`/`C`/`E`/`R` send bars, **`ALL FX OFF`** panic button, and active effect intensity meter (`FLT` / `THR`).

### 9.3 Triple Serial/Parallel/Split Inserts (`61` Active FX / `62` Slots), Stereo Track Color & `TAPE ECHO 3H`

| `FX > DLY 3` (`TAPE ECHO 3H`) | `FX > VOCODER` (20-Band) | `FX > MI FX` (`Clouds`/`Beads`) | `FX > MASTER` (`WARM` & Limiter) |
| :---: | :---: | :---: | :---: |
| ![DLY 3 TAPE ECHO 3H](images/fx_dly3_480.png) | ![VOCODER](images/fx_vocod_480.png) | ![MI FX](images/fx_mifx_480.png) | ![MASTER](images/fx_master_480.png) |

- **`INSERT 1 -> INSERT 2 -> INSERT 3` (`61` Active FX, `62` Slots incl. `IT_OFF`):** True `float32` `SERIAL`, `PARALLEL`, `M-S`, and `SPLIT_LH` routing across saturation/tape/neural (`SOFT`, `HARD`, `FOLD`, `FUZZ`, `SFLD`, `RECT`, `HARM`, `TDRV`, `DSTR`, `VINYL`, `#42 TAPE+`, `#44 EXCIT`, `#49 NNTUBE`), dynamics/EQ/width/crossover (`COMP`, `LOCMP`, `#45 SCMP`, `EQ3`, `OTT`, **`#53 OTT3B`**, `MAXM`, `TWID`, `WIDE`, `APAN`, `#48 MBSPLT`, **`#61 DYNEQ`** zero-latency 8-band SIMD dynamic EQ / resonance suppressor `DPTH/FREQ/SHRP`), modulation/phase/spectral/convolution/spatial (`JUNO`, `PHAS8`, `#43 ROTRY`, `PHAS6`, `FLANG`, `CHOR`, `FLUX`, `WARPS`, `FREQS`, `FRMT`, `COMB`, `SCRM`, `NTCH`, `HRTH`, `PITCH`, `PIT2`, `DELAY`, `#46 ORBIT360`, `#47 CONVL`, `#50 USER`, **`#54 914FB`**, **`#55 SPRNG`**, **`#56 NWDF`**, **`#57 SHFDN`**, **`#58 SPFRZ`**, **`#59 IT_HTUNE`**, and **`#60 DISPR`** cascaded 4–32 stage allpass phase disperser `FREQ/PNCH/STAG`).
- **Recommended Modern Signal-Flow Example:**
  `Engine -> INS 1 (#60 DISPR, transient chirp/punch) -> INS 2 (#61 DYNEQ, zero-latency resonance control) -> INS 3 (#53 OTT3B / #42 TAPE+) -> Stereo Track Color -> Sends -> ITU-R BS.1770-4 4× FIR True-Peak Master Limiter`. See [Tutorial 36 — Phase Dispersion, Dynamic EQ & 4× FIR True-Peak Mastering](tutorials/36_phase_dispersion_dynamic_eq_and_true_peak_mastering.md).
- **Stereo Post-Insert Track Color Stage (`ul_track_color_f32`):** Runs **`DUELL VA`**, **`TUBE RACK` (ADAA1/2)**, and **`6` 3D FEM Modal Cavities** cleanly in stereo after the insert stack while honoring `fx_all_off` — editable standalone on native `800×600` **`FX > TUBE RACK`**, **`EDIT > DUELL VA`**, and **`EDIT > FEM 3D`**.
- **Spatial Audio & `FDN8` Ambisonics Projection (`FX > SPATIAL`):** Per-track **`STD`**, **`FOA` (ACN/SN3D + MagLS binaural stereo)**, and **`VBAP`** modes feed live **`ul_foa_bus`** (with M/S fallback for stereo-only output), while **`FDN8`** projects its 8 diffuse delay taps onto ACN/SN3D `(W, Y, Z, X)` via an orthogonal **Walsh-Hadamard `8→4` matrix** (`1/√8`). See [Tutorial 33c](tutorials/33c_spatial_foa_vbap_and_daw_bus.md).
- **Tape Echo `TAPE ECHO 3H` / `TAPE3H` Multi-Head Curve (`FX > DLY 3`):** Physical 3-head spacing ratios (`1.00 : 1.94 : 2.91`), `12` selectable head + spring modes (`H1`, `H2`, `H3`, `H1+2`, `H2+3`, `H1+3`, `H123`, `H1+R`, `H2+R`, `H3+R`, `H12R`, `ALL`), normalized head weights (`1.00`, `0.88`, `0.76`), asymmetric tape hysteresis saturation, and dual-rate flutter alongside `DLY` (`ms` / sync) and `DLY 2` (`PING`, `ANLG`, `A+PP`, `PITCH`, `SPRAY`, `WIDE`).
- **`17` Stereo Send Reverbs + `MI FX`:** `ROOM`, `SPRING`, `HALL`, `PLATE`, `FDN8`, `VTINY`, `SHIMR`, `RESO`, `CLOUD`, `CLD:GR`/`ST`/`LP`/`SP` (Spectral Madness), `BDS:DT`/`CT`/`VN`/`DG` + `FX > MI FX` (`PITCH`, `DENS`, `POS`, `FREZ`), with `REVERB LOCUT`.
- **Zero-THD Master Bus & ITU-R BS.1770-4 49-Tap 4× FIR True-Peak Limiter (`-1.0 dBTP` Ceiling):** Master bus runs end-to-end `float32` stereo mixing with ITU-R BS.1770-4 LUFS metering and a `fl_simd.h`-vectorized **49-tap 4× Hann-windowed sinc polyphase FIR true-peak detector** (`ul_ebur128.h`, exact `1.0000` DC gain, `-0.04 dB` worst-case `fs/4` accuracy). Signals stay **100% strictly linear (zero THD / zero waveshaper smear)** below ceiling while lookahead limiting caps inter-sample excursions at `-1.0 dBTP` (`0.8912`). **`20-Band Float32 Vocoder`** (`w3_vocoder_f32`) modulates *any* synth track via `TRK 1..4`, **`VOC_FILE`** (`WAV`/`MP3`/`FLAC`/`OGG` decoded in memory under `/data/vocoder/`), **`EXT` (`ain1` Mic)**, or **DAW Sidechain Input**, with live 20-band `MOD vs CARRIER` spectral telemetry. Includes `CHORUS` + `BBD` (`JUNO` `I/II/I+II`), `SLICER` (17 patterns incl. `USER #17`), `MASTER` / `MASTER 2`, `AFTER`, and `FFT SPEC`.

---

## 10. Hybrid `Skiff + Tessera` Sequencer, `SCENE MATRIX 4×4`, `30`-Mode Arpeggiator & Microtuning

![SEQ STEP Piano Roll](images/fw_seq_step.png)
![ARP 3 Oroshi & Ka-ta](images/arp3_480.png)
![TESSERA ARCHITECT Generate 800x600 LCD](images/fw_tessera_generate.png)
![FL-GEN-EDIT Code Parser 800x600 LCD](images/fw_gen_edit_code.png)

- **`Skiff` `1024`-Step Base Sequencer & `SCENE MATRIX 4×4` (`op 123`):** Up to **`1024` steps (`64` pages × `16` steps, `NSTEP = 1024`)**, **1,024 motion events**, 127-row Song chain + **4×4 Clip & Scene launcher (`SCENE MATRIX 4×4`)** with quantized launch (`OFF`, `1/4`, `1BAR`, `2BAR`, `4BAR`), independent overlapping 4-bit chord ties (`NOTES`), `1/64` `NUDGE` + `2 ms` `FLAM` + `FWD`/`REV`/`PING`/`RAND` (`FEEL`), `FREE TAKE` phase-vector BPM tracker (`TAKE`), `4 × 1024` `MOD LNS`, non-destructive `SPICE`, `CAPTURE` retrospective looper, and `CHNCE+TX` (`OPQuencer` `CV-P/R` + fixed TX channel).
- **`NOTE LOCK v2` (`op 87 ns=3`, `800×600` `GR_NLOCK`) & Non-Return `MW DEFAULT`:** Up to **`16`** per-note variations per track supporting per-key parameter locks, envelope/engine swaps, and cross-track key delegation (`route_trk 0..7`). `MENU > MIDI > MW DEFAULT` configures `CC 1` Modulation Wheel fallback (`VIBRATO` default, `TREMOLO`, `CUTOFF`, `OFF`, or `AUTO`); in FrankenLucca Studio, the hardware-style Mod Wheel **holds its value on finger release** (no spring auto-return) and resets strictly on **`RST`**, engine change, or preset change.
- **`3-Group Sequencer` (`G1:STEP | G2:TESSERA | G3:GEN LAB` — `23` Contiguous Pages):** Strict 3-group `FAM_SEQ` organization: **`G1:STEP`** (`10` pages, `1024`-step `Skiff`, **`17` Elektron conditions** incl. `PRE`/`!PRE`/`1ST`/`!1ST`/`NEI`/`!NEI`, per-step gate override, `Motion` `64` pg + slew, **Friberg–Sundström (2002) swing**, **Aksak additive meters**, **USB-MIDI Clock/Note Out**), **`G2:TESSERA`** (`9` contiguous pages w/ unified `1..4` octave span and live animations across all 13 Tessera engines, plus 8-track long-form piece generator), and **`G3:GEN LAB`** (`4` pages covering **`31` algorithmic modes**: Classic `0..6`, Theory `7..17`, Academic `18..26` `ORACL..1/F`, and Frontier `27..30` `MAPEL..PETRI` with non-destructive **`PREVIEW`** + **`PRINT TO STEP`**). See [`SEQUENCER_ACADEMIC_REFERENCES.md`](SEQUENCER_ACADEMIC_REFERENCES.md), [Tutorial 37](tutorials/37_modern_sequencing_ux_flpat_v2_midi_out_and_mts_esp.md), and [Tutorial 38](tutorials/38_academic_algorithmic_and_frontier_sequencing_guide.md).
- **`.f12` TLV Projects, `ULP3` Meta-Presets & `NPU Studio Forge` Auto-Load (`ul_f12_ulp3.h`, `FS1_BUF_CAP = 2 MiB`):** Portable `.f12` (`"F12T"`) & `.u3p` containers capturing up to `8` engines, mod matrix, FX chain, ARP, sequences, and persistent TLV chunks for **`FXRT`** (FX routing), **`XMRP`** (`CROSS-MORPH`), **`ELPR`** (`200 B` full `ENV2/LFO2 Pro` w/ `96 B` legacy compat), **`SMX4`** (`SMAT 40` via/key/slew), **`TUBR`** (`TUBE RACK`), **`DLVA`** (`DUELL VA`), **`SPAT`** (`SPATIAL`), **`FEM3`** (`FEM 3D`), sparse **`SEQP`** (`SEQ Pro`), **`ARPS`/`ARPP`** (ARP Pro & snapshots), **`SART`** (String Articulations), and **`WSH8`/`WSVT`** (`WaveScan` banks for `#55 HYPER8` & `#61 VITALIS`). Core `ED_CRV op 94 sub 54` (`ul_forge_load_wav_mem`) atomically loads offline **`NPU Studio Forge`** `44.1 kHz` WAV exports into `#4 SAMPLE PRO`, `#50 GRNSM`, `#13 SLICE`, or `#68 MOSAIC v2`. See [Tutorials 21a–21d](tutorials/21a-metapresets-f12-basics.md) & [Tutorial 33b](tutorials/33b_npu_studio_forge_offline_ai_packs.md).
- **`Tessera` Generative Layer (`SEQ MIX` + `LIVE GEN` + `GEN 1..4`):** Blend generative output over your `Skiff` sequence via `OVR`, `FILL`, `HARM`, or live keyboard-following `ACMP`, and `COMMIT` (`OVR`/`ADD`/`APPND` + `UNDO`). Includes **13 generative algorithms** (`TURING`, `EUCLID`, `MARKOV`, `ATLAS`, `CONSTL`, `CHORD`, `ANSWER`, etc.) plus `GRIDS`, `MARBL`, `TB3PO`, `HARM`, and all `18` `G3:GEN LAB` generators, with direct touchscreen **`[SCOPE]`** (`CORDS`), **`[EDIT CORD]`** (`MATRIX`), 4-quadrant **`TWEAK`/`LOGIC`** pads, **`CONSTEL`/`FALL`**, and landmark-rich **`LANDSCPE`**.
- **`30`-Mode Arpeggiator & `ARP -> STEP ×1..×8 / FILL` (`ED_CRV op 70`):** `26` modes including `STRUM` (MW/AT velocity strum), `ROAM`, `8 Arp Snapshots` (`CC89/90`), `POLY`, `EUCLID`, `MARKOV`, `BROKEN`, `HOLLOW`, `SEQARP` (transposable pattern arp), `TRILL`/`OROSHI`, `ARP PRO` (`RATCH%`, `OCT+%`, `MUTAT%`, **`ARP -> STEP` multi-copy `×1`, `×2`, `×3`, `×4`, `×8`, or `FILL` into `1024` steps with `OVERWRITE` / `APPEND` mode + `UNDO`**), and `ARP TAP` (`TAP` + `DRIFT %`).
- **`LINEAR MIDI TRACK ENGINE` (`ul_midi_linear.c`, `ED_CRV op 92`):** Unlimited-length Standard MIDI File (SMF Type 0/1) streaming playback directly inside Core C (`16 MiB` max file budget, zero `512`/`1024`-step truncation) with sample-accurate Tempo (`0xFF 0x51`) & Time Signature (`0xFF 0x58`) maps, `PLAY` / `PAUSE` / `STOP`, bar Seek, **Loop `A–B`**, active-note & **Sustain (`CC 64`)** tracking, **16-source router** (`T1..T8`, `GM BUS`, or `OFF`, with Mute, Solo, Transpose, and Channel Remap), and **`EXTRACT A–B -> STEP`** quantized bar extraction (`1/4`, `1/8`, `1/16`, `1/32`) into any track's `Skiff` sequencer.
- **Scales, Chords & Microtuning (`SCL`):** `77` scales (incl. Japanese `IN`/`YO`/`MINYO`/`HIRA`/`IWATO`/`KUMOI`/`RYUKYU`), `SUIKO`/`KOTO`/`USER` temperaments, **16 Scala `.scl` + 16 `.kbm` slots** (`SCL > MICRO 61`), `CHORD MEM`, `CHORD EXT`, `STRUM`, and `FOLLOW`.
- **Bidirectional Standard MIDI File (`.mid`) Import & Export & `16`-Ch GM Backing Bus (`SAVE > FILES > MIDI` & `ED_CRV op 125`):**
  - **16-Channel GM Backing Bus (`ul_gm_bus`):** A **32-voice polyphonic SoundFont PCM renderer** (`4-pt Cubic Hermite`, 1-pole velocity LPF, stereo pan, soft clip) running in lockstep with `song.g[G_BPM]` and transport `PLAY`/loop points. Load **`/data/soundfonts/gm_default.sf2`** for full 128-program GM accompaniment, or fall back seamlessly to Data Pack 2 `.sf2` banks + built-in CC0 waveforms while keeping `T1..T4` free for live flagship synthesis.
  - **Firmware LCD (`SAVE > FILES > MIDI`):** Browse `.mid`/`.midi` files in `/data/midi/` (`FS1_KIND_MIDI`) to import directly via `ul_smf_import` (`1`-track active-track load, `2–4`-track `1:1` mapping, `7+`-track `Smart 4-Track Fold` across Bass/Chords/Lead/Drums with `<= 4` voices/step chord thinning and Ch 10 -> `#10 DRUM`, plus `>512`-step `SONG Chain` segmentation). Select **`[EXP TYPE1.MID]`** to export the active Pattern (`MIDI_XX.mid`), **`[EXP SONG.MID]`** to export the full `SONG Chain` (`SONG_XX.mid`), or press **`SAVE`** to write a named `.mid` file to `/data/midi/`.
  - **Android Studio (`MIDI Files (.mid)`):** Provides interactive track/role inspection, **`4 Synth + GM Bus` (`Hybrid 4 Synth + 12 GM Bus`)** / `Smart 4-Track` / `Multi-Map` / `Merge Roles` / `Long Song (>512)` strategies, `GM Backing Bus` controls (`Bus ON/OFF`, `Mute GM`, `Backing Vol`, per-channel mute & voice readout), `Auto` / `1/16` / `1/8` / `1/4` step quantization, `Assign GM -> Synth Engines` toggle, and Type 1 / Type 0 `.mid` Pattern & Song Chain export to SAF, Share sheet, or `/data/midi/`. See [Tutorial 10](tutorials/10_midi_file_import_export_guide.md).

---

## 11. Native Cross-Platform DAW Plugins (`VST3` / `CLAP` / `LV2`) + Pure Native C++ GUI

| Pure Native C++ DAW GUI (`WS`-Only Parity) | Native C++ DAW GUI (`6`-Tab `STUDIO DECK`) |
| :---: | :---: |
| ![Pure Native C++ DAW GUI WS](images/daw_gui_studio.png) | ![Pure Native C++ DAW GUI Studio Deck](images/daw_gui_deck.png) |

Build clean-room, zero-SDK-dependency plugins directly from [`daw/`](../daw/README.md) on **Windows 11 (`x86_64`)** and **Linux (`x86_64` / `aarch64` Raspberry Pi 5)**:

```sh
cmake -S daw -B build/daw
cmake --build build/daw
ctest --test-dir build/daw --output-on-failure
```

- **Bundles:** `build/daw/FrankenLucca.vst3`, `build/daw/FrankenLucca.clap`, and `build/daw/frankenlucca.lv2`.
- **Pure Native C++ Shared GUI (`daw/gui/`):** Hardware-accelerated **Win32 Direct2D / DirectWrite** (`fl_daw_gui_win32.cpp`) and **Linux X11 / Cairo** (`fl_daw_gui_x11.cpp`) interfaces providing 1:1 `WS`-only FrankenLucca Studio parity (`800×600` interactive `touch1` LCD, 1-tap `DECK` 6-tab Studio Deck, 4-column Preset Browser, `T1..T8` tap auto-enable, `MUTATE` configurator, non-return Mod Wheel, and `KEYS`/`PADS` surfaces).
- **Integration:** Native 44.1 kHz C/C++ DSP with automatic host sample-rate resampling (`48 kHz`, `96 kHz`), `4:3` `DECK` parity (including `15` deep parity LCD pages + `GR_FLAV_LOCK` + `GR_GEN_EDIT` + `GR_FM6_DX7`), **4-channel ACN/SN3D `FOA` & 9-channel `HOA2` Ambisonics buses (`fl_daw_get_foa_block`, incl. `FDN8` Walsh-Hadamard reverb tails)**, embedded `UserDspWasm` (`wasm3` v0.5.0) 3-ABI runtime, Polyphonic Aftertouch, Pitch Bend, 12 automatable parameters (`MACRO0..MACRO7` / `CC 56..63`, `TRACK`, `ENGINE`, `MASTER`, `BPM`), full `ED_CRV` SysEx routing (`ops 94, 112–125`), `.f11`/`.f12`/`.u1p` serialization, and `800×600` RGB565 framebuffer hooks.

### Headless `800×600` HD Documentation Captures
Regenerate crisp documentation PNGs directly on desktop (no physical Android tablet needed):

```sh
python tools/render_manual_screens.py --build-fb800 --shots tools/shots_v559_seq_hd.txt --out-dir docs/images
```

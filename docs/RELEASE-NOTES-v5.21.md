# FrankenLucca Unleashed `v5.21` — Release Notes

**Paired Release:** `FrankenLucca-Unleashed v5.21` (`cibernakaq/FrankenLucca`) · Paired Host: `FrankenLucca Studio 5.2.1` (`versionCode = 42`, `cibernakaq/FrankenLucca-Studio`)

## Highlights

- **Multi-Core Voice Safety & Note 2+ Clarity (`#82 PLATE-2D` & `#81 PHASE-VOC`):**
  - Marked stateful shared-part `float32` engines (`ENG_PHASE_VOC`, `ENG_PLATE_2D`, `ENG_RAVE_AI`, `ENG_NEURAL`) with `ENG_CAP_NO_PAR_VOICES` in `voice.c` `eng_caps()` and guarded `voice_steal_fade()` via `ul_in_steal_fade`, eliminating cross-thread race noise bursts when Note 2+ overlaps an active voice tail under ARM64/DAW multi-core workers (`FELUCCA_CPU2=1`).
  - Added 64-sample plate crossfade, lead-voice pitch continuity tracking, and controlled residual mesh damping on staccato retriggers in `#82 PLATE-2D`, plus continuous `1280`-sample STFT priming (`pv_prime_ring()`) and muted tail separation in `#81 PHASE-VOC`.
- **Realistic 2-Stage Flute Breath (`#51 PHYS 2`):**
  - Upgraded `WG_JET` physical air-jet excitation with a 2-stage breath curve (`ex_rem` `65–110 ms` initial chiff burst tapering `~6 dB` into clean harmonic sustain) and recalibrated `TIMB` across clean orchestral flutes (`CONCERT FLUTE`, `PICCOLO`) vs. traditional breathy flutes (`SHAKUHACHI`, `ANDEAN QUENA`, `BAMBOO PANPIPE`, `CHINESE XIAO FLUTE`).
- **`3,197` Audited Factory Presets (`+36` Atmospheric & Natural Phenomena + Andean & World Expansions):**
  - Expanded **`#64 NOISE PRO`** (`48 -> 64`, `+16` atmospheric/geological phenomena `ARCTIC WHITEOUT`..`TECTONIC TREMOR`), **`#73 TEXTURA`** (`32 -> 44`, `+12` nature biomes `ANDEAN PUNA WIND`..`BAMBOO MONSOON`), and **`#87 SWARM-3D`** (`32 -> 40`, `+8` binaural 3D weather environments `3D THUNDERCELL`..`3D RAINFOREST CANOPY`), bringing the audited factory catalog across all **`72` engines** to **`3,197` factory presets** (`3,260` audited preset + init slots) with recalibrated `preset_trim_lut.h` and `category.c` parity.
  - Consolidates all Pre-Columbian & modern Andean/Afro-Peruvian instruments (`CAJON`, `QUIJADA`, `CHAJCHAS RATTLE`, `BOMBO LEGUERO`, `CAJA CHAYERA`, `BOMBO ANDINO ARO`, `RONCADORA CAJA`, `QUENA`, `ANTARA`, `ZAMPOÑA`), `PULSAR v2` (`40`), and cleaner `LPC-BEND` (`30`) presets.
- **Six New Detailed Engine Tutorials (`Tutorials 23a–24c`):**
  - Added evergreen multi-part guides covering `#85 TAPE-TRON` (`23a`), `#86 COLLIDE-NL` (`23b`), `#87 SWARM-3D` (`23c`), `#84 RAVE-AI v2` + `#81 PHASE-VOC v2` (`24a`), `#82 PLATE-2D` + `#51 PHYS 2` + `#65 PULSAR v2` (`24b`), and `#64 NOISE PRO` + `#73 TEXTURA` + `#68 MOSAIC v2` (`24c`).

## Verification Summary (`v5.21`)

- **10/10 Mandatory C Audits Passed (`0` failures):**
  - `test_multicore_voice_safety` (`FELUCCA_CPU2=1`, `6` real POSIX/Win32 threads, `14/14` cases across shared-part/complex engines): `det <= 6.80e-06`, `mc_diff <= 1.00e-07`, `0` NaN, `0` clip.
  - `test_audio_quality_master_qc --strict` (`3,260` slots across `72` engines): `global_lufs=[-37.86..-14.45]`, `max_pre_pk=0.6260`, `hot_pre=0`, `quiet_lu=0`, `hot_lu=0`, `s_sat=0`, `chord_sat=0`, `spec_bad=0`, `drywet_bad=0`, `dc_bad=0`, `nan=0`, `clip=0`.
  - `test_all_engines_melody_poly_audit` (`72` engines / `144` presets, `grand_avg_rms=0.1870`, `click=0`), `test_all64_rms_audit` (`72` engines / `3,260` slots, `grand_avg_rms=0.1232`, `silent=0`, `nan=0`, `clip=0`), `test_all69_preset_distinctness` (`576` sampled presets across `72` engines, `failed_engines=0`), `test_all69_noclick_poly_seq` (`216/216`, `failed_engines=0`).
  - `test_plate2d_phasevoc_note_switch` (`44/44` PLATE-2D + `33/33` PHASE-VOC, `total_failures=0`), `test_wave5_textura_unit` (`75/75`), `test_swarm_3d_unit` (`254/254`), `test_ulp2_universal_browser` (`19/19`).
- **Native DAW (`VST3`/`CLAP`/`LV2`) & WebAssembly (`/demo/`):** `4/4` CTest suites pass (`test_daw_plugins`, `test_daw_core_mc`, `test_userdsp_3abi`, `test_faust_examples_wasm3`), `FrankenLucca-Unleashed-v5.21-native-daw-bundle.zip` packaged, `build/emu/` (`6,589,572 B` wasm) passes `web/emu/emu_test.mjs` (`emu: all ok`).

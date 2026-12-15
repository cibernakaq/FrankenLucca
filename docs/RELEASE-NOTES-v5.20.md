# FrankenLucca Unleashed `v5.20` — Release Notes

**Paired Release:** `FrankenLucca-Unleashed v5.20` (`cibernakaq/FrankenLucca`) · Paired Host: `FrankenLucca Studio 5.2.0` (`versionCode = 41`, `cibernakaq/FrankenLucca-Studio`)

## Highlights

- **Frontier Synthesis Wave (`72` Consolidated Engines across `8` Families, `3,063` Factory Presets):**
  - **`#85 TAPE-TRON`:** Virtual analog dual-bank tape sampler modeling multi-head tape loops, mechanical flutter, capstan wow, saturation, and `TAPE MOT` pitch/time drift (`16` presets).
  - **`#86 COLLIDE-NL`:** Nonlinear 2D multi-body collision physical modeler (`PLT-BA`, `BAR-ST`, `MEM-RG`, `WIRE-X`) with live sidechain audio-exciter bus (`ul_trk_sc_ring`) and `32` percussion/gamelan/cosmic presets.
  - **`#87 SWARM-3D`:** Binaural HRTF spherical spatial swarm synthesizer with 3D orbit/Doppler, air absorption, and movable virtual microphones (`32` spatial & cosmic presets).
  - **`v2` Upgrades & Live Sidechain Bus:** Upgraded **`#84 RAVE-AI v2`** (`32` presets), **`#68 MOSAIC v2`** (`32` presets), and **`#81 PHASE-VOC v2`** (`33` presets) with live inter-track sidechain routing (`ul_trk_sc_ring`), paired with expanded **`#57 SEEDS`**, **`#55 HYPER8 v2`**, Mutable Instruments (`PRISM`, `MACRO`, `RINGS`, `ELEM`, `BEADS`), and cosmic horror/vintage synth presets (**Mellotron**, **Minimoog**, **Jupiter-8**, **Prophet-5** emulations via presets).
- **`#62 FAUNA v2` Bioacoustic Overhaul & `#12 FM6` Cleanliness:**
  - Deepened insect (`FNA_SP_WASP` / Bee bi-phasic wing-clap + Doppler buzz), poultry (`FNA_SP_ROOSTER` / `FNA_SP_HEN` realistic 4-syllable crow & cluck), avian (`Macaw`, `Toucan`), canid, howling wolf, dual `SIREN SONG` / `SIREN SONG 2`, `PHOENIX`, and deep `LEVIATHAN` presets alongside **Cosmic Terror (`Cthulhu` / Deep-Sea Abyssal)** designs (`86` FAUNA presets total across `47` species).
  - Fixed `#12 FM6` envelope bleed and overdriven organs (`PERC ORGAN`, `TONEWHEEL`), verified cleanly across all `118` presets (`test_fm6_all118_clean`: `119/119`).
  - Added progressive bioacoustics tutorial trilogy (`Tutorials 22a–22c`).
- **Core Genopatch Evolver & Procedural Faust `.wasm` Library:**
  - Added core evolutionary FM/DSP patch mutator (`ED_CRV op 91 sub 6` `Genopatch`) in `ul_mutator.c` (`test_frontier_v2_genopatch`: `59/59` pass).
  - Added `8` pre-compiled Faust (`.dsp` → `.wasm`) procedural foley & instrument patches (rooster crow, creaking door, thunder storm, bubbling brook, bamboo wind, glass chimes, rain on tin roof, wood knock) tested inside `wasm3` (`test_faust_examples_wasm3`).

## Verification Summary (`v5.20`)

- **12/12 C Audio, QC & Distinctness Audit Suites (`0` failures):**
  - `test_audio_quality_master_qc --strict`: `3,126` preset slots (`global_lufs=[-37.86..-14.67]`, `0` NaN, `0` clip, `0` single/chord distortion, `0` DC/spectral/dry-wet fails).
  - `test_all64_rms_audit` (`72` engines / `3,126` slots, `grand_avg_rms=0.1233`), `test_all_engines_melody_poly_audit` (`72` engines / `144` heavy presets, `grand_avg_rms=0.1871`, `0` clicks), `test_all69_preset_distinctness` (`576` sampled presets across `72` engines, `failed_engines=0`), `test_all69_noclick_poly_seq` (`216` cases across `72` engines, `failed_engines=0`).
  - Unit suites: `test_fm6_all118_clean` (`119/119`), `test_fauna_expanded` (`333/333`), `test_tapetron_unit` (`224/224`), `test_collide_nl_unit` (`237/237`), `test_swarm_3d_unit` (`214/214`), `test_frontier_v2_genopatch` (`59/59`), `test_ulp2_universal_browser` (`19/19`).
- **Native DAW Plugins (`VST3` / `CLAP` / `LV2`) & WebAssembly (`/demo/`):** `4/4` CTest suites pass (`test_daw_plugins`, `test_daw_core_mc`, `test_userdsp_3abi`, `test_faust_examples_wasm3`) with `DECK v5.20` GUI; `build/emu/` (`6,559,692 B` wasm, `-O3 -msimd128`) passes `web/emu/emu_test.mjs` (`emu: all ok`).

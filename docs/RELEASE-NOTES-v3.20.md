# FrankenLucca Unleashed `v3.20` Release Notes

**Release date:** 2026-12-13  
**Paired host:** [FrankenLucca Studio `3.2.0`](https://github.com/cibernakaq/FrankenLucca-Studio) (`versionCode = 34`, `NATIVE MC` `float32`)  
**Browser Demo:** [FrankenLucca WebAssembly Studio (`/demo/`)](https://cibernakaq.github.io/FrankenLucca/demo/)

---

## Highlights in `v3.20` — Full `float32` Bus, 8 Disableable Tracks, Wave 5 DSP, `.f12` Meta-Presets & Audio-to-MIDI

`v3.20` unifies everything planned for `v3.1` and `v3.2` into one verified milestone across the Core Bundle, Native DAW plugins, WebAssembly `/demo/`, and FrankenLucca Studio:

### 1. Urgent Usability & Playability Fixes (Lote 0)
- **`P5` (`ENGI_PROPHET` / Rev-4):** Renamed `REV-5` cleanly to **`P5`** across engine headers, `N_ENGNAME`, help text, and host rosters.
- **Strict In-Engine Preset Stepping (`PRST - / PRST +` via `ED_CRV op 112 sub 7`):** Pressing `PRST -` or `PRST +` after switching engines now steps strictly within the newly chosen engine without jumping back to an earlier engine or stale browser filters (`ul_browser_reset_filters`).
- **Default Expressive Mod Wheel (`MENU > MIDI > MW DEFAULT`):** Switched `CC 1` Modulation Wheel default from unbound `OFF` to **`VIBRATO`** (including rotary speed modulation on `TONEWHEEL` and tremolo on `FRODHES`), with `TREMOLO`, `CUTOFF`, and `OFF` also selectable (`test_lote0_hotfixes`: `22/22`).

### 2. End-to-End `float32` DSP Bus, `.f12` TLV Projects, `ULP3` Meta-Presets & `NOTE LOCK v2`
- **Native `float32` Voice-to-Master Bus (`ul_f32_bus.h`):** Direct `ENG_RENDER_F32[NENGINES]` float32 path through per-voice rendering, `mixsum_t` summing, summed `Chorus`/`Delay`/`RE-201` sends, and multi-core `mc_part_slot` while leaving `felucca_engine.h` ABI untouched (`test_float32_bus_parity`: `12/12` on `CPU2=1`).
- **`.f12` (`"F12T"`) TLV Project Container & `ULP3` Meta-Presets (`ul_f12_ulp3.h`, `FS1_BUF_CAP = 256 KiB`):** Saves and recalls multi-track sound design snapshots (`CORE`/`TRKS`/`SEQX`/`MODX`/`ENGX`) including up to 8 engines, modulation, FX, ARP, and sequences, alongside `ED_CRV op 87` multiplexer (`ns = 0..4`, keeping `ops 88..89` free; `test_f12_ulp3_roundtrip`: `64/64`).
- **`NOTE LOCK v2` (`ul_modpro.c`):** Up to **`16`** per-note variations per track (`UL_NLOCK_VAR_MAX = 16u`) supporting per-key parameter locks, envelope/engine swaps, and cross-track key delegation (`route_trk 0..7`) with dedicated `480×360` UI (`GR_NLOCK`; `test_nlock_v2`: `969/969`).

### 3. Strict 3-Group `SEQ`, `Tessera Pro` & `GEN LAB` (`G1:STEP | G2:TESSERA | G3:GEN LAB`)
- **22 Contiguous `FAM_SEQ` Pages:** Reorganized clearly into **`G1:STEP`** (`10` pages), **`G2:TESSERA`** (`9` contiguous pages with unified `base_oct`/`oct_span` `1..4` octave range, previously hidden per-generator controls exposed, and continuous `ui.frame/2` graphics), and **`G3:GEN LAB`** (`3` pages adding **`SGEN_CA1D`** Cellular Automata Rule 30/90/110/150, **`SGEN_EUCMKV`** Euclidean Markov chains, and **`SGEN_CNTRPT`** two-voice counterpoint alongside non-destructive **`PREVIEW`** + **`PRINT TO STEP`**; `test_seq_all3_groups_exhaustive`: `59/59`).

### 4. Wave 5 DSP Engines (`55 → 58` Selectable Engines, `NENGINES = 74`)
- **`#71 TZFM-LPG` (`Family 3 — FM, Phase & Chaos`):** Clean-room West Coast through-zero PM + Bessel fold + Buchla 292-inspired vactrol low-pass gate (`24` factory presets, native `ENG_RENDER_F32`).
- **`#72 WIND-BOW` (`Family 4 — Physical Modeling, Keys & Organs`):** Clean-room coupled conical/cylindrical bore jet-flute / single-reed / bow-string physical model (`28` presets incl. Shaku, Quena, Duduk, Ney, Cello, Erhu, Bowed Vibraphone).
- **`#73 TEXTURA` (`Family 6 — Bio-Acoustic, Organic & Percussion`):** Clean-room procedural multi-layer nature & environmental acoustic biome synthesizer (`32` presets: rainstorms, ocean surf, alpine pine wind, tropical dusk, volcanic vents, hearth crackle; `test_wave5_engines`: `29/29`).

### 5. Disableable 8-Track Scaling (`NTRK = 8`, `0%` Idle DSP Cost)
- **8 Independent Multitimbral Tracks (`NTRK = 8` on Android / DAW / Wasm / SBC):** Boots cleanly with **`T1..T4` ON** and **`T5..T8` OFF (`parts_off_mask() = 0xF0u`)** — disabled tracks bypass voice allocation, DSP rendering, and inserts with **`0.0f` residual** and **zero idle CPU overhead**, and toggle live via **`ED_CRV op 87 ns=4 sub=1`** or long-press `T1..T8` pills (`test_ntrk8_scaling`: `44/44`, `test_stress_bench_unit`: `11/11` Tier 1 `25.7%`, Tier 2 `32.5%`, `0` xruns).

---

## Verified Test, Audio Audit & Artifact Matrix (`v3.20`)

- **All Unit & Integration Suites (`0` failures across all runs):**
  - `test_lote0_hotfixes`: **`22/22`**
  - `test_float32_bus_parity`: **`12/12`** (`CPU2=1`) & **`11/11`** (`CPU2=0`)
  - `test_f12_ulp3_roundtrip`: **`64/64`**
  - `test_nlock_v2`: **`969/969`**
  - `test_seq_all3_groups_exhaustive`: **`59/59`**
  - `test_wave5_engines`: **`29/29`**
  - `test_ntrk8_scaling`: **`44/44`**
  - `test_stress_bench_unit`: **`11/11`** (`Tier 1 25.7%`, `Tier 2 32.5%`, `0` xruns)
  - `test_midi_file_smf`: **`62/62`**
  - `test_fx_all50_exhaustive`: **`783/783`**
  - `test_env_lfo_mod_exhaustive`: **`56/56`**
- **Mandatory All-58-Engine RMS Audit (`test_all64_rms_audit.exe`):** `58` engines, **`2,104`** presets, `grand_avg_rms = 0.1663`, **`0` silent**, **`0` NaN**, **`0` clip**, **`0` peak >= 0.90**.
- **Mandatory All-58-Engine Melody & Poly Stress (`test_all_engines_melody_poly_audit.exe`):** `58` engines / **`116`** heavy presets, `grand_avg_rms = 0.2215`, **`0` silent**, **`0` NaN**, **`0` clip**, **`0` clicks**, **`0` peak >= 0.90**.
- **Native DAW Plugins (`VST3`/`CLAP`/`LV2`) & SBC SDK (`build/FrankenLucca-Unleashed-v3.20-native-daw-bundle.zip`):** **`11,688,876` bytes** (`ctest` `2/2` `test_daw_plugins` & `test_daw_core_mc` passed).
- **WebAssembly Workstation (`/demo/`):** **`5,746,623` bytes** (`build/emu/felucca.wasm`, `emu_test.mjs` all `ok`, `12.0%` RT).

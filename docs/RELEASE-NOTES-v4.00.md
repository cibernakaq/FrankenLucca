# FrankenLucca Unleashed `v4.00` Release Notes

**Release date:** 2026-12-13  
**Paired host:** [FrankenLucca Studio `4.0.0`](https://github.com/cibernakaq/FrankenLucca-Studio) (`versionCode = 35`, `NATIVE MC` `float32`)  
**Browser Demo:** [FrankenLucca WebAssembly Studio (`/demo/`)](https://cibernakaq.github.io/FrankenLucca/demo/)

---

## Highlights in `v4.00` — Frontier Wave 6 & Wave 7 Synthesis (`69` Engines / `8` Families), Global LUFS/RMS Mastering Calibration & `18`-Mode `G3:GEN LAB`

`v4.00` completes the next-generation synthesis, acoustic-mastering, and generative-composition leap across the Core C/C++ Bundle, Native DAW plugins (`VST3`/`CLAP`/`LV2`), WebAssembly `/demo/`, and FrankenLucca Studio:

### 1. Global Preset Loudness Calibration & DC-Free Audio Pipeline
- **Auto-Calibrated Master Preset Trim (`preset_trim_lut.h`):** Eliminates cross-preset volume spikes across the entire library while preserving dynamic punch and headroom.
- **2-Pole Stereo DC Blocker & Polyphonic Distortion Guard:** Clean low-frequency DC rejection across nonlinear waveshaping, LPG, and resonator models.
- **Master QC & RMS Verification (`2,401` Preset Slots Across `69` Selectable Engines):**
  - `test_audio_quality_master_qc --strict`: `2,401` presets audited, `max_pre_pk = 0.5351`, **`0` hot peaks (`> 0.56`)**, **`0` hot LUFS (`> -14`)**, **`0` chord saturations**, **`0` DC errors**, **`0` NaN**, **`0` clipping**.
  - `test_all64_rms_audit`: `69` engines, `2,401` presets, `grand_avg_rms = 0.0996`, **`0` silent**, **`0` quiet (`< 0.08`)**, **`0` hot (`> 0.35`)**, **`0` peak `>= 0.90`**.
  - `test_all_engines_melody_poly_audit`: `69` engines / `138` heavy presets, `grand_avg_rms = 0.1506`, **`0` clicks**, **`0` NaN**, **`0` clipping**, **`0` out-of-range RMS**.

### 2. Wave 6 Classical & Experimental Synthesis (`#74..#80`) + Wave 7 Frontier Engines (`#81..#84`)
Expanded from `58` (`7` families) to **`69` Selectable Flagship-First Engines across `8` Families** (`NENGINES = 85`, adding **Family 8 — `Spectral & Experimental`**, `2,341` catalog presets + `3,563` Surge XT patches):
- **`#74 BRASS-LIP`** (`Physical Modeling, Winds & Organs`): Bidirectional lip-reed pressure-displacement ODE + conical flare waveguide with pedal/growl articulation (`24` presets).
- **`#75 SUBHARM`** (`Spectral & Experimental`): Trautonium / Mixtur-Trautonium & Subharmonicon 4-subharmonic Polyrhythmic Undertone series (`24` presets).
- **`#76 GENDYN`** (`Spectral & Experimental`): Iannis Xenakis Dynamic Stochastic Synthesis with mirrored barrier random-walk breakpoints & exponential/Cauchy distributions (`24` presets).
- **`#77 CHEBYSHEV`** (`FM, Phase & Chaos`): Le Brun Chebyshev polynomials $T_n(x)$ up to order 12 for exact bandlimited single-harmonic additive shaping (`24` presets).
- **`#78 GLISSON`** (`Spectral & Experimental`): Curtis Roads microsound glisson synthesis — windowed sine/sinc grain clouds with swept pitch slope & scatter (`24` presets).
- **`#79 LPC-BEND`** (`Granular, Sampler & Vocoder`): Linear Predictive Coding formant filter bank with pitch-bent & whisper/robotized excitation bending (`24` presets).
- **`#80 BYTEBEAT`** (`Spectral & Experimental`): Integer bitwise generative micro-symphonies, Sierpinski harmonics, and clock-divided glitches (`24` presets).
- **`#81 PHASE-VOC`** (`Spectral & Experimental`): 128-pt real FFT analysis-resynthesis spectral freeze, odd/even harmonic blur, and phase-locked formant shift (`24` presets).
- **`#82 PLATE-2D`** (`Physical Modeling, Winds & Organs`): Bilinear 2D Finite-Difference Time-Domain ($12\times12$ / $16\times16$) Kirchhoff plate percussion & gong simulator (`24` presets).
- **`#83 WAVELET`** (`Spectral & Experimental`): 6-level Haar & Daubechies-4 discrete wavelet packet multiresolution synthesis (`24` presets).
- **`#84 RAVE-AI`** (`Modular, AI & User WASM`): Clean-room Neural Audio Variational Timbre Space with real-time 16-D latent injection (`ul_rave_inject_latent` / `fl_rave_inject_latent` JNI, `24` presets).

### 3. Deep `G3:GEN LAB` — `18` Algorithmic Composition Modes Across `4` Pages (`GR_GEN..GR_GEN4`)
Expanded `FAM_SEQ` to **`23` contiguous pages** (`10` `G1:STEP`, `9` `G2:TESSERA`, `4` `G3:GEN LAB`) with non-destructive **`PREVIEW`**, **`PRINT TO STEP`** (`UNDO_PAT`), `480×360` interactive visualizers, `.f12` `"GENL"` TLV persistence, and `ED_CRV op 87 ns=2` (`sub = 0..6`):
- **Music Theory & Math (`GEN 3`, 6 modes):** **`TONNETZ`** (Neo-Riemannian `P`/`L`/`R`/`N`/`S`/`H` triads), **`L-SYSTEM`** (Lindenmayer parallel grammar strings), **`TINTIN`** (Arvo Pärt M+T-voice tintinnabuli), **`SIEVES`** (Xenakis modular residual congruences), **`MESSIAEN`** (7 Modes of Limited Transposition + non-retrogradable palindromes), **`VOICELDR`** (parsimonious 4-voice leading).
- **Spatial & Evolutionary (`GEN 4`, 5 modes):** **`LIFE 2D`** (interactive $16\times16$ Conway Game of Life pitch/velocity matrix with direct touch editing), **`PENDULUM`** (coupled RK4 double pendulum phase generator), **`BOIDS`** (Reynolds flocking attractor), **`RUNGLER`** (Rob Hordijk 8-bit shift-register chaotic stepped loop), **`GENETIC`** (8-individual tournament evolutionary breeder with per-step locking and star fitness rating).

---

## Verified Test & Artifact Matrix (`v4.00`)
- `test_audio_quality_master_qc --strict`: **`2,401` presets, `0` errors** (`max_pre_pk = 0.5351`, `0` hot/chord-sat/DC/NaN/clip).
- `test_all64_rms_audit`: **`69` engines, `2,401` presets, `grand_avg_rms = 0.0996`, `0` silent/quiet/hot/NaN/clip**.
- `test_all_engines_melody_poly_audit`: **`69` engines / `138` presets, `grand_avg_rms = 0.1506`, `0` clicks/NaN/clip**.
- `test_seq_all3_groups_exhaustive`: **`68/68` passed**.
- `test_f12_ulp3_roundtrip`: **`65/65` passed**.
- `test_genlab_theory_suite`: **`27/27` passed**.
- **Native DAW Plugins (`VST3`/`CLAP`/`LV2`) & SBC SDK (`build/FrankenLucca-Unleashed-v4.00-native-daw-bundle.zip`):** **`12,101,426` bytes** (`ctest` `2/2` `test_daw_plugins` & `test_daw_core_mc` passed).
- **WebAssembly Workstation (`/demo/`):** **`5,990,579` bytes** (`build/emu/felucca.wasm`, `emu_test.mjs` all `ok`, `11.8%` RT).

# FrankenLucca Unleashed `v5.28` — Flagship Release Notes

**Paired Release:** `FrankenLucca-Unleashed v5.28` (`cibernakaq/FrankenLucca`) · Paired Host: `FrankenLucca Studio 5.2.8` (`versionCode = 49`, `cibernakaq/FrankenLucca-Studio`)

## Highlights (`v5.23` → `v5.28`)

### New & Upgraded Synthesis Engines (`67` Selectable / `91` Total, `8` Flagship-First Families)
- **`#54 TTS-VOX` (Offline Speech & Vocal Synthesizer):** Promoted to its own selectable engine slot with clear-diction English and Spanish phrase presets (`16..23`, e.g., `PHRASE HELLO WORLD`, `PHRASE CLEAR MUSIC`, `PHRASE HOLA MUNDO`, `PHRASE CANTA LUZ`) and a tightened release gate eliminating trailing high-frequency hiss (`tail_hf <= 0.0131` across all 8 phrases).
- **`#88 MODULAR-X`:** Virtual modular patch bay engine with state-persisted routing (`ul_modx_state.h`).
- **`#89 PIANO-PM` (Physical-Model Piano):** Hammer-stiffness, string-inharmonicity, sympathetic resonance, and body-filter acoustic piano engine (`CONCERT GRAND`, `INTIMATE FELT`, `SALOON HONKY TONK`, `TACK PIANO`, `PREPARED BOLT`).
- **`#90 ADDITIVE-64` (64-Partial Stereo Additive Synth):** Wide harmonic partial engine with tilt, odd/even balance, stretch, comb, warp, and stereo spread (`HARMONIC GRAND`, `GLASS PRISM 64`, `SPECTRAL CHOIR`, `CRYSTAL BELL`, `COSMIC CATHEDRAL`).
- **`#51 PHYS 2` (`YAYBAHAR` + 10 `Sizhu` Silk & Bamboo Presets):** Refined acoustic modeling for `YAYBAHAR` (`74`) plus 10 Chinese Silk & Bamboo instruments (`DIZI BAMBOO DIMO`, `PIPA SILK TREMOLO`, `ZHENG PENTATONIC`, `GAOHU SILK BOW`, `YANGQIN HAMMER`, `SHENG FREE REED`, `SANXIAN PLUCK`, `RUAN MOON LUTE`, `BAWU FREE REED`, `XUN CLAY VESSEL`).
- **VA, FM & Custom-Firmware Engine Upgrades:** `VA PRO` polyphonic voice refinement, `BS-MONO` diode ladder feedback upgrade, `FRODHES` expanded timbre separation (`RMI 368X PIANO`, `TINE FM CRYSTAL`), `VOX PRO` `KHOOMEI` throat-singing overtone Mod Wheel sweep, `TONEWHEEL` rotary Slow/Fast response, and local BLAMP anti-aliased triangle (`firmware/src/eng_analog.c`) keeping submodules clean.
- **`IT_OTT3B` (Insert FX #53):** Three-band upward/downward OTT-style dynamics processor bringing the insert rack to **`53` FX + 20-band vocoder**.

### Core DSP, SIMD & Quality Infrastructure
- **`float32` Bus & ARM64 NEON SIMD (`fl_simd.h`):** Vectorized hot loops across the heaviest engines with verified portable NEON, x86 SSE2, and scalar parity (`176` NEON `.4s` ops, major `us_chord4` reductions across `TZFM-LPG`, `RAVE-AI`, `WAVELET`, `WIND-BOW`, `BEADS`, `HYPER8`, `ATTRACTOR`, `LPC-BEND`, `BRASS-LIP`, `GLISSON`, `VOX PRO`, and `TAPE-TRON`).
- **Zero-Aliasing `44.1 → 48 kHz` Resampler (`native/rfmcore/resampler.h`):** Windowed-sinc resampler verified by `run_qa.py` Gate 1.
- **Anti-Regression & Dual-Engine B Fixes:** Fixed `ul_showcase.c` Dual-Engine B state leak, added `ul_preset_rigs.h` enriched factory rigs, built **`test_v525_anti_whine_poly_qa`** (polyphonic headroom, zipper/limit-cycle, loudness parity), and added the **Instrument Acoustics Realism DB** (`126` real-instrument presets matched across `9` families via `eval_instrument_realism.py`).
- **Catalog Standardization:** **`3,139`** audited ALL-CAPS English factory presets (`3,200` total audited slots) sorted alphabetically with `INIT` pinned first (`+ 641` embedded Surge XT Base = **`3,780`** in-app).
- **Clean Submodule Hygiene:** Promoted `eng_analog.c` into `firmware/src/` and `resampler.h` into `RemoteFM1Android/native/rfmcore/` so `firmware/engines` and `vendor/FM1VST` stay unmodified for clean CI clones.

### Native DAW, Sequencer & Workstation Controls
- **`SMAT 40` `VIA` Modifier Column:** Per-slot modulation source gating (e.g., `MODW`, `VEL`, `AFTT`).
- **Sequencer & Performance:** `10` built-in 32–128-step audition phrases (`ul_seq_phrases.h`), `PAUSE/RESUME` transport, `Mod Wheel` range config, active-note chord indicator, and live scene morphing (`ul_scene_morph.c`).
- **Native DAW GUI (`VST3`/`CLAP`/`LV2`):** Updated `DECK v5.28` header and refreshed `daw_gui_studio.png` / `daw_gui_deck.png` renders.

## Verification (`v5.28`)

- `python tools/run_qa.py --profile quick`: **11/11 PASS** (`0` lowercase / `3,139` presets, `0` header leaks, `0` RT violations, `176` NEON `.4s` ops, `platform_ctest` `1/1`, `test_fl_simd_unit` SSE2+scalar, multicore `0` failures, `P5` `56/56`).
- `python tools/run_qa.py --profile dsp`: **14/14 PASS** (`3,200` slots / `67` engines, `0` NaN, `0` clip, `0` saturation, RMS/Melody/Distinctness/NoClick `67/67`, `test_v525_anti_whine_poly_qa` Gates `2..9J` `0` failures).
- `python tools/run_qa.py --profile realism`: **3/3 PASS** (`126` real-instrument presets matched across `9` families).
- `python tools/run_qa.py --profile bench`: **3/3 PASS** (`profiled=67`, `total_nans=0`, `#89 PIANO-PM 20.09 µs`, `#90 ADDITIVE-64 30.16 µs`).
- Native DAW bundle (`VST3`/`CLAP`/`LV2`): **4/4 CTests PASS** (`test_daw_plugins`, `test_daw_core_mc`, `test_userdsp_3abi`, `test_faust_examples_wasm3`).
- Objective acoustic probe (`v5.28`): `#54 TTS-VOX 16..23` `tail_hf <= 0.0131`, `#51 PHYS 2 YAYBAHAR + Sizhu` clean tails (`<= 0.0403`), `VOX PRO KHOOMEI` MW sweep `+76 Hz`, `IT_OTT3B` peak clamping confirmed (`0` NaNs / `0` clips).

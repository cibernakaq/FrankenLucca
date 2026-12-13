# FrankenLucca Unleashed `v4.10` Release Notes

**Release date:** 2026-12-13  
**Paired host:** [FrankenLucca Studio `4.1.0`](https://github.com/cibernakaq/FrankenLucca-Studio) (`versionCode = 36`, `NATIVE MC` `float32`, `STUDIO DECK`)  
**Browser Demo:** [FrankenLucca WebAssembly Studio (`/demo/`)](https://cibernakaq.github.io/FrankenLucca/demo/)

---

## Highlights in `v4.10` — `VOX PRO v2`, `HYPER8 v2`, `1024`-Step Sequencer, `LINEAR MIDI`, Smart `MUTATE` & Audio QC v2

`v4.10` delivers major depth upgrades across synthesis, sequencing, live sound-variation tooling, and mastering transparency across the Core C/C++ Bundle, Native DAW plugins (`VST3`/`CLAP`/`LV2`), WebAssembly `/demo/`, and FrankenLucca Studio:

### 1. `#52 VOX PRO v2` — Polyphonic `AUTO-SATB` Choral & Expressive Singing (`74` Presets)
- **End-to-End `float32` Vocal Engine (`16` voices):** Pairs 11 vocal tracts (`SOPRAN..SPECTR`) with **`AUTO-SATB` / `SATB+OCT`** automatic polyphonic choral voice allocation and physiological humanization.
- **Articulation & Expression:** Adds **5 vocal registers** (`AUTO`, `CHEST`, `MIXED`, `HEAD`, `FALSETTO`, `FRY`), **7 consonant onset articulations** (`VOT` + burst/frication + F2/F3 locus glide), **7 diphthong vowel morphs**, onset/release melismas, and **74 calibrated presets** (`32` new opera, register, choral, and expressive presets).

### 2. `#55 HYPER8 v2` — `96` Waves, Dual Filter (`FLT1` + ZDF `FLT2`), `13` `DAHDSR` & `STEP8` (`48` Presets)
- **Expanded Operator Kernel (`float32` + `2×` OS + `HIIR`):** Expands to **`96` band-limited waveforms**, `32` algorithms with `8`-slot continuous `MORPH` + `8×8` Custom Matrix, `7` operator modulation modes (`PM`, `FM`, `PW`, `SYNC`, `PD1..PD3`), and `ADAA2` self-feedback.
- **Dual Voice Filter & Deep Modulation:** Adds **`FLT1` (`12` multimode SVF/comb/formant/morph modes)** + **`FLT2` (ZDF `24 dB` Ladder with `ADAA2` drive)** across `SERIES`, `PARALLEL`, `FLT1 ONLY`, and `SPLIT` topologies, **`13` per-voice `DAHDSR` envelopes** (`8` operator + `5` assignable group), **`3` per-voice LFOs including programmable `STEP8`**, and **`48` curated presets**.

### 3. `1024`-Step Sequencer, `ARP -> STEP ×1..×8 / FILL` & `LINEAR MIDI TRACK ENGINE`
- **`1024`-Step Pattern Depth (`NSTEP = 1024`):** Doubles track pattern capacity to **`64` pages × `16` steps** (`1024` steps per track across `T1..T8`).
- **`ARP -> STEP` Multi-Copy (`ED_CRV op 70`):** Captures arpeggiated phrases into `Skiff` steps with **`×1`, `×2`, `×3`, `×4`, `×8`, or `FILL`**, **`OVERWRITE` / `APPEND`** mode, and 1-tap **`UNDO`**.
- **`LINEAR MIDI TRACK ENGINE` (`ED_CRV op 92`):** Streams unlimited-length SMF Type 0 / Type 1 MIDI files directly inside Core C with sample-accurate Tempo & Time Signature maps, Sustain (`CC 64`) tracking, bar **Seek**, **Loop `A–B`**, a **16-source router** (`T1..T8`, `GM BUS`, `OFF`, Mute, Solo, Transpose), and **`EXTRACT A–B -> STEP`** quantized bar extraction (`1/4`, `1/8`, `1/16`, `1/32`).

### 4. Configurable Smart `MUTATE`, `PRESET FX = AUTHENTIC` & Zero-THD Master Bus
- **Configurable Smart `MUTATE` (`ED_CRV op 91`):** Select any combination of **`8` target groups** (`OSC`, `FLT`, `ENV`, `MOD`, `FX`, `ARP`, `DEEP`, `SPACE`), dial **`5..100%` Intensity**, engage musical guardrails (**`KEEP PLAYABLE`**, **`LOCK PITCH`**, **`LOCK FX`**), and step cleanly through a **4-step `UNDO`**, **`A/B` Compare**, and **`REVERT`**.
- **`PRESET FX = AUTHENTIC` Default (`MENU > AUDIO > PRESET FX` / `ED_CRV op 88`):** Preserves full modern FX sends on flagship engines while capping vintage/drum delay and reverb sends for clean multi-track mixing, with **`FULL`** and **`DRY`** modes one tap away.
- **Zero-THD Master Bus & Audio QC v2 (`2,449` Calibrated Presets):** Master bus stays **100% strictly linear (`0` THD)** for all signals `<= -0.5 dBTP`. Verified across **`2,449` calibrated presets** (`grand_avg_rms = 0.1183`, poly `0.1673`, **`0` single-note sat**, **`0` chord sat**, **`0` NaN**, **`0` clip** under `Audio QC v2 --strict`).
- **Progressive Tutorial Series (`19a–21d`):** Added 12 focused tutorials covering [`HYPER8 v2` (`19a–19d`)](tutorials/19a-hyper8-foundations.md), [`SEEDS` (`20a–20d`)](tutorials/20a-seeds-granular-foundations.md), and [Meta-Presets `.f12` & `ULP3` (`21a–21d`)](tutorials/21a-metapresets-f12-basics.md).

# Tutorial 19a — `HYPER8 v2` Foundations: Signal Flow, `96` Waveforms & `32` Morphable Algorithms

Prev: [18 — `G3:GEN LAB` & `Sound Lab › AI SEQ`](18_genlab_18_modes_and_ai_seq_guide.md) | [Manual Hub](../MANUAL.md) | Next: [19b — Dual Filter & 13 Envelopes](19b-hyper8-dual-filter-envelopes.md)

**Learning Goal:** Understand `HYPER8`'s 8-operator `float32` signal path, choose across its `96` band-limited waveforms, navigate `32` morphable topologies and the `8×8` Custom Matrix, and dial clean ratios and `ADAA2` self-feedback.

**`#55 HYPER8`** (`HYPER8 v2`) is a **16-voice polyphonic, 8-operator synthesizer** that fuses classic FM/PM precision with virtual-analog phase warping, `96` band-limited waveforms, continuous 8-slot algorithm morphing, a Dual Voice Filter, `13` per-voice `DAHDSR` envelopes, and `3` per-voice LFOs.

> **Try this right now (Explore `MORPH` & `ADAA2` Feedback on `32: LUSH GLASS`):**
> 1. Select **`#55 HYPER8`** using **`< ENG | ENGINE | ENG >`** and load preset **`32: LUSH GLASS`** (or **`47: AMBI DRIFT`**).
> 2. Hold a 4-note chord and slowly sweep **`MORPH` (`K2` on `EDIT 1`)** from `0` to `127` to crossfade continuously across 8 operator routing topologies.
> 3. Dial **`MOD` (`K3`)** up for brighter upper harmonics, then nudge **`FB` (`K4`)** to add `ADAA2`-saturated feedback warmth without digital aliasing.

---

## 1. Per-Voice Signal Flow & `EDIT 1 / EDIT 2` Macro Strip

Every `HYPER8` voice runs end-to-end in `float32` (`hyper8_render_f32`), automatically engaging **`2×` oversampling** with **`HIIR` halfband decimation** whenever FM, PM, phase warping, hard sync, or feedback is active:

```text
8 Operators (96 Waves · Ratios · 7 Mod Modes · ADAA2 Self-FB · Per-Op DAHDSR)
   │
   ▼
32 Algorithms (8-Slot Continuous MORPH) OR Custom 8×8 Matrix + Direct Out
   │
   ▼
Per-Op Stereo Pan + Key-Scaling ──▶ Dual Voice Filter (FLT1 12 Modes + FLT2 ZDF 24 dB Ladder)
   │                                   (SERIES / PARALLEL / FLT1 ONLY / SPLIT Ops 1–4 | 5–8)
   ▼
18 Hz Stereo DC Blocker ──▶ Soft-Knee Headroom Guard ──▶ Track FX Chain (INS 1..3 · Sends · Master)
```

| Page | Knob | Control | Range | Role |
| --- | --- | --- | --- | --- |
| **`EDIT 1`** | `K1` | **`MODEL`** | `0..47` | Selects among `48` built-in factory presets (`H8 INIT` through `AMBI DRIFT`). |
| **`EDIT 1`** | `K2` | **`MORPH`** | `0..127` | Sweeps continuously across `8` assigned algorithm slots (`0.00..7.00`). |
| **`EDIT 1`** | `K3` | **`MOD`** | `0..127` | Global modulator index scaling across all inter-operator routes. |
| **`EDIT 1`** | `K4` | **`FB`** | `-64..+63` | Global feedback bias applied strictly to designated feedback operators. |
| **`EDIT 2`** | `K5` | **`PW/PD`** | `0..127` | Global duty-cycle / phase-distortion knee bias for `PW` and `PD1–PD3` modes. |
| **`EDIT 2`** | `K6` | **`E.LVL`** | `-64..+63` | Biases all non-carrier modulator levels simultaneously for instant brightness control. |
| **`EDIT 2`** | `K7` | **`E.TIM`** | `-64..+63` | Scales Decay and Release times together across all 8 operator envelopes. |
| **`EDIT 2`** | `K8` | **`DETUN`** | `0..127` | Adds stereo/harmonic pair detuning across odd and even operators. |

- **Smart CPU Pruning:** Operators that neither route to direct output nor feed an active carrier are automatically pruned per voice.
- **5-Band Octave Mipmaps:** High notes crossfade smoothly toward band-limited sine fundamentals so upper-register chords stay clean.

---

## 2. All `96` Band-Limited Waveforms (`0..95`)

Each operator (`OP 1..8`) selects independently from `96` waveforms organized into four tonal families:

| Index | Family | Waveforms Included | Best Starting Uses |
| --- | --- | --- | --- |
| **`0..13`** | **Core VA & Kernels** | `SINE`, `TRI` (PolyBLAMP), `SAW` / `SQR` / `PULSE` (PolyBLEP), `HALF`, `ABS`, `QUART`, `BENT`, `HOLLOW`, `SUPERSW`, `NOISE`, **`KFOLD`**, **`KHYPR`** | Clean FM carriers, sub-octaves, and West Coast wavefolder cores. |
| **`14..45`** | **TX81Z, Organ & Chebyshev** | `TX2..TX8`, `PARAB`, `ORG84`, `ORG822`, `ORGFULL`, `REED`, `FLUTE`, `CHIME`, `BELL17`, `METCL`, `SUBOCT`, `FIFTH`, `VOW_A..U`, `FORM_N/C/B`, **`CHEB2..CHEB5`** | Retro 4-op grit, drawbar organs, vocal formants, and controlled odd/even harmonics. |
| **`46..63`** | **Analog, Fold & Sparkle** | `SYNCPK`, `SAWWRM`, `SAWFAT`, `PLS25`, `PLS12`, `TRIFLD`, `SINFOLD`, `HARD`, `RESPK`, `RESNT`, `BIT4`, `STAIR8`, `BELLRG`, `GONG`, `PINK`, `CRISP`, `WARPS`, `OCTSAW`, `GLASSH`, `HYPR` | Fat analog basses, sync spikes, ring chimes, and lush pads. |
| **`64..95`** | **Acoustic, Vocal & Air** | `ORG_B3`, `ORG_CHURCH`, `STR_ENSEM`, `STR_CELLO`, `HARP_PLK`, `CLAV_RICH`, `CLARINET`, `OBOE`, `BASSOON`, `SAX_WARM`, `HORN_FR`, `BELL_TINE`, `MARIMBA_W`, `VIBES`, `GONG_DEEP`, `GAMELAN`, `VOX_SOP/ALTO/TENOR/BASS`, `FOLD_SIN2/3`, `CHEB_ODD/EVEN`, `NOISE_LP/BP/AIR/VELV`, `ASYM_SIN1/2`, `TYNE_CORE`, `GLASS_PURE` | Expressive plucked harps, wooden mallets, choral pads, breath transients, and tine pianos. |

> **Sound Design Tip:** Put `TYNE_CORE` (`94`) or `HARP_PLK` (`68`) on a carrier and modulate it with `ASYM_SIN1` (`92`) or `BELL_TINE` (`75`). Even a 2-operator stack sounds rich and organic, leaving six operators free for stereo layers, breath noise (`NOISE_AIR`), and sub reinforcement.

---

## 3. `32` Algorithms, `8`-Slot `MORPH` & Custom `8×8` Matrix

- **`32` Built-In Topologies (`Alg 1..32`):**
  - `Alg 1`: **8-Carrier Additive Drawbars** (zero self-feedback, ideal for pipe/tonewheel organs).
  - `Alg 2`: **7 Carriers + Common Modulator** (`Op 8` modulates `Ops 1..7` together for breath or bow texture).
  - `Alg 3` & `Alg 4`: **4× 2-Op Stacks** (EPs, brass) and **Dual 4-Op Cascades** (thick basses, rich pads).
  - `Alg 5` & `Alg 6`: **Full 8-Op Serial Cascade** and **7-on-1 Star Hub** (evolving metallic bells and leads).
  - `Alg 7..32`: Cross-coupled organs, dual 3-op bell stacks, lattice pyramids, sync twin towers, formant rows (`Alg 13`), feedback rings (`Alg 14`), 4 detuned pairs (`Alg 15`), and deep gong clusters (`Alg 16..32`).
- **Continuous `8`-Slot `MORPH`:** Each patch stores `8` algorithm slots (`morph_algs[0..7]`). Turning **`MORPH`** crossfades modulator weights and carrier gains smoothly between adjacent slots and can be modulated per voice by Group Envelopes or LFOs.
- **Custom `8×8` Grid:** Enable custom matrix mode (`active_custom`) to program arbitrary `[dst][src]` modulation depths (`0..127`) and per-operator `direct_out` (`0..127`) levels.

---

## 4. Operator Ratios, Fixed Mode & `ADAA2` Feedback

| Parameter | Range | Behavior |
| --- | --- | --- |
| **`Coarse` (`0..31`)** | `0 = 0.5×`, `1 = 1×`, `2 = 2×` … `31×` | Sets the harmonic frequency multiplier (or fixed-frequency band when `Fixed` mode is active). |
| **`Fine` (`0..99`)** | `0..99` + global `DETUN` (`0..127`) | Adds micro-detuning and stereo beating across operator pairs. |
| **Per-Op `FB` (`0..127`)** | `0..127` + global `FB` (`-64..+63`) | Routes operator self-feedback through a second-order **`ADAA2` `tanh` saturator** with high-frequency Nyquist tapering. |
| **Kernel Cross-FB (`KERN`)** | `0..127` | Blends cross-coupled feedback between paired operators (`Op k ↔ Op k^1`) for brassy or industrial edge. |
| **Operator Pan (`0..127`)** | `0..127` (`64` = center) | Places each carrier across the stereo field using constant-power panning. |

---

Prev: [18 — `G3:GEN LAB` & `Sound Lab › AI SEQ`](18_genlab_18_modes_and_ai_seq_guide.md) | [Manual Hub](../MANUAL.md) | Next: [19b — Dual Filter & 13 Envelopes](19b-hyper8-dual-filter-envelopes.md)

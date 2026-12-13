# Tutorial 14 — `#68 MOSAIC`, `#69 ATTRACTOR`, `#70 SPECTRA` & Visual Renovation

Prev: [13 — Hexagon NPU AI, `Neural-INR` Wavetables & `NN-AMP`](13_hexagon_npu_neural_inr_ai_guide.md) | [Manual Hub](../MANUAL.md) | Next: [15 — Plugdata (`hvcc`) & Faust WASM](15_plugdata_hvcc_faust_wasm_guide.md)

*Explore three cutting-edge synthesis engines inside the `69`-engine (`8`-family) workstation alongside the clean-room `480×360` oscilloscope, dual-filter diagram, mod-badge, and mixer bus layout.*

---

## 1. `#68 MOSAIC` — Corpus-Based Concatenative Synthesis

Inspired by `FluCoMa` and `CataRT`, `#68 MOSAIC` decomposes `11` corpora (**`VOCAL CHOP`**, **`GLASS BELL`**, **`ACOUST PLK`**, **`BRASS BITE`**, **`INDUST MTL`**, **`TAPE FIELD`**, **`LIVE AIN`**, and user sample slots **`USR1..USR4`**) into `64` analyzed grain atoms indexed by Spectral Centroid (`X`) and Pitch/Fundamental Estimate (`Y`).

| Knob | Control | Role |
| --- | --- | --- |
| `E1` | **`CORPUS`** | Select corpus source (`0..10`) |
| `E2` | **`CENTROID`** | Target X brightness coordinate on the `64`-atom scatter map |
| `E3` | **`PITCH TGT`** | Target Y pitch/harmonicity match (`LOCK` follows MIDI note) |
| `E4` | **`LEN ms`** | Grain window length (`15..75 ms`) with cosine Tukey morph |
| `E5` | **`DENSITY`** | Overlapping grain firing rate (`1..4` polyphonic voices × `8` slots) |
| `E6` | **`SCATTER`** | k-NN candidate radius (`0` = deterministic lock, `+` = organic scatter) |
| `E7` | **`LOCK`** | Pitch-lock mode (`FREE`, `SOFT`, `HARD`) |

![#68 MOSAIC Corpus Scatter Map](../images/fw_mosaic.png)

---

## 2. `#69 ATTRACTOR` — Audio-Rate Chaotic ODEs & Cellular Automata

Instead of reading static waveforms, `#69 ATTRACTOR` integrates differential equations and lattice automata live **at audio rate (`44.1 kHz`)** with RK2 stabilization and pitch tracking across 6 systems: **`LORENZ`**, **`CHUA`**, **`ROSSLER`**, **`HALVOR`**, **`CA-R110`** (1D Rule-110 cellular automata table), and **`GRAY-RD`** (16-cell Gray-Scott reaction-diffusion).

![#69 ATTRACTOR Phase Orbit Visualizer](../images/fw_attractor.png)

---

## 3. `#70 SPECTRA` — Sinusoidal + Noise + Transient SMS Resynthesis

Modeled after Spectral Modeling Synthesis (`SMS`), `#70 SPECTRA` pairs `32` log-spaced harmonic oscillators (**`ODD/EVEN`**, **`STRETCH`** inharmonic factor, **`FORMANT`**, **`SMEAR`**) with a 4-band shaped Bark **Residual Noise** layer and an exponential attack **Transient** punch generator (`RESID` & `TRANS`).

![#70 SPECTRA SMS Partial & Noise Analyzer](../images/fw_spectra.png)

---

## 4. Clean-Room Serum-Inspired UI Renovation (`v2.30` / `2.3.0`)

- **Multi-Mode Oscillator Switcher (`[W | 3D | SP | XY]`):** Inside **`EDIT > VITALIS`**, tap **`W`** (dual-warp waveform + spectrum), **`3D`** (12-slice isometric wavetable waterfall), **`SP`** (32-bin spectrum with `[LO..HI]` focus brackets), or **`XY`** (stereo `L+R` vs `L-R` Lissajous phase goniometer).
- **Dual-Filter Topology & `MIXER BUS` Card (`EDIT > FILTER` right pane):** Visualizes `FLT 1` (orange) → `FLT 2` (cyan) in `SER / PAR / SPLIT L/R` routing above the 4-Track + 16ch `GM` Bus activity bars.
- **Android Host `PARAM 8` Mod Badges & `MIXER` Tab:** Every mapped parameter knob displays live micro-badges (`L1`, `E2`, etc.) — tap any badge to jump straight to that slot in `SMAT 40`; open **Sound Lab › `MIXER`** for full 4-Track + 16ch `GM` faders and Dual-Filter topology switches.

![VITALIS 3D-WT Waterfall](../images/vitalis_3d_480.png) ![Dual-Filter Diagram & Mixer Bus](../images/fw_edit_filter.png)

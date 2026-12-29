# Tutorial 02b — Synthesis Engines (Part 2): Physical, Bioacoustic, Sample/Vocal & Drums

Prev: [02 — Synthesis Engines (Part 1)](02_synthesis_engines_guide.md) | [Manual Hub](../MANUAL.md) | Next: [03 — Sound Sculpting](03_sound_sculpting_filters_mod.md)

Part 2 completes the consolidated **`69`-engine (`8` families, `NENGINES = 85`)** roster across Physical Modeling, Bio-Acoustic, Granular/Sample/Vocal, Drums, Spectral/Experimental (`#68..#84`), and per-voice **True Dual-Engine (`ENG B`)** architecture. See also [Tutorial 14 (`MOSAIC`, `ATTRACTOR`, `SPECTRA`)](14_mosaic_attractor_spectra_engines_guide.md), [Tutorial 16 (`TZFM-LPG`, `WIND-BOW`, `TEXTURA`, `BRASS-LIP`, `CHEBYSHEV`, `LPC-BEND`, `PLATE-2D`)](16_west_coast_physical_biomes_engines_guide.md), and [Tutorial 17 (`SUBHARM`, `GENDYN`, `GLISSON`, `BYTEBEAT`, `PHASE-VOC`, `WAVELET`, `RAVE-AI`)](17_spectral_stochastic_neural_engines_guide.md).

---

## 1. Family 4 — `MI/PHY`: Physical, Bioacoustic & Mutable Instruments (`10` engines)

![Engine #62 FAUNA](../images/fw_fauna.png)

| # | Engine | Poly | Signature Architecture & Sound-Design Highlights |
| --- | --- | --- | --- |
| **66** | **`SCANNED`** | 16 | **Scanned Synthesis (`64`-Node 2D Mass-Spring Membrane):** Real-time physical mass-spring surface across 5 topologies (`RING`, `SHEET`, `PIPE`, `BAR`, `DRUM`) with direct touchscreen **touch-to-pluck** excitation & body resonance, 24 presets. |
| **72 / 74 / 82** | **`WIND-BOW` / `BRASS-LIP` / `PLATE-2D`** | 16 / 16 / 12 | Coupled conical/cylindrical bore winds & bowed strings (`#72`), lip-reed brass flare ODE (`#74`), and bilinear 2D FDTD Kirchhoff plate percussion (`#82`, **`10` materials incl. `WOODBX` Cajon & `RATTLE` Quijada**, **`34` presets** incl. `8` Afro-Peruvian patches) — see [Tutorial 16](16_west_coast_physical_biomes_engines_guide.md). |
| **62 / 73** | **`FAUNA` / `TEXTURA`** | 16 | Bioacoustic Animal Physical Modeling (`#62`: `67` presets incl. `FAUNA + MYTHOS`, Macaws, Sirens, Whales, Insects, Primates) and multi-layer procedural weather/environmental biomes (`#73`, `32` presets). |
| **58** | **`FRODHES`** | 16 | **Physical Electric Piano & Mallet:** Velocity-dependent Hertzian hammer, asymmetric 4-mode complex-phasor resonator, magnetic/electrostatic pickup bark, ZDF tone filter & suitcase tremolo/autopan across **5 models** (`MK1 TINE`, `DYNO`, `WURLI`, `VIBES`, `MARIMBA`), 24 presets. |
| **51 / 9** | **`PHYS 2` / `PHYS`** | 8 / 6 | Continuous `STRBOW`, `AIRJET`, `PLUCK+`, `BARBEL`, and Helmholtz **`OCARNA`** vessel flute (w/ edge-tone chiff & dual chamber) + acoustic `BODY` & `SYMP` (`PHYS 2`, **32 presets** incl. 6 Ocarinas); DaisySP/Rings modal & sympathetic strings (`PHYS`). |
| **35 / 38** | **`PRISM` / `MACRO`** | 8–12 | Complete **24-model MI Plaits** (`EDIT > PLAITS+`) and **48-shape MI Braids** at 2× OS (`EDIT > BRAIDS+`). |
| **36 / 37 / 39 / 25** | **`ELEM` / `RINGS` / `BEADS` / `PLAITS`** | 4–12 | MI Elements exciters + Ominous Voice, 6-mode Rings + Dattorro reverb, 12-bank Beads wavetable granular synth, and fast 4-model Plaits (`PL:LIT`). |

### Spotlight: `#62 FAUNA` & `#58 FRODHES`
- **`#62 FAUNA`:** Switch **`PLAY = TUNED`** on `EDIT 1` to play melodies chromatically like a woody flute or glass horn, or flip to **`BIO-CALL`** for natural trills, chirps, and howls modulated by `EXCIT`, `TENSION`, and `TRACHEA`.
- **`#58 FRODHES`:** Shape **`HARD`** and **`BELL`** on `EDIT 1` for Rhodes tine sparkle vs felt warmth, then dial **`TRM RT` / `TRM DP`** and **`DRIVE`** on `EDIT 2` for classic suitcase stereo movement.

![Engine #58 FRODHES](../images/fw_frodhes.png)
![Engine #82 PLATE-2D Afro-Peruvian](../images/fw_plate2d.png)

---

## 2. Family 5 — `SMP/VX`: Samples, Granular, Vocal, Drone, Noise & User DSP (`14` engines)

![Engine #60 GRIMM](../images/fw_grimm.png)
![Engine #65 PULSAR, #66 SCANNED & #67 NEURAL](../images/fw_pulsar.png)

| # | Engine | Poly | Signature Architecture & Sound-Design Highlights |
| --- | --- | --- | --- |
| **67** | **`NEURAL`** | 16 | **Real-Time Neural DDSP & Timbre Waveshaper (`RTNeural::ModelT` + On-Device Latent Bridge):** Dual harmonic DDSP + `RTNeural` static MLP waveshaper synced with Android's on-device **GPU/CPU latent morph vector (`L0..L3`)** (hardware NPU inactive by default under `GPL-3.0-only`) across 8 models (`CELLO`, `SAX`, `FLUTE`, `TRUMPET`, `VOCAL`, `BASS`, `BELL`, `LEAD`), 24 presets. |
| **65** | **`PULSAR`** | 16 | **Pulsar / FOF / VOSIM Time-Grain Synthesis:** Formant-modulated pulsar trains (`DUTY`, `FORMANT`, `MASK` burst patterns, jitter, stereo `SPREAD`, `ADAA2` drive) across 5 pulse windows (`SINE`, `GAUSS`, `DUAL-F`, `VOSIM`, `GLOTT`), 24 presets. |
| **64** | **`NOISE PRO`** | 32 | **Procedural Noise Synthesizer:** **8 algorithms** (`VELVET`, `PERLIN`, `WDF-NZ`, `RESO-3` 3-band Foley bank, `SHPRD`, `CRACKL`, `BITGLCH`, `DUST3D`) across **24 presets**. |
| **63** | **`USER DSP`** | 32 | **Programmable Micro-DSP:** 8 built-in topologies (`VA-FOLD`..`NOISRES`), ZDF SVF + `tanh` drive, 16 presets, & embedded **`UserDspWasm` (`wasm3` v0.5.0) 3-ABI runtime** (`fl_dsp_*`, Plugdata `hvcc`, Faust `.wasm`) across Core, DAW & Android. |
| **60** | **`GRIMM`** | 12 | **Dark Ambient, Dungeon Synth & Deathdream** (`ABYSS`, `CRYPT`, `DREAM`, `CHOIR`): twin detuned dark oscillators + sub-octave shadow + thermal drift, **3-band ghost-choir formants** (`OO -> OH -> AH -> AE -> EE`), tape hiss/dust, wow/flutter saturation & **4-line Hadamard FDN tail**, 24 presets. |
| **50** | **`GRNSM`** | 32 | 8-mode Sampler/Granular/WSOLA (`SAMPLE`, `SCAN`, `CLOUD`, `HIT`, `FREEZE`, `SPLAT`, `STRTCH`, `LIVEIN` `ain1`) across 7 ROM banks, `USR1..USR4` `.wav`, and **clean-room `.sfz` (`SFZ1`) multi-sampling** up to 32 zones (`4 MiB` `.pool`). |
| **52 / 54 / 5** | **`VOX PRO` / `VOX SING` / `VOICE`** | 12–16 | 5-formant FOF across **11 vocal tracts** (`SOPRAN..SPECTR`, `VOX PRO`), 12-voice bilingual ES/EN `<= 60`-char Text-to-Singing with `14` `data_pack/text/*.txt` presets (`VOX SING`), and 3-formant vocal synth (`VOICE`). |
| **4 / 14 / 13** | **`SAMPLE` / `ADPCM` / `SLICE`** | 32 | **`SAMPLE PRO`** (`4`-pt Cubic Hermite, TSVF filter, 64-sample loop crossfade, stereo `WID`, native `.sf2` SoundFont 2.04 + `.sfz` parser, **64 presets** & CC0 Data Pack 2); SNES 32 kHz 4-bit BRR + 8-tap FIR echo (`ADPCM`), and transient beat slicer (`EDIT > SLICES`). |
| **79** | **`LPC-BEND`** | 16 | Linear Predictive Coding formant bank with pitch-bent & circuit-glitched excitation (`26` presets) — see [Tutorial 16](16_west_coast_physical_biomes_engines_guide.md). |
| **84** | **`RAVE-AI`** | 16 | Neural variational timbre latent space steered live via `LiteRT` `rave_tiny_int8.tflite` + SAF `.tflite` picker (`Sound Lab › DSP/AI`) — see [Tutorial 17](17_spectral_stochastic_neural_engines_guide.md). |
| **75 / 76 / 78 / 80 / 81 / 83** | **Family 8 — `Spectral & Experimental`** | 12–16 | **`SUBHARM`** (Trautonium undertones), **`GENDYN`** (Xenakis stochastic), **`GLISSON`** (Roads microsound), **`BYTEBEAT`** (algorithmic bitwise), **`PHASE-VOC`** (128-pt FFT freeze), and **`WAVELET`** (Haar/D4 packets) — see [Tutorial 17](17_spectral_stochastic_neural_engines_guide.md). |

---

## 3. Family 6 — `DRUMS`: Drums & Percussion (`3` engines)

![Engine #10 DRUM AFROPR Kit](../images/fw_drum_afropr.png)

| # | Engine | Poly | Signature Architecture & Sound-Design Highlights |
| --- | --- | --- | --- |
| **10** | **`DRUM`** | 8 | **58 8-lane GM kits** incl. **`AFROPR`** (8-lane Afro-Peruvian physical-acoustic kit: `CAJON`, `BORDO`, `QUIJG`, `QUIJR`, `CAJIT`, `CHECO`, `CAMPA`, `ZAPAT` for *Festejo*, *Landó*, and *Marinera*), `LANES 1..2`, `LANE MIX` & `KIT USR`. |
| **34** | **`DRUM-X`** | 8 | 12 kits continuously morphable between Kit A ↔ Kit B + GW-1 Trap models. |
| **40** | **`HEX`** | 8 | Erica Synths LXR-02 derived 8-lane digital drum synth (`SNAP`, SVF, drive, bitcrush). |

---

## 4. True Dual-Engine Per-Voice Architecture (`EDIT > DUAL ENG` & `DUAL MOD`)

Open **`EDIT > DUAL ENG`** to layer or cross-modulate *any* of the **73 selectable engines (`ENG A`, across all 8 sonic families)** with a per-voice secondary engine **`ENG B`** (`VA`, `WTBL`, `FM2`, `PLCK`, `PRSM`, `SAWS`, `NOIS`) across **5 sample-accurate 44.1 kHz topologies**:
1. **`LYR` (`A + B`):** Balanced parallel layer (stack `PLCK` chimes onto `GRIMM` pads, or `SAWS` under `FRODHES`).
2. **`FLTFM` (`B->FLT`):** Audio-rate Twin Filter cutoff modulation driven by `ENG B`.
3. **`XFM` (`B<>PM`):** Sample-by-sample through-zero phase cross-modulation.
4. **`WRPS` (`WARP X`):** Wavefolder and ring-mod multiplier kernels (`MI Warps`).
5. **`VLKY` (`VEL/KY`):** Velocity or keyboard-pitch crossfade (`XMOD`) between `ENG A` and `ENG B`.

> **Try this right now (Bioacoustic Plucked Pad):** Load **`#62 FAUNA`** (`DAWN WREN`), set `PLAY = TUNED` on `EDIT 1`, open **`EDIT > DUAL ENG`**, set `ENG B = PLCK` with topology **`LYR`**, and blend `MIX` around 35%.

---

Prev: [02 — Synthesis Engines (Part 1)](02_synthesis_engines_guide.md) | [Manual Hub](../MANUAL.md) | Next: [03 — Sound Sculpting](03_sound_sculpting_filters_mod.md)

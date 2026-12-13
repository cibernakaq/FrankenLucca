# Tutorial 17 — Spectral, Stochastic & Neural Engines (`#75..#84`)

Prev: [16 — West Coast, Physical, Biome & LPC](16_west_coast_physical_biomes_engines_guide.md) | [Manual Hub](../MANUAL.md) | Next: [18 — `GEN LAB` (18 Modes) & LiteRT `AI SEQ`](18_genlab_18_modes_and_ai_seq_guide.md)

Explore **Family 8 (`Spectral & Experimental`)** alongside **`#84 RAVE-AI`** (`Family 7`) — spanning Trautonium undertones, Xenakis dynamic stochastic walks, Roads microsound glissons, bitwise Bytebeat, 128-pt Phase Vocoder spectral freezing, Daubechies-4 Wavelets, and real-time LiteRT neural latent injection.

![Sound Lab Neural & DSP/AI](../images/tablet_sound_lab.png)

---

## 1. Engine Roster & Exact `EDIT 1` / `EDIT 2` Controls

| # | Engine | Architecture | `EDIT 1` (`K1..K4`) | `EDIT 2` (`K5..K8`) | Signature Presets |
| --- | --- | --- | --- | --- | --- |
| **75** | **`SUBHARM`** | Mixtur-Trautonium 4-subharmonic undertone engine (`26`) | `SUB MIX`, `DIV SET`, `FORMNT 1`, `FORMNT 2` | `RESO`, `WAVEFORM`, `DRIVE`, `SPREAD` | `SALA TRAUT`, `MIXTUR CHOIR`, `UNDERTONE BS` |
| **76** | **`GENDYN`** | Xenakis dynamic stochastic breakpoint random walk (`26`) | `SEGMENTS`, `DIST`, `TIME STEP`, `AMP STEP` | `BARRIER`, `PITCH LK`, `CUTOFF`, `STEREO W` | `STOCH STRING`, `XENAKIS LEAD`, `CAUCHY ORGAN` |
| **78** | **`GLISSON`** | Roads microsound frequency-sweeping grain swarm (`26`) | `DENSITY`, `GRAIN MS`, `GLIDEAMT`, `SPREAD` | `TIMBRE`, `DIR`, `FREEZE`, `STEREO` | `CURTIS CLDS`, `RISE SHEPRD`, `CRYSTL CHIM` |
| **80** | **`BYTEBEAT`** | Integer bitwise algorithmic oscillator w/ antialiasing (`26`) | `FORMULA`, `RATE/DIV`, `BITMASK`, `PARAM A` | `PARAM B`, `FILTER`, `CRUSH/LP`, `STEREO W` | `42 MELODY`, `SIERPIN ARP`, `ATARI BASS` |
| **81** | **`PHASE-VOC`** | 128-pt real FFT Phase Vocoder analysis-resynthesis (`26`) | `SOURCE`, `FREEZE`, `BLUR`, `FORMANT` | `PITCH/BIN`, `ROBOTIZE`, `SPECTILT`, `STEREO W` | `SPECTRAL FR`, `GHOST CHOIR`, `GREGORN MRP` |
| **83** | **`WAVELET`** | 6-level Haar & Daubechies-4 discrete wavelet packet (`26`) | `MOTHER`, `SCALE TILT`, `DETAIL`, `THRESHOLD` | `MORPH`, `TRANSIENT`, `PITCH/OCT`, `STEREO W` | `MORLET BELL`, `DB4 PAD`, `HAAR ACID` |
| **84** | **`RAVE-AI`** | Neural variational timbre latent space + LiteRT (`26`) | `MODEL`, `LATENT X`, `LATENT Y`, `DIFFUSION` | `HARMONIC`, `NOISE EXC`, `FORMANT`, `STEREO W` | `NEURAL VLN`, `LATENT SAX`, `GLASS MORPH` |

---

## 2. Undertones, Stochastic Walks & Microsound (`#75`, `#76`, `#78`, `#80`)

- **`#75 SUBHARM`:** Combines subharmonic division ratios (`DIV SET`) with twin formant resonators (`FORMNT 1`, `FORMNT 2`). Dial `SUB MIX` around `72` on `MIXTUR CHOIR` to balance crisp organ formants above deep undertone chords.
- **`#76 GENDYN`:** Turn `PITCH LK` high to lock Xenakis's Brownian/Cauchy walk to clean musical semitones (`STOCH STRING`), or reduce `PITCH LK` and widen `BARRIER` + `TIME STEP` for raw evolving micro-timbral clusters (`SWARM PAD`).
- **`#78 GLISSON` & `#80 BYTEBEAT`:** Morph short sweeping grains with `GLIDEAMT` + `DIR` on `#78 GLISSON` (`CURTIS CLDS`), or switch `FORMULA` (`42 MELODY`, `SIERPIN ARP`) and adjust `CRUSH/LP` on `#80 BYTEBEAT` to keep retro bitwise spectra warm and controlled.

> **Try this right now (Frozen Cathedral Swarm):** Load **`#81 PHASE-VOC`** preset **`GHOST CHOIR`**, hold a lush minor 9th chord, slowly bring up **`FREEZE`** (`92`) and **`BLUR`** (`68`), then sweep **`FORMANT`** (`44 → 82`) to glide vocal partials continuously.

---

## 3. Spectral Transform & Multiresolution Synthesis (`#81 PHASE-VOC`, `#83 WAVELET`)

- **`#81 PHASE-VOC`:** Use **`SPECTILT`** for dark vs crystalline harmonic balance, dial **`ROBOTIZE`** for phase-locked metallic vocoder timbres (`METAL VOCOD`), and combine **`PITCH/BIN`** with **`FREEZE`** for endless spectral sustain.
- **`#83 WAVELET`:** Toggle wavelet mothers (`MOTHER`: Haar, Daubechies-4, Symlet, Morlet, Ricker), carve sparse noise/partials via **`THRESHOLD`**, and dial **`TRANSIENT`** + **`DETAIL`** to emphasize crisp mallet spikes vs soft continuous pads (`DB4 PAD`).

---

## 4. Steering `#84 RAVE-AI` Live with `LiteRT` in `Sound Lab › DSP/AI`

1. Select **`#84 RAVE-AI`** on your active track (e.g., `NEURAL VLN`, `LATENT SAX`, or `ANGEL CHOIR`).
2. Open **Sound Lab (`LAB`) → `DSP/AI`** and scroll to the **`#84 RAVE-AI NEURAL LATENT`** card.
3. Choose one of the **8 neural archetypes** (such as `NEURAL WARM`, `GLASS CHOIR`, `ACID METALLIC`, or `SUB CELLO`), tweak **`Timbre` / `Brightness` / `Morph` / `Warmth` / `Jitter`**, or load your own `.tflite` latent model via the **SAF `.tflite` Picker**.
4. Tap **`INJECT → #84`** to run **`rave_tiny_int8.tflite`** via `LiteRT` (`NPU → GPU → CPU`) and stream all **16 latent dimensions** lock-free into `#84 RAVE-AI` (`fl_rave_inject_latent`) with zero audio glitches.

---

Prev: [16 — West Coast, Physical, Biome & LPC](16_west_coast_physical_biomes_engines_guide.md) | [Manual Hub](../MANUAL.md) | Next: [18 — `GEN LAB` (18 Modes) & LiteRT `AI SEQ`](18_genlab_18_modes_and_ai_seq_guide.md)

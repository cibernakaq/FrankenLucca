# Tutorial 24a — `#84 RAVE-AI v2` & `#81 PHASE-VOC v2`: Live Neural Timbre Transfer & Sidechain Spectral Morphing

Prev: [23c — SWARM-3D Binaural Spatial](23c-swarm3d-binaural-spatial.md) | [Manual Hub](../MANUAL.md) | Next: [24b — PLATE-2D, PHYS 2 & PULSAR v2](24b-plate2d-phys2-pulsar-acoustics.md)

**Learning Goal:** Sculpt living neural textures with **`#84 RAVE-AI v2`** (`12` timbre models + 2D latent space + live sidechain transfer) and perform click-free spectral freezing, cross-track morphing, and pitch/formant shifts with **`#81 PHASE-VOC v2`**.

> **Try this right now (Real-Time Cross-Track Morphing):**
> 1. Load **`#81 PHASE-VOC`** and pick **`27: MORPH:VOX X ICE`** or **`30: MORPH:SIDECHAIN`**. Play rapid staccato jumps and held triads across octaves: continuous 1280-sample STFT priming keeps note transitions clean and artifact-free.
> 2. Switch to **`#84 RAVE-AI`**, load **`0: NEURAL VIOLIN`** or **`27: LIVE TIMBRE WATER`**, and turn **`LATENT X` (`K2`)** and **`LATENT Y` (`K3`)** slowly while sustaining a chord to morph continuously between harmonic body and noisy textural timbre.

---

## 1. `#84 RAVE-AI v2` Architecture & `12` Neural Models

```text
  Note Pitch / Live Sidechain Envelope (ul_trk_sc_ring) / Audio-In
        │
        ▼
  Latent Space Encoder / 2D Warp (LATENT X · LATENT Y)
        │
        ├─▶ Multi-Band Harmonic Partial Bank (HARMONIC)
        └─▶ Noise Envelope Generator & Excitation (NOISE EXC)
                  │
                  ▼
       Causal Convolutional Decoder + FORMANT Shift + DIFFUSION ──▶ STEREO W Out
```

`#84 RAVE-AI v2` (`32` factory presets) pairs clean-room variational latent decoding with live inter-track sidechain transfer across **`12` `MODEL` packs**:
- **Orchestral & Electronic:** `VIOLIN`, `TENOR`, `GLASS`, `TAKO`, `SYNTH`, `GUITAR`, `BRASS`, `CHOIR`
- **Abyssal & Foley Transfer:** `ABYSS H2O`, `SCRAP MTL`, `CHITIN`, `ELDRITCH`

| Knob | Parameter | Sound-Design Role |
| --- | --- | --- |
| `K1` | **`MODEL`** (`0..11`) | Selects one of the 12 latent harmonic + noise transfer models. |
| `K2` | **`LATENT X`** (`-64..+63`) | Shifts latent timbral axis (brightness, bow pressure, metallic density). |
| `K3` | **`LATENT Y`** (`-64..+63`) | Shifts secondary latent morphology (grain clustering, formant curve). |
| `K4` | **`DIFFUSION`** (`0..127`) | Blurs inter-frame spectral envelopes for lush pads vs. tight transient articulation. |
| `K5` | **`HARMONIC`** (`0..127`) | Balance of pitched tonal harmonic partials (`#0..#15`). |
| `K6` | **`NOISE EXC`** (`0..127`) | Stochastic excitation layer (breath, water turbulence, chitin ticks). |
| `K7` | **`FORMANT`** (`-64..+63`) | Independent spectral throat/body scaling without detuning pitch. |
| `K8` | **`STEREO W`** (`0..127`) | Binaural decorrelation width across even/odd neural channels. |

---

## 2. `#81 PHASE-VOC v2` (`33` Presets) — Spectral Freeze, Morph & Sidechain

`#81 PHASE-VOC v2` (`1024`-pt RealFFT phase vocoder, `33` factory presets) selects from **`12` `SOURCE` generators** (`SAW`, `SUPERSAW`, `CHOIR`, `BELL`, `GLASS`, `CELLO`, `ORGAN`, `SONAR`, plus 4 dual-source spectral morphs **`MRP:VOX*ICE`**, **`MRP:SUB*MTL`**, **`MRP:CHR*VOD`**, **`MRP:SC*ABYS`**):

| Control | Function | Practical Sweet Spot |
| --- | --- | --- |
| **`FREEZE` (`K2`)** | Captures and holds spectral magnitudes (`>96` locks frame cleanly). | Use `20–50` for moving smears; `110–127` for crystalline frozen clouds. |
| **`BLUR` (`K3`)** | Smooths spectral peaks across neighboring FFT bins. | `45–80` melts harsh partials into choral glass pads. |
| **`FORMANT` (`K4`)** | Shifts spectral envelope independently of fundamental pitch. | `-28..-10` darkens vocals into baritone hulls; `+18..+36` brightens flutes. |
| **`PITCH/BIN` (`K5`)** | Integer/fractional harmonic bin rescaling (`±24` range). | `±12` or `±19` creates octave/fifth spectral doubling inside one voice. |
| **`ROBOTIZE` (`K6`)** | Resets bin phases at the note pitch period for mechanical speech/tones. | `70–115` turns `MRP:CHR*VOD` or `GLASS` into clean talk-box spectra. |
| **`SPECTILT` (`K7`)** | Pre/post spectral slope tilt (`-64` deep sub warmth .. `+63` glassy air). | `-24` warms abyssal drones; `+18` highlights icy bell air. |

---

## 3. Sidechain Spectral & Neural Recipes

| Goal | Engine & Preset | Sidechain / Key Tweaks | Result |
| --- | --- | --- | --- |
| **Audio-Driven Water Monster** | **`RAVE-AI` `27: LIVE TIMBRE WATER`** | `MODEL=ABYSS H2O`, `NOISE EXC=88`, play T2 bass beneath | Wet underwater bubble transfer locked to input energy. |
| **Frozen Cathedral Morph** | **`PHASE-VOC` `27: MORPH:VOX X ICE`** | `FREEZE=72`, `BLUR=58`, `STEREO W=104` | Shimmering choir-into-ice glass pad with crisp note changes. |
| **Live Sidechain Spectral Choir** | **`PHASE-VOC` `30: MORPH:SIDECHAIN`** | `SOURCE=MRP:SC*ABYS`, `ROBOTIZE=64`, drive another track | Active track's harmonics imprint onto held `PHASE-VOC` chords. |

**Next:** [24b — `PLATE-2D`, `PHYS 2` & `PULSAR v2`](24b-plate2d-phys2-pulsar-acoustics.md) — Explore Afro-Peruvian & Andean physical acoustics, two-stage realistic flute breath, and microsound pulsars.

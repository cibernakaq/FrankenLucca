# Tutorial 13 — Hexagon NPU AI, `Neural-INR` Wavetables & `NN-AMP`

Prev: [12 — 20-Band Vocoder (`MIC`, `WAV/MP3/FLAC/OGG` & Sidechain)](12_vocoder_wav_mp3_mic_sidechain_guide.md) | [Manual Hub](../MANUAL.md) | Next: [14 — `#68 MOSAIC`, `#69 ATTRACTOR`, `#70 SPECTRA` & Visual Renovation](14_mosaic_attractor_spectra_engines_guide.md)

*Run hardware-accelerated `Google AI Edge LiteRT` + `Qualcomm QNN Hexagon HTP` NPU wavetable, latent timbre, groove, and DDSP inference right inside **FrankenLucca Studio `4.0.0`**, stream custom 32-node `Neural-INR` waves live into `#67 NEURAL`, steer `#84 RAVE-AI`, and drive 5 zero-latency `NN-AMP` tonal stages.*

---

## Architecture: Zero-Click Hardware Acceleration in Standard APK

FrankenLucca Studio embeds `litert:2.4.1`, `litert-api:2.4.1`, and `litert-npu-runtime-qualcomm:2.4.1` alongside the quantized `neural_inr_q8.tflite` model (`assets/neural_inr_q8.tflite`):
- **Supported Snapdragon Hexagon HTP Tablets (`QNN HTP`):** Automatically executes INT8 `Neural-INR` wavetable & 24-mode DDSP inference on the Hexagon NPU in `HIGH_PERFORMANCE` mode via `HexagonQnnRunner`.
- **Non-Hexagon Devices (`GPU` → `CPU` → `LOCAL Q8`):** Gracefully falls back across LiteRT GPU, LiteRT CPU, or the zero-dependency INT8 SIREN + DDSP modal kernel (`LOCAL Q8`) — never stalling or silencing the audio thread.

![Neural Synthesizer & RTNeural DDSP](../images/fw_neural.png)

---

## Step 1 — Generating & Streaming a `Neural-INR` 32-Node Wavetable

1. Open **Sound Lab** (`SLAB`) and switch to either **`MB/NN`** or **`DSP/AI`**.
2. Pick **`NEURAL`** (`#67 NEURAL`) on your active track (`T1..T4`), or use the engine dial (`K2`) to select **`#67 NEURAL`** on the `480×360` screen.
3. Under **HEXAGON NEURAL-INR 32-NODE WT**, pick your visualizer mode (**`WAVE`**, **`3D-WT`**, **`SPEC`**, or **`XY`**) — toggling updates both Android and the firmware screen (`op 82` / `0x52`).
4. Tap **`SYNC NPU`** to invoke `HexagonQnnRunner` asynchronously off the audio thread and preview the live accelerator badge (for example `HEXAGON NPU (QNN HTP)` or `LOCAL Q8`) with measured inference time (`us`).
5. Tap **`Stream Hexagon WT → Core`** (`ED_CRV op 127` / `0x7F`) to transmit all 32 control nodes + `DDS MODAL` partial gain directly to the C core, where Catmull-Rom cubic interpolation expands them to a 256-sample single-cycle wavetable (`NRL_NEUR_WT`)!

![Sound Lab Hexagon NPU & Insert Chain](../images/tablet_sound_lab.png)

---

## Step 2 — Exploring `#67 NEURAL` & `NN-AMP` Models (`0..4`)

| `#67 NEURAL` Models (`NRL_MODEL`) | Character & Best Use |
| --- | --- |
| `0..7` (`NEURAL FORM` .. `DDSP STRINGS`) | Harmonic + noise + waveshaper latents (`Latent 8` via `op 122`) |
| `8` **`NEUR-WT`** (`NRL_NEUR_WT`) | Live 32-node Hexagon `Neural-INR` wavetable oscillator + DDSP filter |
| `9` **`DDSP-PRC`** (`NRL_DDSP_PERC`) | 24-mode DDSP inharmonic percussion resonators (metallic & mallet hits) |

On any track's **`INSERT 1..3`** (`IT_NNTUBE` or Sound Lab **`MB/NN`**), dial **`NN-AMP`** across five neural nonlinearity curves (`UL_NN_MODEL_N = 5`):
- `0` **`OFF`** · `1` **`NN-TUBE`** (even-order triode warmth) · `2` **`NN-TAPE`** (soft hysteresis compression) · `3` **`NN-FUZZ`** (asymmetric silicon clip) · `4` **`NN-CRISP`** (treble-focused harmonic exciter).

---

## Step 3 — `#84 RAVE-AI` Latent Space & `Sound Lab › AI SEQ` (`v4.00 / 4.0.0`)

- **`#84 RAVE-AI` (`Sound Lab › DSP/AI`):** Embeds quantized **`rave_tiny_int8.tflite` (`46,016` bytes)** alongside a SAF **`.tflite` Model Picker** to compute real-time 16-D neural timbre latents (or pick `8` curated archetypes) and stream them lock-free over `fl_rave_inject_latent` directly into engine `#84 RAVE-AI`.
- **`AI SEQ` (`Sound Lab › AI SEQ`):** Embeds quantized **`symbolic_groove_int8.tflite` (`294,048` bytes)** driving native C++ **`SymbolicGrooveEngine`** over LiteRT (`NPU -> GPU -> CPU`) for micro-timing/velocity humanization (**`GROOVE2G`**, `5` styles) and scale-locked masked melody fill (**`INPAINT`**, preserving unmasked steps bit-for-bit).

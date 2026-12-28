# NPU Studio Forge (Offline) — Go/No-Go License, RAM & Thermal Gate (`v5.45`)

> **Verdict:** **CONDITIONAL GO (User-Imported SAF Model Architecture Only)** — Do **NOT** bundle large generative diffusion or singing-voice weights inside the GPL-3.0-only APK.

## 1. License Compatibility Audit (`GPL-3.0-only`)

| Candidate Model Class | Typical Weights License | Bundling in GPL-3.0 APK | Decision |
| :--- | :--- | :--- | :--- |
| **Audio Embedding Encoder (`16-dim` for `#68 MOSAIC v2`)** | Apache-2.0 / MIT (tiny open encoder) | **Compatible** (code + optional pack) | **GO (`P4`)** — `ul_mosaic_embed.h` + graceful `"NPU REQUIRED — OFF"` spectral fallback. |
| **Few-Step Flow/Diffusion One-Shot Generator (`Stable Audio Open Small` class)** | Community / Non-Commercial (e.g., Stability Community License) | **INCOMPATIBLE** with redistribution inside GPL-3.0 commercial/free APK | **NO-GO for bundling** → **GO via SAF user-supplied `.tflite`/`.litert` import** (`Documents/FrankenLuccaWorkspace/data/models/`). |
| **Phoneme-to-Singing (`DiffSinger`-class)** | Apache-2.0 code; dataset-dependent voicebank weights | **Code compatible; voicebanks vary** | **NO-GO for bundling** → **GO via SAF user-imported voicebank** exporting WAV stems to `#4 SAMPLE PRO` / `#50 GRNSM`. |

## 2. Tablet RAM & Thermal Budget (`8 GB` Mid-to-High ARM64 Target)

| Pipeline Mode | Peak RAM (Quantized INT8/FP16) | Runtime Constraint |
| :--- | :--- | :--- |
| `P4` Embedding Indexer (offline on sample load) | `~45 MB` | Safe concurrently with `32v` audio engine (`<2 ms` frame inference). |
| `P5` Offline One-Shot Diffusion (`4-8` steps) | `650 MB – 1.4 GB` | **Offline Forge Only** — pause heavy 8-track playback or run in background coroutine, output `.wav` directly to `/data/samples/` (`#4 SAMPLE PRO` / `#50 GRNSM`). |
| `P6` Offline Singing Phrase Generator | `300 – 700 MB` | **Offline Forge Only** — render MIDI + lyrics to `.wav` stem, auto-load in `#4 SAMPLE PRO` or `#50 GRNSM`. |

## 3. Graceful Degradation Contract
Devices without Hexagon HTP / MediaTek NeuroPilot NPU keep **`100%`** of core synthesis, `60` FX, `1024`-step SEQ, `FL-AUTO`, and `#68 MOSAIC v2` spectral matching operational, displaying **`"NPU REQUIRED — OFF"`** in `DECK > DSP/AI` with zero xruns.

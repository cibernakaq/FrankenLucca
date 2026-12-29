# NPU Studio Forge (Offline) — Architecture, License & Hardware Gate (`v5.54` / `Studio 5.5.8`)

> **Status:** **SHIPPED (`FrankenLucca Unleashed v5.54` / `FrankenLucca Studio 5.5.8`, `versionCode = 79`)** — User-imported SAF model pack architecture + **1-tap GitHub downloads** for the 3 OSI-licensed official `.tflite` packs (`P4`/`P5`/`P6`), running **GPU-first (`LiteRT 2.4.1` ML Drift on Adreno / Mali–Immortalis + `XNNPACK CPU`; hardware NPU inactive by default under `GPL-3.0-only`)**. See [Tutorial 33b — `NPU Studio Forge` Offline AI Packs](tutorials/33b_npu_studio_forge_offline_ai_packs.md) for the complete user workflow and `manifest.json` Schema v1 spec.

## 1. License Compatibility Audit (`GPL-3.0-only`)

| Candidate Model Class | Typical Weights License | Bundling in GPL-3.0 APK | Decision |
| :--- | :--- | :--- | :--- |
| **Audio Embedding Encoder (`16-dim` for `#68 MOSAIC v2`)** | Apache-2.0 / MIT (tiny open encoder) | **Compatible** (code + optional pack) | **GO (`P4`)** — `ul_mosaic_embed.h` + graceful `"NPU REQUIRED — OFF"` spectral fallback. |
| **Few-Step Flow/Diffusion One-Shot Generator (`Stable Audio Open Small` class)** | Community / Non-Commercial (e.g., Stability Community License) | **INCOMPATIBLE** with redistribution inside GPL-3.0 commercial/free APK | **NO-GO for bundling** → **SHIPPED via SAF user-supplied `.tflite` pack import** (`Documents/FrankenLuccaWorkspace/data/ai_models/`). |
| **Phoneme-to-Singing (`DiffSinger`-class)** | Apache-2.0 code; dataset-dependent voicebank weights | **Code compatible; voicebanks vary** | **NO-GO for bundling** → **SHIPPED via SAF user-imported voicebank** exporting WAV stems to `#4 SAMPLE PRO`, `#50 GRNSM`, `#13 SLICE`, or `#68 MOSAIC v2`. |

## 2. Tablet RAM & Thermal Budget (`8 GB` Mid-to-High ARM64 Target)

| Pipeline Mode | Peak RAM (Quantized INT8/FP16) | Runtime Constraint |
| :--- | :--- | :--- |
| `P4` Embedding Indexer (offline on sample load) | `~45 MB` | Safe concurrently with `32v` audio engine (`<2 ms` frame inference). |
| `P5` Offline One-Shot Diffusion (`2–8` steps) | `650 MB – 1.4 GB` | **Offline Forge Only** — auto-pauses audio when `estimatedPeakRamMb >= 500 MB`, exports `.wav` directly to `/data/samples/`. |
| `P6` Offline Singing Phrase Generator | `300 – 700 MB` | **Offline Forge Only** — sequential `acoustic.close()` before `vocoder.open()`, exports `.wav` stem & auto-loads via `op 94 sub 54`. |

## 3. Shipped Implementation Summary (`v5.54` / `Studio 5.5.8`)

| Gate | Shipped Module | Enforced Contract |
| :--- | :--- | :--- |
| **Manifest & License Gate** | `forge/ForgeModelManifest.kt` | `schemaVersion: 1`, `packId`, `defaultSteps` `2..8`, relative POSIX path traversal check, `TFL3` header magic, non-OSI weights rejected inside APK assets. |
| **Official 1-Tap Downloader** | `forge/ForgeOfficialPackDownloader.kt` | Downloads official OSI-licensed `P4`/`P5`/`P6` `.tflite` packs from GitHub Releases directly into `data/ai_models/`. |
| **LiteRT 2.4.1 GPU-First Runtime** | `forge/NpuForgeRunner.kt` & `MosaicEmbeddingIndexer.kt` | Default delegate order **`GPU → opportunistic NPU → CPU`**: **ML Drift GPU (`litert-gpu:2.4.1`, `1–2 ms` verified on `OPD2514` / `SM8850P`)** + **`XNNPACK CPU` (`0–1 ms`)**. Hardware NPU remains inactive by default because proprietary `com.qualcomm.qti:qnn-runtime` is incompatible with `GPL-3.0-only`. |
| **SAF Streaming Importer** | `forge/ForgeModelPackImporter.kt` | `64 KiB` streaming `.zip` / folder copy into `Documents/FrankenLuccaWorkspace/data/ai_models/<packId>/` + one-time SPDX acknowledgment. |
| **Thermal & RAM Guard** | `forge/ForgeDeviceGuard.kt` | Blocks renders at thermal `SEVERE` (`3+`), enforces `availMem >= estimatedPeakRamMb + 512 MB`, auto-pauses playback at `>= 500 MB`. |
| **Sequential `P5`/`P6` Runner** | `forge/NpuForgeRunner.kt` | `P5` `2–8` step loop; `P6` closes `acoustic` interpreter completely before opening `vocoder`. |
| **Atomic WAV Export & Load** | `forge/ForgeWavExporter.kt` + Core `ul_v536_sysex.c` (`op 94 sub 54`) | `-1.5 dBFS` `44.1 kHz` PCM16 WAV + `smpl` root note (`<= 2 MiB` `FS1_BUF_CAP`), atomic rename, live load into `#4 SAMPLE`, `#50 GRNSM`, `#13 SLICE`, or `#68 MOSAIC`. |
| **Compose UI Surface** | `ui/faceplate/NpuForgeDeckCard.kt` | Mounted inside **`DECK > DSP/AI`** (`SoundLabV100Panels.kt`) with live Hexagon HTP / MediaTek NeuroPilot / GPU status badge. |

## 4. Graceful Degradation Contract
Devices lacking an accelerated delegate keep **`100%`** of core synthesis, `61` active FX (`62` slots), `1024`-step SEQ, `FL-AUTO`, and `#68 MOSAIC v2` spectral matching operational, running seamlessly on **`XNNPACK CPU`** with zero xruns.

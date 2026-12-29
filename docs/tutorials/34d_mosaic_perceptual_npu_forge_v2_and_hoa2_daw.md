# Tutorial 34d — Frontier Audio: `MOSAIC` 16D Indexing, `NPU Forge v2`, Stereo `FEM 3D` & `HOA2` DAW Buses

**Reading time:** ~6 minutes · **Level:** Advanced · **Surfaces:** Studio `DECK`, Core FX & Native DAW (`VST3`/`CLAP`/`LV2`)

This guide covers the complete **end-to-end frontier audio pipeline**: perceptual 16-dim grain mosaicking, multi-tensor offline neural synthesis, true stereo cavity/tube processing, and 9-channel **2nd-Order Ambisonics (`HOA2`)** DAW routing.

---

## 1. Index `#68 MOSAIC v2` with Aligned 16D Perceptual Embeddings

In **`DECK` → `MUTATE / SEQ`**, find the **`MOSAIC`** control row (`Ola4DspDeckCard`):

- Tap **`INDEX MOSAIC (64)`** to run off-main-thread indexing. Studio inspects the newest `.wav` in `data/samples/` (or falls back to the built-in 64-atom tonal/percussive perceptual corpus), computes **L2-normalized 16-dim vectors** (`8` log-band MFCCs, `4` pitch-class chroma quadrants, centroid, flatness, flux, and RMS), and uploads all 64 slots via **`ED_CRV op 94 sub 52 mode 2`**.
- If you place a compatible `.tflite` embedder inside `data/ai_models/mosaic_embed/`, Studio probes **`GPU → opportunistic NPU → CPU`** automatically — running on **Adreno GPU (Snapdragon)** or **Mali / Immortalis GPU (MediaTek)** via ML Drift, with **hardware NPU inactive by default** under `GPL-3.0-only` (and honestly disabling auto-fallback so the status label reflects the real accelerator used).
- Core `#68 MOSAIC v2` queries the exact same 16D basis via **`ul_mosaic_embed_topk()`** (`k ≤ 6` cosine ranking with round-robin repetition avoidance). Tap **`CLR`** at any time to return to classic Euclidean spectral matching.

---

## 2. Generate One-Shots & Singing Voices with `Studio Forge v2` (GPU/CPU)

Open **`DECK` → `DSP / AI` → `STUDIO FORGE (AI · GPU/NPU)`** (pinned at the very top of the drawer, `op 94 sub 54` auto-load):

- **Schema v2 multi-tensor packs** (`inputContract`) support full conditioning while remaining compatible with schema v1 packs:
  - **`ONE-SHOT (P5)`:** Enter a **`Prompt`**, roll a deterministic **`SEED`**, choose **`2 / 4 / 6 / 8` steps**, and run Rectified-Flow Euler integration (`x_{k+1} = x_k + Δt · g · v_θ(x_k, t_k, c)`) from a Box-Muller Gaussian latent.
  - **`SINGING (P6)`:** Enter EN/ES **`Lyrics`**, pick a base MIDI note (`N:48..72`) and **`BPM`**. A built-in rule-based G2P encoder generates phoneme IDs, durations, and vibrato F0 contours. The acoustic model closes strictly **before** the vocoder opens to keep tablet RAM bounded.
- Generated WAVs are peak-normalized (`-1.5 dBFS`), mirrored to your active SAF workspace if enabled, and **auto-loaded** straight into `SAMPLE`, `GRNSM`, `SLICE`, or `MOSAIC` slots `1–4`.
- **1-Tap `PROBE SILICON` & `COPY REPORT` (`Studio 5.5.7`):** Tests `NPU`, `GPU`, and `CPU` strictly with `disableAutoFallbackToCpu()` using the embedded pure-**`INT8` `probe_int8.tflite` (`1,248 B`)** first plus an **`FP32:`** comparison (`microflow_oneshot_v2.tflite` or `probe_identity.tflite`), captures **`NativeLog:`** immediately after the NPU attempt (before GPU/CPU logs rotate the ring tail), and displays a clear note explaining why **ML Drift GPU (`1–2 ms` on `SM8850P`)** is the active `GPL-3.0-only` primary hardware path (proprietary `com.qualcomm.qti:qnn-runtime` is intentionally excluded).

> **Hardware honesty (NPU inactive by default):** Hardware NPU execution (Hexagon HTP / MediaTek NeuroPilot APU) is **inactive by default** in `GPL-3.0-only` APKs because vendor NPU runtimes (`com.qualcomm.qti:qnn-runtime`) are proprietary. Models execute on **Adreno GPU (Snapdragon)** or **Mali / Immortalis GPU (MediaTek)** via LiteRT 2.4.1 ML Drift (`1–2 ms` on `SM8850P`) + **XNNPACK CPU** (`0–1 ms`) with zero audio xruns.

---

## 3. Stereo `FEM 3D` / `TUBE RACK` & `HOA2` 9-Ch DAW Buses

- **`FEM 3D` & `TUBE RACK`:** Independent Left/Mid and Right/Side filter states eliminate stereo crosstalk. Adjust **`SIZE`**, **`DAMP`**, and **`MIX`** directly in `DECK` while watching live **`mode_rms[0..15]`** modal bars on Core `GR_FEM3D`.
- **Spatial Modes (`STD / FOA / VBAP / HOA2`):** **`FDN8`** reverb projects into both 4-ch **FOA** (`W, Y, Z, X`) and 9-ch **HOA2** (`W, Y, Z, X, V, T, R, S, U` ACN/SN3D) buses.

```mermaid
flowchart LR
  TRK["8 Tracks + FDN8 Reverb"] --> ST["Bus 0: Stereo (2 ch)"]
  TRK --> FOA["Bus 1: FOA ACN/SN3D (4 ch)"]
  TRK --> HOA2["Bus 2: HOA2 ACN/SN3D (9 ch)"]
```

| DAW Format | Stereo Main | FOA Aux (`4 ch`) | HOA2 Aux (`9 ch`) |
|---|---|---|---|
| **VST3** | Bus 0 (`L/R`) | Bus 1 (`kAmbiFOA`) | Bus 2 (`kAmbiHOA2`) |
| **CLAP** | Port 0 | Port 1 | Port 2 |
| **LV2** | Ports `out_l/r` | Optional `out_foa_w/y/z/x` | Optional `out_hoa_v/t/r/s/u` |

---

## Try This Right Now

1. Select **`#68 MOSAIC`**, tap **`INDEX MOSAIC (64)`**, and verify the readout switches to **`MOSAIC EMBED (64)`**. Play slow chords and sweep X/Y to hear cosine-grouped grain neighborhoods.
2. Insert **`FEM 3D` (`BELL` cavity)** on a stereo pluck, adjust **`SIZE`** and **`DAMP`**, and watch the Core LCD modal energy bars respond to your live playing.
3. Load the **`FrankenLucca`** VST3/CLAP/LV2 plugin in your DAW, set Track 1 spatial mode to **`HOA2`**, and route Auxiliary Bus 2 (`9 ch`) into your Ambisonics decoder (e.g., IEM / Sparta / Reaper ReaSurroundPan).

---

[← Tutorial 34c](34c_engine_deep_parity_b3_subharm_wseq_slice_seeds_vector.md) | [Tutorials Hub](00a_workstation_fundamentals_signal_flow.md)

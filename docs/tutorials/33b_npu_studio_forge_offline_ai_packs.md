# `NPU Studio Forge` — Offline AI One-Shots & Neural Singing Packs

> **Prev:** [33a — Native `800×600` LCD Pages & `SMAT 40` Bridges](33a_core_800x600_lcd_pages_and_smat_bridges.md) | **Hub:** [MANUAL.md](../MANUAL.md) | **Next →** [33c — Spatial `FOA`/`VBAP` & FDN8 DAW Bus](33c_spatial_foa_vbap_and_daw_bus.md)

**`STUDIO FORGE (AI · GPU/NPU)`** inside **`DECK > DSP/AI`** uses your tablet's **GPU via LiteRT 2.4.1 ML Drift** (**Adreno GPU** on Snapdragon tablets, **Mali / Immortalis GPU** on MediaTek tablets) backed by **XNNPACK ARM64 NEON CPU** as an **offline sound generator** that renders custom one-shots (`P5`) and neural singing stems (`P6`) straight to `44.1 kHz` `.wav` files — then **atomically loads them** into **`#4 SAMPLE PRO`**, **`#50 GRNSM`**, **`#13 SLICE`**, or **`#68 MOSAIC v2`**. *(Hardware NPU execution is **inactive by default** under `GPL-3.0-only`.)*

---

## 1. GPL-3.0 Compliance & Why Packs Are User-Imported

Large diffusion and singing-voice weights often carry non-commercial or community licenses that are incompatible with redistribution inside a **`GPL-3.0-only`** APK. To keep FrankenLucca 100% legally clean:

- **Zero generative weights are bundled** inside FrankenLucca Studio.
- You supply compatible quantized `.tflite` packs yourself via Android SAF (**`Import .zip`** or **`Import Folder`**), stored under `Documents/FrankenLuccaWorkspace/data/ai_models/<packId>/`.
- On first use, Studio displays the pack's `licenseSpdx` and `licenseNotice` for a one-time acknowledgment before unlocking generation.

---

## 1b. 1-Tap Official Open-Source Packs (GitHub Releases)

Just like the Surge XT expansion pack, **FrankenLucca Studio** ships three lightweight, **OSI-licensed** official companion packs hosted directly on GitHub Releases (`cibernakaq/FrankenLucca`, pinned to `v5.50` in `Studio 5.5.1+`) so the APK stays clean and minimal. Runtime inference uses **LiteRT 2.4.1** in **`GPU → opportunistic NPU → CPU`** order — **ML Drift GPU (`litert-gpu:2.4.1`, `libLiteRtClGlAccelerator.so`, `1–2 ms` on Snapdragon 8 Elite `SM8850P`)** is the 100% `GPL-3.0-only` primary hardware accelerator, backed by instant **XNNPACK CPU** (`0–1 ms`):

| Pack | License | Archive Name | One-Tap Button |
| :--- | :--- | :--- | :--- |
| **`P4` MOSAIC 16D Embedder** | `Apache-2.0` | `frankenlucca-ai_pack-p4_mosaic_embed.zip` | **`DL P4`** (`DECK > DSP/AI` / `OLA4`) |
| **`P5` Micro-Rectified-Flow One-Shot** | `MIT` | `frankenlucca-ai_pack-p5_oneshot_flow.zip` | **`DL P5 (GITHUB)`** (`NPU STUDIO FORGE`) |
| **`P6` Micro-Singing EN/ES (`acoustic` + `vocoder`)** | `Apache-2.0` | `frankenlucca-ai_pack-p6_singing_en_es.zip` | **`DL P6 (GITHUB)`** (`NPU STUDIO FORGE`) |

- All three packs are generated reproducibly by `tools/forge_packs/build_p4_mosaic_pack.py`, `build_p5_microflow_pack.py`, and `build_p6_singing_pack.py` (using our zero-dependency `tflite_fb_builder.py` Schema v3 `TFL3` emitter) and verified via `python tools/forge_packs/verify_forge_pack.py --all`.
- Use **`VERIFY PACK`** inside `NPU STUDIO FORGE` to confirm `TFL3` integrity and inspect the active hardware delegate (`NPU` / `GPU` / `CPU`).
- For external third-party models (*Stable Audio Open Small* / *DiffSinger*), see [`tools/forge_packs/RECIPE_STABLE_AUDIO_AND_DIFFSINGER.md`](../../tools/forge_packs/RECIPE_STABLE_AUDIO_AND_DIFFSINGER.md).

## 2. `manifest.json` Schema v1 / v2 (Exact Specification)

Every model pack folder (or `.zip` archive root) requires a valid **`manifest.json`**:

```json
{
  "schemaVersion": 1,
  "packId": "my-oneshot-flow-v1",
  "displayName": "Percussive Flow INT8",
  "kind": "P5_ONESHOT",
  "licenseSpdx": "Apache-2.0",
  "licenseNotice": "User-supplied quantized model weights.",
  "estimatedPeakRamMb": 640,
  "defaultSteps": 4,
  "sampleRate": 44100,
  "files": [
    { "role": "denoiser", "path": "models/denoiser_int8.tflite", "sha256": "" }
  ]
}
```

| Field | Rules & Validation |
| :--- | :--- |
| **`schemaVersion`** | Must be `1`. |
| **`packId`** | `1..64` chars (`a-z`, `A-Z`, `0-9`, `.`, `_`, `-`). |
| **`kind`** | **`P5_ONESHOT`** (few-step Flow/Diffusion one-shot) or **`P6_SINGING`** (requires **both** `acoustic` and `vocoder` file roles). |
| **`licenseSpdx`** | Required SPDX identifier; APK assets strictly forbid non-OSI licenses. |
| **`estimatedPeakRamMb`** | Clamped `32..4096 MB`; drives RAM headroom & auto-pause checks. |
| **`defaultSteps`** | Strictly **`2..8`** inference steps. |
| **`sampleRate`** | `16000..48000` Hz (exported target WAV is always **`44100` Hz**). |
| **`files[].path`** | Relative POSIX path only (no `..`, leading `/`, `\`, or `:`). Every `.tflite` file is verified for the **`TFL3`** magic header. |

---

## 3. GPU-First LiteRT Acceleration, Opportunistic NPU & Safety Guards

Forge runs in **`GPU → opportunistic NPU → CPU`** order by default and degrades gracefully on any Android 10+ (`arm64-v8a`) device:

- **Primary Hardware Path (`ML Drift GPU` + `XNNPACK CPU` — NPU Inactive by Default):** Executes **`FP16`/`FP32`** natively on **Qualcomm Adreno GPU** (Snapdragon tablets) or **ARM Mali / Immortalis GPU** (MediaTek tablets) at **`1–2 ms`** on Snapdragon 8 Elite (`SM8850P`) starter packs (`0–1 ms` on XNNPACK CPU), avoiding destructive `INT8` quantization noise and requiring zero per-SoC AOT compilation. Hardware NPU execution is **inactive by default**.
- **Why Direct Qualcomm Hexagon HTP NPU Is Not Bundled (`GPL-3.0-only`):** Android Bionic linker namespaces block third-party apps from `dlopen()`-ing `/vendor/lib64/libQnnHtp.so`; Google's `litert-npu-runtime-qualcomm` (Apache-2.0) ships only the dispatch/compiler bridge without QNN; bundling proprietary `com.qualcomm.qti:qnn-runtime` (`~50 MB`) is incompatible with `GPL-3.0-only` APK redistribution; and Android 10+ SELinux W^X prohibits sideloading `.so` files.
- **Opportunistic NPU Probing (`PROBE SILICON`):** Devices/OS builds exposing public vendor NPU dispatch libs (Qualcomm Hexagon HTP / MediaTek NeuroPilot APU) remain probed inside **`STUDIO FORGE (AI · GPU/NPU)` → `PROBE SILICON`**, which runs a dual **`probe_int8.tflite` (`1.2 KB`) + `FP32`** test, captures post-NPU **`NativeLog`** lines immediately after the NPU attempt, and exports a full **`COPY REPORT`**.
- **Thermal Guard:** Blocks new renders when Android thermal status reaches **`SEVERE` (`3+`)**.
- **RAM Headroom Guard:** Requires **`availMem >= estimatedPeakRamMb + 512 MB`** before starting.
- **Audio Auto-Pause:** Automatically pauses live playback whenever `estimatedPeakRamMb >= 500 MB`.
- **Sequential `P6` Memory Management:** On `P6_SINGING`, Forge runs the **`acoustic`** model, calls **`close()`** to release its tensors, and only then calls **`open()`** on the **`vocoder`** model to halve peak RAM.

---

## 4. Atomic Export & Live Core Auto-Load (`ED_CRV op 94 sub 54`)

When rendering completes, `ForgeWavExporter`:
1. Normalizes peak level cleanly to **`-1.5 dBFS`**.
2. Writes a **`44.1 kHz` PCM16 RIFF/WAVE** file containing a **`smpl`** root-note chunk (`MIDI 60` default), strictly capped at **`<= 2 MiB`** (`FS1_BUF_CAP`).
3. Atomically renames `.tmp` → `<workspace>/data/samples/forge_*.wav`.
4. Fires **`ED_CRV op 94 sub 54`** so the Core immediately loads the sample into your selected engine and slot (**`#4 SAMPLE`**, **`#50 GRNSM`**, **`#13 SLICE`**, or **`#68 MOSAIC`**) without restarting.

---

## 5. Try This Right Now

### Recipe A — Generate & Chop a One-Shot in `#13 SLICE`
1. Open **`DECK > DSP/AI`** — **`STUDIO FORGE (AI · GPU/NPU)`** sits right at the **very top** (no scrolling needed) — and tap **`IMPORT .ZIP (SAF)`** (or **`DL P5 (GITHUB)`**) to load a `P5_ONESHOT` pack.
2. Acknowledge the license prompt, select **`4` steps**, set target to **`#13 SLICE`**, and tap **`GENERATE`**.
3. Once auto-loaded, switch to **`PADS`** (`SMPL` mode) or **`#13 SLICE`** to pitch, reverse, or chop your new texture live.

### Recipe B — Resynthesize a Singing Stem in `#50 GRNSM`
1. Switch Forge mode to **`P6_SINGING`**, select a dual-file (`acoustic` + `vocoder`) voicebank pack, and set target to **`#50 GRNSM`**.
2. Let Forge complete its two-stage pass (`acoustic` → `close` → `vocoder`).
3. Hold a chord on the keyboard and sweep grain scatter/formants to turn the dry stem into an evolving vocal pad.

> **Prev:** [33a — Native `800×600` LCD Pages & `SMAT 40` Bridges](33a_core_800x600_lcd_pages_and_smat_bridges.md) | **Hub:** [MANUAL.md](../MANUAL.md) | **Next →** [33c — Spatial `FOA`/`VBAP` & FDN8 DAW Bus](33c_spatial_foa_vbap_and_daw_bus.md)

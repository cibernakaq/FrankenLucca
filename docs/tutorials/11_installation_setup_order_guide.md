# Tutorial 11 — Ordered Installation, Hardware Specs & Setup Guide

Prev: [10 — Bidirectional Standard MIDI File (`.mid`) Import & Export](10_midi_file_import_export_guide.md) | [Manual Hub](../MANUAL.md) | Next: [12 — 20-Band Vocoder (`MIC`, `WAV/MP3/FLAC/OGG`, Inter-Track)](12_vocoder_wav_mp3_mic_sidechain_guide.md)

*Follow these hardware guidelines and four ordered steps to install **FrankenLucca Studio `5.5.8`** (`versionCode = 79`) and **FrankenLucca Unleashed `v5.54`** cleanly on your Android tablet with zero-config Surge Base presets, optional `3,563`-patch Full Expansion, 1-tap official AI packs (`P4`/`P5`/`P6`), class-compliant MIDI controllers + Universal MIDI Learn, and zero audio dropouts.*

---

## Verified Android Tablet Specifications

**FrankenLucca Studio** executes a 32-voice, 4-part `float32` native C/C++ synthesis engine (`2× HIIR` oversampling, `44.1 kHz` FDN8 reverb, `RTNeural`, `Signalsmith`, and `20-Band Vocoder`) directly on your tablet's `arm64-v8a` CPU.

| Tier | Minimum (Light Sketches) | Recommended (Full 32-Voice Workstation) |
| --- | --- | --- |
| **OS / ABI** | `Android 10` (`API 29`), `64-bit arm64-v8a` | `Android 13+` (`API 33+`, ADPF `PerformanceHint`), `arm64-v8a` |
| **Processor** | Octa-core `arm64` (mid-range 2.0 GHz+) | Snapdragon `8` series / flagship 8-core (e.g. ref tablet `OPD2514` `SM8850P`, `10–14%` load) |
| **RAM** | `4 GB` (`Shared` driver, `4–6` buffer bursts) | `8–12 GB+` (`Exclusive` AAudio MMAP, `2–3` buffer bursts) |
| **Controllers & I/O** | Touchscreen (`KEYS / PADS / SKIFF`) or BLE MIDI | 3+ oct USB-C OTG / BLE MIDI keyboard + wired headphones / audio interface |

> **Pre-Gig Tip:** Run **Settings › Diagnostics › Tablet Stress Benchmark** and enable **Live Concert Mode** in **Settings › MIDI & audio** to verify `0` xruns before performing live.

---

## Why the Installation Order Matters

1. **Install the Signed Release APK first** (**`FrankenLuccaStudio-5.5.8.apk`**) — it already embeds the native **`v5.54` `NATIVE MC`** core (`libfm1core_frankenlucca.so` w/ `800×600` HD UI, `UserDspWasm` `wasm3` v0.5.0 3-ABI runtime, `SSS` live-voice gate, `UPOLS` NEON `IT_CONVL`, `61` active FX incl. `#60 DISPR`/`#61 DYNEQ`/4× FIR True-Peak, **LiteRT 2.4.1 ML Drift GPU [Adreno/Mali] + `XNNPACK CPU`**, and `3,473` calibrated factory presets), embedded **`LiteRT` `.tflite` models** (`Basic Pitch` & `AI SEQ`), AND the **Surge XT Base Pack (`641` Factory presets + `221` `.wt` wavetables)**, so zero external firmware `.rfm1` download or manual extraction is needed on first launch. Optional **1-tap GitHub downloads** inside Studio fetch the Surge Full Expansion (`29 MiB`) and the three official OSI-licensed AI packs (`P4`/`P5`/`P6` for `Studio Forge v2`).
2. **Grant your Unified Workspace Folder on first run** — creates **`Documents/FrankenLuccaWorkspace/data/`** (lowercase `data/`; legacy `States/` and `RemoteFM1/` remain supported via non-destructive read fallback) for user patches, `256` `.mid` songs, custom `USR` `.fpt` phrases, `.wav` samples, and packs.
3. **Optional Expansion & SoundFont Packs** — inside the **Preset Browser**, tap **Download Full Pack (`29.04 MiB`)** / **Install `.zip`** to add all **`3,563` Surge XT presets + `1,097` `.wt` + `200` tunings**, or **Mount Surge Folder** on an existing desktop Surge XT `resources/data` directory. Also copy **`felucca_unleashed-soundfont_pack.zip`** if you want all `19` CC0 `.sf2` / `.sfz` instruments for `#12 SAMPLE`.

---

## Step 1 — Install `FrankenLuccaStudio-5.5.8.apk`

1. Download **`FrankenLuccaStudio-5.5.8.apk`** from [FrankenLucca Studio Releases](https://github.com/cibernakaq/FrankenLucca-Studio/releases).
2. Allow **Install unknown apps** for your browser/file manager if Android prompts.
3. **Samsung tablets:** Temporarily turn off **Settings › Security and privacy › Auto Blocker**, install the APK, then turn Auto Blocker back on.
4. Launch **FrankenLucca Studio**. **`NATIVE MC`** boots straight into a curated, loudness-calibrated showcase preset across all **`73` consolidated engines / `8` families** (`97` total internal slots, including `#53 SURGE v2`, `#68 MOSAIC`–`#70 SPECTRA`, `#71 TZFM-LPG`–`#73 TEXTURA`, `#74 BRASS-LIP`–`#80 BYTEBEAT`, and `#81 PHASE-VOC`–`#96 MORPHO-RD`) and unpacks the `641` embedded Surge Factory presets automatically in the background.

> **Side-by-Side Safe:** `org.frankenlucca.studio` installs independently alongside upstream `com.quixotic7.remotefm1`.

---

## Step 2 — Unified Workspace Folder (`Documents/FrankenLuccaWorkspace/data/`)

1. On first launch (or under **Settings › Your data › Workspace folder**), accept the recommended **`/sdcard/Documents/FrankenLuccaWorkspace/`** or choose a custom folder. The core initializes:
   ```text
   <Workspace>/data/
     ├── presets/      <-- Imported .fxp/.u2p banks & embedded Surge Base Pack
     ├── wavetables/   <-- 221 Base .wt files (or 1,097 w/ Full Expansion)
     ├── tunings/      <-- 6 Base (or 200 Full) .scl/.kbm microtunings
     ├── soundfonts/   <-- Data Pack 2: 19 CC0 .sf2 banks + optional gm_default.sf2
     ├── samples/      <-- Data Pack 2: .sfz + .wav banks + user .wav samples
     ├── phrases/      <-- User-saved USR pattern phrases (*.fpt)
     ├── dsp/          <-- Optional Plugdata (hvcc) & Faust .wasm instruments
     ├── vocoder/      <-- Optional .wav / .mp3 / .flac / .ogg modulator clips
     ├── text/         <-- 14 EN/ES singing lyric .txt files
     └── midi/  projects/  patterns/  songs/  p600/
   ```
   *(Legacy `States/` and `RemoteFM1/` folders are preserved untouched for non-destructive read compatibility.)*
3. *(DAW / Linux SBC Users)* Desktop (`VST3` / `CLAP` / `LV2` w/ Pure Native C++ Shared DAW GUI, `Live Performance Quad`, `FOA` 4ch + `HOA2` 9ch buses) and ARM64 SBC binaries ship inside **`FrankenLucca-Unleashed-v5.54-native-daw-bundle.zip`** on [FrankenLucca Releases](https://github.com/cibernakaq/FrankenLucca/releases).

---

## Step 3 — Optional Full Surge XT Expansion & SoundFont Packs

- **Surge XT Full Expansion (`felucca_unleashed-surge_full_expansion_pack.zip`, `29.04 MiB`):** Install with 1 tap inside the **Preset Browser** (`Download Full Pack`), drop the `.zip` into `/sdcard/Download/` and tap `Install .zip`, or mount a local Surge XT `resources/data` folder via SAF to unlock all **`3,563` patches + `1,097` `.wt` + `200` tunings**.
- **`felucca_unleashed-soundfont_pack.zip`:** Extract `soundfonts/*.sf2` (`19` CC0 banks) and `samples/*` (`GrandPiano.sfz`, `ChamberStrings.sfz`, `Ocarina.sfz` + `.wav`) into `RemoteFM1/data/frankenlucca_unleashed/`.
- *(Optional `gm_default.sf2`)* Copy any preferred General MIDI `.sf2` bank into `/data/soundfonts/gm_default.sf2` to power multi-track **`4 Synth + GM Bus`** `.mid` imports.

---

## Step 4 — 60-Second Verification & Spanish Summary (`Resumen Rápido ES`)

1. **Audio, Mic & Concert Settings:** Open **Settings › MIDI & audio**, confirm **Audio driver (`Exclusive` default)** and test **Buffer bursts (`2` default)** or **Live Concert Mode**.
2. **Preset Browser & Data Packs Check:** Open the **Preset Browser** (`PRST`), verify **`FACTORY (69)` (`2,460` calibrated presets w/ `32`-char names)** across all **`8` families** plus the `641` Surge XT Factory patches, filter by category/author (`AUTH=Claes`), and try **`#53 SURGE v2`** or **`#82 PLATE-2D`** inside **Studio Deck (`DECK`)** or **`AI SEQ`** (`LiteRT`).
3. **Vocoder Protection:** Try **`FX > VOCODER`** (`MOD = EXT`) safely even without a microphone—dry audio never mutes (`EXT(DRY)` passthrough fail-safe).

> **Resumen en Español:** Instala primero `FrankenLuccaStudio-5.5.8.apk` (Android `10+` `arm64-v8a`; recomendado `Android 13+`, `8–12 GB RAM`, GPU Adreno/Mali compatible con LiteRT 2.4.1): ya incluye el motor `v5.54` (`800×600` HD, `185` páginas / `157` `GR_*`, `73` motores en `8` familias, `3,473` presets calibrados, `61` FX activos incl. `UPOLS` `IT_CONVL` con IRs `USR1..USR4`, `#60 DISPR`, `#61 DYNEQ` y limitador 4× FIR True-Peak, `SSS`, `FLAVOUR` & `Per-Note Locks`, `UserDspWasm` `wasm3` v0.5.0, vista unificada `WS` escala `1.50×` + `Live Performance Quad` + botón `DECK`), **LiteRT 2.4.1 ML Drift GPU (`Adreno`/`Mali`) + `XNNPACK CPU`** (NPU inactiva por defecto bajo `GPL-3.0-only`), perfiles MIDI class-compliant + **Universal MIDI Learn** y el **Surge Base Pack (`641` presets + `221` wavetables)** listo al primer arranque. Desde la app puedes descargar en 1 toque el **Full Expansion Pack (`29 MiB`, `3,563` presets + `1,097` `.wt` + `200` tunings)** y los 3 packs oficiales de IA (`P4`/`P5`/`P6` `.tflite`), montar `/sdcard/Documents/FrankenLuccaWorkspace/` y verificar el rendimiento con **Tablet Stress Benchmark**.

---

Prev: [10 — Bidirectional Standard MIDI File (`.mid`) Import & Export](10_midi_file_import_export_guide.md) | [Manual Hub](../MANUAL.md) | Next: [12 — 20-Band Vocoder (`MIC`, `WAV/MP3/FLAC/OGG`, Inter-Track)](12_vocoder_wav_mp3_mic_sidechain_guide.md)

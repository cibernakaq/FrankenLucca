# FrankenLucca Unleashed — North Star Roadmap & Architectural Compass

> **Mission — The Open-Source Swiss Army Knife of Classic, Modern & Frontier Sound Synthesis:**
> **FrankenLucca Unleashed** (`GPL-3.0-only`) exists to bring flagship multi-engine workstation synthesis—spanning classic analog/FM/VA, physical modeling, vocal/bioacoustic synthesis, spectral/cellular frontier DSP, deep sequencing, and sandboxed automation—to every musician using accessible hardware (**Android tablet + budget MIDI controller**, desktop DAW plugins, browser WebAssembly, and future ARM64 SBCs), with **100% auditable open-source C11/C++17 DSP** and **zero proprietary black-box blobs**.

---

## 1. Core Architectural Laws (Non-Negotiable)

1. **Core-First Single Source of Truth (`firmware/src/`):** All engines, FX, envelopes, LFOs, sequencers, presets, and automation live in portable C11/C++17 (`fl_hal.h`, `fl_simd.h` ARM64 NEON / x86 SSE2 / scalar). Android (`FrankenLucca Studio`), DAW plugins (`VST3`/`CLAP`/`LV2`), WebAssembly `/demo/`, and ARM64 SBCs are thin hosts with zero duplicated DSP.
2. **Academic Mathematical Verification Gate:** Every new synthesis engine or core DSP revision must be verified upfront against peer-reviewed literature (`IEEE`, `DAFx`, `JASA`, `CMJ`, `AES`) and documented in [`docs/ENGINE_ACADEMIC_REFERENCES.md`](ENGINE_ACADEMIC_REFERENCES.md).
3. **Deterministic Quality & Audio Realism Gates:** Every milestone passes `audit_static_invariants.py` (incl. `ED_CRV` opcode-collision checks), `--profile audit`, `--profile quick`, `--profile vocal` (`7/7` academic vocal gates), `--profile clarity` (`73/73 flagged=0`), `--profile dsp` (`ITU-R BS.1770-4` dual-regime loudness `hot_pre=0, sat=0, nan=0, clip=0`), `diff_engine_audio_qa.py`, and `--profile sbc`.
4. **Hybrid LiteRT GPU (`Adreno`/`Mali`) + ARM64 NEON Architecture:** On-device AI models (`Studio Forge` `P4`/`P5`/`P6`, `MOSAIC` 16D, `Neural-INR`) run on **Qualcomm Adreno GPU** (Snapdragon tablets) or **ARM Mali / Immortalis GPU** (MediaTek tablets) via LiteRT 2.4.1 ML Drift + **XNNPACK CPU** (`1–2 ms` / `0–1 ms` on `SM8850P`). Hardware NPU execution (Hexagon HTP / NeuroPilot APU) remains **inactive by default** because proprietary vendor NPU runtimes (`com.qualcomm.qti:qnn-runtime`) are incompatible with `GPL-3.0-only`. Real-time synthesis always runs on CPU ARM64 NEON (`fl_simd.h`).

---

## 2. 10-Pillar Flagship Workstation Scorecard (`v5.53` / `Studio 5.5.4`, `code = 75`)

| # | Pillar | Verified State (`v5.53` / `Studio 5.5.4`) |
|---|---|---|
| 1 | **Engine Breadth & Taxonomy** | **`73` consolidated Flagship-First engines** (`97` total w/ alias compatibility) across **`8` families**, **`3,473` ALL-CAPS EN calibrated factory presets** + **`420` Showcase rigs** + **`641` Surge Base** (`4,114` in-app), **Surge XT-style Taxonomy v2** (`12×54×24`, `KEEP OPEN`). |
| 2 | **Analog & Circuit Modeling** | `VA PRO` Tri-VCO (`8` WDF/TPT models), `P5` (`57/57` noclick), `POLY-600` (clean names, `16v`), `J-106`, `CS-POLY`, `BS-MONO`, `SVF-ANALOG`, `BASS-DRIVE`, `DUELL VA` (`k=4.02` self-osc + ADAA1 wavefold). |
| 3 | **Spectral, Wavetable & Additive** | `SURGE XT v2`, `VITALIS` (256-pt IFFT + Dual-Warp), `HYPER8 v2` (`96` waves, `13` DAHDSR), **Q8-fixed WaveScan** (`VITALIS` & `HYPER8`), `SPECTRA`, `WAVE`, `SEEDS`, **`ADDITIVE-512` NEON** (with stereo spread). |
| 4 | **Physical, Vocal & Bioacoustics** | `PHYS 2` (`10` Guitar Articulations + Electro-Charango), `PLATE-2D` (Afro-Peruvian `WOODBX`/`RATTLE`), `COLLIDE-NL`, `BRASS-LIP`, `WIND-BOW`, `PIANO-PM`, `FRODHES`, `TONEWHEEL`, `PHISEM`, `PORT-HAM`, **`#52 VOX PRO`** + **overhauled `#54 LYRIC-VOX`** (`--profile vocal` `14/14 PASS`, Fant LF + parallel 5-formant + legato G2P + 27 EN/ES texts), `#62 FAUNA v2` (`47` species). |
| 5 | **Granular, Sampling & Frontier** | `SAMPLE PRO` (`.sf2`), `GRNSM` (`.sfz`), `TAPE-TRON`, `SLICE` (`16LVL` + Lazy Chop), `BEADS`, `NOISE PRO`, `TEXTURA`, `MOSAIC v2` (16-dim cosine embeddings), `WASSERSTEIN`, `ITER-MOD`, `QUANTUM`, `MORPHO-RD` (true 2D), `SWARM-3D` (FOA/MagLS & VBAP). |
| 6 | **Effects, Routing & Spatial Bus** | **`61` active insert FX (`62` slots incl. `IT_OFF`)** incl. `OTT3B`, `914FB`, `SPRNG`, `NWDF`, `SHFDN`, `SPFRZ`, `IT_HTUNE`, **`#60 IT_DISPR`**, **`#61 IT_DYNEQ`**, `20`-Band Vocoder, **stereo float32 `SERIAL / PARALLEL / SPLIT / M-S`**, **stereo post-insert track color stage** (`DUELL VA` / `TUBE RACK` ADAA1/2 / `FEM 3D` 6 cavities), **`CROSS-MORPH`**, **live `ul_foa_bus` + `FDN8` Walsh-Hadamard `8→4` ACN/SN3D projection**, **ITU-R BS.1770-4 Annex 2 49-tap 4× FIR True-Peak Master Limiter**. |
| 7 | **Modulation & Expressive Surfaces** | **`SMAT 40` (`117` destinations `0..116`, incl. `WSCAN`, `TUBE`, `FEM`, `XMORPH`, `SPATAZ`)**, **`ENV2/LFO2 Pro`**, `MSEG`, `KOMPLEX`, `STEP8`, **engine-aware `XYZ 3D` Matrix** (`op 62 act=2/3` + interactive right-side **`Z:BAR`** default slider), **`RibbonStrip` (`PITCH / MOD / MORPH / SPICE+DICE`)** wired to `SEQ + ARP + live drift`, non-return Mod Wheel, `4×4 RGB Pads`, `77` microtonal scales + `Isomorphic` grid. |
| 8 | **Sequencing & Sandboxed Automation** | `4` `FAM_SEQ` groups (`28` pages): **`1024`-step `SEQ`** (`CLEAN ALL`, `SEQ > UTIL`, `PAUSE→PLAY` resume), **`72` + Custom `USR` Phrases** (`50/50 PREVIEW`), **`GEN LAB` (`18` modes) + `TESSERA` + `FL-PAT` + `AI SEQ`**, **Full Linear MIDI (`256` songs, rescan, `SPLIT -> SONG CHAIN`)**, **`FL-AUTO` sandboxed VM** (`op 94 sub 45`, `"AUTO"` TLV). |
| 9 | **Workstation Ergonomics & Extensibility** | **`WS` + `DECK` (`4:3` `800×600` HD, `185` pages / `157` `GR_*` incl. `15` parity pages)**, **curated customizable OLED side rails** (`PAGE-/+`, `PRST-/+`, `FAV ★`, `XYZ`, `MUTE`, `CLICK`, `CMP`, `VOC`), **`NPU Studio Forge v2`** (`DECK > DSP/AI`, SAF `data/ai_models/`, `P4`/`P5`/`P6` official downloadable `.tflite` packs, `op 94 sub 52/54`), **Bluetooth A2DP/BLE auto-routing**, `UserDspWasm` (`wasm3` v0.5.0, 3-ABI), `GENO-DNA`, `FL-SCRIPT`/`SYNTH-DSL`, unified `Documents/FrankenLuccaWorkspace/data/`. |
| 10 | **Cross-Platform Parity & Persistence** | Android **`FrankenLucca Studio 5.5.7`** (`code=78`, Live Performance Quad `MASTER · BPM · CUTOFF · RESO` via `op 112 sub 15`, standalone native build w/ zero external `FM-1 CFW` dependency, **LiteRT GPU-first: Adreno/Mali + XNNPACK CPU; NPU inactive under GPL-3.0**, dual pack naming), native **`VST3`/`CLAP`/`LV2`** (`FOA` 4ch + `HOA2` 9ch ACN/SN3D, `CTest 4/4`), browser **`800×600` Wasm `/demo/`**, complete `.f12` TLV persistence, `linux-arm64-sbc` green, `#32 P5` CI deterministic (`57/57`), `--profile dsp` **`28/28 PASS`**, **Linux CI `master_qc --strict` `hot_pre=0`**. |

---

## 3. Strategic Guiding Horizons

### Horizon 1 — Coherence, Expression & Live Reliability *(Shipped — `v5.46` / `Studio 5.4.7`)*
- `ED_CRV op 90..93` & `op 97/98` collision immunity (restoring quick-tap `MUTATE`, `HYPER8 v2`, `Linear MIDI`, `FAUNA v2`, `CROSS-MORPH`, `Guitar Articulations`).
- Coherent float32 signal flow (`PARALLEL`/`SPLIT_LH` parity, stereo post-insert `TUBE RACK`/`DUELL VA`/`FEM 3D`, Q8-fixed `WaveScan`, stereo `ADDITIVE-512`, `SPICE`/`DICE` across `SEQ`/`ARP`/live, `MORPH` ribbon).
- Academically validated vocal realism (`--profile vocal` `14/14 PASS`, `#54 LYRIC-VOX` overhaul).
- Frictionless live hardware feel: Bluetooth auto-routing, engine-aware `XYZ 3D` + interactive `Z:BAR` slider, curated customizable side rails.

### Horizon 2 — Deep Core LCD Parity & Offline `NPU Studio Forge` *(Shipped in `v5.47` / `Studio 5.4.8`)*
- **Shipped:** Dedicated Core `800×600` LCD edit pages for **`WAVESCAN`**, **`DUELL VA`**, **`FEM 3D`**, **`TUBE RACK`**, **`SPATIAL`**, **`XMORPH`**, and **`FL-AUTO`** (`ul_v547_ui.c`, `169` total pages / `141` `GR_*`).
- **Shipped:** Complete `.f12` / `SMAT 40` / `DSP` bridges (`ELPR 200B` w/ `96B` legacy compat, `SMX4`, `TUBR`, `DLVA`, `SPAT`, `FEM3`, sparse `SEQP`, `SM_DST_WSCAN/TUBE/FEM/XMORPH/SPAT_AZ` `112..116`, `ENV2/LFO2 Pro`, `ul_xmorph` equal-power pre-send weighting, and `FDN8` Walsh-Hadamard `8→4` ACN/SN3D projection).
- **Shipped:** **`NPU Studio Forge`** offline generators (`DECK > DSP/AI`, SAF `data/ai_models/` packs, `P5` `2–8` step one-shots & `P6` sequential neural singing, thermal/RAM guards, atomic `44.1 kHz` WAV export + `op 94 sub 54` auto-load; [`docs/NPU_STUDIO_FORGE_GO_NOGO.md`](NPU_STUDIO_FORGE_GO_NOGO.md)).
- **Shipped:** Tier A heritage decoupling (zero external `FM-1 CFW 2 RFM1` build dependency, dual repo & pack discovery) and deterministic `#32 P5` Linux GCC/Clang CI parity (`57/57`).
- **Remaining Author External Setup:** Create/verify `Polar.sh` / `Ko-fi` accounts before uncommenting `.github/FUNDING.yml` & enabling `KOFI_ACTIVE`/`POLAR_ACTIVE` in `SupportCommunity.kt`.

### Horizon 2b — Full 73-Engine Parity, `HOME` 8-Control, `HOA2` DAW & Real `P4`/`P5`/`P6` *(Shipped in `v5.48` / `Studio 5.4.9`)*
- **Shipped:** Flagship `HOME` `8 ENG | 4+4 | MIX` + `SCOPE | FFT | 3D` + `OSC CORE` 4×2 + universal `CORE PAGES` (`op 112 sub 8..11`).
- **Shipped:** 14 new native `800×600` LCD parity pages (`184` total / `156` `GR_*`), `#7 TONEWHEEL` 9 drawbars + C/V + Leslie, `#75 SUBHARM` 4 dividers, unlocked `#17 WSEQ`/`#13 SLICE`/`#57 SEEDS`/`#22 VECTOR`, `ADDITIVE-512` 32v (`GR_ADD_PRO`), and 7 new `.f12` chunks (`ADD5`/`WSEQ`/`SLCF`/`SEED`/`VEC4`/`B3CW`/`SHDV`).
- **Shipped:** Stereo-isolated `FEM 3D`/`TUBE RACK`, 9-ch `HOA2` ACN/SN3D DAW auxiliary buses (`VST3`/`CLAP`/`LV2`, `CTest 4/4`), aligned 16D `MOSAIC` top-k cosine indexer, and `NPU Studio Forge v2` (Rectified Flow + EN/ES G2P).

### Horizon 2c — Flagship Gap Closure, Official AI Packs & DSP `28/28` Polish *(Shipped in `v5.49`–`v5.50` / `Studio 5.5.0`–`5.5.1`)*
- **Shipped (`v5.49` / `5.5.0`):** Seamless Sound Switching (`SSS`, isolated `.pool` ring/snap `250 ms` $\cos^2$ tails), upgraded `UPOLS` NEON `IT_CONVL` (`8` factory IRs incl. `CHARCAB` + `USR1..USR4` `.wav` IRs, `.f12` `IRCV`), Global Voice `FLAVOUR` + `Per-Note Parameter Locks` (`GR_FLAV_LOCK`, `.f12` `FLVK`), live Modulation Rings (`ED_CRV op 112 sub 12`), 2-tap `Tap-to-Map` `SMAT 40`, interactive 8-node Touch `MSEG`, and 3 official GitHub-hosted open-source `.tflite` AI packs (`P4`/`P5`/`P6`) with 1-tap downloader verified live on `OPD2514` (`LiteRT 2.4.1` XNNPACK CPU).
- **Shipped (`v5.50` / `5.5.1`):** Fixed the `v5.49` Seamless Sound Switching (`SSS`) ghost-tail bug (`ui.c:2353` live-voice gate + `ul_sss_reset_all()` in QA harnesses), which was the single root cause behind all 3 pre-existing `--profile dsp` failures (`IT_FFB914_914FB`, `S3_FRICATIVES`, `G4_MRD_IMPACT_PP` → **`28/28 PASS`** with `0/73` loudness regressions), fixed `4 · MOD` tab bar ellipsis in `DECK` (`SignalChainRibbon`), and wired explicit LiteRT `Environment.Option.DispatchLibraryDir`/`CompilerPluginLibraryDir` + `com.google.ai.edge.litert:litert-gpu:2.4.1` (silicon NPU/GPU check queued for when `OPD2514` returns from Antigravity Mobile).
- **Shipped (`v5.51` / `5.5.2`, `code = 73`):** Upgraded `ul_ebur128.h` to a real **ITU-R BS.1770-4 Annex 2 49-tap 4× polyphase FIR True-Peak detector & limiter** (`fl_simd.h`, `fs/4` error `-0.041 dB`), added **`#60 IT_DISPR`** (Cascaded Allpass Phase Disperser) and **`#61 IT_DYNEQ`** (Zero-Latency 8-Band SIMD Dynamic EQ / Resonance Suppressor) end-to-end across Core C + Android `DECK` + QA (`61` active FX / `62` slots), and applied surgical headroom trims so Linux CI `master_qc --strict` passes with `hot_pre=0`.
- **Shipped (`v5.52` / `5.5.3`, `code = 74`):** Added live FX/Master telemetry (`ED_CRV op 112 sub 13`), **Core `800×600` LCD & Compose `Canvas` visualizers** for `#60 DISPR` (analytical group-delay curve $\tau(\omega)$), `#61 DYNEQ` (8 hanging GR bars), and **4× FIR True-Peak / `LUFS M` / `GR`** strip; **1-tap `PROBE SILICON` (`NPU`/`GPU`/`CPU` w/ `COPY REPORT`)** in `DECK › DSP/AI` using embedded verified `probe_identity.tflite`; and **Universal Quick-Jump Palette (`JUMP`, `ED_CRV op 112 sub 14`) + contextual engine shortcut chips** in `DECK`.
- **Shipped (`v5.53` / `5.5.4`, `code = 75`):** Added **Live Performance Quad** (`MASTER · BPM · CUTOFF · RESO` via **`ED_CRV op 112 sub 15`**), replacing the legacy FM-1 `SELECT`/`PRESETS`/`ALGORITHM` knobs on the `WS` faceplate with real per-engine native `CUT`/`RES` + `crv_filt` DJ filter fallback, live cyan modulation arcs, and `PREF_BPM_LOCK` handling while keeping external physical MIDI controller mappings intact.
- **Shipped (`Studio 5.5.5–5.5.7`, `code = 76–78`):** Real-device `OPD2514` (`SM8850P`) silicon probe confirmed **Adreno ML Drift GPU (`1–2 ms`)** + **XNNPACK CPU (`0–1 ms`)** while proving direct Hexagon HTP NPU is blocked by Android Bionic `/vendor/lib64/` isolation and proprietary `com.qualcomm.qti:qnn-runtime` (`GPL-3.0-only` incompatible). Consolidated **`GPU → opportunistic NPU → CPU`** default execution across `Studio Forge` & `MOSAIC`, added pure-`INT8` `probe_int8.tflite` + immediate post-NPU `NativeLog`, and updated UI/docs to reflect **Adreno (Snapdragon) / Mali–Immortalis (MediaTek) GPU** with **NPU inactive by default**.

### Horizon 3 — Physical ARM64 SBC & Open-Hardware Stage Synth *(2027+)*
- Native Linux ARM64 **Raspberry Pi 5 / CM5** real-time audio image with rotary-encoder/LCD carrier PCB (`docs/SBC-ARM64-PORT-2027.md`), reusing the Geometry A `4:3` cockpit and `fl_hal.h` core unchanged.
- Community **DIY MIDI Hardware Workstation** bill of materials and 3D-printable enclosure designs.
- *(Local PC Deferred)* Tier B/C structural folder/repo rename (`Felucca Unleashed` / `RemoteFM1Android`) when working directly at the desktop PC.

### Horizon 4 — Far Horizon: macOS Universal2 & Audio Unit (`AUv2`) *(Post-SBC)*
- Deferred behind Raspberry Pi 5 SBC work: `daw/gui/fl_daw_gui_macos.mm`, clean-room `AUv2` wrapper (`FrankenLucca.component`), and `macos-15` Universal2 CI (`CTest` + `auval`).

---

*See [`docs/ENGINE-SPEC-GUIDE.md`](ENGINE-SPEC-GUIDE.md), [`docs/ENGINE_ACADEMIC_REFERENCES.md`](ENGINE_ACADEMIC_REFERENCES.md), [`docs/ENV_LFO_FX_ACADEMIC_AUDIT.md`](ENV_LFO_FX_ACADEMIC_AUDIT.md), [`docs/MANUAL.md`](MANUAL.md), and [`docs/WORKSTATION-MANUAL.md`](WORKSTATION-MANUAL.md) for detailed module documentation.*

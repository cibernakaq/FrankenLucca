# FrankenLucca Unleashed — Strategic Architecture & Release Roadmap

## 1. Mission & Core Philosophy

**FrankenLucca Unleashed** exists to **democratize flagship hardware-class music synthesis** through clean, auditable, GPL-3.0 open-source software. Every synthesis engine, modulation matrix, generative sequencer, and mastering processor runs from a single portable C/C++ DSP core (`firmware/src/`) with zero proprietary black-box blobs.

### Core-First & SBC / DIY Hardware Mandate
- **Single Source of Truth (`firmware/src/`):** All DSP, preset structures, sequencing, and protocol state live in the portable Core. Android (`FrankenLucca Studio`), desktop DAW plugins (`VST3`, `CLAP`, `LV2`), browser WebAssembly (`/demo/`), and embedded targets share the exact same audio rendering behavior.
- **SBC & DIY Ready (`docs/SBC-ARM64-PORT-2027.md`):** The engine architecture is explicitly designed to break free from legacy MCU memory ceilings and scale cleanly onto affordable 64-bit ARM64 Single-Board Computers (Raspberry Pi 5 / CM5, RK3588, Rockchip/Allwinner Linux RT targets) for DIY standalone hardware grooveboxes and open-hardware stage instruments.
- **Zero-Breakage Compatibility:** Legacy `.f11` projects, `.ulp2` / `.u1p` presets, user preset slots, and SysEx dumps targeting retired engine IDs resolve transparently via `ul_engine_resolve_alias()` (`firmware/src/core.h`) without altering binary IDs `0..70`.

---

## 2. 10-Pillar Pro Workstation Scorecard

| # | Pillar | Current Status (`v5.20 / Studio 5.2.0` Baseline) |
|---|---|---|
| 1 | **Engine Breadth & Focus** | **72 consolidated Flagship-First engines** (`NENGINES = 88` alias-compatible, **3,063 calibrated factory presets**) across **8 families** + zero-fork `ENG_LOFI_UL` |
| 2 | **Circuit & Analog Modeling** | `P5` (SSM/CEM + Poly-Mod), `POLY-600` (`16v`), `J-106` (Dual-BBD), `VA PRO` Tri-VCO (`8` WDF filters), `SVF-ANALOG`, `BASS-DRIVE`, `BS-MONO` (OTA/Diode + poly) + Vintage Emulation Presets |
| 3 | **Spectral & Wavetable Synthesis** | `SURGE XT v2` (`3,063` audited + `3,563` Surge pack), `VITALIS` (256-pt IFFT + Dual-Warp + Audio->WT), `SPECTRA` (SMS), `WAVE` (WT+), `HYPER8 v2` (`96` waves, `32` morphable algos, `13` DAHDSR), `SEEDS` (expanded patches) |
| 4 | **Physical & Bio-Acoustic Modeling** | `FRODHES`, `TONEWHEEL` (de-click + Leslie), **`#86 COLLIDE-NL`** (nonlinear multi-body collisions + sidechain), `RINGS`, `ELEM`, `PHYS 2`, `SCANNED`, `PULSAR`, `BRASS-LIP`, `WIND-BOW`, **`#82 PLATE-2D`** (`WOODBX`/`RATTLE`), **`#62 FAUNA v2`** (`47` species, `86` presets incl. cosmic entities) |
| 5 | **Granular, Sampling & Vocal DSP** | **`#85 TAPE-TRON`** (dual-bank tape loops & `TAPE MOT`), `GRNSM` (`SFZ1`), `BEADS`, `SAMPLE` (`SF2`), `SLICE`, `GRIMM`, `TEXTURA`, **`VOX PRO v2`** (`AUTO-SATB`, 5 registers, 7 VOTs, melismas), `VOX SING`, `LPC-BEND`, `20`-band Vocoder |
| 6 | **Serial FX & Mastering Chain** | `50` serial inserts (`3` slots/track) + **`ul_trk_sc_ring`** live inter-track sidechain bus, `PRESET FX = AUTHENTIC/FULL/DRY`, Dual-BBD, `RE-201`, Shimmer/Cloud/Convl/MB-Split/NN-Amp, **Zero-THD Master Bus (`<= -0.5 dBTP`)** |
| 7 | **Modulation & Expressive Surfaces** | `SMAT 40`, `MSEG`, `13` per-voice `DAHDSR`, `LFO Chaos` (`PATH 2D`), `STEP8` Step-LFO, `XYZ 3D` (`9` targets), **Channel Aftertouch `DualKeybed`**, non-return Mod Wheel, `4×4 RGB Pads`, `NOTE LOCK v2`, **Core Genopatch Evolver** |
| 8 | **Sequencing & Generative Lab** | **3-Group `SEQ`** (`G1:STEP 1024` + `ARP -> STEP ×1..×8/FILL` | `G2:TESSERA PRO` | `G3:GEN LAB` 18 modes), **`LINEAR MIDI TRACK PLAYER`** (`EXTRACT A–B -> STEP`), `AI SEQ` LiteRT, `Basic Pitch` |
| 9 | **Open User Extensibility** | **`UserDspWasm` (`wasm3` v0.5.0) 3-ABI** (`fl_dsp`/`hvcc`/Faust, `1V–16V`, `MPE Bend`, `CC`/`LRN`, `UserDspSafScanner`, **`8` Faust `.wasm` examples**), **`#84 RAVE-AI v2`**, **`#87 SWARM-3D`** (`HRTF`), `4`-col `.f12` / `ULP3` meta-presets |
| 10 | **Cross-Platform Workstation Parity** | **Native `800×600` HD UI** (`32`-char preset names), Android `WS`-only (`1.50×`) + **Geometry A `4:3` Center-LCD `DECK` + Enlarged Browser/Picker + Floating Deep Drawers**, **Pure Native C++ Direct2D & X11/Cairo DAW GUI (`VST3`/`CLAP`/`LV2`)**, `800×600` Wasm `/demo/` |

---

## 3. Phased Release Roadmap

### v3.0 — Consolidation, Legal Hardening & Quality Milestone *(Shipped)*
- **Engine Consolidation (`70 -> 55` selectable engines):** Retired 15 redundant/overlapping engines (`PHASE`, `VOICE`, `TRIO`, `GRAIN`, `PHYS`, `NOISE`, `ADPCM`, `SUPER`, `PROPHET`, `PL:LIT`, `ACID`, `STRETCH`, `ADDTV`, `ENSEMB`, `DWAVE`) while folding their standout presets and synthesis modes into their Flagship/Pro parents (`<= 128` presets/engine).
- **Flagship-First 7-Family Ordering:** Identical ordering across firmware (`engines.c`, `ui.c`), `480×360` touch/layer UI (`ui_layer.c`, `ul_touch.c`), and Android (`FaceplateState.kt`, `PresetCatalog.kt`, `factory_catalog.json`).
- **Tier-1 Trademark Hygiene:** Renamed commercial references to clean descriptive equivalents (`REV-5`, `POLY-600`, `J-106`, `CS-POLY`, `SVF-ANALOG`, `BASS-DRIVE`, `TONEWHEEL`, `TAPE ECHO 3H`) while preserving all open-source upstream engine names (`FRODHES`, `SURGE`, `VITALIS`, `PLAITS`, `BRAIDS`, `RINGS`, `ELEM`, `BEADS`, etc.).
- **Hardware Cap Lifts:** Lifted artificial `.rfm1` voice limits (`POLY-600` expanded from `6/8` up to `16` voices with selectable `16 / 6 / 8` poly modes; `BS-MONO` includes polyphonic presets).

### v3.1 & v3.2 — Shipped in `v3.20 / Studio 3.2.0`
- **End-to-End `float32` DSP Bus (`ul_f32_bus.h`):** Direct voice-to-insert-to-master IEEE-754 `float32` path across voices, summing, Chorus/Delay/RE-201 sends, and `mc_part_slot` (`test_float32_bus_parity`: `12/12`).
- **Dedicated `XYZ 3D` Surface (`Xyz3dSurface.kt`):** Generalized capacitive XY+Z touchscreen matrix in FrankenLucca Studio mapping cleanly to `VECTOR`, `GRIDS`, `WAYPNTS`, `MOSAIC`, `CC 85-88`, and `MPE/AT` while automatically hiding the 1D ribbon.
- **3-Group `SEQ` (`G1:STEP | G2:TESSERA | G3:GEN LAB`):** 22 contiguous `FAM_SEQ` pages, unified `1..4` octave range & continuous animation across all 13 Tessera engines, and `GEN LAB` Cellular Automata / Markov / Counterpoint generators with non-destructive `PREVIEW` + `PRINT TO STEP` (`test_seq_all3_groups_exhaustive`: `59/59`).
- **`.f12` TLV Projects, `ULP3` Meta-Presets & `NOTE LOCK v2`:** Extensible `.f12` (`"F12T"`) & `ULP3` containers (`test_f12_ulp3_roundtrip`: `64/64`) plus `16`-variation per-note parameter/engine delegation (`test_nlock_v2`: `969/969`).
- **Offline Audio-to-MIDI (`Basic Pitch` LiteRT + `pYIN`):** Embedded Apache-2.0 Spotify `basic_pitch.tflite` (`204,448` B) + native C++ `pYIN` HMM tracker in **Sound Lab › `AUDIO→MIDI`**.
- **Full `.wasm` MIDI/MPE/Clock Host (`docs/USER-DSP-PLUGDATA-FAUST-ROADMAP.md`):** SPSC lock-free MIDI/MPE/Clock ringbuffer + `setPolyVoices(1/2/4)` auto-detecting `fl_dsp_*`, Heavy (`hvcc`), and Faust `-lang wasm` inside `Sound Lab › DSP/AI`.
- **Wave 5 Synthesis Engines (`55 -> 58` Engines, `NENGINES = 74`):** `#71 TZFM-LPG` (`24` presets), `#72 WIND-BOW` (`28` presets), and `#73 TEXTURA` (`32` presets), RMS- and melody/poly-audited across all `58` engines (`2,104` presets, `0` failures).
- **Disableable 8-Track Scaling (`NTRK = 8`, `0%` Idle DSP Cost):** Boots with `T1..T4` ON and `T5..T8` OFF (`0xF0u`), toggling live over `ED_CRV op 87 ns=4 sub=1` and banked `4+4` track controls (`test_ntrk8_scaling`: `44/44`, Tier 2 peak `32.5%`, `0` xruns).

### v4.0 — Frontier Synthesis, Global Calibration, 18-Mode `GEN LAB` & Neural Groove/Timbre *(Shipped in `v4.00 / Studio 4.0.0`)*
- **Global Loudness Calibration & DC-Free Bus (`preset_trim_lut.h`):** Standardized master preset trims and 2-pole stereo DC rejection audited across all `69` selectable engines (`2,401` preset slots, `0` NaNs, `0` clipping, `0` chord saturation).
- **Wave 6 (`#74..#80`) & Wave 7 (`#81..#84`) Synthesis (`58 -> 69` Engines / `8` Families, `NENGINES = 85`):** Adds **`#74 BRASS-LIP`**, **`#75 SUBHARM`**, **`#76 GENDYN`**, **`#77 CHEBYSHEV`**, **`#78 GLISSON`**, **`#79 LPC-BEND`**, **`#80 BYTEBEAT`**, **`#81 PHASE-VOC`**, **`#82 PLATE-2D`**, **`#83 WAVELET`**, and **`#84 RAVE-AI`** (with live 16-D `LiteRT` latent injection & SAF `.tflite` import in `Sound Lab › DSP/AI`).
- **Deep `G3:GEN LAB` (`18` Modes Across `4` `FAM_SEQ` Pages + `.f12` `"GENL"`):** Adds `TONNETZ`, `L-SYSTEM`, `TINTIN`, `SIEVES`, `MESSIAEN`, `VOICELDR`, `LIFE 2D`, `PENDULUM`, `BOIDS`, `RUNGLER`, and `GENETIC`, paired with Android interactive `GenLabInteractiveCard` and extended `9`-target `XYZ 3D` (`TONNETZ`/`BOIDS`/`PLATE-2D`).
- **Neural Symbolic Sequencer (`Sound Lab › AI SEQ`):** `SymbolicGrooveEngine` (`GROOVE2G` humanization & `INPAINT` masked filler) backed by quantized `symbolic_groove_int8.tflite` (`LiteRT`, `72 µs` on OPD2514).

### v4.10 — Expressive Synthesis, 1024-Step Sequencing, Linear MIDI & Audio Quality Control *(Shipped in `v4.10 / Studio 4.1.0`)*
- **`#52 VOX PRO v2` & `#55 HYPER8 v2`:** Added polyphonic `AUTO-SATB` singing, 5 vocal registers (`CHEST`, `MIXED`, `HEAD`, `FALS`, `FRY`), 7 consonant VOTs, 7 diphthongs, and onset/release melismas; upgraded `HYPER8 v2` with `96` waveforms, `7` mod modes, dual voice filter, `13` per-voice `DAHDSR` envelopes, and programmable `STEP8` Step-LFO (`Tutorials 19a–21d`).
- **Sequencing, Smart Mutation & Non-Return Controls:** Expanded `Skiff` to `NSTEP = 1024` (`64×16`) + `ARP -> STEP ×1..×8 / FILL`, added unlimited-length **`LINEAR MIDI TRACK PLAYER`** (`EXTRACT A–B -> STEP`), **`MutateConfigPopover`** (`8` target groups + guardrails + `4`-step undo), hardware non-return Mod Wheel, **`PRESET FX = AUTHENTIC`**, and **Zero-THD Master Bus** (`<= -0.5 dBTP`).

### v5.00 & v5.01 — `800×600` HD UI, Pure C++ DAW GUI, Afro-Peruvian Physical Percussion & `UserDspWasm` (`1V–16V`) *(Shipped)*
- **Native `800×600` HD & Obsidian Hardware Cockpit:** Upgraded core framebuffer to `800×600` (`AF_S=16/AF_M=21/AF_L=38` fonts, simultaneous `T1..T8` HOME console, `32`-char readable preset names), migrated Android to unified **`WS`-only (`1.50×`)** + 1-tap **`DECK`** toggle with zero Material3 sliders/switches left, and shipped **Pure Native C++ Shared DAW GUI** (`VST3`/`CLAP`/`LV2` Win32 Direct2D & Linux X11/Cairo).
- **Cultural Physical Modeling & Clean Modular Architecture:** Added **Afro-Peruvian Percussion** (`#82 PLATE-2D` `WOODBX`/`RATTLE` + `#10 DRUM` `AFROPR`), cleanly decoupled `ENG_LOFI_UL` outside `firmware/engines`, expanded **`UserDspWasm`** (`1V–16V`, configurable `MPE Bend`, direct `LRN`/`CC`, `UserDspSafScanner`), and calibrated all `2,460` presets under **Audio QC v5** (`0` sat/clip/NaN).

### v5.10 — Geometry A Exact `4:3` Center-LCD Studio Deck & Floating Popup Deep Drawers *(Shipped in `v5.10 / Studio 5.1.1`)*
- **Exact `4:3` Zero-Sidebar Center LCD + Externalized Utility Strip:** Anchors the live `800×600` LCD at center-stage with strict `4:3` proportions (`edgeToEdge = true` on Android; `{378, 58, 604, 454}` in C++ DAW GUI), moves `LCD`, `MANUAL`, `Q1..Q4`, `SAVE`, `MUTATE`, `UNDO`, and `RST` outside the screen bezel, and pairs invariant **`FIXED CORE NAV`** (`MASTER`/`SELECT`/`PRESETS`/`ALGO` + `PG`/`PR`), symmetrical wings, `E1..E8` Context/Macro strip, and bidirectional **`LCD SYNC`**.
- **Spacious Floating Popup Deep Drawers (`90% × 86%`):** Opens `VOX PRO v2`, `HYPER8 v2`, `SEEDS`, `VITALIS`, `SURGE XT`, `VA/JN-80`, `PARAM 8`, `LINEAR MIDI`, `SCENES`, `DSP/AI`, `AUDIO→MIDI`, and `AI SEQ` inside generous floating modals (`deck-floating-drawer`) while keeping stage (`WS`) and cockpit (`DECK`) strictly separated and mirrored 1:1 in `daw/gui/fl_daw_gui_shared.hpp`.

### v5.20 — Frontier Synthesis (`#85..#87`), `FAUNA v2` Bioacoustics, Sidechain `v2` Engines & Genopatch *(Current — `v5.20 / Studio 5.2.0`)*
- **Frontier Synthesis & `v2` Sidechain Upgrades (`70 -> 72` Engines, `3,063` Audited Presets):** Ships **`#85 TAPE-TRON`** (dual-bank virtual analog tape loop sampler w/ `TAPE MOT`), **`#86 COLLIDE-NL`** (nonlinear multi-body collision physics + live inter-track sidechain exciter `ul_trk_sc_ring`), **`#87 SWARM-3D`** (binaural HRTF spherical 3D swarm), and **`RAVE-AI v2` / `MOSAIC v2` / `PHASE-VOC v2`** sidechain upgrades alongside expanded **`SEEDS`**, **`HYPER8 v2`**, Mutable, Cosmic Horror, and Vintage Emulation preset libraries.
- **`#62 FAUNA v2` & `#12 FM6` Cleanliness:** Deepens bioacoustic synthesis (`FNA_SP_WASP`/`ROOSTER`/`HEN`, macaw, toucan, canids, dual sirens, phoenix, leviathan, and Cthulhu cosmic soundscapes across `47` species / `86` presets + Tutorials `22a–22c`), resolves `#12 FM6` bleed (`test_fm6_all118_clean`), adds Core Genopatch Evolver (`op 91 sub 6`) + Android Channel Aftertouch keybed + `8` Faust procedural `.wasm` examples + enlarged Browser/Picker typography.

### v5.44 / Studio 5.4.5 — Current Shipped Milestone & Consolidated Pending Backlog *(Shipped in `v5.44 / Studio 5.4.5`, `code = 66`)*
- **Shipped (`v5.40 → v5.44` / `Studio 5.4.3 → 5.4.5`):** Native Core `GR_PATS` 50/50 split `PREVIEW` (`72` phrases, `AUTO: OFF` default), Full Linear MIDI Player (`SOLO: EXCL/MULTI`, direct `IMPORT -> STEP`, `28` contiguous `FAM_SEQ` pages across `4` groups), zero-hijack `LAYER_REC`/`LAYER_SEQ`, `PAUSE→PLAY` resume + `HOME` live telemetry, `#58 FRODHES` anti-click & clean drive, `#48 POLY-600` CEM3320 HF damping, `#72 WIND-BOW` viscothermal reed HF loss, `#18 CS-POLY` `CS BELL` refinement, `P_APROB=127` arp drop fix, `--profile clarity` QA gate (`73/73 flagged=0`), `DECK` `MUTATE RADAR` & `PATTERN` header fixes, flat `Documents/FrankenLuccaWorkspace/data/` workspace + `+ .MID` importer, automatic `/data/midi/` scan, `64`-char `.mid`/`.midi` filename support + extension filtering + basename deduplication, `ul_lmid_host_ensure_bound()` + `LOAD & PLAY` auto-start fix, and ACK-paced Linear MIDI chunk upload (`LinearMidiUploadAck` retries & progress).

#### A. Immediate Maintenance
- **README Internal Reference Sync:** Update remaining internal sections of `README.md` (`v5.43`, `Studio 5.4.3`, `versionCode = 64`, `50 FX`) to match the header (`v5.44`, `Studio 5.4.5`, `versionCode = 66`, `59` active / `60` slots).
- **CI Maintenance:** Resolve pre-existing Linux GCC `test_p5_noclick_release` failure on untouched `#32 P5` (`P22`/`P28`/`RETRIG P20`).
- **Workspace Folder & Visible Naming Alignment (Tier 1 + Tier 2):** Make build/QA/packaging scripts (`CMakeLists.txt`, `tools/*.py`, `.agents/`) resilient to `FrankenLucca` / `FrankenLucca-Studio` folder names (with legacy fallback), migrate visible pack filenames (`felucca_unleashed-*.zip` → `frankenlucca-*.zip`) with backward-compatible read aliases, and rename local workspace folders cleanly. *(Keep Tier 3 internal JNI `com.quixotic7.remotefm1`, C/submodule symbols, and `GPL-3.0-only` upstream attributions untouched.)*
- **Automated Documentation Screenshot & Diagram Pipeline:** Expand headless C framebuffer capture (`tools/render_manual_screens.py`) to batch-render pixel-perfect `800×600` Core UI PNGs in seconds, add host-rendered Jetpack Compose `@Preview` (`compose-preview` / JVM snapshots) for `FrankenLucca Studio` (`WS`, `DECK`, drawers, Light/Dark themes), and use Mermaid/SVG for conceptual signal-flow & sequencer diagrams. **Policy:** Reserve physical tablet (`OPD2514`) screenshots strictly for hero/marketing visuals or cases where a live hardware capture is clearly the best and most informative option.

#### B. Core Sequencer & Workstation UX (`MIDI>SEQ` — Option 2 Selected)
- **Long MIDI Import Without Inflating `NSTEP` (`1,024` steps / track):**
  1. Show an explicit truncation warning when a `.mid` file exceeds `NSTEP = 1,024` at the selected quantization (e.g. `"142 BARS > MAX 64 @1/16 — TRY 1/8 OR LINEAR"`).
  2. Add an automatic **`SPLIT → SONG CHAIN`** mode that splits long `.mid` files into contiguous `64`-bar sections (at `1/16`) chained across `SONG CHAIN` (`127` sections = `> 8,000` bars) without inflating static RAM (`trk[8].step[NSTEP]`) or `.f12`/`.fpt` project sizes.
- **Zero-to-Expert Sequencer Mastery Guide (Ordered Multi-Part Tutorial):** Author a friendly, complete, step-by-step guide covering all `4` `FAM_SEQ` groups (`28` pages) updated for `v5.44+`:
  - **Part 1 — `G1:STEP`:** `1,024`-step editing, `HOLD SEQ` quick actions, clean `LAYER_REC`, `PAUSE→PLAY` resume, `GR_PATS` 50/50 `PREVIEW` (`72` phrases), P-Locks, Ratchets & Conditions.
  - **Part 2 — `G2:TESSERA`:** `13` algorithmic engines, `CORDS`, `LONGFORM`, and live modulation.
  - **Part 3 — `G3:GEN LAB` & `AI SEQ`:** Practical musical recipes across all `18` generators (`PREVIEW` → `PRINT TO STEP`) + `GROOVE2G`/`INPAINT`.
  - **Part 4 — `G4:MIDI LIB / MIDI MIX / MIDI>SEQ` & `DECK › LINEAR MIDI`:** Flat `Documents/FrankenLuccaWorkspace/data/midi/`, `+ .MID`, `LOAD & PLAY`, `SOLO: EXCL/MULTI`, ACK-paced upload, and `IMPORT -> STEP` (incl. `1/8` & `BAR A..B` workflows for long `.mid` files).
- **`WS` (Stage/Live) vs. `DECK` (Deep Sound Design & Composition) Flagship UX Audit:** Benchmark our `WS` / `DECK` separation, role boundaries, control organization, visual hierarchy, touch ergonomics, and task workflows against professional flagship workstations (Waldorf Iridium MK2, ASM Leviasynth/Hydrasynth, Arturia MiniFreak/PolyBrute, Yamaha Montage M, Roland Fantom, Korg Nautilus/Kronos, Elektron) to evaluate whether each mode fulfills its purpose cleanly or warrants targeted UX/layout redesigns (within legal/open-source boundaries).

#### C. Core C11 + NEON DSP Backlog *(Mandatory Academic Verification Gate — IEEE/DAFx/JASA/CMJ/AES + `docs/ENGINE_ACADEMIC_REFERENCES.md`)*
- **`P0` — WaveScan (`#55 HYPER8` & `#61 VITALIS`):** 8-wave morphable chaining/scanning (Hydrasynth-style) with continuous LFO/ENV/Ribbon/SMAT modulation, band-limited wavetable mipmapping, phase-coherent/spectral vs time-domain morphing math, and alias suppression under fast scan modulation (no freestyle/ad-hoc DSP).
- **`P1` — Hi-Density Additive (`256–512` partials):** Vectorized via `fl_simd.h` (NEON/SSE2) inside `ADDITIVE-64` / `#70 SPECTRA` to remove the `~2.1 kHz` ceiling on low notes (`C1 ≈ 32.7 Hz`) for metallic, choral, and bright resynthesized timbres.
- **`P2` — Ambisonics (FOA/HOA) & VBAP:** ACN/SN3D encoding, MagLS binaural decoding on tablet, and multichannel spatial output for native `VST3/CLAP/LV2` plugins across `#87 SWARM-3D` and FDN Reverbs.
- **`P3` — 3D Acoustic Cavities (Parametric FEM Modal Banks):** Discard raw real-time 3D FDTD (exceeds ARM64 tablet thermal budget); investigate precomputed FEM modal banks with continuous geometry/material morphing for `#51 PHYS 2` / `ELEM` or a 3D Body FX.
- **`P3b` — Academic & Mathematical Verification Audit of Envelopes, LFOs & FX:** Conduct a dedicated, transparent per-module audit (with a clear pass/deviation report) verifying that all current Envelope (`DAHDSR`, `MSEG`, `BOUNCE`, `CYCLE`), LFO (`LFO 1–4`, `KOMPLEX`, `STEP8`, `PATH 2D`, `Lorenz`/`Rössler` Chaos, Polyphonic LFO), and Insert/Send FX (`59` active inserts, `SHFDN`, `SPFRZ`, `IT_HTUNE`, `BBD`, `RE-201`, `OTT3B`, `ZDF`/WDF filters, `20`-band vocoder) equations, discretization, `FS` invariance, anti-aliasing/ADAA, and stability strictly conform to peer-reviewed literature (IEEE/DAFx/JASA/CMJ/AES) — recording citations, critiques, and any fixes in `docs/ENGINE_ACADEMIC_REFERENCES.md` (or a dedicated FX/Modulation academic ledger).
- **`P3c` — Classic, Modern & Frontier Envelopes, LFOs & FX Literature Survey:** Research published specialist designs and frontier DSP papers to identify any high-value Envelope, LFO, or FX techniques still missing or worth upgrading (e.g., analog-modeled capacitor/RC envelope curves, slew/function-generator physics, stochastic/coupled-oscillator LFOs, spectral/neural/time-domain FX innovations) and produce an explicit Go/No-Go report before any implementation.

#### D. Hybrid NPU + NEON Offline Backlog *(`GPL-3.0-only` code; external open-license models `Apache-2.0`/`MIT`/`CC-BY` in `Documents/FrankenLuccaWorkspace/data/ai_models/`; clean `"NPU / MODEL PACK REQUIRED — OFF"` degradation)*
- **`P4` — Neural Audio Mosaicking (`#68 MOSAIC v2`):** Offline NPU perceptual/semantic embeddings on sample load + fast C11 k-d/HNSW index at RT (auto-fallback to classic spectral descriptors when no NPU is present).
- **`P5` — `NPU Studio Forge` Offline Diffusion / Flow Matching:** Asynchronous `2–8` step generation (`0.5–8 s` one-shots, drums, Foley, textures) saved as standard `44.1 kHz` `.wav` into `/data/samples/` to feed `#4 SAMPLE PRO`, `#50 GRNSM`, `#68 MOSAIC v2`, `#61 VITALIS`/`#49 DWAVE` (Audio→WT), `#81 PHASE-VOC v2`, and `#58 SPFRZ`.
- **`P6` — `NPU Studio Forge` Offline Neural Singing by Phrase:** ES/EN lyrics + melody from `STEP SEQ` or `LINEAR MIDI` rendered offline on NPU (`2–5 s`) to `.wav` + syllable/note markers for live use in `#16 SLICE` (`16LVL` vocal chops), `#4 SAMPLE PRO`/`#50 GRNSM`, `#59 IT_HTUNE` + `#81 PHASE-VOC v2` + `20-Band Vocoder` (live polyphonic harmonization), and `#85 TAPE-TRON`.

#### E. External / Deferred
- **Author External Setup:** Create/verify `Polar.sh` and `Ko-fi` (`cibernakaq`) accounts before uncommenting `.github/FUNDING.yml` and enabling `KOFI_ACTIVE`/`POLAR_ACTIVE` in `SupportCommunity.kt`.
- **Physical SBC Port:** Raspberry Pi 5 / CM5 deployment remains deferred until hardware is available (keep `linux-arm64-sbc` cross-compilation green).

### 2027+ Next Horizon — Physical ARM64 SBC & DIY Hardware Stage Synth
- **Hardware Port (`docs/SBC-ARM64-PORT-2027.md`):** Deferred solely until target ARM64 SBC test hardware (`Raspberry Pi 5 / CM5` + rotary encoder/LCD carrier) is on the bench — building directly atop the invariant `FIXED CORE NAV` Geometry A cockpit already proven across Android `5.1.0` and native C++ DAW `v5.10`.

## 4. `v5.45` / `Studio 5.4.6` — "Swiss Army Knife of Classic, Modern & Frontier Synthesis" (Shipped Checkpoint)
- **Positioning:** FrankenLucca Unleashed is an open-source **Swiss Army Knife of sound synthesis** spanning classic analog/FM/VA, physical modeling, bioacoustic/spectral/cellular frontier engines, full Linear MIDI + `1024`-step sequencing, sandboxed `FL-AUTO` automation, spatial FOA/VBAP, and dual-vendor NPU graceful degradation — running across Android tablets, native DAW plugins (`VST3`/`CLAP`/`LV2`), WebAssembly `/demo/`, and ARM64 Linux SBCs.
- **Completed Across Olas 1–6 (`v5.45` / `Studio 5.4.6`, `code = 67`):**
  - `MIDI LIB` `256` songs, live add/delete rescan, scrollbar, `PG UP`/`PG DN`/`RESCAN`, `PLAY/PAUSE`/`STOP` sync, `SPLIT -> SONG CHAIN` (`op 92 sub 27`).
  - `PHRASES` `PRST±` non-jump fix + `▲/▼` + Custom `USR` Phrases (`/data/phrases/*.fpt`, 64 KiB cache, `SV->USR`).
  - `CLEAN ALL` Step Sequencer (`op 94 sub 30 cmd 9`, 2-tap armed Studio confirmation) & `#32 P5` `57/57` noclick pass.
  - Clean `#48 POLY-600` preset names (`255` slot prefixes stripped) + **Surge XT-style Preset Taxonomy v2** (`12` top × `54` subcats × `24` tags, `KEEP OPEN` browser toggle).
  - Automated `A4` screenshot pipeline (`render_fb800.c --manifest`, `render_manual_screens.py --fb800`, `StudioDocPreviews.kt`).
  - **`FL-AUTO` (`ul_auto_vm.h/.c`, `op 94 sub 45`, `"AUTO"` TLV):** 8 no-code rules + sandboxed bytecode VM (`128`-op fuel limit, SPSC queue, zero OS/FS/heap).
  - **Academic-Verified DSP (Ola 4, `op 94 sub 46..49`):** `P0` WaveScan (`#55 HYPER8`, `#61 VITALIS`), clean-room `TUBE RACK` (ADAA1/ADAA2 + PSU sag + 4 macros `ABYSS/WARP/FRACTURE/SPYRAL`), `DUELL VA` (`k=4.02` self-oscillation, ADAA1 sine wavefold, `BASS GUARD`, `4×/5×` unison), `P1` Hi-Density Additive (`256/512` partials NEON).
  - **Spatial, FEM & Audits (Ola 5):** `P2` Ambisonics FOA (ACN/SN3D + MagLS binaural) & 2D/3D VBAP (`ul_ambi_vbap.h`), `P3` 3D FEM Modal Cavities (`ul_fem_cavity3d.h`, 6 cavities × 16 modes NEON), `P3b/P3c` `docs/ENV_LFO_FX_ACADEMIC_AUDIT.md`.
  - **Frontier NPU & Docs (Ola 6):** `P4` `#68 MOSAIC v2` 16-dim embedding cosine index (`ul_mosaic_embed.h`), `P5/P6` `docs/NPU_STUDIO_FORGE_GO_NOGO.md` (conditional GO via SAF user models), and **4-part Zero-to-Expert Sequencer Guide** (`docs/tutorials/seq_01..seq_04_*.md`).

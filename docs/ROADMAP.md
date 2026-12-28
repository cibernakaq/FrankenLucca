# FrankenLucca Unleashed — North Star Roadmap & Architectural Compass

> **Mission — The Open-Source Swiss Army Knife of Classic, Modern & Frontier Sound Synthesis:**
> **FrankenLucca Unleashed** (`GPL-3.0-only`) exists to bring flagship multi-engine workstation synthesis—spanning classic analog/FM/VA, physical modeling, vocal/bioacoustic synthesis, spectral/cellular frontier DSP, deep sequencing, and sandboxed automation—to every musician using accessible hardware (**Android tablet + budget MIDI controller**, desktop DAW plugins, browser WebAssembly, and future ARM64 SBCs), with **100% auditable open-source C11/C++17 DSP** and **zero proprietary black-box blobs**.

---

## 1. Core Architectural Laws (Non-Negotiable)

1. **Core-First Single Source of Truth (`firmware/src/`):** All engines, FX, envelopes, LFOs, sequencers, presets, and automation live in portable C11/C++17 (`fl_hal.h`, `fl_simd.h` ARM64 NEON / x86 SSE2 / scalar). Android (`FrankenLucca Studio`), DAW plugins (`VST3`/`CLAP`/`LV2`), WebAssembly `/demo/`, and ARM64 SBCs are thin hosts with zero duplicated DSP.
2. **Academic Mathematical Verification Gate:** Every new synthesis engine or core DSP revision must be verified upfront against peer-reviewed literature (`IEEE`, `DAFx`, `JASA`, `CMJ`, `AES`) and documented in [`docs/ENGINE_ACADEMIC_REFERENCES.md`](ENGINE_ACADEMIC_REFERENCES.md).
3. **Deterministic Quality & Audio Realism Gates:** Every milestone passes `audit_static_invariants.py` (incl. `ED_CRV` opcode-collision checks), `--profile audit`, `--profile quick`, `--profile vocal` (`7/7` academic vocal gates), `--profile clarity` (`73/73 flagged=0`), `--profile dsp` (`ITU-R BS.1770-4` dual-regime loudness `hot_pre=0, sat=0, nan=0, clip=0`), `diff_engine_audio_qa.py`, and `--profile sbc`.
4. **Hybrid NPU + NEON Graceful Degradation:** Frame-rate AI/NPU models (`Qualcomm Hexagon HTP` / `MediaTek NeuroPilot APU`) feed lock-free tensors into real-time NEON C11 DSP; devices without NPU headroom auto-disable cleanly with zero xruns.

---

## 2. 10-Pillar Flagship Workstation Scorecard (`v5.46` / `Studio 5.4.7`, `code = 68`)

| # | Pillar | Verified State (`v5.46` / `Studio 5.4.7`) |
|---|---|---|
| 1 | **Engine Breadth & Taxonomy** | **`73` consolidated Flagship-First engines** (`97` total w/ alias compatibility) across **`8` families**, **`3,473` ALL-CAPS EN calibrated factory presets** + **`420` Showcase rigs** + **`641` Surge Base** (`4,114` in-app), **Surge XT-style Taxonomy v2** (`12×54×24`, `KEEP OPEN`). |
| 2 | **Analog & Circuit Modeling** | `VA PRO` Tri-VCO (`8` WDF/TPT models), `P5` (`57/57` noclick), `POLY-600` (clean names, `16v`), `J-106`, `CS-POLY`, `BS-MONO`, `SVF-ANALOG`, `BASS-DRIVE`, `DUELL VA` (`k=4.02` self-osc + ADAA1 wavefold). |
| 3 | **Spectral, Wavetable & Additive** | `SURGE XT v2`, `VITALIS` (256-pt IFFT + Dual-Warp), `HYPER8 v2` (`96` waves, `13` DAHDSR), **Q8-fixed WaveScan** (`VITALIS` & `HYPER8`), `SPECTRA`, `WAVE`, `SEEDS`, **`ADDITIVE-512` NEON** (with stereo spread). |
| 4 | **Physical, Vocal & Bioacoustics** | `PHYS 2` (`10` Guitar Articulations + Electro-Charango), `PLATE-2D` (Afro-Peruvian `WOODBX`/`RATTLE`), `COLLIDE-NL`, `BRASS-LIP`, `WIND-BOW`, `PIANO-PM`, `FRODHES`, `TONEWHEEL`, `PHISEM`, `PORT-HAM`, **`#52 VOX PRO`** + **overhauled `#54 LYRIC-VOX`** (`--profile vocal` `14/14 PASS`, Fant LF + parallel 5-formant + legato G2P + 27 EN/ES texts), `#62 FAUNA v2` (`47` species). |
| 5 | **Granular, Sampling & Frontier** | `SAMPLE PRO` (`.sf2`), `GRNSM` (`.sfz`), `TAPE-TRON`, `SLICE` (`16LVL` + Lazy Chop), `BEADS`, `NOISE PRO`, `TEXTURA`, `MOSAIC v2` (16-dim cosine embeddings), `WASSERSTEIN`, `ITER-MOD`, `QUANTUM`, `MORPHO-RD` (true 2D), `SWARM-3D` (FOA/MagLS & VBAP). |
| 6 | **Effects, Routing & Spatial Bus** | **`59` active insert FX (`60` slots incl. `IT_OFF`)** incl. `OTT3B`, `914FB`, `SPRNG`, `NWDF`, `SHFDN`, `SPFRZ`, `IT_HTUNE`, `20`-Band Vocoder, **stereo float32 `SERIAL / PARALLEL / SPLIT / M-S`**, **stereo post-insert track color stage** (`DUELL VA` / `TUBE RACK` ADAA1/2 / `FEM 3D` 6 cavities), **`CROSS-MORPH`**, `fx.c:2297` `uint16_t` tail fix, Zero-THD Master Bus. |
| 7 | **Modulation & Expressive Surfaces** | `SMAT 40`, `ENV/LFO Pro`, `MSEG`, `KOMPLEX`, `STEP8`, **engine-aware `XYZ 3D` Matrix** (`op 62 act=2/3` + interactive right-side **`Z:BAR`** default slider), **`RibbonStrip` (`PITCH / MOD / MORPH / SPICE+DICE`)** wired to `SEQ + ARP + live drift`, non-return Mod Wheel, `4×4 RGB Pads`, `77` microtonal scales + `Isomorphic` grid. |
| 8 | **Sequencing & Sandboxed Automation** | `4` `FAM_SEQ` groups (`28` pages): **`1024`-step `SEQ`** (`CLEAN ALL`, `SEQ > UTIL`, `PAUSE→PLAY` resume), **`72` + Custom `USR` Phrases** (`50/50 PREVIEW`), **`GEN LAB` (`18` modes) + `TESSERA` + `FL-PAT` + `AI SEQ`**, **Full Linear MIDI (`256` songs, rescan, `SPLIT -> SONG CHAIN`)**, **`FL-AUTO` sandboxed VM** (`op 94 sub 45`, `"AUTO"` TLV). |
| 9 | **Workstation Ergonomics & Extensibility** | **`WS` + `DECK` (`4:3` `800×600` HD)**, **curated customizable OLED side rails** (`PAGE-/+` fixed, `PRST-/+`, `FAV ★`, `XYZ`, `MUTE`, `CLICK`, `CMP`, `VOC` popover), **Bluetooth A2DP/BLE auto-routing** (`Shared` + `>=4` bursts + settle), `UserDspWasm` (`wasm3` v0.5.0, 3-ABI), `GENO-DNA`, `FL-SCRIPT`/`SYNTH-DSL`, unified `Documents/FrankenLuccaWorkspace/data/`. |
| 10 | **Cross-Platform Parity & Persistence** | Android **`FrankenLucca Studio 5.4.7`** (`code=68`), native **`VST3`/`CLAP`/`LV2`** (`fl_daw_get_foa_block`, `CTest 4/4`), browser **`800×600` Wasm `/demo/`**, `.f12` TLV persistence (incl. `FXRT`, `XMRP`, `ELPR`, `ARPS`, `ARPP`, `SART`, `WSH8`, `WSVT`), `linux-arm64-sbc` green. |

---

## 3. Strategic Guiding Horizons

### Horizon 1 — Coherence, Expression & Live Reliability *(Current — `v5.46` / `Studio 5.4.7`)*
- `ED_CRV op 90..93` & `op 97/98` collision immunity (restoring quick-tap `MUTATE`, `HYPER8 v2`, `Linear MIDI`, `FAUNA v2`, `CROSS-MORPH`, `Guitar Articulations`).
- Coherent float32 signal flow (`PARALLEL`/`SPLIT_LH` parity, stereo post-insert `TUBE RACK`/`DUELL VA`/`FEM 3D`, Q8-fixed `WaveScan`, stereo `ADDITIVE-512`, `SPICE`/`DICE` across `SEQ`/`ARP`/live, `MORPH` ribbon).
- Academically validated vocal realism (`--profile vocal` `14/14 PASS`, `#54 LYRIC-VOX` overhaul).
- Frictionless live hardware feel: Bluetooth auto-routing, engine-aware `XYZ 3D` + interactive `Z:BAR` slider, curated customizable side rails.

### Horizon 2 — Deep Core LCD Parity & Offline `NPU Studio Forge` *(Mid-Term)*
- Expose dedicated Core `800×600` LCD edit pages for `WaveScan`, `TUBE RACK`, `DUELL VA`, `FOA/VBAP`, `FEM 3D`, `CROSS-MORPH`, and `FL-AUTO` so standalone DAW/SBC users have 100% feature parity without Android.
- Complete remaining `.f12` / `SMAT 40` / `FL-AUTO` bridges (`SMX4`, `SEQP`, `SM_DST_WSCAN/TUBE/FEM/XMORPH/SPAT_AZ`, `ENV2/LFO2 Pro`, `ul_xmorph` pre-send weighting, and `FOAs` in FDN reverb).
- Ship **`NPU Studio Forge`** offline generators (user-supplied open-license SAF packs in `data/ai_models/`): `2–8` step Diffusion/Flow-Matching one-shots & Neural Singing rendered offline to `44.1 kHz` `.wav` into `/data/samples/` (documented in [`docs/NPU_STUDIO_FORGE_GO_NOGO.md`](NPU_STUDIO_FORGE_GO_NOGO.md)).
- Complete remaining external author setup (`Polar.sh` / `Ko-fi` links in `.github/FUNDING.yml` & `SupportCommunity.kt`).

### Horizon 3 — Physical ARM64 SBC & Open-Hardware Stage Synth *(2027+)*
- Native Linux ARM64 **Raspberry Pi 5 / CM5** real-time audio image with rotary-encoder/LCD carrier PCB (`docs/SBC-ARM64-PORT-2027.md`), reusing the Geometry A `4:3` cockpit and `fl_hal.h` core unchanged.
- Community **DIY MIDI Hardware Workstation** bill of materials and 3D-printable enclosure designs.

---

*See [`docs/ENGINE-SPEC-GUIDE.md`](ENGINE-SPEC-GUIDE.md), [`docs/ENGINE_ACADEMIC_REFERENCES.md`](ENGINE_ACADEMIC_REFERENCES.md), [`docs/ENV_LFO_FX_ACADEMIC_AUDIT.md`](ENV_LFO_FX_ACADEMIC_AUDIT.md), [`docs/MANUAL.md`](MANUAL.md), and [`docs/WORKSTATION-MANUAL.md`](WORKSTATION-MANUAL.md) for detailed module documentation.*

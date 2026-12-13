# FrankenLucca Unleashed `v3.00` Release Notes

**Release date:** 2026-12-12  
**Paired host:** [FrankenLucca Studio `3.0.0`](https://github.com/cibernakaq/FrankenLucca-Studio) (`versionCode = 33`, `NATIVE MC` `float32`)  
**Browser Demo:** [FrankenLucca WebAssembly Studio (`/demo/`)](https://cibernakaq.github.io/FrankenLucca/demo/)

---

## Highlights in `v3.00` — Architecture Consolidation, Core DSP Rescues, World & Bioacoustic Expansion

### 1. Core-First Workstation Consolidation (`70 → 55` Flagship-First Engines, 7 Families)
- **SBC / DIY Portability Mandate:** Synthesis, polyphony, `OCT STACK`, favorites persistence, engine alias resolution, and the Core C 32-voice stress benchmark live directly inside **FrankenLucca Unleashed** so every Android, Desktop DAW (`VST3`/`CLAP`/`LV2`), WebAssembly, and future ARM64 SBC build shares identical behavior.
- **Flagship-First Roster (`NENG_SHOWN = 55u` Across 7 Structured Families):**
  - Replaced redundant legacy duplicates with a curated **55-engine** roster across 7 Flagship-First families (`11` Flagship Hybrid/Wavetable, `14` Virtual Analog & Classics, `5` FM/Phase/Chaos, `8` Physical Modeling/Keys/Organs, `9` Granular/Sampler/Vocal/SFX, `5` Bio-Acoustic/Organic/Percussion, `3` Modular/AI/User WASM).
  - Preserved strict `NENGINES = 71` binary project compatibility (`0..70`) via **`ul_engine_resolve_alias()`**, seamlessly migrating all 15 consolidated engines (`ANALOG → SVF-ANALOG`, `SUPER → HYPER8`, `DWAVE → WAVE`, `PROPHET → REV-5`, `PLAITS → PRISM`, `MACRO → VORTEX`, `PHYS → PHYS 2`, `ADPCM/SLICE → SAMPLE`, `STRETCH → GRNSM`, `VOX PRO → VOICE`, `NOISE → NOISE PRO`, `DRUM-X → DRUM`, plus legacy splits).
- **Tier-1 Trademark Cleanups (Legal Hygiene + Complete Open-Source Attribution):**
  - Renamed active commercial trademarks cleanly (`REV-5`, `POLY-600`, `J-106`, `CS-POLY`, `SVF-ANALOG`, `BASS-DRIVE`, `TONEWHEEL`, `TAPE ECHO 3H` / `TAPE3H`), while preserving classic open-source / community credits (`SURGE`, `VITALIS`, `FRODHES`, `TESSERA`, `PRISM`, `VORTEX`, `ELEM`, `RINGS`, `BEADS`, etc.) in [`CREDITS.md`](../CREDITS.md).
- **Strategic Reference Guides:** Added [`docs/ENGINE-SPEC-GUIDE.md`](ENGINE-SPEC-GUIDE.md) (per-engine synthesis architecture & instrument guide), updated [`docs/ROADMAP.md`](ROADMAP.md) (`v3.1` full `float32` bus, dedicated `XYZ 3D` surface, 3-group `SEQ`, `.f12` Project Meta-Preset & `Basic Pitch`+`pYIN` audio-to-MIDI; `v3.2` Wave 5 DSP + `NTRK` scaling), and refreshed [`CREDITS.md`](../CREDITS.md).

### 2. Seven Deep Core DSP Rescues + `SURGE v2` & `TONEWHEEL` De-Click Fixes
- **`#55 HYPER8` (Timbral Diversity & Group Envelopes):** Multi-character operators, clean/bell/brass/woodwind/bass/pad ratio sets & `48` diverse factory presets beyond uniform distortion.
- **`#58 FRODHES` (Distinct Tine / Reed / Bar Models):** Separated Rhodes Mk1 tine strike, Suitcase bark, Wurli 200A reed asymmetry, Vibraphone motor tremolo, and Marimba/Toy Piano resonances across presets.
- **`#61 VITALIS` (256-pt IFFT + Surge WT Bridge):** Deepened harmonic warp chains, dual-warp spectral smoothing, and unified `.wt` wavetable compatibility.
- **`#29 WAVE` (Consolidated Unified Wavetable Workbench):** Absorbed `DWAVE` tables & `/data/wavetables/*.wt` mipmapped streaming into one flagship wavetable engine (`64` slots).
- **`#17 WSEQ` (Duell-Derived Wave Sequencer Upgrade):** Enhanced per-step crossfade, gate/probability lanes, and cleaner clock sync with global `ARP` / `BPM`.
- **`#19 VECTOR` (Visual 4-Corner Trajectory Canvas):** Added live diamond Vector X/Y trace & corner orbit graphics inside `480×360` `EDIT`.
- **`#57 SEEDS` (Clean-Room 4-Seed Wavetable/Particle Morph):** Upgraded multi-mode spectral seeding and smooth `A→B→C→D` interpolation.
- **`#53 SURGE v2` & `#7 TONEWHEEL` Stability:** Eliminated zipper noise, AGC pumping, voice-steal clicks, L/R asymmetry in `SURGE v2`, and contact key-clicks on note changes across `TONEWHEEL` (`JAZ888`, `GOSPEL`, `WHISTLE`, `ERROLL`).

### 3. `FAUNA` + `MYTHOS` Sub-Bank, World Instruments Pack & `OCT STACK`
- **`#62 FAUNA` & `MYTHOS` (`67` Bioacoustic & Mythological Presets):** Expanded vocal tract trachea depth (`FAUNA_TRACHEA_MAX = 192`), `F3` formant, glottal click-train & subglottal chaos — adding South American macaws (`MACAW`), sirens, dolphins/orcas/humpback/blue whales, insects (wasps/bees/cicadas), primates, galliform/waterfowl birds, canines of multiple sizes, and the **`MYTHOS`** sub-bank (world dragons, phoenix, kitsune, oni, chimera, leviathan, and nocturnal folklore).
- **World Cultural Instruments & Microtuning Pack:** Added non-Western instruments across **`PHYS 2`** (`WG_POLY = 16`), **`ELEM`**, and **`RINGS`** (Shakuhachi, Bansuri, Duduk, Ney, Erhu, Oud, Sitar, Sarangi, Shamisen, Koto, Santoor, Tabla, Darbuka, Mbira, Balafon, Kora, Gamelan, Djembe, Slit Drum, Pipa, Guzheng), **`73`** built-in scales, and **`9`** `.scl` tunings (Raga Bhairav/Yaman/Todi, Pelog, Slendro, Maqam Hijaz/Rast/Bayati, Hirajoshi).
- **Core `OCT STACK` (`chord.c`):** Added `-2/-1/+1/+2` octave doubling to live Chord mode so chords replicate cleanly at octave intervals on hardware, Android, DAW, and Wasm builds.

### 4. Workstation Reliability Fixes, `RST`, Persistent `FAV` & Core Stress Benchmark (`ul_stress_bench`)
- **Fixed `RST` (`ED_CRV op 116`) Mutings & `MASTER` Lock:** Preserves track volume/master balance cleanly on Reset Page/Group/Track instead of silencing output.
- **Universal Persistent `FAV` (`favorites.c` / `ED_CRV op 86`):** Supports all `71` engines + `256` external FNV-1a patch hashes + touch card/star toggle + persistent disk flush.
- **Sequencer & ARP Fixes:** Restored real `0..100 ms` `CHORD STRUM` arpeggiated strumming timing (`sk_strum_play_chord_ex`), switched `GEN 1` / `GEN 2` algorithmic generators to non-destructive preview until explicit **`PRINT TO STEP`**, clarified `SEQARP` empty `STEP → HELD` fallback, and set LCD tone default to **`VIVID`**.
- **Core C 3-Tier 32-Voice Stress Benchmark (`ul_stress_bench`):** Deterministic `Quick` / `Detailed` / `Maximum` 32-voice stress suite built straight into C core (`rfm1_stress_bench_run`), measuring real voice throughput, p50/p99 block timing, xruns, and sustained headroom.

---

## Verified Test, Audio Audit & Artifact Matrix (`v3.00`)

- **Core Batch 1 Fixes (`test_batch1_core_fixes.exe`):** **`39/39`** passed.
- **SURGE v2 & TONEWHEEL De-Click (`test_surge_wheel_declick.exe`):** **`29/29`** passed.
- **Exhaustive FX Suite (`test_fx_all50_exhaustive.exe`):** **`783/783`** passed (all 50 inserts, 17 reverbs, `AFTERBURNER`, `DLY 2`, `TAPE ECHO 3H`, `BBD`, `DIGI FRM`, Master Limiter + fixes in `DSTR`, `SUB`, `FLUX`, `SCRM`, `VINYL`, `RESO`).
- **Exhaustive ENV / LFO / Mod Suite (`test_env_lfo_mod_exhaustive.exe`):** **`56/56`** passed (`ENV 1/2`, `MSEG`, `LFO 1/2`, `SHAPER`, `KOMPLEX`, `Tides2`, `SMAT 40`, `Flavour`).
- **Exhaustive 3-Group Sequencer Suite (`test_seq_all3_groups_exhaustive.exe`):** **`41/41`** passed (`STEP`+`MOD LNS`+`ARP`+`Spice/Dice`, 13 `Tessera` generators + `CHORD STRUM`, `GEN 1/2` preview & print).
- **Batch 3 Consolidation, Rescues, Fauna & Audits:** `test_batch3_consolidation_aliases` (**`61/61`**), `test_batch3_dsp_rescues` (**`38/38`**), `test_batch3_fauna_world_octstack` (**`0` failures**), `test_stress_bench_unit` (**`11/11`**, Tier 2 peak `48.4%` CPU, `0` xruns).
- **Mandatory All-55-Engine RMS Audit (`test_all64_rms_audit.exe`):** `55` engines, **`2,019`** slots, `grand_avg_rms = 0.1695`, **`0` silent**, **`0` NaN**, **`0` clip**, **`0` peak >= 0.90**.
- **Mandatory All-55-Engine Melody & Poly Stress (`test_all_engines_melody_poly_audit.exe`):** `55` engines / **`110`** heavy presets, `grand_avg_rms = 0.2241`, **`0` silent**, **`0` NaN**, **`0` clip**, **`0` clicks**, **`0` peak >= 0.90**.
- **Native DAW Plugins (`VST3`/`CLAP`/`LV2`) & SBC SDK (`build/FrankenLucca-Unleashed-v3.00-native-daw-bundle.zip`):** **`11,297,781` bytes** (`test_daw_plugins` & `test_daw_core_mc` `0` failures).
- **WebAssembly Workstation (`/demo/`):** **`5,530,271` bytes** (`build/emu/felucca.wasm`, `emu_test.mjs` `0` failures, `11.3%` RT).

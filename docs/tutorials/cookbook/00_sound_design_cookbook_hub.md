# Sound Design Cookbook — Hub & Volume Guide

[Manual Hub](../../MANUAL.md) | **Cookbook Hub** | Next: [Vol 1A — VA Polysynths](01a_va_polysynths_cookbook.md)

Welcome to the **FrankenLucca Unleashed Sound Design Cookbook**—`260+` progressive recipes across **all `72` consolidated Flagship-First engines (`8` families, `NENGINES = 88` compatibility)** and **`3,197` calibrated factory presets (`3,260` audited slots, w/ `32`-char readable names) + up to `3,563` Surge XT `.fxp` patches**. Every engine section builds from a 10-second musical patch to studio-polished modulation and multi-track architectures.

> **Try this right now:** Pick any track (`T1..T8` — tapping `T5..T8` auto-enables it!), load a starting preset in `PRST` / `SAVE > PRESETS` (or `< ENG | ENGINE | ENG >`), and toggle **`Compare A/B`** (`op 114`) anytime while sculpting—press **`[ENV] + [HOME]`** (`RST`) to reset the active page cleanly.

---

## 1. All 11 Cookbook Volumes (`72` Flagship Engines + Legacy Aliases × `3` Levels)

| Volume | Sonic Family & Focus | Engines Covered |
| --- | --- | --- |
| **[Vol 1A — VA Polysynths](01a_va_polysynths_cookbook.md)** | `Virtual Analog` Classic & WDF Polysynths | `SVF-ANALOG`, `VA PRO` (Tri-VCO · `36` presets), `P5` (`#32`), `POLY-600` (`16v`), `RODEO`, `MARE`, `J-106` (`#26`) |
| **[Vol 1B — VA Bass & Acid](01b_va_bass_acid_cookbook.md)** | `Virtual Analog` Mono/Poly Bass, Acid & Supers | `SEM`, `HADES`, `CS-POLY` (`#18`), `BASS-DRIVE` (`#28`), `BS-MONO` (`K-WASUB` + poly presets), `HYPER-SAW`, `TRIO` |
| **[Vol 2 — FM, PD & Organ](02_fm_pd_organ_cookbook.md)** | `FM, Phase & Chaos` FM, Phase Distortion & B3 | `FM6`, `FMX`, `HYPER8` (`48` presets), `TONE`, `CZ`, `TONEWHEEL` (`#7` B3 Organ) |
| **[Vol 3A — Wavetable, Vitalis & Surge](03a_wavetable_vitalis_surge_cookbook.md)** | `Flagship Hybrid & WT` Spectral & Hybrid Wavetables | `WAVE` (unified w/ `.wt`), `SURGE` (`v2` Dual-Scene), `VITALIS` (`256`-pt IFFT + Dual-Warp), `HYBRID`, `WSEQ`, `VECTOR`, `SEEDS` |
| **[Vol 3B — Vector, Strings & Chip](03b_vector_strings_chip_cookbook.md)** | `WT / Classics / Chip` Terrain, Strings & Retro Chip | `VPS`, `TERRAIN`, `STRINGS`, `ENSEMB`, `ADDTV`, `SID`, `LOFI` |
| **[Vol 4 — MI & Physical Modeling](04_mutable_physical_fauna_cookbook.md)** | `Physical & Bio-Acoustic` Macro, Resonators, Keys & Bio | `PRISM` (`PLAITS`), `MACRO` (`BRAIDS`), `ELEM`, `RINGS`, `BEADS`, `PHYS 2` (`OCARNA`), `FRODHES`, `FAUNA` (`+ MYTHOS`), `SCANNED` |
| **[Vol 5A — Samples, Granular & Slicer](05a_samples_granular_slicer_cookbook.md)** | `Granular & Sampler` Multi-Sample, `.sf2`/`.sfz` & Tape | `SAMPLE PRO` (`19` `.sf2` + `.sfz`), `SLICE`, `GRAIN`, `GRNSM` (`SFZ1` + `LIVEIN`), **`TAPE-TRON` (`#85`)** |
| **[Vol 5B — Vocal, Drone, Grimm & Noise](05b_vocal_drone_grimm_noise_cookbook.md)** | `Vocal, AI & Noise` Formants, Singing, FDN & `.wasm` | `VOX PRO`, `VOX SING`, `DRONE` (`CELL`), `GRIMM`, `USER DSP` (`.wasm` MIDI/MPE), `NOISE PRO`, `PULSAR`, `NEURAL` |
| **[Vol 6 — Drums & Percussion](06_drums_percussion_cookbook.md)** | `Percussion` 8-Lane Kits & Morph Percussion | `DRUM` (`58` kits incl. **`AFROPR`**), `DRUM-X`, `HEX` |
| **[Vol 7 — West Coast, Physical & Biomes](07_modern_physical_westcoast_biomes_cookbook.md)** | `Modern Physical, West Coast & Biomes` | **`TZFM-LPG` (`#71`)**, **`WIND-BOW` (`#72`)**, **`TEXTURA` (`#73`)**, **`BRASS-LIP` (`#74`)**, **`CHEBYSHEV` (`#77`)**, **`PLATE-2D` (`#82`, `WOODBX` / `RATTLE`)**, **`COLLIDE-NL` (`#86`)** |
| **[Vol 8 — Spectral, Experimental & Neural AI](08_spectral_experimental_ai_cookbook.md)** | `Spectral, Corpus, Chaos & LiteRT AI` | **`MOSAIC v2` (`#68`)**, **`ATTRACTOR` (`#69`)**, **`SPECTRA` (`#70`)**, **`SUBHARM` (`#75`)**, **`GENDYN` (`#76`)**, **`GLISSON` (`#78`)**, **`LPC-BEND` (`#79`)**, **`BYTEBEAT` (`#80`)**, **`PHASE-VOC v2` (`#81`)**, **`WAVELET` (`#83`)**, **`RAVE-AI v2` (`#84`)**, **`SWARM-3D` (`#87`)** |

> **Companion Reference Guides:** [Complete User Manual](../../MANUAL.md) | [Engine Spec Guide](../../ENGINE-SPEC-GUIDE.md) | [Tutorials 16–24c (New Engines, FAUNA v2, Frontier & Soundscapes)](../23a-tapetron-analog-tape-replay.md) | [Sound Sculpting](../03_sound_sculpting_filters_mod.md) | [Effects Signal Chain](../04_effects_audio_chain.md)

---

## 2. Anatomy of the 3 Progressive Levels

| Level | Goal | Core Controls & Pages |
| --- | --- | --- |
| 🌱 **Simple** | **Instant musical sound** | Curated factory preset (`first_showcase_preset()`), `EDIT 1` (`K1..K4`), and `EDIT 2` (`K5..K8` / `[ARP]+K1..K4`). |
| 🎛️ **Moderate & Expressive** | **Playable studio polish** | Adds `ENV` (`ENV 2`, `CYCLE`, `ESYNC`), `LFO` / `LFO 2` (`PERLIN`, `CHAO`, `SHAP`, `LFO DELAY TIME`), `SHAPER`, `VEL`/`AFTT`/`CC74`, and tailored `FX`. |
| 🚀 **Complex & Fascinating** | **Flagship sound design** | Stacks `TWIN FLT` (`19` modes) + `DRAW FLT`, `VITALIS` Dual-Warp (`WARP B`), `LORENZ`/`ROSSLER`/`PATH 2D`, `SMAT 40` (`MOD 40`), `ENG B`, `ARP` (`26` modes), `SCENE MATRIX 4×4`, `WAYPNTS`, and `TAPE MOT`. |

---

## 3. Quick Cheatsheet of Favorite `FX` Chains

Recall any of these chains in **`FX > INSERT 1 → 2 → 3`** (`50` algorithms incl. `CONVL`, `MBSPLT`, `NNTUBE`, `USER`) plus global **`DLY 1..3`** and **`17` Reverbs**:

| Sonic Goal | `INSERT 1` | `INSERT 2` | `INSERT 3` | Delay / Reverb / Master |
| --- | --- | --- | --- | --- |
| **80s Analog Wide Pad** | `TAPE+` (hysteresis) | `JUNO` (`I+II` Dual-BBD) | `WIDE` or `MAXM` | `DLY 2 (A+PP)` + `HALL` / `CLOUD` |
| **Punchy Club Bass** | `TDRV` or `FOLD` | `EQ3` / `COMP` | `OTT` or `MAXM` | Dry sends + `MASTER: BMONO` + `COMP (PUNCH)` |
| **B3 Organ & Vintage EP** | `TAPE+` (warm drive) | `ROTRY` (dual-rotor) | `EXCIT` (air top) | `SPRING` or `ROOM` |
| **Evolving Ambient Space** | `PHAS8` or `WARPS` | `ORBIT360` (3D ITD/ILD) | `TWID` | `DLY 3 (RE-201 H12R)` + `CLD:SP` / `BDS:VN` |
| **Pumping Lead / Pluck** | `TAPE+` | `JUNO (I)` or `FLANG` | `SCMP` (`CLK` / `TRK 1`) | `DLY (1/8D)` + `SHIMR` (`LOCUT` up) |
| **Lo-Fi Tape / Chiptune** | `VINYL` or `DSTR` | `CRUSH` / `SCRM` | `LOCMP` | `DLY 2 (ANLG)` + `VTINY` / `PLATE` |

---

## 4. Multi-Timbral `4+4` Track Starters (`PARTS > LAYER / SPLIT` · `NTRK = 8`)

- **Synthwave Anthem Rig:** `T1: #26 J-106` (`JUNO BRASS`) + `T2: #59 BS-MONO` (`REESE 98`) + `T3: #16 STRINGS` (`SOLINA`) + `T4: #10 DRUM`.
- **Neo-Soul & Jazz Keys (`AI SEQ: NEO-SOUL`):** `T1: #58 FRODHES` (`MK1 TINE`) layered with `T2: #7 TONEWHEEL` (`JAZZ 888`) + `T3: #42 HADES` (`DEEP SUB`).
- **Cyberpunk Spectral & Neural (`+ T5` Active):** `T1: #61 VITALIS` (`NEURO GRWL`) + `T2: #60 GRIMM` (`ABYSS`) + `T3: #75 SUBHARM` (`UNDERTONE BS`) + `T4: #40 HEX` + `T5: #81 PHASE-VOC` (`GHOST CHOIR`).
- **Organic Acoustic & Generative Drift (`GEN LAB: TONNETZ / BOIDS`):** `T1: #72 WIND-BOW` (`ANDEAN QUENA`) + `T2: #82 PLATE-2D` (`HANG HANDPN`) + `T3: #84 RAVE-AI` (`NEURAL VLN`) + `T4: #73 TEXTURA` (`HARMONIC RAIN`).

---

## 5. Essential Workstation Tips & External Libraries (`SAVE > FILES`)

- **Live Feedback (`PARAM 8` & `Bode`):** Watch the outer modulation rings on `KN1..K8` (`op 118`) and sweep `CUT`/`RES` directly on `EDIT > FILTER`'s live Bode curve (`800×600` HD).
- **Safe Experimentation:** Use **`MUTATE`** (`⚙`) + **`UNDO`**, store 4 instant takes in **`DECK` (`Studio Deck`) › `Q1–Q4`**, or tap **`MANUAL`** to snap the patch to your physical deck.
- **Takeover & Spread:** Enable **`TAKEOVER = JOIN`** (`MENU > CONTROL`) to prevent jumps, and dial **`VOICE SPREAD`** (`0..100%`) or `EDIT > VOICE PRO` panner maps (`ROT8`, `SWARM`, `OCTLR`).
- **User Packs (`/data/frankenlucca_unleashed/`):** Drop `.u1p` presets in `presets/`, `.wt`/`.wav` wavetables in `wavetables/` (up to `192` `#49 DWAVE` slots), `.scl`/`.kbm` tunings in `tunings/`, and `.syx` dumps in `p600/`.
- **Contextual Help (`[GLO] + [EDIT]`):** Opens the 3-tab `800×600` overlay (`1:ENGINE`, `2:FX CHAIN`, `3:PAGE & KEYS`) without leaving your patch.

---

[Manual Hub](../../MANUAL.md) | **Cookbook Hub** | Next: [Vol 1A — VA Polysynths](01a_va_polysynths_cookbook.md)

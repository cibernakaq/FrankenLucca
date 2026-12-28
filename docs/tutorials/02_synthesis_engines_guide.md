# Tutorial 02 — Synthesis Engines (Part 1): Classic Analog, FM/Organ & Wavetable

Prev: [01 — Getting Started](01_getting_started_controls.md) | [Manual Hub](../MANUAL.md) | Next: [02b — Synthesis Engines (Part 2)](02b_synthesis_engines_physical_vocal_drums.md)

**FrankenLucca Unleashed** brings together **73 consolidated Flagship-First synthesis engines (`NENGINES = 97` w/ legacy alias resolution)** and **3,473 built-in calibrated factory presets (`3,540` audited slots incl. INIT)** organized into **8 sonic families** sharing a **32-voice `float32` dynamic pool**, plus per-voice **True Dual-Engine (`ENG B`)** layering. Part 1 covers classic Analog, FM/Organ, and Wavetable/Hybrid foundations; [Part 2](02b_synthesis_engines_physical_vocal_drums.md) covers Physical Modeling, Bio-Acoustic, Samples/Vocal, Drums, `ENG B`, and links to Tutorials 14, 16, 17, 25–26, and 34 for frontier engines (`#68..#96`).

> **Try this right now:** Tap **`< ENG | ENGINE | ENG >`** to jump straight to **`#61 VITALIS`** or **`#26 JUNO`**, play a chord, and sweep `K1`–`K4` while watching the live `480×360` visualizer respond.

---

## 1. Family 1 — `VA/PLY`: Classic & WDF Virtual Analog Polysynths / Bass (`15` engines)

| # | Engine | Poly | Signature Architecture & Sound-Design Highlights |
| --- | --- | --- | --- |
| **56** | **`VA PRO`** | 16 | **Tri-VCO** (`3` PolyBLEP/BLAMP VCOs w/ independent `VCO2` shape/link, `VCO3` `-24..+24` st / `SUB-1` / `SUB-2`, simultaneous Pink/White noise, `X-MOD` FM & Ring Mod) + **8 switchable WDF/TPT filter models** (`WDF-LAD`, `DIODE`, `K35-SK`, `OB-OTA`, `WDF-LP12`, `COMB`, `FORMNT`, `ST-MRPH` `LP->BP->HP->NOTCH`), `EDIT > VA PRO+` (`PG 1..4`), **36 presets**. |
| **59** | **`BS-MONO`** | 8 | Mono/paraphonic Bass & Acid: dual PolyBLEP/BLAMP DCOs (`Tri/Saw/Pulse/PWM`, hard sync), **`K-WASUB`** (`-1/-2` oct `SIN/TRI/PLS/SAW`), audio-rate `FLT FM`, 12/24 dB OTA & Diode ladder overdrive, tempo-synced `LFO GRD`, 24 presets. |
| **26** | **`J-106`** | 16 | Calibrated DCO + sub + self-oscillating IR3109 OTA ladder + HPF, **`VCA ENV/GATE`**, **`VCF INV`**, **`LFO Delay`**, and **Dual-BBD Stereo Chorus (`I / II / I+II`)**. |
| **48** | **`POLY-600`** | 16 / 8 / 6 | Dual CEM3340 VCOs + Curtis CEM3372 ladder with **12 dB / 24 dB `SLOPE` switch**, **`PM D2`** Poly-Mod, `HPF`/`SUB`, 255 factory slots & `.syx` I/O. |
| **32** | **`P5`** | 16 | Switchable **SSI (Rev 1/2)** vs **Curtis (Rev 3/4)** filters at 2× OS, `VINTAGE` drift, Poly-Mod & `.syx` import (absorbs `PROPHET`). |
| **44** | **`RODEO`** | 32 | OB-Xa/OB-8 dual-VCO Hard Sync/X-Mod + 6-mode Simper SVF w/ self-oscillation, 32+ presets. |
| **45** | **`MARE`** | 16 | 4-VCO dual stereo TPT ladder (`STER`/`PARA`/`SERI`/`SPLT`), paraphonic chords, 32 presets. |
| **41** | **`SVF-ANALOG`** | 32 | Classic dual-BLEP VA (`0`) + state-variable morphing filter + 48 open-source presets + live `EDIT > FILTER` Bode plot. |
| **42 / 18** | **`BASS-DRIVE` / `CS-POLY`** | 32 / 16 | Divider sub-oscillator bass overdrive (`#42`) and dual-channel series HPF+LPF + ring mod (`#18`). |
| **59** | **`BS-MONO`** | 8 | Mono/paraphonic Bass & Acid: dual DCOs + **`K-WASUB`** sub-osc (`SIN/TRI/PLS/SAW`), audio-rate `FLT FM`, 12/24 dB OTA/Diode ladder & tempo-synced `LFO GRD` (includes `ACID` + poly presets). |

### `#56 VA PRO` Tri-VCO & `#26 JUNO` Deep Controls
- **`#56 VA PRO` Tri-VCO (`EDIT > VA PRO+` `PG 1..4` & `Sound Lab`):** Combines three PolyBLEP/PolyBLAMP VCOs per voice (independent `VCO2` shape or `LINK`, `VCO3` free `-24..+24` st or `SUB-1`/`SUB-2` lock), simultaneous Pink/White noise, linear `FM` / Ring `X-MOD`, and 8 nonlinear WDF/TPT filter topologies across **36 presets** (`24` classic + `12` Tri-VCO patches such as `TRIVCO BS`, `MINI 3X`, `OB TRIAD`, and `RING WDF`).
- **`#26 JUNO` (`Sound Lab > JN-80`):** Choose contoured ADSR envelopes (`VCA ENV`) or punchy organ-style `GATE`, invert the filter envelope (`VCF INV`) for classic sweeping brass/plucks, ramp `LFO Delay`, and widen any patch with Dual-BBD stereo chorus (`I / II / I+II`).

![Engine #56 VA PRO Tri-VCO](../images/fw_vapro.png)
![Engine #59 BS-MONO](../images/fw_bsmono.png)

---

## 2. Family 2 — `FM/ORG`: FM, Phase-Distortion & Tonewheel Organ (`7` engines)

| # | Engine | Poly | Signature Architecture & Sound-Design Highlights |
| --- | --- | --- | --- |
| **7** | **`TONEWHEEL`** | 32 | **OrganVave B3:** **32 authentic 9-drawbar B3 registrations** (`16'..1'`), anti-click contact envelope, **9-stage Scanner Chorus/Vibrato (`V1..V3`, `C1..C3`)**, and **dual-rotor Leslie Horn/Drum stereo Doppler/AM**. |
| **55** | **`HYPER8`** | 16 | **8-op** `FM/PM/PW/Sync/PD1..3`: 32 algorithms, `K-FOLD`/`K-HYPR` wavefolder, `H8 MACRO` rigs, `8×8` Free Matrix, per-op **`DAHDSR`**, 48 diverse presets. |
| **71 / 77** | **`TZFM-LPG` / `CHEBYSHEV`** | 16 / 32 | West Coast Through-Zero PM + Buchla wavefolder + vactrol LPG (`#71`) and Le Brun $T_n(x)$ polynomial shaper (`#77`) — see [Tutorial 16](16_west_coast_physical_biomes_engines_guide.md). |
| **46 / 12** | **`FMX` / `FM6`** | 16 | 6-op multi-wave (`10` waves) `PM`/`FM`/`RING` across 40 algorithms (`FMX`), and DX7-compatible 6-op FM w/ FuMi-1 & ZEN-1 + `.syx` import (`FM6`). |
| **31 / 27 / 2** | **`TONE` / `CZ` / `PHASE`** | 32 | Macro 3-op FM (`TONE`), Casio CZ-101 dual-line phase distortion (`CZ`), and resonant phase-shaped synth (`PHASE`). |

---

## 3. Family 3 — `WT/VEC`: Wavetable, Hybrid, Vector, Additive & Strings (`15` engines)

![Engine #61 VITALIS](../images/fw_vitalis.png)

- **`#61 VITALIS` (16v):** Clean-room **Spectral Warping Wavetable Synthesizer** powered by a real-time **256-point Real IFFT** across `8` factory + `USR1..USR4` banks (`8` frames × `64` harmonics):
  - **8 Spectral Morphs (`SPCT M`):** `NONE`, `VOCODE`, `FORMNT`, `HARM`, `INHARM`, `SMEAR`, `PHASE`, `SHEPRD`.
  - **Time & Oscillator Warps (`WARP M`):** `NONE`, `SYNC`, `FM_SLF`, `BEND`, `SQUEEZ`, `PWM`, `QUANT`, plus audio-rate **`FM_OSC` / `RM_OSC`** cross-modulation.
  - **Live Creation (`EDIT > VITALIS` & `Sound Lab > VITALIS WT`):** Sketch custom curves with **`Wave Lines`**, sculpt `32/64` bars in **`Harmonic Editor`**, or import **`Audio → WT`** (`Blend`, `Pitch Splice`, `Vocode`) into `USR1..USR4`.
- **`#57 SEEDS` (16v):** 4-seed (`S0..S3`) `A -> B -> C -> D` waypoint morph across `ADD`/`RM`/`FM`/`HYBRD` topologies, `SCATTR`, `DUST` excitation, and DC-blocked `FEEDB` (24 presets).
- **`#29 WAVE` (32v) & `#49 DWAVE` (32v):** 32 wavetables + `PPG-24dB`/`DIODE` filters + `WAVE+` waterfall/`WaveDraw`/`SpecDraw` (`WAVE`, 61 presets); 26 harmonic tables + `USR1..USR3` + **192 extended `/data/wavetables/` slots** for the `177` Surge XT `.wt` wavetables (`DWAVE`).
- **`#53 SURGE` (16v) & `#47 HYBRID` (16v):** 6 synthesis modes (`CLAS`, `MODRN`, `WINDW`, `ALIAS`, `FM3`, `WTBL`) + ZDF SVF + **120 built-in presets** (`SURGE`), and 3-osc × 10 modes + dual filter + 16-slot matrix (`HYBRID`).

| # | Companion Engines | Poly | Character |
| --- | --- | --- | --- |
| **17 / 22 / 15 / 21** | `WSEQ` / `VECTOR` / `VPS` / `TERRAIN` | 32 | Wave sequencing, 4-corner X/Y vector, phase-shaping & 2D wave-terrain. |
| **16 / 43 / 33** | `STRINGS` / `ENSEMB` / `ADDTV` | 16–32 | Divide-down strings, 6-tap ensemble & 8-partial additive synth. |
| **23 / 3** | `SID` / `LOFI` | 12 / 32 | reSID 6581/8580 chiptune voice & 8-bit sample-rate/bit-depth wavetables. |

> **Try this right now (Lush `JUNO` Dual-BBD Pad):** Select **`#26 JUNO`**, open **`Sound Lab` (`LAB`) → `JN-80 / VOICE`**, set **`Juno VCA = ENV`**, enable **`Juno Chorus = I+II`**, and set **`LFO Delay`** to ~40%.

---

Prev: [01 — Getting Started](01_getting_started_controls.md) | [Manual Hub](../MANUAL.md) | Next: [02b — Synthesis Engines (Part 2)](02b_synthesis_engines_physical_vocal_drums.md)

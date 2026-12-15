# Tutorial 22a — `FAUNA v2` Bioacoustics: Avian Syrinx Physics & Distinct Bird Calls

Prev: [21d — Meta-Presets & Live Sets](21d-metapresets-live-sets-export.md) | [Manual Hub](../MANUAL.md) | Next: [22b — Mammals, Primates & Marine Calls](22b-fauna-mammals-primates-marine.md)

**Learning Goal:** Understand how `#62 FAUNA` models biological vocal tracts rather than static samples, distinguish the dedicated avian species (`SONGBIRD`, `AYAYMAMA`, `OWL HOOT`, `BARN OWL`, `MACAW`, `ROOSTER`, `DUCK`, `GOOSE`, `HEN`), and switch effortlessly between `BIO-CALL` phrases and chromatic `TUNED` instruments.

**`#62 FAUNA`** is a physical bioacoustic synthesizer (`float32`, up to `6` voices) combining nonlinear myoelastic-aerodynamic source models (`RK2` vocal-fold/syrinx limit cycles and avian labia) with a multi-stage vocal-tract resonant filter (`F1 / F2 / F3`), tracheal reflection tube, and articulated call-contour state machines across **`47` distinct species** and **`86` factory presets**.

> **Try this right now (Compare a Real Rooster Crow against Duck & Hen):**
> 1. Select **`#62 FAUNA`** and load preset **`52: GALLO`** (`SP = ROOSTER`, `PLAY = BIO-CALL`). Hold **C4** (`60`) for 2 seconds: you will hear a crisp `5`-syllable *"ki-ki-ri-KIII!"* rising phrasing followed by a falling tail vibrato.
> 2. Load **`50: PATO`** (`SP = DUCK`) and **`53: GALLINA`** (`SP = HEN`). Play legato thirds to hear nasal low-formant quacks vs. rapid staccato glottal cluck bursts.
> 3. Flip **`PLAY` (`P_E1`)** from `BIO-CALL` to `TUNED` on any preset to turn that species' vocal tract into a playable chromatic solo/pad lead.

---

## 1. Avian Syrinx Architecture vs. Formant Filter Stage

```text
  Nonlinear Air-Jet / Dual-Labia Exciter (Subglottal Pressure + Syrinx Detune)
     │
     ├── PITCH & PHRASE FSM (BIO-CALL 4-to-5-syllable curves OR TUNED 12-TET pitch)
     │
     ▼
  3-Band Vocal-Tract Formants (F1 pharyng., F2 oral, F3 beak/nasal) + Trachea Delay
     │
     ▼
  Soft-Saturation & 64-Sample Click-Free Onset Ramp ──▶ Track FX (EQ · Stereo · Verb)
```

Unlike static sample playback, every key press re-triggers aerodynamic turbulence and pitch-dependent beak articulation:
- **Syrinx Double-Source (`SONGBIRD`, `AYAYMAMA`, `MACAW`):** Pairs two coupled syrinx bronchia oscillators for realistic two-voice beating and rapid trill sweeps.
- **Broadband Turbulence & Shrieks (`BARN OWL` vs `OWL HOOT`):** Crossfades chaotic glottal noise into high-Q narrowband formants (`OWL` stays focused around low `480 Hz` chest Resonance; `BARN OWL` injects `>3 kHz` air hiss).
- **Dedicated Poultry & Waterfowl Differentiation (`28..31`):**
  - `28 ROOSTER`: Multi-stage pitch climb `[+2st -> +4st -> +6.5st -> +9.5st sustain -> -8st fall]` with bright beak formants.
  - `29 DUCK`: Tightly coupled `F1/F2` nasal nasalized envelope with squeezed reed impulse trains.
  - `30 GOOSE`: Lower chest sub-fundamental + honking mid-band formant sweep (`2x` honk bursts).
  - `31 HEN`: Rapid `110 ms` percussive glottal cluck pulses with throat click transients.

---

## 2. Core Controls (`EDIT 1` & `EDIT 2`)

| Page | Knob | Parameter | Sound-Design Role |
| --- | --- | --- | --- |
| **`EDIT 1`** | `K1` | **`SPECIES`** (`0..36`) | Selects the base biological acoustic organism (`SONGBIRD` through `MYTH:AMRU`). |
| **`EDIT 1`** | `K2` | **`PLAY`** (`TUNED`, `BIO-CALL`) | Selects chromatic pitched instrument tracking (`TUNED`) or articulated biological phrasing (`BIO-CALL`). |
| **`EDIT 1`** | `K3` | **`EXCIT`** (`0..127`) | Subglottal lung air pressure driving nonlinearity, breath grit, and onset snap. |
| **`EDIT 1`** | `K4` | **`TENSION`** (`0..127`) | Vocal fold stiffness (raises partial overtone bite and syrinx instability). |
| **`EDIT 2`** | `K5` | **`TRACHEA`** (`0..127`) | Tube length scaling shifting all vocal tract formants (`F1/F2/F3`) downward (larger animal) or upward. |
| **`EDIT 2`** | `K6` | **`RATE`** (`0..127`) | Trill, crow syllable, wingbeat, or tail vibrato modulation speed. |
| **`EDIT 2`** | `K7` | **`SPREAD`** (`0..127`) | Bilateral syrinx / harmonic detune and stereo field widening. |
| **`EDIT 2`** | `K8` | **`DAMP`** (`0..127`) | Soft-tissue wall absorption (high = bright open beak; low = muffled closed pouch). |

---

## 3. Recipe: Andean Tropical Forest Macaw (`#44 HUACAMAYO BRASA`)

| Step | Setting | Target | Musical / Acoustic Result |
| --- | --- | --- | --- |
| 1 | `SPECIES = 16 (MACAW)`, `PLAY = BIO-CALL` | Base raucous macaw squawk | Harsh dual-syrinx scream contour (`1.2–2.8 kHz`). |
| 2 | `EXCIT = 104`, `TENSION = 96` | Strong aerodynamic overdrive | Adds signature throat rasp without harsh clipping. |
| 3 | `TRACHEA = 42`, `RATE = 76` | Compact agile parrot tract | Brightens oral cavity formants and accelerates squawk repeats. |
| 4 | `DAMP = 108`, Reverb Send `48` | Jungle canopy tail | Open beak projection inside natural dense foliage reflections. |

**Next:** [22b — Mammals, Primates & Marine Calls](22b-fauna-mammals-primates-marine.md) — Sculpt resonant lion roars, distinct primate calls (`CHIMP`, `GIBBON`, `TITI MONO`), canines, and deep ocean cetaceans.

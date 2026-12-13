# Tutorial 20b — `SEEDS` Formant Shifting, Pitch Structure & Shimmer Resonators

Prev: [20a — `SEEDS` Granular Foundations](20a-seeds-granular-foundations.md) | [Manual Hub](../MANUAL.md) | Next: [20c — Modulation & Artifact-Free Motion](20c-seeds-modulation-motion.md)

**Learning Goal:** Shape harmonic vs inharmonic intervals across `SEEDS`'s four `TOPO` modes, lock pitch clusters with `SCL` & `CHORD`, sculpt vocal formants via `TWIN FLT`, and build shimmer/freeze clouds with `MI FX` and `REVERB`.

![FX MI FX Clouds and Beads Resonator](../images/fx_mifx_480.png)

---

## 1. Harmonic Topologies & Pitch Structure (`TOPO` + `SCL`)

Each of the four **`TOPO`** modes reshapes how `MORPH` (`A → B → C → D`) transforms the four seeds (`S0..S3`) inside every note:

| `TOPO` | Signal Coupling | Harmonic Progression (`A → D`) | Best Musical Roles |
| --- | --- | --- | --- |
| **`0: ADD`** | `S0 + S1 + S2 + S3` weighted mix | Moves from octave/fifth foundations (`1.0, 0.5, 2.0, 3.0`) to odd partials (`1, 3, 5, 7`) and stretched shimmer (`4.03, 6.07`); `FEEDB` engages `ADAA2` wavefolding. | Warm evolving pads, drawbar reeds, deep sub foundations (`MORP PAD`, `DRIFT PD`). |
| **`1: RM`** | Ring-mod pairs (`S0×S1`, `S2×S3`) + anchor | Sweeps from octave/fifth ring pairs into metallic bell sidebands (`2.41, 3.82, 5.13`) while keeping `S0`/`S2` pitch anchor. | Bell keys, dark void drones, metallic swarms (`BELL KEY`, `VOID PAD`). |
| **`2: FM`** | 4-seed FM cascade (`S3 → S2 → S1 → S0`) | Transitions from classic 2:1 / 4:1 EP tines into odd-partial chimes (`3, 5, 7`) and gnarly sub-growl (`6.18`). | Glass EPs, kalimba/marimba plucks, FM growl basses (`GLASS EP`, `SEED CHM`). |
| **`3: HYBRD`** | `S0` hard-syncs `S1` + `S2` FM + `S3×S1` RM | Combines edge-smoothed hard-sync formants (`1.35×..5.25×`) with ring-mod sheen and FM grit. | Vocal pads, cutting sync leads, squelchy acid textures (`HYB LEAD`, `HALO PAD`). |

- **Scale & Chord Locking (`SCL`):**
  - Tap **`SCL`** to quantize your keyboard, `ARP`, or `G2:TESSERA` / `G3:GEN LAB` patterns to **`61` scales** or **`16` Scala `.scl`/`.kbm` microtunings** (`SCL > MICRO 61`).
  - Turn on **`SCL > CHORD`** or **`EXT`** so single notes trigger stacked intervals inside `SEEDS`'s 16-voice pool—try `SUS2` or `MIN9` chords feeding `MORPH` sweeps for instant film-score pads.

---

## 2. Spectral Formant Shifting (`DUST` Resonator + `EDIT > TWIN FLT`)

1. **Pitch-Tracking `DUST` Sparkle Resonator:** `DUST`'s internal SVF tracks your played pitch and scales dynamically with `MORPH` (`2.8×` to `7.0×` fundamental, clamped safely inside `380 Hz..0.36×FS`), creating a crisp spectral formant sparkle that follows melodies automatically.
2. **Vocal Formant Bank (`EDIT > TWIN FLT`):**
   - Enable **`TWIN FLT`** on your `SEEDS` track and select **`VOWEL`** (resonant vowel formant filter), **`COMB`** / **`COMBB`** (tuned acoustic pipe), or **`CWARP`** / **`RWARP`** (frequency-warped resonators).
   - Use **`SERI`** routing when you want `TWIN FLT` to shape `SEEDS`'s entire tone, or **`PARA`** (`50%` blend) to keep `SEEDS`'s dry fundamental body underneath a moving formant peak.
   - Add **`EDIT > AUDIO FM`** (`OSC` or `NOISE`, subtle depth) to modulate `TWIN FLT` cutoff at `44.1 kHz` for breathy, organic grit.

> **Try this right now (Talking Vocal Cloud):**
> 1. Load **`6: VOID PAD`** (`TOPO = RM`) on `#57 SEEDS`.
> 2. Open **`EDIT > TWIN FLT`**, set Type to **`VOWEL`**, routing to **`SERI`**, and `RES2` around `55`.
> 3. Hold a sustained triad and sweep `CUT2` slowly between `35` and `95` to shift across `OO → OH → AH → EE` formant bands.

---

## 3. Transient Excitation & Shimmer / Freeze (`MI FX` & `REVERB`)

- **Crisp Transient Excitation:**
  - Pair **`DUST`** (`18..40`) with **`WAVE = TRI`** or **`HARM`** and fast attack (`ENV > ATK = 0`) to mimic mallet strikes, kalimba tines, or plucked harp strings (audition **`8: WOOD PLK`**, **`14: KALIMBA`**, and **`20: HARP STR`**).
  - Raise **`RES`** (`28..58`) and **`FEEDB`** (`16..46`) so each `DUST` impulse excites a resonant modal ring before settling into sustain.
- **Shimmer & Freeze Tails (`FX > MI FX` & `FX > REVERB`):**
  - Open **`FX > REVERB`** and select **`SHIMR`**, **`CLOUD`**, or **`CLD:GR / ST / LP / SP`** (`REV` send `50–75%`) with **`REV LOCUT`** around `45%` to keep low frequencies clear.
  - Open **`FX > MI FX`** (`Clouds`/`Beads` granular processor), dial **`PITCH = +12` st** (octave shimmer) and **`DENS = 60%`**, then toggle **`FREZ`** while holding a chord to lock an infinite frozen spectral pad.

---

## 4. Companion Granular & Spectral Engines to Pair with `SEEDS`

| Need | Engine to Layer (`PARTS`) | Why It Pairs Well with `SEEDS` |
| --- | --- | --- |
| **Wavetable Sample Clouds** | **`#39 BEADS`** or **`#50 GRNSM`** | Feeds real recorded `.wav`/`.sfz` grain buffers underneath `SEEDS`'s pure phase-locked harmonic seeds. |
| **Glisson Pitch Sweeps** | **`#78 GLISSON`** | Adds microsound frequency-swept sine/sinc glissons above `SEEDS`'s steady chord bed. |
| **FFT Spectral Freeze** | **`#81 PHASE-VOC`** | Locks odd/even harmonic spectra cleanly in `SPLIT` or `LAYER` mode. |
| **True Dual-Engine Layer** | **`EDIT > DUAL ENG`** (`ENG B`) | Blend `PRSM`, `PLCK`, or `NOIS` per voice inside the same track via `XFM` or `WRPS` topologies. |

---

## 5. Shimmer & Formant Drill (`TWIN FLT` + `MI FX`)

1. Start from **`4: GLASS EP`** (`TOPO = FM`, `WAVE = TRI`) and dial **`DUST = 24`** for gentle transient shimmer.
2. Open **`EDIT > TWIN FLT`**, select **`COMB`**, set **`PARA`** routing (`50%`), and tune `CUT2` around `72` for hollow acoustic body resonance.
3. Open **`FX > MI FX`**, set **`PITCH = +12` st**, **`DENS = 55%`**, and raise `REV` send to **`52`** on **`FX > REVERB = SHIMR`**—single notes now bloom into orchestral cathedral chimes.

---

## 6. Formant & Pitch Control Quick Reference

| Goal | Primary `SEEDS` Control | Supporting Stage |
| --- | --- | --- |
| **Shift vowel peaks smoothly** | `MORPH` (`0..127`) + `DUST` (`25..65`) | `EDIT > TWIN FLT` (`VOWEL` / `CWARP`) |
| **Lock inharmonic clusters to key** | `TOPO = ADD` or `FM` (`SCATTR < 35`) | `SCL` (`61` scales + `CHORD`) |
| **Add metallic bell sidebands** | `TOPO = RM` or `HYBRD` + `FEEDB` | `FX > REVERB` (`SHIMR` / `RESO`) |
| **Freeze ambient chord clouds** | `TONE` (`70..95`) + `RES` (`25..45`) | `FX > MI FX` (`FREZ = ON`, `PITCH = +12`) |

---

Prev: [20a — `SEEDS` Granular Foundations](20a-seeds-granular-foundations.md) | [Manual Hub](../MANUAL.md) | Next: [20c — Modulation & Artifact-Free Motion](20c-seeds-modulation-motion.md)

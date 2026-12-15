# Tutorial 22b — `FAUNA v2` Mammals, Primates & Marine Bioacoustics

Prev: [22a — Avian Syrinx Physics](22a-fauna-bioacoustics-avian.md) | [Manual Hub](../MANUAL.md) | Next: [22c — Mythical Hybrids & Deep Bio-Lab](22c-fauna-mythical-hybrids-biolab.md)

**Learning Goal:** Sculpt terrestrial mammal roars, distinguish every primate species (`HOWLER`, `PRIMATE` gorilla/baboon, `CHIMP`, `GIBBON`, `TITI MONO`), shape marine echolocation & whale songs (`WHALE`, `DOLPHIN`, `SIREN`), and perform expressively with Polyphonic Aftertouch on FrankenLucca Studio.

---

## 1. Primate Differentiation: From Rainforest Canopies to Bass Barks

Early mammal patches often collapsed into generic growls because primates span three completely different vocal mechanisms. `FAUNA v2` gives each clade dedicated biomechanics:

| Species ID & Name | Biomechanical Focus | Spectral Signature | Preset Highlights |
| --- | --- | --- | --- |
| **`17 HOWLER`** | Enlarged hyoid bone Helmholtz cavity | Huge `180–420 Hz` dark resonance + deep rhythmic inhalations | `45: MONO AULLADOR` |
| **`21 PRIMATE`** | Heavy chest bark (`Gorilla` / `Baboon`) | Low subglottal bifurcation (`f/2`) + punchy bark transient | `47: GORILA PECHO` |
| **`32 CHIMP`** | Rising **pant-hoot** acceleration (`Hoo-hoo-hoo-WAAA!`) | Starts low (`340 Hz` breathy), accelerates tempo + explodes into `1.8 kHz` pant climax | `46: CHIMPANCE` |
| **`33 GIBBON`** | Pure sinusoidal **brachiation whoop-song** | Narrowband soaring glissando (`+7st → +12st → -4st`), minimal chaos | `48: GIBON` |
| **`34 TITI MONO`** | High-speed miniature **chirp-trill twitter** | Agile `900–3200 Hz` avian-like staccato pulses with throat clicks | `49: TITI MONO` |

> **Expressive Performance Tip (Studio Keyboard Aftertouch):**
> With `AT ●` enabled on FrankenLucca Studio's keyboard, pressing deeper or sliding your finger vertically on any key sends **Polyphonic Aftertouch (`0xA0`)** and **Channel Pressure (`0xD0`)**. Route `AT -> LFO1` or `SMAT 40` to **`EXCIT` (`P_E2`)** or **`TRACHEA` (`P_E4`)** to swell a peaceful `GIBBON` call into a tense canopy alarm mid-note!

---

## 2. Large Terrestrial Mammals & Canids

- **Bovine Bilabial Envelope (`13 BOVINE MOO`):** Starts with closed lips (`MM`, `tract_open < 0.2`) before opening gradually into a broad pharyngeal vowel (`OOO`, `tract_open > 0.8`) with mild subharmonic tremor.
- **Big Cat Pharyngeal Sweep (`11 LION ROAR`):** Starts wide open (`> 0.8`) for maximum roar projection before progressively tightening toward a deep snarl (`< 0.4`). Lower **`TRACHEA`** down to `24–36` to growl down into tiger/bear registers.
- **Canid Vocalizations (`5 WOLF HWL`, `14 CANID BARK`):** Combine clean harmonic glottal pitch glides (`WOLF`) vs. crisp plosive diaphragm kicks + short throat decays (`CANID BARK`: chihuahua yaps at higher `TRACHEA` `96`, mastiff woofs at `TRACHEA` `28`).

---

## 3. Marine Acoustics & Hypnotic Siren Morphs

Underwater sound propagation suppresses jagged high harmonics while exaggerating resonant phase glides and click trains:

1. **Click-Train Echolocation (`19 DOLPHIN`):** Combines narrow ultrasonic chirp sweeps with high-rate acoustic click bursts (`P_E5 RATE`). Sweep **`TRACHEA`** cleanly for playful Bottlenose whistles vs. Orca tonal calls.
2. **Deep-Ocean Whale Song (`20 WHALE`):** Long tracheal cavity (`tract` scaled low) with silky low-pass vocal damping and slow haunting pitch arcs spanning fifths and octaves.
3. **Hypnotic Siren Singing (`18 SIREN`, `#43 SIRENA CANT`):** Blends ethereal dual-syrinx harmonic shimmer with liquid underwater vibrato (`RATE = 46`, `SPREAD = 88`, `DAMP = 114`). Set `PLAY = TUNED` and layer with subtle Stereo Delay + Hall Reverb for an addictive cinematic vocal lead!

---

## 4. Hands-On Exercise: Dynamic Canid-to-Wolf Morph Patch

1. Load **`29: CANID BARK`**, switch `PLAY = TUNED`, and map a **`SMAT 40`** slot from **`MOD WHL` → `EXCIT` (+48)** and **`VELO` → `TENSION` (+36)**.
2. Play light melodies (clean muted bark pluck), then push the non-return Mod Wheel halfway up: subglottal bite rises smoothly into an expressive snarling bass lead without losing tuning.

**Next:** [22c — Mythical Hybrids & Deep Bio-Lab](22c-fauna-mythical-hybrids-biolab.md) — Unlock the `FAUNA+` / Android `FAUNA BIO-LAB` drawer to crossbreed any two species into custom mythological creatures.

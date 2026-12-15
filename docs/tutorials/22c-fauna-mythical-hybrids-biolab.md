# Tutorial 22c — `FAUNA v2` Deep Bio-Lab: Dual-Species Morphing & Mythical Creatures

Prev: [22b — Mammals, Primates & Marine Calls](22b-fauna-mammals-primates-marine.md) | [Manual Hub](../MANUAL.md) | Back to Hub: [22a — Avian Physics](22a-fauna-bioacoustics-avian.md)

**Learning Goal:** Unlock **`FAUNA+` (Firmware UI)** and the **Android `FAUNA BIO-LAB` floating drawer (`ED_CRV op 93`)** to crossbreed any two species continuously (`HYBRID MORPH`), sculpt nonlinear vocal-fry subharmonics (`SUBHARM`), inject chaotic bifurcations (`CHAOS`), add dragon breath/serpent scale rattles (`BREATH/FIRE`, `CLICK/RATTLE`), and design original mythological beasts like `GRIFFIN` and `AMARU`.

---

## 1. Opening the Deep Bio-Lab (`FAUNA+` / Android `FAUNA LAB`)

While **`EDIT 1 / EDIT 2`** sets the primary organism (`SPECIES A`), the real creature-design studio opens on the deep Bio-Lab layer (`ul_fna2_cfg` per track):

- **On Hardware / Core UI:** Press **`EDIT`** while `#62 FAUNA` is active and step to page **`FAUNA+`** (`GR_FAUNA_PRO`) showing the live dual-species **Hybrid Syrinx & Formant Peak Plot (`F1 / F2 / F3`)**.
- **On FrankenLucca Studio (Android):** Open **`DECK` → `DRAWERS ↗` → `FAUNA LAB`** (opens automatically whenever `#62 FAUNA` is active!). Every knob maps straight to core DSP over **`ED_CRV op 93`**.

```text
  SPECIES A (0..36) ──┐
                      ├──[ HYBRID MORPH (0..127) ]──▶ Blends F1/F2/F3 Formants + Pitch Curves
  SPECIES B (0..36) ──┘
                                 │
   ┌─────────────────────────────┼─────────────────────────────┐
   ▼                             ▼                             ▼
SUBHARM (f/2 & f/3 vocal fry)  CHAOS (Duffing grit)   BREATH/FIRE + CLICK/RATTLE
   │                             │                             │
   └─────────────────────────────┴─────────────────────────────┘
                                 │
                                 ▼
              TRACT SIZE · FORMANT Q · PHRASE SHAPE · STEREO W
```

---

## 2. All `11` Deep Bio-Lab Controls (`FAUNA+` / `FAUNA BIO-LAB`)

| Control | Range | Acoustic Effect in Core DSP |
| --- | --- | --- |
| **`ACTIVE / BIO ON`** | `OFF / ON` | Engages per-track deep Bio-Lab overrides (`0` retains lean classic behavior). |
| **`SPECIES B`** | `0..36` | Secondary organism blended with primary `SPECIES` (mixes formant peaks + contour!). |
| **`HYBRID MORPH`** | `0..127` (`0–100%`) | Continuous morph weight (`0` = pure Species A, `64` = balanced chimera, `127` = Species B). |
| **`SUBHARM`** | `0..127` | Injects glottal period-doubling (`f/2`) and vocal-fry tripling (`f/3`) subharmonics. |
| **`CHAOS`** | `0..127` | Nonlinear subglottal bifurcation jitter splitting tone into visceral growls & screeches. |
| **`BREATH / FIRE`** | `0..127` | Broadband turbulent airflow / fire-roar / steam hiss filtered dynamically by the tract. |
| **`CLICK / RATTLE`** | `0..127` | Biological percussion transients: crustacean snaps, serpent scale rattles, raptor beak clicks. |
| **`PHRASE SHAPE`** | `0..127` | Scales articulation contrast, rhythmic swing, and syllable accents in `BIO-CALL`. |
| **`TRACT SIZE`** | `0..127` (`64 = 1.0×`) | Macro-scales entire skull & tracheal anatomy (`0` = tiny hummingbird/insect, `127` = leviathan). |
| **`FORMANT Q`** | `0..127` (`64 = neutral`) | Tightens or widens SVF vocal-tract peak sharpness (high `Q` = metallic/crystalline alien throat). |
| **`STEREO W`** | `0..127` | Binaural syrinx dispersion widening the creature across L/R space. |

---

## 3. Why `GRIFO` and `AMARU` Sound Unmistakable

Before `FAUNA v2`, mythical patches shared generic growl resonators. Now each creature combines bespoke species models with targeted Bio-Lab crossbreeding:

| Preset | Anatomy Crossbreed (`A ↔ B` @ Morph) | Key Bio-Lab Signature |
| --- | --- | --- |
| **`61: MYTHOS:GRIFO`** | `35 MYTH:GRIF` ↔ `11 LION ROAR` (`46%`) | Eagle raptor shriek onset slamming directly into a heavy lion chest roar (`SUBHARM=66`, `CHAOS=68`). |
| **`66: MYTHOS:AMARU`** | `36 MYTH:AMRU` ↔ `12 BELLOW` (`41%`) | Andean feathered serpent combining condor syrinx whistle + tectonic low sub-roar + jagged **scale rattle** (`CLICK=104`, `SUBHARM=88`, `TRACT=92`). |
| **`59: MYTHOS:DRAGON`** | `23 MYTH:DRGN` ↔ `11 LION ROAR` (`28%`) | Massive winged furnace roar (`BREATH=104`, `SUBHARM=92`, `TRACT=98`). |
| **`60: MYTHOS:KRAKEN`** | `24 MYTH:KRKN` ↔ `20 WHALE` (`31%`) | Abyssal sonar-belly rumble + wet tentacle clicks (`SUBHARM=106`, `CLICK=78`, `TRACT=114`). |

---

## 4. Custom Sound-Design Lab: Building an "Abyssal Leviathan Owl"

Try designing a brand-new mythical creature in 45 seconds:
1. Start from **`21: LECHUZA`** (`SPECIES A = 10 BARN OWL`), open **`FAUNA LAB`** (`DECK` drawer), and toggle **`BIO ON`**.
2. Set **`SPECIES B = 24 (MYTH:KRKN)`** and bring **`MORPH` to `48%`** (`~61`) so haunting barn-owl shrieks warp into subterranean tentacle sub-harmonics.
3. Dial **`TRACT = 104`** (cathedral-sized skull), **`SUBHARM = 92`**, **`CHAOS = 54`**, **`CLICK = 68`** (chitinous beak snaps), **`FORM Q = 86`**, and **`STEREO = 84`**.
4. Save the result into a **`U-PRST`** or **Meta-Preset** (`21a`) with Cathedral Reverb — you now have an expressive cinematic creature playable across 6 octaves!

**Next:** [23a — `TAPE-TRON` Analog Tape Replay](23a-tapetron-analog-tape-replay.md) — Blend dual multi-head tape strips with authentic `8S STOP` run-out and capstan wow/flutter.

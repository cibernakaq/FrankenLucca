# Tutorial 20d — `SEEDS` Cinematic Soundscapes: `4` Step-by-Step Patches

Prev: [20c — Modulation & Artifact-Free Motion](20c-seeds-modulation-motion.md) | [Manual Hub](../MANUAL.md) | Next: [21a — Meta-Presets (`.f12`) Basics](21a-metapresets-f12-basics.md)

**Learning Goal:** Construct **four complete cinematic `SEEDS` patches** from scratch—combining `SEEDS`'s waypoint core with `TWIN FLT`, `MOD 40`, `VOICE PRO`, `SLICER`, `DLY 3`, and `MI FX` shimmer/freeze—and discover companion presets across all `24` factory slots.

![HOLD=FX and Track Sends](../images/fw_hold_fx.png)

---

## 1. Patch 1: Living Vocal Cloud (Ref: `18: HALO PAD` / `0: MORP PAD`)

*Target:* A breathing, choir-like ambient bed that shifts vowel formants smoothly as you hold chords.

1. **Core Seed Tone (`EDIT 1` / `2`):** Select **`#57 SEEDS`**, start from **`18: HALO PAD`** (or `0: MORP PAD`), and dial **`TOPO = HYBRD`**, **`WAVE = SINE`**, **`MORPH = 44`**, **`SCATTR = 58`**, **`DUST = 26`**, **`TONE = 84`**, **`RES = 30`**, **`FEEDB = 22`**.
2. **Envelope (`ENV`):** Shape a slow cinematic bloom: **`ATK = 28`**, **`DEC = 94`**, **`SUS = 118`**, **`REL = 88`**.
3. **Vocal Formants & Motion (`EDIT > TWIN FLT` & `MOD 40`):**
   - Enable **`TWIN FLT = VOWEL`** (`SERI`, `CUT2 = 54`, `RES2 = 48`).
   - In **`LFO > MOD 40`**, map **`LFO 1` (`PERLIN`, slow rate) → `CUT2` (`+28`)** and **`AT` → `MORPH` (`+32`)**.
4. **Space (`FX`):** Add **`CHORUS`** (`36`), **`DLY`** (`32`), and **`REVERB = CLOUD`** (`62`, `REV LOCUT = 40`).

---

## 2. Patch 2: Plucked Glass Swarm (Ref: `1: SEED CHM` / `14: KALIMBA`)

*Target:* Delicate, stereo-scattering crystalline plucks ideal for arpeggios and film cues.

1. **Core Seed Tone (`EDIT 1` / `2`):** Load **`1: SEED CHM`** (`TOPO = FM`, `WAVE = SINE`), set **`MORPH = 64`**, **`SCATTR = 34`** (stereo micro-detune spread across `S0..S3`), **`DUST = 32`** (mallet transient sparkle), **`TONE = 112`**, **`RES = 28`**, **`FEEDB = 22`**.
2. **Envelope (`ENV`):** Dial **`ATK = 0`**, **`DEC = 82`**, **`SUS = 32`**, **`REL = 68`**, `ENV DEST = CUT` (`+24`).
3. **Stereo Swarm & Arpeggio (`VOICE PRO` & `ARP`):**
   - Open **`EDIT > VOICE PRO`** and pick **`PANMAP = SWARM`** (`ROT4` or `SPRD` also work great).
   - Enable **`ARP`** (`MODE = BROKEN` or `EUCLID`, `LATCH = ON`, `OCT+ = 2`).
4. **Shimmer & Ping-Pong (`FX`):** Choose **`FX > REVERB = SHIMR`** (`52`) and **`FX > DLY 2 = PING`** (`36`) so plucked notes bounce cleanly across headphones or monitors.

---

## 3. Patch 3: Frozen Drone Choir (Ref: `6: VOID PAD` / `12: DRIFT PD`)

*Target:* An infinite, organ-like spectral drone bed you can freeze and solo over on companion tracks.

1. **Core Seed Tone (`EDIT 1` / `2`):** Load **`6: VOID PAD`** (`TOPO = RM`, `WAVE = SINE`), set **`MORPH = 56`**, **`SCATTR = 68`**, **`DUST = 20`**, **`TONE = 78`**, **`RES = 32`**, **`FEEDB = 34`**.
2. **Evolving Motion (`LFO > KOMPLEX` & `MOD 40`):** Route **`LFO 1` (`SIN`) → `MORPH` (`+24`)** and **`KMPX 1` → `SCATTR` (`+20`)** so beating ring-mod overtones drift organically.
3. **Spectral Freeze (`FX > MI FX` & `HOLD`):**
   - Raise `REV` send (`65`), open **`FX > MI FX`**, and set **`PITCH = +12` st**, **`DENS = 65%`**, **`POS = 45%`**.
   - Play a slow open fifth (`C3 + G3 + D4`), tap **`FREZ = ON`** inside **`MI FX`** (or tap **`HOLD`** on the left OLED rail), then switch to `T2` to solo over your frozen choir.

---

## 4. Patch 4: Experimental IDM Texture (Ref: `11: SPRK FX` / `17: RING SWM`)

*Target:* Syncopated, glitch-sparkling microsound percussion and metallic textures locked to tempo.

1. **Core Seed Tone (`EDIT 1` / `2`):** Load **`11: SPRK FX`** (`TOPO = HYBRD`, `WAVE = HARM`), push **`MORPH = 104`**, **`SCATTR = 74`**, **`DUST = 96`**, **`TONE = 98`**, **`RES = 58`**, **`FEEDB = 48`**.
2. **Stepped Modulation (`LFO > LFO STEP` & `MOD 40`):** Turn on **`LFO STEP`** (`STEP` mode, `16` steps, `STAGGR = 35%`) and map **`SLFO` → `E1 (MORPH)`** and **`E5 (TONE)`** inside **`MOD 40`**.
3. **Rhythmic Chop & Tape Echo (`FX > SLICER`, `INSERT 1`, `DLY 3`):**
   - Enable **`FX > SLICER`** (try Pattern `5` or `11`, depth `55%`) to carve the particle cloud into rhythmic micro-slices.
   - Insert **`FOLD`** (`INS 1`, Mix `35%`) and route into **`FX > DLY 3`** (`TAPE ECHO 3H`, `H123` multi-head, `Flutter 30%`) for gritty stereo echoes.

---

## 5. Quick Guide to `SEEDS`'s `24` Factory Presets

| Category | Factory Presets (`#57 SEEDS`) | Signature Character |
| --- | --- | --- |
| **`PAD`** | `0: MORP PAD`, `6: VOID PAD`, `12: DRIFT PD`, `18: HALO PAD` | Lush morphing pads (`ADD`/`RM`/`HYBRD`) with wide stereo drift. |
| **`LEAD`** | `3: HYB LEAD`, `7: SYNC SOL`, `13: FM LEAD`, `19: SAW SING` | Cutting mono sync, FM, and supersaw solo leads. |
| **`PLUCK`** | `8: WOOD PLK`, `14: KALIMBA`, `20: HARP STR` | Woody acoustic strikes, sparkling tines, and plucked harp chords. |
| **`KEYS`** | `4: GLASS EP`, `10: BELL KEY`, `16: REED ORG`, `22: TINE CLV` | Velocity-expressive glass EPs, bell keys, reed organs, and clavinets. |
| **`BASS`** | `2: SUB ROOT`, `9: ACID SED`, `15: FM GRWL`, `21: RM BASS` | Deep sub anchors, squelchy resonant acid, and aggressive FM/RM bass. |
| **`FX`** | `1: SEED CHM`, `5: DUST ATM`, `11: SPRK FX`, `17: RING SWM`, `23: COSMIC` | Particle atmospheres, ring-mod swarms, and cosmic shimmer textures. |

---

## 6. Mixing & Layering `SEEDS` in a Full Track

- **Carve Room for Drums & Bass:** Raise **`FX > REVERB > LOCUT`** (`45–65%`) and dial `TONE` slightly warmer (`74..88`) when `SEEDS` sits behind vocals or leads.
- **Pair With Anchored Bass:** Layer **`#57 SEEDS`** (`HALO PAD`, `SPLIT HI >= C4`) above **`#55 HYPER8`** (`SUB CATHED`, `SPLIT LOW < C4`) inside a **`.f12` Meta-Preset** (see [Tutorial 21a](21a-metapresets-f12-basics.md)) for instant widescreen stage splits.

---

Prev: [20c — Modulation & Artifact-Free Motion](20c-seeds-modulation-motion.md) | [Manual Hub](../MANUAL.md) | Next: [21a — Meta-Presets (`.f12`) Basics](21a-metapresets-f12-basics.md)

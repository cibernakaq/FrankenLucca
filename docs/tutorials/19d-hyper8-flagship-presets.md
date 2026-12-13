# Tutorial 19d — `HYPER8 v2` Flagship Patches & FX Staging

Prev: [19c — LFOs & Deep Modulation](19c-hyper8-lfo-modulation-depth.md) | [Manual Hub](../MANUAL.md) | Next: [20a — `SEEDS` Granular Foundations](20a-seeds-granular-foundations.md)

**Learning Goal:** Build **four production-ready `HYPER8` patches** step-by-step, audition companion factory presets across the 48-slot library, and stage `HYPER8` cleanly through FrankenLucca Unleashed's FX bus (`PRESET FX = AUTHENTIC` vs `FULL`, Triple Inserts, and Master Headroom).

![FX Vertical LED Faders & Signal Chain](../images/fw_fx.png)

---

## 1. Patch 1: Progressive 8-Op Glass Pad (Ref: `32: LUSH GLASS`)

*Target:* A wide, shimmering stereo bell-pad that blooms smoothly from glassy chimes into warm choral sustain.

1. **Topology & Waves (`OP`):** Start from `Alg 1` (8-carrier additive) → `Alg 3` (4×2 stacks) → `Alg 15` across `morph_algs`. Load **`GLASS_PURE`** (`95`) on `Op 1`, **`BELL_TINE`** (`75`) on `Op 2`, **`TYNE_CORE`** (`94`) on `Op 3`, **`VOX_ALTO`** (`81`) on `Op 5`, **`CHEB_EVEN`** (`87`) on `Op 7`, and **`NOISE_AIR`** (`90`) on `Op 8` for silky breath shimmer.
2. **Mod Modes, Pan & Key-Scaling:** Assign `PW` to `Op 3`, `PD1` to `Op 5`, spread carrier pans (`Op 1: 38`, `Op 3: 90`, `Op 5: 46`, `Op 7: 82`), and set negative `kbd_scale` (`-8..-20`) so upper-octave chords stay velvety.
3. **Dual Filter & Motion (`FLT` / `ENV` / `MOD`):** Route `FLT1` (`LP12`, `Cut 102`, `Res 18`) **`SERIES`** into `FLT2` (`LP24`, `Cut 96`, `Res 22`, `Drive 14`). Assign `G1` (`Dly 8`, `Atk 28`) → `FLT1_CUT`, `G2` (`Atk 42`) → `PAN_WIDTH`, `LFO 1` (`SIN`, `Fade 48`) → `MORPH`, and `LFO 2` (`TRI`) → `FLT2_CUT`.

---

## 2. Patch 2: `ADAA2` ZDF Ladder Bass (Ref: `39: SUB CATHED` & `13: ACID FM 8`)

*Target:* Sub-heavy analog/FM bass with warm `ADAA2` ladder saturation and zero low-end mud.

1. **Mono / Legato Stack:** Switch `EDIT > VOICE` to `LEGATO` and load `Alg 4` (dual 4-op cascade) or `Alg 5`. Put **`ORG_CHURCH`** (`65`) or **`SAWFAT`** (`47`) on `Op 1` (`Coarse 0` = `0.5×` sub octave) and **`SUBOCT`** (`31`) + **`HORN_FR`** (`74`) on `Ops 2..4` (`Coarse 1..2`).
2. **Dual Filter & Warm Drive:** Set `FLT1` to `LP12` (`Cut 64`, `Res 18`) → **`SERIES`** into `FLT2` **`LP24`** (`Cut 54`, `Res 28`, **`ADAA2 Drive 16–36`**, `Env 40`).
3. **Punch Contour:** Keep carrier `ATK = 0`, add `Hold = 8` on `G1` (`Atk 4`, `Dec 68`, `Amt +30`) → `FLT2_CUT`, and set `Decay Shape = Punch Exp` so every bass note hits with analog authority before clamping tight.

---

## 3. Patch 3: Sync / Formant Solo Lead (Ref: `46: SYNC LEVA` & `35: FORMNT VOC`)

*Target:* Expressive mono solo lead cutting cleanly through dense mixes with hard-sync bite and vocal resonance.

1. **Hard-Sync Core:** Load `Alg 10` (`Sync/PW Twin Tower`) with **`FOLD_SIN2`** (`84`) on `Op 1` (`Mode = SYNC`), **`CHEB_ODD`** (`86`) on `Op 3` (`Mode = SYNC`, `Fine +4`), and **`ASYM_SIN1`** (`92`) on `Op 5` (`Mode = PD2`).
2. **Self-Feedback & Vocal Sweep:** Dial `fb_amt` (`12–18`) on `Ops 1..3` for singing harmonic sustain. For a talking formant lead, switch `FLT1` to **`FORMANT_VOW`** (`Cut 62`, `Res 46`) **`SERIES`** into `FLT2 LP24` (`Cut 90`, `Drive 14`).
3. **Expressive Vibrato:** Enable `LFO 1` (`SIN`, `KEY_SYNC`, `Fade 40`) → `PITCH` (`+6..8`), and leave **`MW DEFAULT = VIBRATO`** so Mod Wheel swells solos cleanly.

---

## 4. Patch 4: Evolving `STEP8` Pluck (Ref: `36: STEP PULSE` & `41: CRYSTL ARP`)

*Target:* Animated polyphonic pluck where every held note triggers an 8-step resonant filter groove.

1. **Bell-Pluck Stack:** Pair **`VIBES`** (`77`) or **`HARP_PLK`** (`68`) carriers with `2×`, `4×`, and `7×` `SINE` modulators (`DEC 42..62`, `SUS 14..56`, `Decay Shape = Snappy Pluck`).
2. **8-Step Rhythm (`LFO 3`):** Set `LFO 3` shape to **`STEP8`**, enable **`KEY_SYNC`**, and program alternating accents `{48, -24, 32, -16, 56, 12, -32, 24}` targeting `FLT1_CUT` or `FLT2_CUT`.
3. **Stereo Ping & Arpeggio:** Spread carrier pans (`34 / 94 / 48 / 80`), route `G1` → `PAN_WIDTH`, and latch **`ARP`** (`BROKEN` or `EUCLID`) so arpeggiated notes dance across the stereo field.

---

## 5. FX Staging: `PRESET FX = AUTHENTIC` vs `FULL`, Inserts & Headroom

| Setting (`MENU > AUDIO > PRESET FX`) | Behavior on `HYPER8` & Workstation Presets | Best Context |
| --- | --- | --- |
| **`AUTHENTIC`** *(Default)* | Preserves full built-in FX sends on modern flagship engines like **`HYPER8`**, `VITALIS`, and `SEEDS`, while capping delay/reverb on classic vintage & drum engines (`FM6`, `JUNO`, `P5`, `FRODHES`). | Multi-track layering and live performance. |
| **`FULL`** | Loads every preset's complete catalog FX send values verbatim across all 69 engines. | Solo auditioning of vintage patches with full wet ambience. |
| **`DRY`** | Zeroes `DLY` and `REV` sends on preset load (`0` send). | Clean studio tracking or external DAW reverb/delay buses. |

- **Triple Serial Inserts (`FX > INSERT 1..3`):** Chain `#49 NNTUBE` (`TAPE`/`TUBE` saturation) or `COMP` in `INS 1`, `#43 ROTRY` / `JUNO` chorus in `INS 2`, and `EQ3` or `#47 CONVL` room IR in `INS 3`.
- **Headroom Discipline:** Keep `HYPER8` track `LEVEL` anchored around **`104` (`-4.0 dB`)** under `CURVE = PRO`, dial **`REVERB > LOCUT`** (`35–60%`) to keep sub-bass mud out of reverb tails, and rely on the **`-2 dBFS` / `-1.0 dBTP` Master True-Peak Limiter** to keep layered chords clean.

### Recommended `HYPER8` FX Send & Insert Templates

| Patch Style | `INSERT 1` | `INSERT 2` | `CHOR` / `DLY` / `REV` Sends |
| --- | --- | --- | --- |
| **Glass Pad** | `EQ3` (gentle air lift) | `JUNO` or `WIDE` | `CHOR 32` · `DLY 34` (`PING`) · `REV 62` (`CLOUD`) |
| **Ladder Bass** | `NNTUBE` (`TUBE` low drive) | `COMP` (tight attack) | `CHOR 0` · `DLY 0` · `REV 8` (`ROOM` + `LOCUT 60%`) |
| **Sync Lead** | `TDRV` or `FOLD` | `PHAS8` or `ROTRY` | `CHOR 18` · `DLY 28` (`TAPE3H`) · `REV 34` (`HALL`) |
| **`STEP8` Pluck** | `LOCMP` | `APAN` | `CHOR 24` · `DLY 36` (`PING`) · `REV 48` (`SHIMR`) |

> **More Showcase Presets to Study:** Audition **`34: OBX HYBRID`** (warm ladder poly brass), **`38: BOWED CELL`** (coupled FM cello), **`40: MARIMB STR`** (`SPLIT` Dual Filter demo), **`43: HARP WIND`** (`COMB+` harp), and **`47: AMBI DRIFT`** (`PARALLEL` Dual Filter + 3-LFO bed).

---

## 6. Next Steps: Layering `HYPER8` Inside Multi-Part Sets

Once your `HYPER8` patch is dialed in, save it to a User slot (`SAVE > USER`) or pair it with `#57 SEEDS` and `#52 VOX PRO` inside a **`.f12` Meta-Preset** (see [Tutorial 21a](21a-metapresets-f12-basics.md)) for full 8-track stage recall.

---

Prev: [19c — LFOs & Deep Modulation](19c-hyper8-lfo-modulation-depth.md) | [Manual Hub](../MANUAL.md) | Next: [20a — `SEEDS` Granular Foundations](20a-seeds-granular-foundations.md)

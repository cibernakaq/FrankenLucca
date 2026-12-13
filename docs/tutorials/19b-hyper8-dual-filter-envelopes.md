# Tutorial 19b — `HYPER8 v2` Dual Voice Filter & `13` Per-Voice `DAHDSR` Envelopes

Prev: [19a — `HYPER8` Foundations](19a-hyper8-foundations.md) | [Manual Hub](../MANUAL.md) | Next: [19c — LFOs & Deep Modulation](19c-hyper8-lfo-modulation-depth.md)

**Learning Goal:** Sculpt `HYPER8`'s raw 8-operator spectrum through its **Dual Voice Filter (`FLT1` + `FLT2` ZDF Ladder)** and program all **`13` per-voice `DAHDSR` envelopes** (`8` operator + `5` assignable group) with velocity and key scaling.

![EDIT FILTER Live Bode Curve](../images/fw_edit_filter.png)

---

## 1. Dual Voice Filter (`FLT1` + `FLT2` ZDF 24 dB Ladder)

Every `HYPER8` voice sums its active carriers through two independent stereo filter engines before reaching the `18 Hz` DC blocker and soft-knee output stage:

| Filter Stage | Available Modes | Controls | Sonic Character |
| --- | --- | --- | --- |
| **`FLT1` (`12` Modes)** | `BYPASS`, `LP12`, `BP12`, `HP12`, `NOTCH`, `LP24`, `HP24`, `PEAK`, **`COMB+`**, **`COMB-`**, **`FORMANT_VOW`**, **`MORPH_LP_HP`** | `Cutoff` (`0..127`), `Resonance` (`0..127`), `Env -> Cut` (`0..127`) | Digital multimode SVF, tuned `128`-sample comb delays, dual-bandpass vowel formants (`AH/EH/EE/OH/OO`), and continuous LP→BP→HP morphing. |
| **`FLT2` (`5` Modes)** | `BYPASS`, **`LP24`**, `LP12`, `HP24`, `BP24` | `Cutoff`, `Resonance`, **`ADAA2 Drive` (`0..127`)**, `Env -> Cut` | Zero-Delay Feedback 4-pole analog ladder with **`ADAA2` warm input saturation** and automatic drive gain compensation. |

### Four Filter Routing Topologies (`flt_route` & `flt_mix`)

```text
  SERIES   : Ops 1–8 ──▶ FLT1 ──▶ FLT2 (ADAA2 Drive) ──▶ flt_mix (FLT1 ↔ FLT2)
  PARALLEL : Ops 1–8 ─┬─▶ FLT1 ──┐
                      └─▶ FLT2 ──┴─▶ Crossfade (flt_mix)
  FLT1 ONLY: Ops 1–8 ──▶ FLT1 ──▶ Out (bypass FLT2)
  SPLIT    : Ops 1–4 ──▶ FLT1 ─┐
             Ops 5–8 ──▶ FLT2 ─┴─▶ Mix (flt_mix)
```

1. **`SERIES` (`FLT1 → FLT2`):** Shape mid-range character or acoustic comb resonance in `FLT1` (`COMB+`, `FORMANT_VOW`, `HP12`), then feed directly into `FLT2` ZDF `LP24` with **`ADAA2 Drive`** for creamy analog warmth. `flt_mix` blends smoothly between `FLT1` and the cascaded output.
2. **`PARALLEL`:** Run `FLT1` and `FLT2` side-by-side and crossfade via `flt_mix` (`0..127`). Ideal for pairing a sweeping `MORPH_LP_HP` notch texture against a warm `LP24` low end (as in **`47: AMBI DRIFT`**).
3. **`FLT1 ONLY`:** Classic single-filter path for crisp FM keys, bells, and percussive patches.
4. **`SPLIT` (`Ops 1–4 → FLT1`, `Ops 5–8 → FLT2`):** Process two operator banks through completely separate filters inside a single voice—for example, woody `MARIMBA_W` strikes (`Ops 1–4`) through `FLT1 LP12` layered with lush `STR_ENSEM` (`Ops 5–8`) through `FLT2 LP24` (heard in **`40: MARIMB STR`**).

> **Try this right now (`COMB+` + `ADAA2` Ladder Pluck):**
> 1. Load **`33: JADE PLUCK`** on `#55 HYPER8`.
> 2. Notice how `FLT1` runs **`COMB+`** (`Cut 92`, `Res 24`) to add resonant string-body sheen while `FLT2` (`SERIES`, **`LP24`**, `Drive 12`) smooths the pick transient.
> 3. Raise `FLT2 Drive` to `40..60` for warm harmonic saturation without losing sub punch.

---

## 2. All `13` Per-Voice `DAHDSR` Envelopes

![ENV Shaded Envelope](../images/fw_env.png)

### A. `8` Operator `DAHDSR` Envelopes (`OP 1..8`)
Each operator shapes its amplitude across six stages (**`Delay` → `Attack` → `Hold` → `Decay` → `Sustain` → `Release`**) plus looping and stepped quantization:

| Feature | Range / Options | Sound-Design Role |
| --- | --- | --- |
| **`Delay`** | `0..127` (`0..2.0 s`) | Hold back a shimmer carrier or breath operator (`NOISE_AIR`) so it blooms after the note attack. |
| **`Hold`** | `0..127` (`0..2.0 s`) | Pin peak modulator level briefly before decay begins—essential for punchy FM brass and slap bass. |
| **`Loop`** | `OFF`, `STAGE` (`D→A`), `FULL` (`A..D`) | `STAGE` bounces repeatedly between Sustain and Attack while gated; `FULL` cycles Delay–Attack–Hold–Decay continuously. |
| **`Quantize`** | `OFF`, `1..15` steps | Steps envelope level into `1..15` discrete amplitude terraces for rhythmic stepped sweeps. |
| **`Decay Shape`** | `Classic`, `Punch Exp`, `Snappy Pluck`, `Warm Log` | Tunes how fast initial transients drop toward sustain across the patch. |

### B. `5` Assignable Group `DAHDSR` Envelopes (`G1..G5`)
Every Group Envelope provides full `Delay / Attack / Hold / Decay / Sustain / Release`, bipolar **`Amount` (`-64..+63`)**, and **`Vel Sens` (`0..127`)**:

| Group Target | Range at Full Depth | Musical Use |
| --- | --- | --- |
| **`FLT1_CUT`** | `±4` octaves | Independent sweep on `FLT1` (or `Ops 1–4` in `SPLIT` mode). |
| **`FLT2_CUT`** | `±4` octaves | Independent sweep on `FLT2` ZDF Ladder (delayed brass/pad blooms). |
| **`PITCH`** | `±12` semitones | Transient pitch punch on drums/basses or subtle lip-scoop on horns. |
| **`FM_DEPTH`** | `±125%` modulator scale | Dynamic brightness contour across all inter-operator routes at once. |
| **`FOLD_MORPH`** | `±50%` `MORPH` offset | Automatically sweeps `MORPH` across `morph_algs[0..7]` on every held note. |
| **`PAN_WIDTH`** | `±100%` stereo width | Expands a centered transient attack outward into wide stereo sustain. |

---

## 3. Velocity, Key Scaling & `H8 OP DAHDSR` Touch Page

- **Per-Operator `vel_sens` (`0..127`):** Assign higher velocity sensitivity to bright upper modulators (such as `14:1` bell tines in **`37: TINE GRAND`**) while keeping fundamental carriers steadier so soft playing stays mellow and hard strikes bite cleanly.
- **Per-Operator `kbd_scale` (`-64..+63` around `C4` / MIDI `60`):** Negative values (`-10..-24`) tame upper-octave modulator brightness so high chords never turn brittle; positive values boost treble sparkle on bass-heavy splits.
- **Hardware / LCD `H8 OP DAHDSR` (`EDIT > H8 MACRO` `BNK 3/4` & `BNK 4/4`):** Tap `OP 1..8` pills directly on the `480×360` screen or turn `K1..K4` to edit **`DELAY`**, **`HOLD`**, **`LOOP`**, **`QUANT`**, **`ATK`**, and **`DEC`** while watching the live curve and `ALL 8 OPS` summary bars.

---

## 4. Common Dual-Filter & Envelope Troubleshooting

| Symptom | Likely Cause | Quick Fix |
| --- | --- | --- |
| **Upper notes sound harsh or metallic** | High modulator `level` with `kbd_scale = 0` | Set negative `kbd_scale` (`-12..-24`) on high-ratio modulators or lower `FLT2 Cut`. |
| **In `SPLIT` mode, half the patch vanishes** | Carriers all sit in `Ops 1–4` while `FLT2` is muted | Check `Alg` carrier bits: put bass/percussion on `Ops 1–4` and pads on `Ops 5–8`. |
| **Looping `STAGE`/`FULL` env ignores `Sustain`** | `FULL` loops back to `0` at `Decay` end | Use `STAGE` (`D→A`) to bounce between `Sustain` and peak, or `OFF` for normal sustain. |

---

Prev: [19a — `HYPER8` Foundations](19a-hyper8-foundations.md) | [Manual Hub](../MANUAL.md) | Next: [19c — LFOs & Deep Modulation](19c-hyper8-lfo-modulation-depth.md)

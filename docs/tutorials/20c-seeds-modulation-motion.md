# Tutorial 20c — `SEEDS` Modulation & Artifact-Free Motion (`LFO`, `SMAT 40`, `XYZ`, `AT`)

Prev: [20b — Formant, Pitch & Texture](20b-seeds-formant-pitch-texture.md) | [Manual Hub](../MANUAL.md) | Next: [20d — Cinematic Soundscapes](20d-seeds-cinematic-soundscapes.md)

**Learning Goal:** Route **`LFO`**, **`ENV` / `MSEG`**, **`SMAT 40`**, **`XYZ PAD`**, **`WAYPNTS`**, and **Aftertouch / MPE** to `SEEDS`'s `MORPH`, `SCATTR`, `DUST`, `TONE`, and `FEEDB` parameters cleanly without clicks, DC drift, or gain spikes.

![LFO 3D Lissajous & Routing](../images/fw_lfo.png)

---

## 1. Built-In Safeguards for Smooth, Artifact-Free Motion

When modulating granular or feedback engines aggressively, cheap DSP designs suffer from zipper noise, DC thumps, or runaway filter oscillation. `SEEDS` prevents all three by design:
- **Sample-Accurate Waypoint Interpolation:** Every audio block smoothly ramps seed ratios, amplitudes, modulation depth, and color from `morph_prev` to `morph_t` per sample, keeping fast `MORPH` sweeps completely zipper-free.
- **DC-Blocked Feedback Saturation:** Cross-seed feedback (`FEEDB`) passes through a dedicated DC highpass filter and soft `tanh` saturator (`fb_z`) before touching seed phases.
- **`2×` Oversampled ZDF SVF & RMS AGC:** Nonlinear damping inside the `88.2 kHz` SVF plus `ADAA2` `tanh` output limiting keeps high-`RES` + `FEEDB` modulation musical and clip-free.

---

## 2. Recommended `LFO`, `ENV` & `SMAT 40` (`LFO > MOD 40`) Recipes

Target `SEEDS`'s engine parameters directly inside **`LFO > MOD 40`** (`E1 = MORPH`, `E3 = SCATTR`, `E4 = DUST`, `E5 = TONE`, `E6 = RES`, `E7 = FEEDB`):

| Slot Idea | Source | Destination | Curve / Polarity | Amount | Sonic Result |
| --- | --- | --- | --- | --- | --- |
| **Organic Drift** | `LFO 1` (**`PERLIN`**) or **`CHAOS`** | `E1` (**`MORPH`**) | `S-CRV` / `BI` | `+28..+45` | Non-repeating harmonic drift across `A ↔ B ↔ C ↔ D`. |
| **XY Spline Sweep** | **`PATHX` / `PATHY`** (`PATH 2D`) | `E5` (**`TONE`**) + `E3` (**`SCATTR`**) | `LIN` / `BI` | `+25..+35` | 16-node XY spline co-animating brightness and stereo width. |
| **Rhythmic Feedback** | **`MSEG`** (loopable 8-node) | `E7` (**`FEEDB`**) | `EXP` / `UNI` | `+30` | Rhythmic harmonic swell without muddying the note attack. |
| **Formant Coupling** | **`TIDE 1`** / **`SWARM 1`** (`CORDS`) | `CUT2` (`TWIN FLT`) | `LIN` / `BI` | `+40` | Chaotic Sprott coupling sweeping `TWIN FLT` (`VOWEL`/`COMB`). |
| **Stepped Motion** | **`SLFO`** (`LFO STEP`) | `E1` (**`MORPH`**) or `E5` (**`TONE`**) | `STEP` / `BI` | `+36` | Clocked, polyphonically staggered step modulation. |
| **Pressure Bloom** | **`AT` / `POLY AT`** | `E4` (**`DUST`**) + `E1` (**`MORPH`**) | `EXP` / `UNI` | `+35` | Pressing deeper into keys awakens stereo `DUST` particle shimmer. |

> **Try this right now (`VCA` Depth Scaling in `MOD 40`):**
> 1. In **`LFO > MOD 40`**, assign **Slot `M1`**: `LFO 1 (PERLIN) → E1 (MORPH)` at `+45`.
> 2. Set **`M1 CTRL = AT`** (or **`MODW`**, `CC 1`) with `ctrl_amt = +100` (or route `AT → M1 AMT` with `VCA` mode).
> 3. Play softly—`MORPH` stays anchored. Lean into Aftertouch or push the Mod Wheel, and `PERLIN` motion blooms smoothly on demand!

---

## 3. `XYZ PAD`, `WAYPNTS` & MPE Per-Note Expression

- **`SAVE > XYZ PAD` (`CC 85..88`):** Map **`X` → `MORPH` (`E1`)**, **`Y` → `TONE` (`E5`)**, and **`Z` → `DUST` (`E4`)** or **`FEEDB` (`E7`)** for single-finger real-time soundscape morphing.
- **`SAVE > WAYPNTS`:** Snapshot four complete `SEEDS` states into corners `A/B/C/D` (such as `A` warm `ADD` pad, `B` bright `FM` chime, `C` `VOWEL` `HYBRD`, `D` high-`DUST` shimmer) and turn on the **Orbit LFO** for lush 2D cross-morphing.
- **`MENU > MIDI > MIDI IN = MPE`:** `SEEDS`'s `16`-voice pool pairs naturally with MPE (`CC 74` slide, `±48` st pitch bend, Polyphonic Aftertouch `0xA0`)—glide or brighten individual voices inside a sustained chord without affecting neighboring notes.

---

## 4. Avoiding Modulation Pitfalls on `SEEDS`

| Symptom | Root Cause | Clean Solution |
| --- | --- | --- |
| **Filter closes completely mid-chord** | Bipolar `LFO` on `TONE` (`E5`) when `TONE < 50` | Switch `MOD 40` slot polarity to **`UNI`** (unipolar) or raise base `TONE` to `75..95`. |
| **Excessive pitch wobble in chords** | High `SCATTR` (`> 90`) + pitch `LFO` together | Keep `SCATTR` around `30..60` for lush detune and apply vibrato via `MW DEFAULT` (`<= 30%`). |
| **Clicking on fast arpeggiated notes** | `ATK = 0` + `REL = 0` on dense `SSAW` `MORPH` jumps | Nudge `ENV > ATK` to `2..4` and `REL` to `18..32` so stolen voices fade smoothly. |
| **Too much low-mid buildup on feedback** | `FEEDB > 80` on low-octave `ADD` chords | Trim `FEEDB` to `25..50` and raise **`FX > REVERB > LOCUT`** (`45%`) to keep bass clean. |

---

## 5. Motion Recording & Performance Snapshots (`TAPE MOT` + `Q1–Q4`)

- **Record Sweeps Live (`SAVE > TAPE MOT`):** Arm **`TAPE MOT`** (`1 / 2 / 4 BAR`) to capture live `MORPH`, `TONE`, `SCATTR`, and `DUST` knob twists over your `Skiff` loop without burning extra `SMAT 40` slots.
- **Stage Recall (`Sound Lab › Q1–Q4` & `Compare A/B`):**
  1. Save a calm verse texture (`MORPH 28`, `DUST 14`) into **`Q1`**.
  2. Push `MORPH` (`96`), `DUST` (`72`), and `FEEDB` (`46`) for a climax texture and save into **`Q2`**.
  3. Toggle **`Compare A/B` (`CMP`)** during soundcheck to verify transitions stay balanced in loudness.

---

## 6. Recommended `SMAT 40` Polarity & Curve Cheat Sheet

| Target on `SEEDS` | Recommended Curve | Polarity | Why It Works Musically |
| --- | --- | --- | --- |
| **`E1` (`MORPH`)** | `S-CRV` or `LIN` | `BI` (with `LFO`) / `UNI` (with `AT`) | Smooth ease-in/out across waypoints `A..D` without abrupt endpoint jumps. |
| **`E3` (`SCATTR`)** | `EXP` | `UNI` | Keeps chord tuning tight at zero modulation and widens dramatically near peak expression. |
| **`E4` (`DUST`)** | `EXP` | `UNI` | Introduces sparkle bursts only on accented notes or high pressure. |
| **`E5` (`TONE`)** | `LOG` or `LIN` | `BI` / `UNI` | Matches musical ear response across `38 Hz..18 kHz` filter sweeps. |
| **`E7` (`FEEDB`)** | `S-CRV` | `UNI` | Adds saturated harmonic edge cleanly without crossing below `0`. |

---

Prev: [20b — Formant, Pitch & Texture](20b-seeds-formant-pitch-texture.md) | [Manual Hub](../MANUAL.md) | Next: [20d — Cinematic Soundscapes](20d-seeds-cinematic-soundscapes.md)

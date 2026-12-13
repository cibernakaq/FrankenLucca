# Tutorial 21b — Building Multi-Part Layered & Key-Split `.f12` Meta-Presets (`T1..T8`)

Prev: [21a — Meta-Presets (`.f12`) Basics](21a-metapresets-f12-basics.md) | [Manual Hub](../MANUAL.md) | Next: [21c — Macros, `MUTATE` & `Compare A/B`](21c-metapresets-routing-macros-fx.md)

**Learning Goal:** Scale cleanly across **`T1..T8`** at `0%` idle DSP cost, stack **`VOX PRO` + `HYPER8` + `SEEDS` + `DRUM`** across `PARTS` layers and splits, and master gain staging and FX send trim.

![4-Timbral PARTS Performance](../images/fw_parts.png)

---

## 1. Enabling Tracks `T1..T8` With Zero Idle CPU Waste

- **Default Boot State (`T1..T4` ON, `T5..T8` OFF):** Tracks `T5..T8` boot disabled (`parts_off_mask() = 0xF0`) so unused tracks consume **`0%` DSP** and zero voices from the **32-voice shared `float32` pool**.
- **Toggle Tracks Live:** Long-press **`T1..T8`** in the workstation strip or adjust **`HOME > PARTS 2`** (`PART ON/OFF`) to wake `T5..T8` only when needed (`MIN 1 PART ON` is always enforced).
- **MIDI Input Routing (`MENU > MIDI > MIDI IN`):** Leave **`FOLW`** active when playing from a single keyboard (`Ch 1` drives your full `PARTS` stack or split), or pick **`CH1-4` / `TRACK`** when sequencing tracks from separate external channels.

---

## 2. Step-by-Step 4-Part Performance Stack (`VOX PRO` + `HYPER8` + `SEEDS` + `DRUM`)

Assign four complementary engines across `T1..T4` so each occupies its own frequency pocket and stereo lane:

| Track | Engine & Preset Role | Poly Cap | Zone / Routing | Stereo Pan & Low-End Role |
| --- | --- | --- | --- | --- |
| **`T1`** | **`#55 HYPER8`** (`39: SUB CATHED` or `34: OBX HYBRID`) | 16 | `SPLIT LOW` (`< C4`) or `LAYER` | `PAN = 0` (Center anchor + `BASS MONO`) |
| **`T2`** | **`#52 VOX PRO`** (`SOPRAN` / choir pad) | 12 | `SPLIT HI` (`>= C4`) or `LAYER` | `PAN = -18` (Left-Center warmth) |
| **`T3`** | **`#57 SEEDS`** (`18: HALO PAD` / `1: SEED CHM`) | 16 | `SPLIT HI` (`>= C4`) or `LAYER` | `PAN = +18` (Right-Center + `SCATTR` width) |
| **`T4`** | **`#10 DRUM`** (or `#34 DRUM-X`) | 8 | `Skiff` `16`-step groove | `PAN = 0` (`DLY = 0`, tight `REV`) |

### Choosing Your `HOME > PARTS` Topology
1. **Rich Layered Super-Synth (`MODE = LAYER`):** Select stack **`123`** (`T1+T2+T3`) so `T1..T3` play together from your keyboard while `T4` supplies drums on **`PLAY`**.
2. **Two-Handed Stage Split (`MODE = SPLIT`):** Set split point **`C4`** (`C1..C7`), assign **`T1 = LOW`**, **`T2 = HI`**, **`T3 = HI`**, and **`T4 = ---`** (sequencer-only).
3. **Expressive Velocity Crossfade (`SAVE > MACROS 2`):** Enable **`XFADE`** to crossfade smoothly from warm `HYPER8` at soft velocities into shimmering `SEEDS` + `VOX PRO` at high velocities, or **`DUEL`** for hard L/R dual-mono separation.

> **Try this right now (`R-RBN` Poly-Timbral Arps):** Switch **`HOME > PARTS > MODE`** to **`R-RBN`** (round-robin) across `T1 (HYPER8)` + `T2 (VOX PRO)` + `T3 (SEEDS)` and trigger an arpeggio—each successive note cycles across three completely different synthesis engines!

---

## 3. Gain Staging & FX Send Trim Discipline

Stacking three or four dense engines requires clean gain staging so chords stay punchy instead of compressing the master bus:

- **Audio-Taper `LEVEL` (`MENU > AUDIO > CURVE = PRO`):** Keep per-track `LEVEL` between **`88` and `104`** (`104 = -4.0 dB` anchor) when layering 3+ parts. This preserves dynamic transient snap ahead of the **`-2 dBFS` / `-1.0 dBTP` Master True-Peak Limiter**.
- **Constant-Power Stereo Panning:** Placing `T2` slightly left (`-18`) and `T3` slightly right (`+18`) preserves `L² + R²` energy within `0.5%` while carving space down the center for `T1` bass and `T4` kick/snare.
- **`PRESET FX = AUTHENTIC`:** Leave **`MENU > AUDIO > PRESET FX = AUTHENTIC`** enabled while assembling parts so drum and vintage tracks (`T4 DRUM`, `FM6`, `JUNO`) retain dry punch (`DLY = 0`, `REV <= 6`) instead of flooding shared sends.
- **Send Trim & Frequency Hygiene:**
  - Keep `T1` bass `DLY` and `REV` sends low (`0..10`) so sub-harmonics never smear.
  - Open **`FX > REVERB`** and dial **`LOCUT`** (`40–65%`) to keep `< 250 Hz` energy out of `VOX PRO` and `SEEDS` reverb tails.
  - Enable **`FX > MASTER > BASS MONO`** so low frequencies sum cleanly to mono while upper `SEEDS` `SCATTR` and `HYPER8` pans stay wide.

---

## 4. Expanding to `T5..T8` for Full Arrangements

| Extra Track | Recommended Role | Why It Fits Cleanly |
| --- | --- | --- |
| **`T5`** | **`#61 VITALIS`** or **`#56 VA PRO`** | Dedicated lead or counter-melody line routed via `Ch 5` or `Skiff`. |
| **`T6`** | **`#71 TZFM-LPG`** or **`#58 FRODHES`** | Percussive West Coast or tine accent comping without touching `T1..T3` split. |
| **`T7` / `T8`** | **`#12 SAMPLE`** (`SF2/Z`) or **`#63 USER DSP`** | Acoustic SoundFont backing or custom `.wasm` texture turned OFF on tracks not in use. |

---

## 5. Multi-Part Polyphony & DSP Budget Checklist

- **Respect the 32-Voice Dynamic Pool:** Keep sustained pad release times reasonable (`REL <= 75`) when layering three polyphonic engines (`HYPER8` + `VOX PRO` + `SEEDS`) so 4-note chords never exhaust voices early.
- **Keep `VOICE ALLOC = ACTIVE` or `STEAL`:** In **`Sound Lab`**, `STEAL` applies a glitch-free `~23 ms` crossfade with per-voice DC clamping whenever all 32 voices fill up, while `ACTIVE` prioritizes sustaining held notes cleanly.
- **Mute Unused Parts in `HOME > PARTS 2`:** Disable any track you are not actively playing or sequencing—disabled tracks drop immediately to `0%` CPU and `0` active voices.
- **Avoid Overlapping Sub Fundamentals:** High-pass upper pad layers (`T2 VOX PRO`, `T3 SEEDS`) using **`TWIN FLT = HP12`** or **`INSERT = EQ3`** (`~180 Hz`) so `T1 HYPER8` sub bass remains tight and punchy.

### Quick Multi-Part Mixing Targets

| Track Role | Target `LEVEL` (`PRO`) | `PAN` Range | `DLY` / `REV` Trim |
| --- | --- | --- | --- |
| **Bass / Sub (`T1`)** | `96..104` | `0` (Center) | `DLY 0..6` · `REV 0..10` |
| **Choir / Keys (`T2`)** | `88..98` | `-16..-24` | `DLY 16..28` · `REV 28..45` |
| **Granular / Shimmer (`T3`)** | `84..96` | `+16..+24` | `DLY 28..42` · `REV 45..65` |
| **Drums (`T4`)** | `98..106` | `0` (Center) | `DLY 0` · `REV 4..12` |

---

Prev: [21a — Meta-Presets (`.f12`) Basics](21a-metapresets-f12-basics.md) | [Manual Hub](../MANUAL.md) | Next: [21c — Macros, `MUTATE` & `Compare A/B`](21c-metapresets-routing-macros-fx.md)

# Tutorial 21c — Performance Macros, Mod Wheel, Smart `MUTATE` & `Compare A/B`

Prev: [21b — Multi-Part Layers & Splits](21b-metapresets-multi-part-layers.md) | [Manual Hub](../MANUAL.md) | Next: [21d — Live Sets, Studio Browser & DAW Export](21d-metapresets-live-sets-export.md)

**Learning Goal:** Wire **`MACROS 1–8`**, **Mod Wheel (`MW DEFAULT`)**, and **`XYZ PAD`** across multi-part Meta-Presets, explore safe variations using **Smart `MUTATE`** guardrails, and verify edits with **`Compare A/B`**.

![SAVE WAYPNTS 4-Corner Bilinear Morph](../images/fw_save_waypoints.png)

---

## 1. Performance Macros (`CC 56..63`), Mod Wheel & `XYZ` Morphing

Before saving a `.f12` or `.u3p` Meta-Preset, give yourself expressive macro handles that steer multiple tracks together:

- **Universal Macros (`SAVE > MACROS 1..3`, `CC 56..63`):**
  - Toggle `KN1..K8` between `PARAM 8` and **`MACROS 1–8`** in FrankenLucca Studio.
  - Route **`MAC 1..8`** inside **`LFO > MOD 40` (`SMAT 40`)** on `T1..T4`—for example, `MAC 1` → `HYPER8` `CUT` + `SEEDS` `MORPH` + `VOX PRO` `BRTH` for one-knob brightness swells.
- **Mod Wheel (`CC 1`) & `MENU > MIDI > MW DEFAULT`:**
  - Choose **`VIBRATO`** *(default)*, **`TREMOLO`**, **`CUTOFF`**, or **`OFF`** as the automatic fallback whenever a track has no explicit `MODW` slot in `MOD 40`.
  - **Non-Return Behavior:** FrankenLucca Studio's Mod Wheel **holds its position on finger release** (no spring auto-return) and resets strictly on **`RST`**, engine change, or preset load—ideal for parking tonal morphs mid-song.
- **`XYZ PAD` (`CC 85..88`) & `WAYPNTS`:** Map **`XYZ`** (`X/Y/Z`) to filter/shimmer macros or enable **`SAVE > WAYPNTS`** 4-corner bilinear morphing (`A/B/C/D` + Orbit LFO) for single-finger stage control.

| Controller | Default CC / Path | Best Multi-Track Assignment |
| --- | --- | --- |
| **`MAC 1..8`** | `CC 56..63` (`MACROS 1..3`) | Co-sweep filter brightness, `SEEDS MORPH`, and `DLY`/`REV` throws across `T1..T4`. |
| **`MODW`** | `CC 1` (`MW DEFAULT`) | Expressive vibrato (default), rotary speed (`TONEWHEEL`), tremolo (`FRODHES`), or `SMAT 40` morph. |
| **`XYZ PAD`** | `CC 85..88` (`SAVE > XYZ PAD`) | Live X/Y/Z spatial performance pad (`X` timbre, `Y` cutoff, `Z` feedback/drive). |

---

## 2. Smart `MUTATE` & Musical Guardrails (`ED_CRV op 91`)

Tap **`MUTATE`** (or open the **`MUTATE` configurator** in FrankenLucca Studio) to generate controlled variations of any track without ruining tuning or mix balance:

| Setting | Options / Range | Role |
| --- | --- | --- |
| **`8` Target Groups** | `OSC`, `FLT`, `ENV`, `MOD`, `FX`, `ARP`, `DEEP`, `SPACE` | Combine any subset (`DEFAULT` = `OSC\|FLT\|ENV\|MOD\|FX`; `DEEP` mutates `HYPER8` ops & `DUAL ENG`). |
| **`Intensity`** | `5..100%` (default `35%`) | Scales random step excursion around current parameter values. |
| **`KEEP PLAYABLE`** | On / Off *(default ON)* | Bounds attack (`<= 88`), protects filter cutoff (`>= 28`), caps resonance (`<= 104`), keeps `LEVEL >= 80`, and tames extreme FX. |
| **`LOCK PITCH`** | On / Off | Freezes transpose, detune, tuning, scale root, and `HYPER8` operator ratios so mutated parts stay in tune. |
| **`LOCK FX`** | On / Off | Preserves `INS 1..3`, `DLY`, and `REV` sends while mutating only synthesis timbre. |

- **4-Step `UNDO` & `REVERT`:** Every `MUTATE` push stores onto a **4-step LIFO `UNDO` ring** (`UNDO` steps backward; **`REVERT`** snaps immediately back to your pre-mutation origin).

> **Try this right now (Safe Multi-Part Evolution):**
> 1. Select `T3 (SEEDS)` inside your layered setup and open **`MUTATE`** settings.
> 2. Enable **`KEEP PLAYABLE` + `LOCK PITCH` + `LOCK FX`**, select **`OSC | FLT | MOD`** at **`40%`**, and tap **`MUTATE`** twice.
> 3. Hold a chord—`SEEDS` evolves organically while `T1` bass tuning and your `REVERB` balance stay untouched!

---

## 3. `Compare A/B` (`CMP`) & `MANUAL` Snapshot Discipline Before Saving

- **Track `Compare A/B` (`CMP`, `ED_CRV op 114`):** Tap **`CMP`** to lock your current track state into slot **`A`**, tweak freely in slot **`B`**, and toggle **`A ↔ B`** glitch-free while holding chords.
- **Mutator `A/B` (`MUTATE A/B`):** Compares **`A (ORIG)`** directly against **`B (MUT)`** so you keep only genuine improvements before writing your final `.f12` or `.u3p` Meta-Preset.
- **`Sound Lab › MANUAL` & `RST`:** Tap **`MANUAL`** to snap all physical/UI panel knobs onto the active track when starting a new sound from hardware, or tap **`RST`** (`[ENV] + [HOME]`) to revert a single page cleanly back to its baseline.

---

## 4. Pre-Save Polish Checklist for Multi-Part Meta-Presets

1. **Audition Macros `1–8` & `CC 1` Mod Wheel:** Sweep `MAC 1..3` and push the Mod Wheel on every active track (`T1..T4`) to confirm smooth musical ranges and zero clipping.
2. **Test Velocity Extremes:** Play soft (`vel ~30`), medium (`vel ~80`), and hard (`vel ~120`) chords to verify `XFADE` or `vel_sens` layers stay balanced.
3. **Verify `PARTS` & `MIDI IN` State:** Confirm `MODE` (`LAYER` / `SPLIT`), split note (`C4`), and `PART ON/OFF` match your stage rig before saving `.f12` or `.u3p`.
4. **Confirm `Compare A/B` Is Committed:** Ensure you are sitting on the final preferred slot (`A` or `B`) and that `HOLD = FX` latches are cleared unless intended for performance startup.

---

## 5. Resetting & Recovering Cleanly During Sound Design

| Action | Control / Shortcut | Effect |
| --- | --- | --- |
| **Step back 1–4 mutations** | **`UNDO`** (`ED_CRV op 91`) | Restores previous snapshot from the 4-step LIFO Mutator undo ring. |
| **Return to pre-mutation patch** | **`REVERT`** (`op 91 sub 5`) | Snaps the track directly back to its pre-mutation origin. |
| **Reset current parameter page** | **`RST`** / `[ENV] + [HOME]` | Restores only the active LCD page (`op 116 mode 0`) to its preset baseline. |
| **Snap live physical panel** | **`MANUAL`** (`Sound Lab`) | Captures all 8 live hardware/deck knob positions onto the active track. |

---

Prev: [21b — Multi-Part Layers & Splits](21b-metapresets-multi-part-layers.md) | [Manual Hub](../MANUAL.md) | Next: [21d — Live Sets, Studio Browser & DAW Export](21d-metapresets-live-sets-export.md)

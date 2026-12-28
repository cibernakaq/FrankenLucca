# Native `800×600` Core LCD Pages, `SMAT 40` Bridges & `.f12` Persistence

> **Prev:** [32c — OLED Side Rails & Bluetooth Live Setup](32c_oled_side_rails_and_bluetooth_live_setup.md) | **Hub:** [MANUAL.md](../MANUAL.md) | **Next →** [33b — `NPU Studio Forge` Offline AI Packs](33b_npu_studio_forge_offline_ai_packs.md)

Every flagship DSP, modulation, spatial, and automation engine in **FrankenLucca Unleashed** now has its own **native `800×600` LCD page**, reachable standalone on Android, desktop DAW plugins (`VST3`/`CLAP`/`LV2`), WebAssembly `/demo/`, and future ARM64 SBCs — with zero dependency on Android-only drawers.

---

## 1. The 7 Native `800×600` Parity Pages (`169` Total Pages / `141` `GR_*`)

Navigate directly using `PAGE −/+`, the **`EDIT`**, **`FX`**, **`SAVE`**, or **`SEQ`** buttons, or tap the controls straight on the `4:3` touchscreen:

| Page Label | Group / Family | Scope | K1–K4 Hardware Cards | Live Visualization |
| :--- | :--- | :--- | :--- | :--- |
| **`WAVESCAN`** | `FAM_EDIT` *(gated to `#55 HYPER8` & `#61 VITALIS`)* | Track | `SLOT`, `WAVE`, `SCAN`, `MOD` | 8-slot wavetable bar chart + active scan playhead |
| **`DUELL VA`** | `FAM_EDIT` | Track | `MODE`, `SLFOSC`, `FOLD`, `BASSG` | ADAA1 wavefold transfer curve & self-oscillator indicator |
| **`FEM 3D`** | `FAM_EDIT` | Track | `CAVITY`, `SIZE`, `DAMP`, `MIX` | 16-mode eigenfrequency bar spectrum (`VIOLIN`, `GUITAR`, `BELL`, `ORGAN`, `HALL`, `MARIMB`) |
| **`TUBE RACK`** | `FAM_FX` | Track | `MODEL`, `DRIVE`, `BIAS`, `MIX` | ADAA1/ADAA2 transfer plot (`OFF`, `12AX7`, `EL34`, `6L6`, `STARV`, `CASC`) & PSU sag readout |
| **`SPATIAL`** | `FAM_FX` | Track | `MODE`, `AZIM`, `ELEV`, `FOA W` | 360° polar radar + ACN/SN3D `W/Y/Z/X` energy bars (`STD`, `FOA`, `VBAP`) |
| **`XMORPH`** | `FAM_SAVE` | Track | `TRK B`, `MORPH`, `MODE`, `TRAJ` | Dual-track morph meter (`EQPWR`, `SPEC`, `WASSR`, `XVOC`) & trajectory (`MAN`, `PING`, `SINE`, `ABA`) |
| **`FL-AUTO`** | `FAM_SEQ` | Global | `ENGINE`, `RULE`, `INTV`, `ACTION` | Active rule table, `ON`/`OFF` status & live fired-event counter |

> **Context-Aware Gating:** `WAVESCAN` appears in `FAM_EDIT` only when the active track runs **`#55 HYPER8`** or **`#61 VITALIS`**, keeping page navigation uncluttered on all other engines.

---

## 2. Extended `SMAT 40` Destinations (`112..116`, Total `117`)

The 40-slot per-track modulation matrix (**`MOD 40`**) now reaches five additional DSP & spatial destinations (`SM_DST_N = 117`):

| Index | Label | Target | Musical Use |
| :--- | :--- | :--- | :--- |
| **`112`** | **`WSCAN`** | `WaveScan` morph position (`#55 HYPER8` / `#61 VITALIS`) | Sweep 8 chained waves with `LFO1`, `ENV2`, `MSEG`, or Mod Wheel |
| **`113`** | **`TUBE`** | `TUBE RACK` drive saturation | Dynamic velocity- or envelope-driven tube bloom on attack transients |
| **`114`** | **`FEM`** | `FEM 3D` cavity scale / coupling | Animate body resonance size from key-tracking or slow drift LFO |
| **`115`** | **`XMORPH`** | `CROSS-MORPH` `A↔B` balance | Cross-fade two independent tracks rhythmically via `STEP8` or `PATH 2D` |
| **`116`** | **`SPATAZ`** | `SPATIAL` azimuth angle (`0..360°`) | Orbit sounds smoothly around the listener in `FOA` or `VBAP` mode |

All five destinations also honor **`SMAT 40` `VIA` scaling, key-range filtering, and slew smoothing** (`SMX4`).

---

## 3. `ENV2/LFO2 Pro` & Full `.f12` Project Persistence

Every new DSP bridge and page saves automatically inside portable **`.f12` (`"F12T"`)** project files so multi-track rigs reload identically across Android, DAW plugins, and standalone builds:

- **`ELPR` (`200 B`):** Complete `ENV2/LFO2 Pro`, envelope follower, and `MSEG` sync state (with automatic read compatibility for legacy `96 B` projects).
- **`SMX4`:** `SMAT 40` `VIA` sources, key ranges, and slew settings.
- **`TUBR` / `DLVA` / `SPAT` / `FEM3`:** Per-track `TUBE RACK`, `DUELL VA`, `SPATIAL`, and `FEM 3D` states across all 8 tracks.
- **`SEQP`:** Sparse persistence for `SEQ Pro` arbitration flags, `Linear MIDI` link, `AI SEQ`, polyrhythm, canon, step modifiers, chord conductor, and MPE step lanes.

---

## 4. Try This Right Now

### Recipe A — Velocity-Driven Tube Bloom on `#55 HYPER8`
1. Select **`#55 HYPER8`**, press **`EDIT`**, and navigate to **`WAVESCAN`**. Load 3–4 contrasting waves into slots `1..4`.
2. Press **`FX`** → **`TUBE RACK`**, choose **`12AX7`**, set **`DRIVE`** to `42%` and **`MIX`** to `70%`.
3. Open **`LFO` → `MOD 40`**:
   - Slot 1: `LFO1` → **`WSCAN`** (`+65%`)
   - Slot 2: `VEL` → **`TUBE`** (`+55%`)
4. Play softly for pure glassy wavetable motion, then strike harder to ignite harmonic triode grit.

### Recipe B — Automated Cross-Track Morph Rig
1. Load a warm pad on **`T1`** and a rhythmic physical pluck on **`T2`**.
2. Open **`SAVE` → `XMORPH`**, set **`TRK B`** to `T2`, **`MODE`** to **`EQPWR`**, and **`TRAJ`** to **`SINE`**.
3. Save the rig as a `.f12` project; reopen it in a desktop DAW (`VST3`/`CLAP`/`LV2`) and confirm `TUBR`, `SMX4`, `ELPR`, and `XMRP` recall identically.

> **Prev:** [32c — OLED Side Rails & Bluetooth Live Setup](32c_oled_side_rails_and_bluetooth_live_setup.md) | **Hub:** [MANUAL.md](../MANUAL.md) | **Next →** [33b — `NPU Studio Forge` Offline AI Packs](33b_npu_studio_forge_offline_ai_packs.md)

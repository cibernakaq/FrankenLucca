# Tutorial 01 — Getting Started, General Controls, Navigation & DAW Plugins

Prev: — | [Manual Hub](../MANUAL.md) | Next: [02 — Synthesis Engines (Part 1)](02_synthesis_engines_guide.md)

Welcome to **FrankenLucca Unleashed**, a **32-voice**, **8 disableable multitimbral track (`T1..T4` ON / `T5..T8` OFF = `0%` idle DSP)**, **69-engine (`8` families, `NENGINES = 85`)** open-source workstation synthesizer running natively inside **FrankenLucca Studio** (`org.frankenlucca.studio`, via the **`NATIVE MC`** ARM64 Multi-Core `float32` engine `libfm1core_frankenlucca.so`), inside modern browsers at **[`/demo/`](https://cibernakaq.github.io/FrankenLucca/demo/)**, and natively as **`VST3` / `CLAP` / `LV2` DAW plugins**.

![Home Overview](../images/fw_home.png)

> **Try this right now (60-Second Studio Setup):**
> 1. Confirm the green **`NATIVE MC`** badge at the top-left of FrankenLucca Studio.
> 2. Tap **`LAB`** to open **`Sound Lab`**, set **LCD Tone** to **`Soft`** (or open **`MENU > DISPLAY > TONE`** with the **`SOFT SLATE`** low-glare palette), and set **Takeover** to **`JOIN`**.
> 3. Step engines with **`< ENG | ENGINE | ENG >`**, tap **`T1..T4`** to switch tracks, and press **`PLAY`**.

---

## 1. Workflow Philosophy & Signal-Flow Navigation

Every button group follows the left-to-right audio signal chain (`Osc / Source ─▶ Sub / Dual ─▶ Mix ─▶ Filter / ZDF / AudioFM ─▶ Envelopes ─▶ LFO / Matrices ─▶ Sends / Inserts ─▶ Chorus / Delay / Reverb / After ─▶ Master ─▶ Out`):

1. **`SELECT` & `GLO + SELECT`:** Turn **`SELECT`** to step smoothly across pages inside the active button group; hold **`GLO` + `SELECT`** anywhere to adjust global **`BPM`** (`40..240`).
2. **Native `480×360` Widescreen & `PARAM 8` (`KN1..K8`):**
   - Lists (`PRESETS`, `USER`, `PHRASES`, `AUTOMATION`) display **13 visible rows** across the full canvas.
   - **`KN1..K4`** control Row 1 (`K1..K4`), while **`KN5..K8`** control companion Row 2 (`K5..K8`, hardware `[ARP] + K1..K4`), or switch seamlessly to **`MACROS 1–8` (`CC 56..63`)**.
3. **Workstation Strip & `Sound Lab` (`ED_CRV ops 112–118`):**
   - Switch engines with **`< ENG | ENGINE | ENG >`** or the **69-engine / 8-family picker**, and switch or long-press **`T1..T8`** (`4+4` banked track strip) to enable or bypass tracks live.
   - Use **`SEL - / +`** and **`VAL - / +`** for tactile 1-step precision, toggle **`STEP-1`** (locking `SELECT`/`PRESETS` knobs into exact `1-by-1` detents), or tap the left/right **OLED side rails** (**`PAGE -/+`**, **`PRST -/+`**, **`VOC MIC`**, **`AUD FILE`**, **`FINE`**, **`HOLD`**, **`SNAP`**).
   - Use **`LATCH`**, **`TAP`**, **`MUTATE`**, **`UNDO`**, **`Compare A/B`**, or **`RST`** (`[ENV] + [HOME]`) to reset the active page, family, or track back to its captured preset baseline (`op 116`).
   - Open **`Sound Lab` (`LAB`)** (`op 118`) for **`MANUAL`** (snap live physical panel knobs onto the active track), **`Quick Recall 1–4` (`Q1–Q4`)**, **`TAKEOVER` (`JUMP` / `JOIN`)**, **`VOICE ALLOC`**, **`VITALIS WT`**, **`DSP/AI`** (`#84 RAVE-AI` & `.wasm`), and **`AI SEQ`** (`GROOVE2G` / `INPAINT` LiteRT).
4. **Low-Glare Display Calibration (`MENU > DISPLAY > TONE` & `SOFT SLATE`):**
   - Switch LCD intensity between **`FULL`**, **`SOFT`**, and **`NIGHT`** alongside the built-in **`SOFT SLATE`** palette for comfortable dark-room or stage sessions.
5. **Direct Touch (`touch1`) & Help (`GLO + EDIT`):**
   - Drag parameter cards, `T1..T4` mixer bars, vertical FX LED faders, `HOLD = FX` pads, `FILTER` Bode curves, `MSEG`, `SHAPER`, `WAVE+` / `VITALIS`, and `STEP` piano roll directly on screen.
   - Press **`GLO + EDIT`** anywhere to open the 3-tab **Contextual Help Overlay** (`1:ENGINE`, `2:FX CHAIN`, `3:PAGE & KEYS`).

---

## 2. Panel Layout & Signal-Flow Button Groups

| Button / Group | Page Cycle (Signal-Flow Order) | Quick Shortcut |
| --- | --- | --- |
| **`HOME`** | `HOME` → `MIXER` → `CLOCK` → `PARTS` → `PARTS 2` | Hold for System **`MENU`** (`DISPLAY > TONE`, `MIDI`, `AUDIO`) |
| **`EDIT`** | `EDIT 1` → `EDIT 2` → engine pages (`FILTER`, `VA PRO+`, `WAVE+`, `VITALIS`, `PLAITS+`, `BRAIDS+`, `P5`, `P600`) → `DUAL ENG` → `SUB OSC` → `AUDIO FM` → `TWIN FLT` → `VOICE PRO` | Hold for Engine Family Picker (`SAVE > PRESETS`) |
| **`ENV`** | `ENV` → `ENV DEST` → `ENV 2` → `CYCLE` → `CYCLE 2` → `MSEG` → `TIDES 2` | `ENV + HOME` (1-tap page reset) |
| **`LFO`** | `LFO` → `LFO 2` → `LFO DEST` → `LFO 2A/2B` → `LFO B` → `SHAPER` → `LFO STEP` → `KOMPLEX` → `MOD 40` → `CORDS` → `NOTE LOCK` | Hold `LFO` for momentary **`LFO TRIG`** |
| **`FX`** | `FX` → `INSERT 1..3` (+ `M`) → `VOCODER` → `SLICER` → `CHORUS` → `MI FX` → `DLY 1..3` → `REVERB` → `AFTER` → `MASTER 1..2` → `FFT SPEC` | Hold for `480×360` **`HOLD = FX`** (`4×4` pads) |
| **`SCL`** | `SCL` → `CHORD` → `EXT` → `TUNING` → `MICRO` → `MICRO 61` (`.scl`/`.kbm`) → `KEY` → `STRUM` → `FOLLOW` | Hold for quick root transpose |
| **`SAVE`** | `USER` → `PRESETS` → `PRST FIND` → `PHRASES` → `PROJECT` → `TOOLS` → `FILES` (`9` folders) → `MORPH` → `MACROS 1..3` → `XYZ PAD` → `WAYPNTS` → `TAPE MOT` | Hold to `Undo` last load/edit |
| **`ARP` / `SEQ`** | `ARP` → `ARP 2..3` → `ARP PRO` → `ARP SEQ` → `ARP TAP` / `G1:STEP` (`STEP`..`SPICE`) → `G2:TESSERA` (`9` pages) → `G3:GEN LAB` (`GEN 1..4`, `18` modes) | Hold for length, swing & gate |

---

## 3. Preset Browser, Zero `"INIT"` Policy & Search

![SAVE PRESETS 13-Row Browser](../images/fw_save_presets.png)

Explore **2,341 built-in catalog presets** (`2,401` globally LUFS/RMS-calibrated slots) across all **69 consolidated engines** plus **up to `3,563` Surge XT presets**, **1,097 `.wt` wavetables**, **19 `.sf2` / `.sfz` banks**, and **14 EN/ES `text/*.txt` lyric files** via `/data/frankenlucca_unleashed/`:
- **Zero Default `"INIT"` Policy:** Booting or switching engines always loads an expressive, clip-free showcase preset. Neutral init patches live cleanly under `LIST = INIT` (`CAT_INIT`) or `SAVE > TOOLS > INIT`.
- **Browse (`SAVE > PRESETS`):** Scroll **13 visible rows** (`K1`), switch engine (`K2`), toggle `FAV` (`K3`), filter category (`K4`: `ALL`, `FAV`, `BASS`, `LEAD`, `PAD`, `PLUCK`, `KEYS`, `DRUM`, `FX`, `INIT`), and toggle **`SORT: A-Z`** (`OCT+`).
- **Search (`SAVE > PRST FIND`):** Dial up to 4 characters (`K1..K4` — try **`U L`** or **`S X`**) and clear with `OCT-`.
- **External Banks (`SAVE > FILES > PRST`):** Auto-syncs `/data/frankenlucca_unleashed/presets/` cleanly under **`[ALL: N PRST]`** (see [Tutorial 06](06_surge_data_pack_guide.md)).

---

## 4. 4-Track Multitimbrality (`PARTS` / `PARTS 2`), `ROUTE_FOLW` & DAW Plugins

![4-Timbral PARTS Performance](../images/fw_parts.png)

- **`PARTS` & `PARTS 2`:** Choose **`MONO`** (active track), **`LAYER`** (`11` combinations + `XFADE`/`DUEL`), **`SPLIT`** (`LOW`/`HI` around `C1..C7`), **`R-RBN`/`RND-R`**, and per-track `PART ON/OFF` (`0%` CPU on muted parts in `PARTS 2`).
- **`ROUTE_FOLW` (`MENU > MIDI > MIDI IN = FOLW`):** MIDI Channel 1 automatically follows your active track (`T1..T4`) or `PARTS` stack, while Channels 2–4 address `T2..T4` individually. **`MENU > AUDIO > CURVE: PRO`** applies musical audio-taper volume and log-$Q$ filter curves.
- **Native DAW Plugins (`VST3` / `CLAP` / `LV2`):** Build directly from [`daw/`](../../daw/README.md) for Windows 11 (`x86_64`) and Linux (`x86_64` / `aarch64` Raspberry Pi 5):

```sh
cmake -S daw -B build/daw
cmake --build build/daw
ctest --test-dir build/daw --output-on-failure
```

---

Prev: — | [Manual Hub](../MANUAL.md) | Next: [02 — Synthesis Engines (Part 1)](02_synthesis_engines_guide.md)

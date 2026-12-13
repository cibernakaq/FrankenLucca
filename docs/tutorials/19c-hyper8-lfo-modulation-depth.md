# Tutorial 19c — `HYPER8 v2` LFOs, Step-LFO, Mod Modes & Studio Deck Editing

Prev: [19b — Dual Filter & 13 Envelopes](19b-hyper8-dual-filter-envelopes.md) | [Manual Hub](../MANUAL.md) | Next: [19d — Flagship Patches & FX Staging](19d-hyper8-flagship-presets.md)

**Learning Goal:** Animate `HYPER8` patches with **`3` per-voice LFOs** (including the `8`-step `Step-LFO`), harness all **`7` operator modulation modes**, route **Mod Wheel** and **`H8 MACRO`** controls, and edit deep parameters in **FrankenLucca Studio Deck**.

![LFO 3D Lissajous & Routing](../images/fw_lfo.png)

---

## 1. `3` Polyphonic Per-Voice LFOs + `8`-Step `Step-LFO`

Unlike global track LFOs, `HYPER8`'s three internal LFOs (`LFO 1..3`) run **independently per voice**, giving polyphonic chords natural organic spread or tight key-synced rhythmic gates:

| Setting | Options / Range | Behavior |
| --- | --- | --- |
| **`Shape`** | `SIN`, `TRI`, `SAW`, `SQR`, `S&H`, `RND_SMOOTH`, `EXP_DEC`, **`STEP8`** | `RND_SMOOTH` produces smooth cubic drift; **`STEP8`** cycles through `8` programmable levels (`-64..+63`). |
| **`Rate`** | `0..127` (`0.05 Hz` to `~28 Hz`) | Spans glacial pad evolution up to shimmering tremolo and rapid stepped arps. |
| **`Depth`** | `-64..+63` | Bipolar modulation amount (negative values invert phase/direction). |
| **`Phase Mode`** | `FREE` / `KEY_SYNC` | `FREE` staggers phase per voice; `KEY_SYNC` resets phase cleanly on each note-on. |
| **`Fade-In`** | `0..127` (`0.02 s..4.0 s`) | Ramps depth smoothly from zero so vibrato or filter wobble blooms naturally. |
| **`Destination`** | `FLT1_CUT`, `FLT2_CUT`, `PITCH`, `FM_DEPTH`, `MORPH`, `PW_SYNC`, `AMP` | Up to `±3` oct filter sweeps, `±2` st pitch, `±85%` FM depth, `±50%` `MORPH`, `PW` warp, or tremolo. |

> **Try this right now (`STEP8` Polyphonic Pulse):**
> 1. Load **`36: STEP PULSE`** (or **`41: CRYSTL ARP`**) on `#55 HYPER8`.
> 2. Notice how `LFO 3` runs **`STEP8`** (`{48, -24, 32, -16, 56, 12, -32, 24}`) with **`KEY_SYNC`**, driving **`FLT1_CUT`** per voice.
> 3. Hold a staggered 3-note chord—each note triggers its own phase-locked rhythmic filter groove!

---

## 2. `7` Operator Modulation Modes (`PM`, `FM`, `PW`, `SYNC`, `PD1–PD3`)

Each operator (`OP 1..8`) independently chooses how incoming modulation signals transform its phase or waveform:

| Mode | Synthesis Mechanism | Best Musical Applications |
| --- | --- | --- |
| **`PM`** | Phase Modulation (classic DX-style feedback/cascade) | Bell chimes, electric pianos, crisp FM plucks, and glass pads. |
| **`FM`** | True Linear Frequency Modulation (instantaneous pitch deviation) | Aggressive solo leads, metallic clangs, and organic bowed partials. |
| **`PW`** | PolyBLAMP-smoothed Duty / Pulse-Width warping on *any* waveform | Lush PWM string beds, hollow reeds, and evolving choral sweeps (`PW/PD`). |
| **`SYNC`** | Edge Hard-Sync triggered by modulator positive zero-crossings | Cutting hard-sync solo leads (`HTE SYNC`, `SYNC LEVA`), screaming harmonics. |
| **`PD1`** | Phase Distortion square/pulse resonant knee | Tight clavinet bite, punchy digital bass, and resonant synth keys. |
| **`PD2`** | Phase Distortion sawtooth asymmetry | Fat analog-style poly brass (`OBX HYBRID`), bowed cello warmth. |
| **`PD3`** | Phase Distortion double-pulse / formant harmonic boost | Vocal choir pads (`VOX MORPH8`), plucked koto/harp transients. |

- **Fast Performance Shaping (`EDIT 1 / EDIT 2`):** Sweep **`MOD` (`K3`)** to scale modulation index, **`PW/PD` (`K5`)** to shift duty/phase-distortion knees globally, **`E.LVL` (`K6`)** to brighten or darken all non-carrier modulators, and **`E.TIM` (`K7`)** to tighten or stretch all operator Decay/Release times at once.

---

## 3. Mod Wheel, `H8 MACRO` & Studio Deck (`OP` / `FLT` / `ENV` / `MOD`)

- **Mod Wheel (`CC 1`) Vibrato & Matrix Depth:**
  - Under **`MENU > MIDI > MW DEFAULT = VIBRATO`** *(default)*, pushing the Mod Wheel adds smooth `5.5 Hz` pitch vibrato automatically when no explicit `MODW` matrix slot overrides it.
  - FrankenLucca Studio's Mod Wheel intentionally **holds its position on finger release** (no auto-return) and resets strictly on **`RST`**, engine change, or preset load.
  - Want Mod Wheel to sweep `MORPH`, `MOD`, or `FLT2` instead? Map **`MODW`** inside **`LFO > MOD 40` (`SMAT 40`)** to `E2` (`MORPH`), `E3` (`MOD`), or `E5` (`PW/PD`).
- **`EDIT > H8 MACRO` (`BNK 1/4` & `BNK 2/4`):**
  - Pick from **8 curated macro templates** (`CUSTOM`, `PBRASS`, `DXBELL`, `ACIDFM`, `GLASPD`, `WDPERC`, `CHOIR`, `METL`) and shape your patch non-destructively using 5 unified pots: **`TIMBR`**, **`BITE`**, **`SPACE`**, **`PUNCH`**, and **`MOTN`**.
- **FrankenLucca Studio Deck (`OP` / `FLT` / `ENV` / `MOD`):**
  - Inside **FrankenLucca Studio**, `HYPER8`'s dedicated Studio Deck (`ED_CRV op 90`) organizes deep editing into four tabs:

| Studio Deck Tab | Controls Exposed | Typical Workflow |
| --- | --- | --- |
| **`OP`** | Per-op waveform (`0..95`), `kbd_scale` (`-64..+63`), `fb_amt` (`0..127`), stereo `pan` (`0..127`). | Pick acoustic/fold waveforms, pan carriers L/R, and tame high-register modulator brightness. |
| **`FLT`** | `FLT1` (`12` modes) + `FLT2` (`5` ZDF Ladder modes + `ADAA2 Drive`) + `4` routes + `Mix`. | Combine `FORMANT_VOW` or `COMB+` with warm `LP24` ladder saturation. |
| **`ENV`** | All `8` operator `DAHDSR`s (`Delay`, `Hold`, `Loop`, `Quantize`) + `5` Group `DAHDSR`s (`G1..G5`). | Add delayed shimmer tails (`Delay`), transient sustain (`Hold`), or `FLT2` sweeps (`G1..G5`). |
| **`MOD`** | All `3` polyphonic LFOs (`SIN..STEP8`), `FREE`/`KEY_SYNC`, `Fade-In`, and `8`-step `Step-LFO` bars. | Design multi-rate pad drift, delayed vibrato, or synced rhythmic filter pulses. |

---

## 4. Combining `HYPER8` Internal LFOs with `SMAT 40`

- **Use `HYPER8` LFOs (`LFO 1..3`)** when you want **polyphonic per-voice phase** (e.g., `STEP8` synced to each note-on, or `FREE` detuned drift per chord voice) targeting `MORPH`, `PW_SYNC`, `FLT1_CUT`, or `FLT2_CUT`.
- **Use `LFO > MOD 40` (`SMAT 40`)** when you want external controllers (**`MODW`**, **`AT`**, **`POLY AT`**, **`PAD X/Y/Z`**, **`MAC 1..8`**) or workstation modulators (**`PATH 2D`**, **`LORENZ`**, **`KOMPLEX`**, **`MSEG`**) driving `EDIT 1/2` macros (`MORPH`, `MOD`, `FB`, `PW/PD`, `E.LVL`, `E.TIM`, `DETUN`) or Track FX sends.

| Modulation Goal | Best Tool | Example Route |
| --- | --- | --- |
| **Per-note rhythmic filter gate** | `HYPER8 LFO 3` (`STEP8` + `KEY_SYNC`) | `LFO 3 → FLT1_CUT` (`Depth +42`) |
| **Delayed polyphonic vibrato** | `HYPER8 LFO 1` (`SIN`, `Fade 45`) | `LFO 1 → PITCH` (`Depth +6`) |
| **Aftertouch harmonic bloom** | `LFO > MOD 40` (`SMAT 40`) | `AT → E3 (MOD)` (`+32`, `EXP`) |
| **XY expressive pad morph** | `SAVE > XYZ PAD` + `SMAT 40` | `PAD X → E2 (MORPH)`, `PAD Y → CUT` |

> **Quick Drill (Combining `H8 MACRO` + `STEP8`):** Load **`41: CRYSTL ARP`**, open **`EDIT > H8 MACRO`**, pick template **`GLASPD`**, and gently raise **`MOTN`** (`+20%`) and **`SPACE`** (`+25%`) while `LFO 3` `STEP8` runs underneath. You get instant animated stereo bloom without altering a single operator ratio.

---

Prev: [19b — Dual Filter & 13 Envelopes](19b-hyper8-dual-filter-envelopes.md) | [Manual Hub](../MANUAL.md) | Next: [19d — Flagship Patches & FX Staging](19d-hyper8-flagship-presets.md)

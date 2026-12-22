# Tutorial 28c — Microtonal Lab, Isomorphic Grid, Sethares Coupling & `IT_SPFRZ` (`ISO` & `77` Scales)

## Overview
FrankenLucca integrates the **Microtonal, Electronic & Experimental** toolkit across both the portable C11 core and FrankenLucca Studio:

1. **77 Built-in Microtonal Scales + 72-Degree Scala (`.scl`/`.kbm`) Support**
   - `CARLOS-A` (Wendy Carlos Alpha, `78.0c`, period `1170.0c`)
   - `CARLOS-B` (Wendy Carlos Beta, `63.8c`, period `1212.2c`)
   - `CARLOS-G` (Wendy Carlos Gamma, `35.1c`, period `1193.4c`)
   - `72EDO` (`16.67c` sixth-tone equal division)
   - External `.scl` imports now support up to **72 degrees** and **32 user slots** on Android, DAW, and Linux ARM64 SBC targets (retaining 32/16 on memory-constrained MCU builds).

2. **Sethares Timbre-Scale Coupling (`SETHARES LOCK`) in `#90 ADDITIVE-64`**
   - Conventional harmonic spectra (`2:1` octaves) clash with non-octave scales such as **Bohlen-Pierce (`3:1` tritave)** or **Wendy Carlos Alpha/Beta/Gamma**.
   - Enabling `SETHARES LOCK` maps each partial `h = 1..64` to the active track's scale period `P` in real time: `f_k = f_0 · 2^(log2(k) · P / 1200)`.
   - Four new factory presets auto-arm Sethares coupling on load: `BOHLEN TRITAVE`, `SETHARES GLASS`, `JI PURE ORGAN`, and `CARLOS ALPHA BELL`.

3. **Insert Effect `#58 IT_SPFRZ` (`SPFRZ` — Spectral Freeze & Blur)**
   - 16-band log-spaced resonant spectral analyzer/resynthesizer (`80 Hz .. 9.6 kHz`) runnable on *any* track or engine (guitars, vocals, drums, resampled audio).
   - Parameters: **`FREZ`** (`0..127`: live smear → infinite spectral hold), **`BLUR`** (diffusion/decay smoothing), **`SHFT`** (`-12..+12` semitones resynthesis shift), and **`MIX`**.

4. **Studio `DECK → DRAWERS ↗ → MICROTONAL` & Expressive `ISOMORPHIC` Grid**
   - Browse all 77 scales by category (`ALL`, `EDO`, `JI`, `NON-OCT`, `MAQAM`, `RAGA`, `WORLD`, `HIST`), toggle `SETHARES: ON/OFF`, and import `.scl`/`.kbm` via Android SAF.
   - Switch the bottom performance surface to **`ISO`** (`IsomorphicGridSurface`) for 5 invariant-interval layouts (`4THS`, `WICKI-HAYDEN`, `HARMONIC TABLE`, `JANKO`, `XEN-CUSTOM`), densities `6×4` to `12×6`, `NOTE`/`DEG`/`CENTS` labels, polyphonic Y-slide (`CC74`), optional X-slide pitch bend, `HOLD/LATCH`, and live `OCT-`/`OCT+`.

## Quick Workflow
1. Select `#90 ADDITIVE-64` and load `BOHLEN TRITAVE` (auto-arms `SETHARES: ON`).
2. Open `DECK → DRAWERS ↗ → MICROTONAL`, choose `NON-OCT` → `BP-ET`.
3. Tap `ISO` in the WS surface switcher, pick `XEN` or `4THS`, set label mode to `DEG` or `CENTS`, and play chords — every partial locks cleanly to the `3:1` tritave!
4. Insert `#58 SPFRZ` in FX slot 2, sweep `FREZ` past `80` to freeze any chord into an infinite evolving drone.

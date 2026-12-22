# `GENO-DNA` — Interactive Genetic Preset Evolution & `MATCH WAV`

> **Prev:** [26c — `PORT-HAM` & `MORPHO-RD` 2D](26c_port_ham_and_morpho_rd_2d.md) | **Hub:** [MANUAL.md](../MANUAL.md) | **Next →** [27b — `FL-SCRIPT` Basics](27b_algorithmic_dsl_fl_script_basics.md)

**`GENO-DNA`** lets you evolve entirely new, musically safe patches on **all `73` selectable engines** using a portable C11 genetic algorithm (**BLX-α crossover**, adaptive Gaussian mutation, elitism, `4`-level undo) plus **`MATCH WAV`** audio-to-patch optimization.

Open it via **`DECK → DRAWERS ↗ → GENO-DNA`** (or the **`GENO-DNA`** quick button in **`6·SEQ / AI`**).

## Interactive Radial Colony Workflow

1. **`RE-SEED`:** Captures the active track's current patch as the central **Seed** hub and populates 8 branches (**`B0..B7`**).
2. **Tap or Drag on the Radial Canvas:**
   - **Tap any branch (`B0..B7`)** to audition it instantly.
   - **Drag continuously** from the center Seed toward any outer branch to morph smoothly (`0% → 100%`).
3. **`GEN-LOCK` (`OSC` / `FLT` / `ENV` / `FX`):** Lock any parameter group you already love so evolution only mutates the rest.
4. **Crossbreed Two Favorites:** Load Patch 1 → tap **`PAR A`** (lights active), load Patch 2 → tap **`PAR B`**, or star (`★ B0..B7`) elite branches, adjust **`MUT %`**, and hit **`BREED+`**.
5. **`UNDO` & `COMMIT`:** Step backward up to `4` generations anytime, or **`COMMIT`** your favorite mutant as the new Seed before saving a preset.

## `MATCH WAV` — Audio-to-Patch Optimization

1. Tap **`MATCH WAV`** and pick any short `.wav` file (`16-bit`, `24-bit PCM`, or `32-bit float` via Android SAF).
2. On a background worker thread (never stalling real-time audio), the core extracts a **multi-resolution STFT + `16`-band Log-Mel + `8` MFCC + `8`-bin ADSR + autocorrelation `F0`** fingerprint and runs **`15` generations** of headless `(μ+λ)` evolution strategy.
3. Watch the live progress readout (`GEN k/15 · xx.x% MATCH`) and audition the resulting bred patch instantly.

## Dual-Vendor NPU Status Badge

The header pill clearly reports your tablet's coprocessor tier:
- **`NPU SEED · HEXAGON NPU`** (Qualcomm Snapdragon Hexagon HTP)
- **`NPU SEED · MEDIATEK APU`** (MediaTek Dimensity / Kompanio NeuroPilot APU)
- **`CPU ES · NPU OFF`** (clean graceful degradation on CPU-only devices — zero xruns, zero crashes)

## Try This Right Now

1. Pick **`#56 VA PRO`**, open **`GENO-DNA`**, lock **`OSC`** and **`ENV`**, set `MUT` to **`55%`**, and tap **`BREED+`** twice.
2. Drag your finger from the center hub outward toward **`B3`**, listening to the filter/FX morph in real time.
3. Tap **`MATCH WAV`**, select any snare, synth pluck, or bell `.wav`, and watch `GENO-DNA` converge on its spectral envelope.

> **Prev:** [26c — `PORT-HAM` & `MORPHO-RD` 2D](26c_port_ham_and_morpho_rd_2d.md) | **Hub:** [MANUAL.md](../MANUAL.md) | **Next:** [27b — `FL-SCRIPT` Basics](27b_algorithmic_dsl_fl_script_basics.md)

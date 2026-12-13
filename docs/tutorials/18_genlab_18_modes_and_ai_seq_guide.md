# Tutorial 18 — `G3:GEN LAB` (`18` Algorithmic Modes) & `Sound Lab › AI SEQ`

Prev: [17 — Spectral, Stochastic & Neural Engines](17_spectral_stochastic_neural_engines_guide.md) | [Manual Hub](../MANUAL.md) | Next: —

Go beyond step entry and classic Euclidean triggers with **`G3:GEN LAB`** — `18` non-destructive algorithmic composition engines across 4 dedicated `SEQ` pages, interactive touch lattices (`TONNETZ`, `LIFE 2D`, `GENETIC`), extended `9`-target `XYZ 3D` steering, and **on-device LiteRT symbolic groove humanization & melodic inpainting (`AI SEQ`)**.

![Sound Lab AI SEQ LiteRT Panel](../images/tablet_ai_seq.png)

---

## 1. All `18` `G3:GEN LAB` Generators (`SEQ › GEN 1..GEN 4`)

Every `G3:GEN LAB` generator runs in **non-destructive `PREVIEW`** first so you can audition variations freely across any track (`T1..T8`), save live states inside `.f12` projects (`"GENL"`), and commit cleanly via **`PRINT TO STEP`** (backed by **`UNDO_PAT`**):

- **Classic Math & Fractals (`GEN 1`–`GEN 2`, `7` modes):** `GRIDS` (drum topography), `FRACTAL`, `MARKOV`, `LORENZ`, `CA 1D` (Wolfram elementary automata), `EUCLID MARKOV`, and `COUNTERPT` (two-voice counterpoint).
- **Theory & Algorithmic Symmetry (`GEN 3`, `6` modes):**
  1. **`TONNETZ`:** Neo-Riemannian triad lattice (`P` Parallel, `L` Leading-Tone, `R` Relative, `N` Nebenverwandt, `S` Slide, `H` Hexatonic).
  2. **`L-SYSTEM`:** Lindenmayer string rewriting grammars turning plant/fractal axioms into melodic contours.
  3. **`TINTIN`:** Arvo Pärt M-voice + T-voice tintinnabuli (`SUPER1`, `INF1`, `ALT1`).
  4. **`SIEVES`:** Iannis Xenakis residual congruence sieves `(M1_s1 <op> M2_s2)`.
  5. **`MESSIAEN`:** All 7 Modes of Limited Transposition paired with non-retrogradable palindromic rhythms.
  6. **`VOICELDR`:** Parsimonious 4-voice chord progression optimizer (`L1 <= 7` semitone motion).
- **Spatial & Evolutionary (`GEN 4`, `5` modes):**
  1. **`LIFE 2D`:** Interactive $16\times16$ Conway Game of Life grid mapping active cells to scale pitches and velocities.
  2. **`PENDULUM`:** Coupled RK4 double-pendulum chaotic motion sampler.
  3. **`BOIDS`:** Craig Reynolds flocking boids steering pitch and rhythmic density.
  4. **`RUNGLER`:** Rob Hordijk 8-bit shift-register stepped chaotic melody loop.
  5. **`GENETIC`:** 8-individual tournament evolutionary breeder with per-step locking (`16` locks) and star fitness rating.

> **Try this right now (Interactive `LIFE 2D` + `TONNETZ` Session):** In `4×4 Pads` or `16-Step Skiff`, tap **`GEN LAB`** in the top header. Switch to **`LIFE 2D`**, tap cells directly on the $16\times16$ grid, hit **`Step Gen`** while playing, then tap **`Print -> Step`** to lock your favorite generation into `Skiff`.

---

## 2. Steering `GEN LAB` with `XYZ 3D` (`9` Targets)

Switch the bottom performance bay to **`XYZ` (`XYZ 3D`)** to access `9` capacitive X/Y/Z control modes (`VECTOR`, `GRIDS`, `WAYPNTS`, `MOSAIC`, `CC 85-88`, `MPE/AT`, **`TONNETZ`**, **`BOIDS`**, and **`PLATE-2D`**):
- Select **`TONNETZ`** or **`BOIDS`** in `XYZ 3D` to steer harmonic triad space or flock attractors smoothly via finger position and capacitive Z pressure (`ED_CRV op 87 ns=2 sub=6`).

![Capacitive XYZ 3D Surface](../images/tablet_xyz_3d.png)

---

## 3. Neural Groove & Masked Inpainting (`Sound Lab › AI SEQ`)

Open **Sound Lab (`LAB`) → `AI SEQ`** to run **`SymbolicGrooveEngine`** backed by **`symbolic_groove_int8.tflite`** via Google AI Edge **`LiteRT`** (`NPU → GPU → CPU`):

1. **`GROOVE2G` (Micro-Timing & Velocity Humanizer):**
   - Pick any of `5` curated groove models: **`MPC`**, **`NEO-SOUL`**, **`RUBATO`**, **`TECHNO`**, or **`GINGA`**.
   - Dial **`Strength`** (`0..100%`) and **`Seed`** to compute quantized INT8 micro-timing offsets (`-24..+24` ticks) and velocity curves (`1..127`) across up to `64` steps.
2. **`INPAINT` (Bit-Exact Masked Step Filler):**
   - Choose **`Root`** (`C..B`), **`Scale`** (`16` scales matching `PadScale`), **`Density`** (`10..100%`), and your masked step window (**`[Start..End]`**).
   - Every unmasked step outside `[Start..End]` is preserved **bit-for-bit**, while masked gaps fill with voice-led, scale-locked phrases.
3. **Audition & Commit:** Tap **`PREVIEW`** for immediate MIDI audition on the active track, then **`COMMIT TO STEP`** to write straight into your track's `Skiff` sequence (`T1..T8`).

---

Prev: [17 — Spectral, Stochastic & Neural Engines](17_spectral_stochastic_neural_engines_guide.md) | [Manual Hub](../MANUAL.md) | Next: —

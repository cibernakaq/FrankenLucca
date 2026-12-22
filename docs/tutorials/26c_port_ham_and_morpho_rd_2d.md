# `#95 PORT-HAM` & `#96 MORPHO-RD` — Port-Hamiltonian Physics & 2D Reaction-Diffusion Morphing

> **Prev:** [26b — `ITER-MOD` & `QUANTUM`](26b_iter_mod_and_quantum.md) | **Hub:** [MANUAL.md](../MANUAL.md) | **Next →** [27a — `GENO-DNA` & `MATCH WAV`](27a_geno_dna_genetic_evolution_and_match_wav.md)

The final pair of experimental engines showcases **energy-passive multiphysics** and **living 2D morphogenetic wavetables** ordered by true Walsh-Sequency.

## `#95 PORT-HAM` — Passive Port-Hamiltonian Multiphysics Resonator

**`PORT-HAM`** models coupled physical subsystems (strings, membranes, nonlinear springs, bow/hammer energy ports) using a **2× oversampled passive Port-Hamiltonian** integrator. Because the discrete energy function never injects artificial gain, feedback and high damping remain rock-solid and musical at every setting.

- **`SYSTEM` (`E1`):** Choose among `6` coupled energy topologies.
- **Character:** Rich organic attack transients, warm resonant body coupling, and remarkably smooth pitch stability across octaves.

## `#96 MORPHO-RD` — True 2D Toroidal Reaction-Diffusion + Walsh-Sequency

**`MORPHO-RD`** simulates a **living `8 × 8` toroidal PDE surface** (Gray-Scott & FitzHugh-Nagumo with a 5-point 2D Laplacian and continuous traveling micro-stimulus so patterns **never freeze**), plus Wolfram-authentic Cellular Automata (**Rules 30, 90, 110, 150**) with rule-distinct Walsh-sequency shaping masks, proper endpoint-`B` restoration on note-on, and configurable `IMPACT (0..127)` / `PING-PONG A↔B` oscillation.

- **Continuous Orbital Pickup Head:** A bilinear rotating reader scans the 2D torus continuously (with `90°` quadrature stereo offset for R), delivering smooth evolving timbre over `0.5–12 s` on a single held chord.
- **True Walsh-Sequency Filtering & Crossfade:** Every harmonic is ordered by actual zero-crossing **sequency** (never noisy Sylvester bin order) with `f0`-aware anti-aliasing and **double-buffered per-sample wavetable crossfading** (`35–305 ms`) — eliminating harsh step noise on presets like **`HADAMARD CHOIR`**, **`CELLULAR ORGAN`**, and **`CA RULE 30`**.

| Control | Parameter | Effect |
|---|---|---|
| **`E1`** | `MODE` | `GRAY-SC`, `FITZHUG`, `CA R30`, `CA R90`, `CA R110`, `CA R150` |
| **`E2` / `E3`** | `FEED` / `KILL` | Chemical growth/decay balance (shapes spots, spirals, mitosis) |
| **`E4`** | `RATE` | Orbital pickup speed & PDE evolution tempo |
| **`E5` / `E6`** | `WALSH` / `SEQFLT` | Purity blend & true-sequency brightness rolloff |
| **`E7` / `E8`** | `DAMP` / `SPREAD` | Output smoothing & stereo quadrature width |

## Try This Right Now

1. Load **`#96 MORPHO-RD` → `GRAY-SCOTT PAD`**, hold a C-minor chord for `5+` seconds, and listen to the orbital pickup sweep smoothly across the living 2D chemical torus.
2. Switch to **`HADAMARD CHOIR`**, **`CELLULAR ORGAN`**, and **`CA RULE 30`** — verify clean tonal purity with zero buzzy static, then raise **`RATE`** (`E4`) to accelerate the morph.
3. Try **`#95 PORT-HAM`** Showcase presets for expressive bowed/struck multiphysics tones.

> **Prev:** [26b — `ITER-MOD` & `QUANTUM`](26b_iter_mod_and_quantum.md) | **Hub:** [MANUAL.md](../MANUAL.md) | **Next:** [27a — `GENO-DNA` & `MATCH WAV`](27a_geno_dna_genetic_evolution_and_match_wav.md)

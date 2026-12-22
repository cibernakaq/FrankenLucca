# `#91 WASSERSTEIN` & `#92 PHISEM` — Optimal-Transport Spectral Morphing & Particle Physics

> **Prev:** [25c — Stage Keys & FX](25c_piano_pm_additive64_and_stage_keys.md) | **Hub:** [MANUAL.md](../MANUAL.md) | **Next →** [26b — `ITER-MOD` & `QUANTUM`](26b_iter_mod_and_quantum.md)

These two frontier engines use mathematical physics — optimal transport geodesics and stochastic Poisson particle collisions — both vectorized with portable **ARM64 NEON** (`fl_simd.h`).

## `#91 WASSERSTEIN` — 1D Optimal Transport Spectral Morphing

Unlike ordinary crossfades (which fade one timbre down while fading another up), **Wasserstein-2 CDF interpolation** physically *slides* harmonic energy from spectrum **`SPEC A`** to spectrum **`SPEC B`** along the shortest mathematical transport path.

- **`SPEC A` / `SPEC B` (`E1`–`E2`):** Pick any pair of `8` spectral archetypes (harmonic, vocal, bell, brass, hollow, glass, organ, saw).
- **`MORPH` (`E3`):** Sweep continuously between `A` and `B` — listen to formants and overtones glide seamlessly instead of dipping in volume.
- **`STRTCH` / `TILT` / `WARP` / `DAMP` / `SPREAD` (`E4`–`E8`):** Stretch inharmonicity, tilt brightness, warp transport curvature, damp highs, and widen stereo partial panning.

## `#92 PHISEM` — Physically Informed Stochastic Event Modeling

Based on Perry Cook's particle-collision physics, **`PHISEM`** simulates individual beads, beans, metal jingles, and wooden clicks colliding inside a resonant cavity, exciting a `4`-mode NEON resonator bank.

- **`MODEL` (`E1`):** Choose `8` physical instruments (maraca, cabasa, sekere, tambourine, sleigh bells, wind chimes, bamboo, rainstick).
- **Dynamic Velocity & Articulation:** Harder strikes increase particle kinetic energy and density naturally; sustained notes trigger rolling shaker/rattle envelopes instead of static looped samples.

## Try This Right Now

1. Load **`#91 WASSERSTEIN`**, pick any Showcase preset, and slowly sweep **`MORPH`** (`E3`) while holding a sustained fifth — hear energy *glide* between spectra.
2. Assign **`LFO2`** or the **`Mod Wheel`** to `SM_DST_E3` (`MORPH`) for slow evolving pads.
3. Switch to **`#92 PHISEM`**, alternate soft and hard taps on **`PADS`**, and pair **`SLEIGH BELLS`** or **`GOURD MARACA`** with **`#55 SPRNG`** for natural acoustic depth.

> **Prev:** [25c — Stage Keys & FX](25c_piano_pm_additive64_and_stage_keys.md) | **Hub:** [MANUAL.md](../MANUAL.md) | **Next:** [26b — `ITER-MOD` & `QUANTUM`](26b_iter_mod_and_quantum.md)

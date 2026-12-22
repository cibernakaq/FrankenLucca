# `FL-SCRIPT` Recipes Across the `73` Selectable Engines

> **Prev:** [27b — `FL-SCRIPT` Basics](27b_algorithmic_dsl_fl_script_basics.md) | **Hub:** [MANUAL.md](../MANUAL.md) | **Next →** [27d — `SYNTH-DSL` Live Coding](27d_algorithmic_dsl_synth_dsl_live_coding.md)

Every single one of FrankenLucca's **`73` selectable engines** (`97` total including archived/consolidated slots) is programmable from **`FL-SCRIPT`**. Because the evaluator reads each engine's live `edit[0..7]` metadata straight from the `ENGINES[]` table, one script format scales effortlessly from classic FM and VA to optimal transport, quantum oscillators, and 2D reaction-diffusion.

## Recipe 1 — Warm Analog Reese (`#56 VA PRO` + `NWDF`)

```text
patch "ANALOG REESE" {
  engine VA_PRO
  e0 = 48; e1 = 68; e4 = 72
  env attack=4ms decay=220ms sustain=74% release=180ms
  filter type=LP cutoff=64% res=42% env=+36%
  lfo1 0.35Hz
  smat LFO1 -> CUT +18%
  smat VEL -> CUT +40%
  fx1 NWDF model=NEVE b=58 c=52 mix=46%
  fx2 OTT3B a=42 b=54 c=58 mix=28%
  chorus = 22%
}
```

## Recipe 2 — Optimal-Transport Pad (`#91 WASSERSTEIN` + `SHFDN`)

```text
patch "NEON CATHEDRAL" {
  engine WASSERSTEIN
  e0 = 1; e1 = 4; e2 = 42%; e7 = 90%
  env attack=35ms decay=420ms sustain=78% release=680ms
  filter type=LP cutoff=72% res=35% env=+40%
  lfo1 0.45Hz
  smat LFO1 -> E3 +38%
  smat AT -> CUT +32%
  fx1 SHFDN a=48 b=62 c=74 mix=34%
  fx2 NWDF model=TAPE b=48 c=64 mix=28%
  reverb = 45%
}
```

## Recipe 3 — Living 2D Morphogenetic Texture (`#96 MORPHO-RD`)

```text
patch "LIVING TORUS" {
  engine MORPHO-RD
  e0 = 0          // 0=Gray-Scott, 1=FitzHugh-Nagumo
  e1 = 68         // Feed / bifurcation
  e2 = 54         // Kill / recovery
  e3 = 64         // Orbital pickup rotation rate
  e4 = 76         // Spatial morph depth
  e7 = 94         // Crossfade smoothness
  env attack=280ms decay=600ms sustain=92% release=850ms
  smat MODW -> E3 +45%
  smat AT -> E4 +35%
  fx1 SHFDN a=52 b=58 c=76 mix=38%
  fx2 SPRNG a=44 b=52 c=62 mix=24%
}
```

## Recipe 4 — Expressive Physical Piano (`#89 PIANO-PM` + `SPRNG`)

```text
patch "CONCERT HALL" {
  engine PIANO-PM
  e0 = 0; e2 = 64; e4 = 72
  env attack=2ms decay=900ms sustain=18% release=420ms
  smat VEL -> CUT +52%
  fx1 SPRNG a=36 b=60 c=58 mix=28%
  fx2 914FB a=56 b=68 c=52 mix=22%
  reverb = 44%
}
```

## Recipe 5 — Self-Generating Variation Kit (Using `rand()`)

Combine `rand(min, max)` with `smat` routing to audition dozens of distinct metallic percussive patches on **`#92 PHISEM`** or **`#93 ITER-MOD`**:

```text
patch "RAND MARACA" {
  engine PHISEM
  e0 = rand(0, 6)
  e1 = rand(30, 95)
  e2 = rand(40, 110)
  e3 = rand(25, 90)
  env attack=1ms decay=rand(60ms, 340ms) sustain=0% release=rand(40ms, 220ms)
  filter type=BP cutoff=rand(45%, 88%) res=rand(20%, 60%)
  fx1 NWDF model=BRIT b=rand(30, 80) c=rand(40, 75) mix=32%
  delay = rand(10%, 40%)
}
```

## Engine Family Quick Map

| Family | Representative Engine Names for `engine <NAME>` |
| :--- | :--- |
| **Analog / VA / Bass** | `VA_PRO`, `BS_MONO`, `HYPER8`, `SURGE`, `OB_POLY`, `MODULAR_X` |
| **FM / PM / Additive** | `FM6`, `DX1`, `PHASE`, `ADDITIVE_64`, `TONE`, `CHEBYSHEV` |
| **Physical / Modal** | `PIANO_PM`, `PHY2`, `RINGS`, `PLATE_2D`, `WIND_BOW`, `PHISEM`, `PORT_HAM` |
| **Wavetable / Granular** | `WAVE`, `SCANNED`, `WSEQ`, `GRNSM`, `SLICE`, `SAMPLE`, `TAPE_TRON` |
| **Vocal / Bio / Neural** | `LYRIC_VOX`, `VOX_PRO`, `FAUNA`, `RAVE_AI`, `LPC_BEND` |
| **Frontier 2026** | `WASSERSTEIN`, `ITER_MOD`, `QUANTUM`, `PORT_HAM`, `MORPHO_RD` |
| **Algorithmic / Custom** | `BYTEBEAT`, `USER_DSP` |

> **Error reporting:** If an engine or FX name is misspelled, `FL-SCRIPT` stops cleanly without overwriting your track and returns `ERR:L<line> <reason>` (for example `Unknown engine name/id` or `Unknown FX insert name/id`).

> **Prev:** [27b — `FL-SCRIPT` Basics](27b_algorithmic_dsl_fl_script_basics.md) | **Hub:** [MANUAL.md](../MANUAL.md) | **Next →** [27d — `SYNTH-DSL` Live Coding](27d_algorithmic_dsl_synth_dsl_live_coding.md)

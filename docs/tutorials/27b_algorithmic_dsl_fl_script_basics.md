# `FL-SCRIPT` Basics — Declarative Patch Programming

> **Prev:** [27a — `GENO-DNA` & `MATCH WAV`](27a_geno_dna_genetic_evolution_and_match_wav.md) | **Hub:** [MANUAL.md](../MANUAL.md) | **Next →** [27c — `FL-SCRIPT` Across All `73` Engines](27c_algorithmic_dsl_fl_script_73_engines.md)

**`FL-SCRIPT`** is FrankenLucca's human-readable, zero-heap declarative patch language. Instead of tweaking knobs across six screens to reproduce or share a sound, you write a short, readable text block—complete with real units (`ms`, `Hz`, `%`), comments, and bounded randomization (`rand(a, b)`)—and compile it straight onto any track inside the portable C11 core.

Open the live editor in FrankenLucca Studio via **`DECK → DRAWERS ↗ → SCRIPT`** (or tap **`SCRIPT`** inside **`6·SEQ / AI`**), then leave the mode toggle on **`FL-SCRIPT`**.

## Why Two Languages?

FrankenLucca ships **two complementary algorithmic languages** (Option A):

| Language | Role | Runs Where | Best For |
| :--- | :--- | :--- | :--- |
| **`FL-SCRIPT`** | Declarative **patch** DSL | Any of the **`73`** selectable engines | Reproducible sound recipes, batch variations, teaching, Git-diffable presets |
| **`SYNTH-DSL`** | Live-coding **DSP graph** DSL | **`#63 USER DSP`** (`UDSP_SCRIPT = 8`) | Building new oscillators, waveshapers, comb plucks, and filter pipes from scratch |

## Anatomy of an `FL-SCRIPT` Patch

```text
// Comments start with // or #
patch "NEON CATHEDRAL" {
  engine WASSERSTEIN
  e0 = 1; e1 = 4; e2 = 42%; e7 = 90%
  env attack=35ms decay=420ms sustain=78% release=680ms
  filter type=LP cutoff=72% res=35% env=+40%
  lfo1 0.45Hz
  smat LFO1 -> E3 +38%
  fx1 SHFDN a=48 b=62 c=74 mix=34%
  fx2 NWDF model=TAPE b=48 c=64 mix=28%
  reverb = 40%
}
```

### Syntax Rules
- **Whitespace & separators:** Spaces, tabs, commas (`,`), semicolons (`;`), and newlines are flexible separators. `{` and `}` group the patch body visually.
- **Case-insensitive:** `engine VA_PRO`, `ENGINE va-pro`, and `eng VA PRO` all match cleanly (`_`, `-`, and spaces are normalized during lookup).
- **Comments:** Both `// ...` and `# ...` ignore the rest of the line.
- **Named or indexed engine parameters:** Write `e0..e7` **or** the engine's actual edit label (for example `cutoff`, `morph`, or `spread`—spaces/hyphens/underscores ignored).

## Units & `rand(min, max)`

`FL-SCRIPT` converts musical units into the core's internal `0..127` control scale automatically:

| Format | Example | Mapping |
| :--- | :--- | :--- |
| **Raw integer** | `64`, `+40`, `-24` | Stored directly (clamped to parameter range) |
| **Percentage (`%`)** | `72%`, `+38%` | Multiplied by `1.27` (`100%` → `127`) |
| **Milliseconds (`ms`)** | `attack=35ms` | Logarithmic envelope curve (`1 ms` → `0`, `4000 ms` → `127`) |
| **Hertz (`Hz`)** | `lfo1 0.45Hz` | Logarithmic LFO rate (`0.05 Hz` → `0`, `20 Hz` → `127`) |
| **Random range** | `rand(65, 95)` | Deterministic PRNG roll inside `[min, max]` on every compile |

> **Tip:** Wrapping values in `rand(...)` turns a single `FL-SCRIPT` file into a live **patch generator**—tap **`COMPILE & PLAY`** repeatedly to audition fresh, musically constrained variations without leaving the drawer.

## Complete Directive Reference

| Directive | Syntax & Accepted Keys |
| :--- | :--- |
| **`patch`** | `patch "TITLE" { ... }` (optional header label) |
| **`engine` / `eng`** | `engine <NAME\|ID>` (any of the `73` selectable engines) |
| **`env`** | `attack\|atk\|a`, `decay\|dec\|d`, `sustain\|sus\|s`, `release\|rel\|r` |
| **`filter` / `flt`** | `type=LP\|BP\|HP\|NT\|NOTCH`, `cutoff\|cut`, `res\|reso`, `env` (`-127..127`) |
| **`lfo1` / `lfo2`** | `lfo1 <rate>` (e.g. `lfo1 0.45Hz` or `lfo1 42`), `lfo2 <rate>` |
| **`smat`** | `smat <SRC> -> <DST> <AMT>` (`AMT` in `-100..100`) |
| **`fx1` / `fx2` / `fx3`** | `fx1 <NAME\|ID> [model=TWEED\|BRIT\|NEVE\|TAPE\|FUZZ] a=.. b=.. c=.. mix=..` |
| **Sends** | `chorus\|chor`, `delay\|dly`, `reverb\|rev`, `drive\|dist` |
| **Engine edit** | `e0..e7 = <val>` or `<edit_label> = <val>` |

### `SMAT` Sources & Destinations
- **Sources (`<SRC>`):** `VEL`, `LFO1`/`LFO`, `LFO2`, `MODW`/`MW`, `AT`, `ENV`/`EG1`, `ENV2`/`EG2`, `MSEG`, `KEY`, `RAND`
- **Destinations (`<DST>`):** `CUT`, `RES`, `PIT`/`PITCH`, `AMP`, `PAN`, `E0`/`E1`..`E6` (`MORPH` aliases `E3`)

### Quick FX Aliases
All `57` inserts are addressable by exact `N_ITYPE` name or ID, plus shortcuts for the newest flagship FX:
- **`914FB`** / **`FFB914`** → `#54` Fixed Filter Bank (`914`)
- **`SPRNG`** / **`SPRING`** → `#55` Physical Spring Reverb
- **`NWDF`** → `#56` Neural Wave Digital Filter (`model=TWEED|BRIT|NEVE|TAPE|FUZZ`)
- **`SHFDN`** / **`SHIMMER`** → `#57` Shimmer FDN Reverb
- **`OTT3B`** → `#53` 3-Band OTT Compressor (`OTT` → `#39`)
- **`OFF`** / **`NONE`** → Bypass insert slot

## Try This Right Now

1. Open **`DECK → DRAWERS ↗ → SCRIPT`** in **`FL-SCRIPT`** mode.
2. Pick the **`MORPHO-RD`** template chip, replace `e1 = 68` with `e1 = rand(40, 92)`, and tap **`COMPILE & PLAY`**.
3. Save your script to `.txt` via **`SAVE`** (Android SAF) and reload it anytime with **`LOAD`**.

> **Prev:** [27a — `GENO-DNA` & `MATCH WAV`](27a_geno_dna_genetic_evolution_and_match_wav.md) | **Hub:** [MANUAL.md](../MANUAL.md) | **Next →** [27c — `FL-SCRIPT` Across All `73` Engines](27c_algorithmic_dsl_fl_script_73_engines.md)

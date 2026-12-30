# Tutorial 39c — Universal `FL-GEN-EDIT` (`FL-CODE`, `FL-GRID`, `FL-TABLE`)

Prev: [39b — `TESSERA ARCHITECT` & 32 Live Cords](39b_tessera_architect_full_song_composition_and_cords.md) | [Manual Hub](../MANUAL.md) | Next: [40 — Live Performance Quad, `JUMP`, `PROBE SILICON` & LTS Stack](40_live_performance_quad_quick_jump_silicon_probe_and_lts_guide.md)

Whenever a generative engine needs precise symbolic input—a Xenakis sieve formula, a Lindenmayer rule, a 16×16 Game of Life seed, or a 12-tone row—you no longer hunt across separate menus. **`FL-GEN-EDIT`** provides one Core C11 editor accessible from both **Core `800×600` LCD (`SEQ → GEN EDIT`)** and **Studio (`EDIT` button in Tessera / GEN LAB PRO)**.

## What You Will Learn
- How to write valid **`FL-CODE`** expressions with deterministic zero-`malloc` error feedback.
- How to sculpt **`FL-GRID`** (`QUAD 4×4` & `LIFE 16×16`) live.
- How to edit all 6 **`FL-TABLE`** arrays (`ROW12`, `AWAKE A/B`, `POLY`, `PIECE`, `USER 12T`).

![FL-GEN-EDIT Code Parser 800x600 LCD](../images/fw_gen_edit_code.png)
![FL-GEN-EDIT Grid Matrix 800x600 LCD](../images/fw_gen_edit_grid.png)

## 1. `FL-CODE` — Formal Language & Formula Editor
Select the target parser, enter your expression, and tap **`COMPILE → CORE`** (Core validates and returns `{ok, err_code, err_col, hits}` via `ED_CRV op 94 sub 57 act 2`):

| Target | Syntax Example | What It Does |
|---|---|---|
| **`SIEVES`** | `3@0 & 4@1 | !5@2` | Boolean congruence grammar (`&`, `|`, `!`, `()`, `mod@rem`). Writes 64 steps to the track while preserving existing pitches. |
| **`CA1D`** | `R30` | Selects Wolfram 1D rule (`0..255`) and regenerates the track. |
| **`LIFE2D`** | `B3/S23` | Validates birth/survival notation (`B.../S...`) and runs Life 2D. |
| **`L-SYS`** | `F:F[+F]F` | Validates L-System alphabet (`F, f, +, -, [, ], :, A, B`) and regenerates. |
| **`PCFG`** | `I IV V I` | Validates chord-grammar tokens and runs Rohrmeier PCFG harmony. |
| **`FORM`** | `A:8 B:4 A:4 C:4` | Sets project `CHAIN` form (`AB..AABC`) and per-position repeat counts `ch_rep[0..3]`. |

*Tip:* An unmatched parenthesis in `SIEVES` (e.g. `(3@0 | 4@1`) returns error code `4` (`MISSING )`) with the exact column index; modulus `0` returns error code `3` (`MOD RANGE 1..256`).

## 2. `FL-GRID` — Interactive Matrix Editor
- **`QUAD 4×4`:** Tap any cell to step its scale degree (`0..13`). Writes directly into `ul_gen_quad[ti][y][x]` (mirrored on row 0 to legacy `ts_quad.grid[ti][x]`) and plays live when `QUAD` is active.
- **`LIFE 16×16`:** Toggle toroidal cellular-automata seed cells in `ul_gen_life16[ti][16][2]` across all 8 tracks.

## 3. `FL-TABLE` — Parameter & Sequence Tables
All 6 table editors talk directly to Core C11 via `op 94 sub 57 act 4`:
1. **`ROW12`:** 12-tone Schoenberg prime row (`0..11`). Select `SERIES` with `sr_start = 64..67` (`P / R / I / RI`) to hear it scale-quantized live.
2. **`AWAKE A` / `AWAKE B`:** 16-step nibble arrays for the dual coprime Awake sequencer.
3. **`POLY`:** Slots `1–4` edit clock divisors (`1..16`), slots `5–8` edit scale degrees (`0..14`).
4. **`PIECE`:** 8-node custom energy arch (`0..100%`) driving `TS_PL_USER` long-form dynamics.
5. **`USER 12T`:** 12-degree microtonal cent offsets (`-960..+945` tenth-cents) for the `MICRO 77` user tuning slot.

## 4. Persistence & Cross-Platform Parity
Every edit made in `FL-GEN-EDIT` is saved inside the **`.f12` `GLAB` (`GLB1`) and versioned `TESS` (`TSV2`) subchunks**, so your formulas, grids, and tables load identically across Android Studio, native `VST3/CLAP/LV2` DAW plugins, Linux ARM64 SBCs, and the WebAssembly `/demo/`.

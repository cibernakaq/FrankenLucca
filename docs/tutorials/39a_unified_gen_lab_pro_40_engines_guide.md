# Tutorial 39a — Unified `GEN LAB PRO` (40 Generative Engines)

Starting in `v5.57`, `GEN LAB` and Tessera's real-time algorithmic engines live together inside **one unified 40-engine catalog** (`0..39`). You keep every classic block generator (`GRIDS` through `PETRI`) and gain all nine low-latency live generators (`TURNG` through `POLY`) under one consistent selector, run-mode switch, and SysEx protocol.

## What You Will Learn
- How the 40 engines map into **6 musical categories** (`RHYTHM`, `MELODY`, `HARM`, `PHYS`, `ACAD`, `FRONT`).
- When to choose **`PRINT`**, **`LIVE`**, or **`AUTO-S`** per track.
- How legacy Tessera aliases map cleanly without duplicate menus.

![Unified GEN LAB PRO 800x600 LCD](../images/fw_gen_lab_pro.png)
![FM6-Only DX7 User Bank 800x600 LCD](../images/fw_fm6_dx7_bank.png)

## 1. The 6 Categories
| Category | Engines | Best For |
|---|---|---|
| `RHYTHM` | `GRIDS`, `EUCMK`, `WITEK`, `XRONO`, `MORPH`, `QUAD`, `POLY` | Drums, Euclidean grooves, optimal-transport morphing, polymeters |
| `MELODY` | `MARBL`, `TB3PO`, `TURNG`, `AWAKE` | Acid lines, evolving 32-bit Turing loops, dual coprime melodies |
| `HARM` | `HARM`, `CNTPT`, `TONNTZ`, `TINTN`, `V-LDR`, `VITER`, `PCFG` | Voice-led chords, Neo-Riemannian walks, Viterbi reharmonization |
| `PHYS` | `CA 1D`, `LIFE2`, `PENDL`, `BOIDS`, `RUNGL`, `BOUNC`, `CNSTL` | Cellular automata, constant-speed elastic billiards, polar orbits |
| `ACAD` | `L-SYS`, `SIEVE`, `MESSN`, `ORACL`, `SCHIL`, `HAWKS`, `XENAK`, `1/F`, `SERIS` | Xenakis sieves, Nørgård Infinity Series, 12-tone $P/R/I/RI$ rows |
| `FRONT` | `GENET`, `MAPEL`, `CHIMR`, `HILBR`, `PETRI`, `ANSWR` | Quality-diversity archives, Petri nets, Eno loops, Continuator replies |

## 2. Three Per-Track Run Modes
Tap the run-mode badge in **`GEN LAB PRO`** (Android) or turn `K3` on **`GEN EDIT`** (Core `800×600` LCD) to switch:
1. **`PRINT`** — Generates a fixed 1024-step pattern into the track preview buffer; click **`PRINT → STEP`** to bake it permanently into the Step Sequencer.
2. **`LIVE`** — Streams engines `31..39` directly on every step in `< 2 µs` with zero RAM bloat, reacting instantly to `CORDS 32` modulation (`TIDE`, `SWARM`, `LFO`, `ENV`).
3. **`AUTO-S`** — Keeps block/academic engines (`0..30`) synchronized to **Tessera Architect** section changes: whenever `FORM` or `CHAIN` moves to a new section letter (`A -> B`), dirty tracks regenerate automatically on the bar boundary.

## 3. Legacy Alias Consolidation
Four redundant Tessera engines now route directly to their stronger `GEN LAB PRO` equivalents:
- `ATLAS` → **`GRIDS`** (5×5 topographic map)
- `EUCLID` → **`EUCMK`** (up to 128-step Euclidean + Markov)
- `MARKOV` → **`ORACL`** (Factor Oracle suffix-linked improvisation)
- `CHORD` → **`V-LDR`** (voice-leading chord graphs + strum)

## Next Steps
- Continue to [Tutorial 39b — Tessera Architect & 32 Cords](39b_tessera_architect_full_song_composition_and_cords.md) to orchestrate full 8-track songs.
- Open [Tutorial 39c — Universal `FL-GEN-EDIT`](39c_universal_gen_editor_fl_code_grid_table.md) to program Sieves, L-Systems, grids, and 12-tone rows directly.

# FrankenLucca Unleashed `v5.57` Release Notes

**Release Pairing:** `FrankenLucca Unleashed v5.57` + `FrankenLucca Studio 5.5.11` (`versionCode = 82`).

## Highlights
- **Unified `GEN LAB PRO` (40 Generative Engines):** Consolidated all 31 block/academic/frontier engines (`GRIDS..PETRI`) with the 9 live Tessera stream generators (`31..39`: `TURNG`, `BOUNC`, `CNSTL`, `SERIS`, `ANSWR`, `MORPH`, `AWAKE`, `QUAD`, `POLY`), organized across 6 categories (`RHYTHM`, `MELODY`, `HARM`, `PHYS`, `ACAD`, `FRONT`) with per-track run modes (`PRINT` / `LIVE` / `AUTO-S`). Legacy aliases map cleanly (`ATLAS→GRIDS`, `EUCLID→EUCMKV`, `MARKOV→ORACL`, `CHORD→V-LDR`).
- **`TESSERA ARCHITECT` & 32 Live Cords:**
  - Full 8-track piece generator (`15` styles `AUTUMN..WILD`) with **Temporal Structure** (`4/4`, `POLY 3457`, `AKSAK`, `AMB ENO`), **Duration** (`8B`, `16B`, `32B`, `PIECE MIN`), curated preset init via `set_engine_of()`, 8 organic cords, and `< 256 B` stack in-place **`SWAP`**.
  - **HSMM + SPEAC** tension state tracking + **Huron (2006) ITPRA** cadential `auto_fill` on bar `N-1`, plus Eigenfeldt & Pasquier 8-track role-aware `ENTRIES` density (including `PHISEM`, `PLATE-2D`, `COLLIDE-NL`).
  - **All 32 modulation cords live** (`TS_CORD_LIVE = 32`), paginated cleanly on the Core `800×600` LCD with `BUS A/B` controls and full 8-track routing web.
- **Universal Formal-Language Editor (`FL-GEN-EDIT`):**
  - Core C11 zero-`malloc` **`FL-CODE`** recursive-descent parser for Xenakis Sieves (`3@0 & 4@1 | !5@2`), `CA1D`, `LIFE2D`, `L-SYS`, `PCFG`, and `FORM` blueprints (`A:8 B:4 A:4 C:4` updating `ch_form` + `ch_rep`).
  - **`FL-GRID`** (`QUAD 4×4` + `LIFE 16×16`) and **`FL-TABLE`** (`ROW12`, `AWAKE A/B`, `POLY`, `PIECE`, `USER 12T`) wired end-to-end across Core LCD (`SEQ → GEN EDIT`), `.f12` `GLAB`/`TSV2` persistence, and `ED_CRV op 94 sub 57 (act 1..6)`.
- **Academic Mathematical Upgrades:**
  - `TIDE 1..3`: 4-stage Runge-Kutta (`RK4`) Sprott jerk chaotic attractor with centered output and deterministic play reset.
  - `SWARM 1..8`: irrational golden-ratio ($\varphi = 1.618034$) anti-synchronous spacing.
  - `TURING`: 32-bit Whitwell shift register. `SERIES`: centered reflective OEIS A004718 + Mode 1 12-tone $P/R/I/RI$ serialism. `BOUNCE`: continuous `float32` constant-speed Tabachnikov elastic billiard. `MORPH`: deterministic Toussaint 1D optimal-transport swap distance. `POLY`: true 4-voice coincidence output. `CONSTEL`: Whitney differential polar orbits. `ANSWER`: 8 distinct prime Eno tape lengths + Mode 2 Continuator/Factor Oracle reply.
- **Cleanups & Hardware Remnant Removal:**
  - Removed legacy FM-1 `"2ND CORE"` menu item via `FELUCCA_FM1_CPU1` (keeping `NATIVE MC` / `fl_mc_posix` intact).
  - Moved `DX7USR` bank out of `MICRO 77` into an `FM6`-only page (`GR_FM6_DX7`, `"DX7 BANK"`).
  - Fixed per-track `ts_undo_buf[NTRK][NSTEP]` isolation (preventing cross-track clobber/overflow), live `ev_*` evolve, `ENT` `CUT/FADE` labels, and `RNM[TS_ROLE_N]`.
- **QA & Documentation:** Added `tests/test_unified_gen_architect_qa.c`, expanded `docs/SEQUENCER_ACADEMIC_REFERENCES.md`, and published 3-part **Tutorial 39** (`39a`, `39b`, `39c`).

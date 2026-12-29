# Tutorial 39b — Tessera Architect & 32 Organic Cords

**Tessera Architect** turns FrankenLucca into an 8-track living composition engine. Instead of leaving tracks with mismatched sounds or flat 16-step loops, Architect pairs all 8 tracks with curated synthesis presets, temporal structures, long-form **SPEAC/HSMM/ITPRA** section logic, and **32 live organic modulation cords**.

## What You Will Learn
- How to generate a cohesive 8-track piece in 15 styles (`AUTUMN` .. `WILD`) and compare it non-destructively using **`SWAP`**.
- How **Temporal Structure**, **Duration**, and **`SPEAC + ITPRA`** shape long-form energy and turnaround fills.
- How to patch **`CORDS 32`** (`TIDE` Sprott RK4 attractors + $\varphi$-scaled `SWARM` LFOs) into synth **and** generator parameters.

![TESSERA ARCHITECT Generate 800x600 LCD](../images/fw_tessera_generate.png)
![TESSERA 32 Live Cords Web 800x600 LCD](../images/fw_tessera_cords32.png)
![TESSERA TIDE RK4 & SWARM 800x600 LCD](../images/fw_tessera_tide_swm.png)

## 1. Generating & Swapping Full 8-Track Pieces
1. Open **`DECK → TESSERA`** in Studio (or **`GENERATE`** on the Core LCD).
2. Choose one of the **15 curated styles**: `AUTUMN`, `SHORE`, `WOZZA`, `ORBIT`, `LOOPS`, `HALO`, `MIRROR`, `INTERLK`, `CRATE`, `COSMIC`, `STATIC`, `FORGE`, `CHAOS`, `FRACTUR`, or `WILD`.
3. Select a **Temporal Structure**:
   - **`4/4`** — Classic 16-step groove across 8 tracks.
   - **`POLY 3457`** — Asymmetric polymetric loop lengths (`12, 16, 20, 28`) across tracks.
   - **`AKSAK`** — Non-isochronous additive meters (`7/8`, `9/8`, `11/8`, `8/8`) via `ul_aksak_mode`.
   - **`AMB ENO`** — Long-cycle ambient mode switching `CONSTEL` to Whitney differential polar orbits and `ANSWER` to 8 distinct prime tape lengths (`5..53`).
4. Pick a **Duration** (`8B`, `16B`, `32B`, or `PIECE MIN` 5-minute arch) and toggle **`SPEAC ON`**.
5. Tap **`GENERATE`**. Architect initializes each track's engine via `set_engine_of()` so every preset loads cleanly, configures pan/level/sends, and wires 8 living organic cords across `T1..T8`.
6. Not sure if the new take beats your previous sketch? Tap **`SWAP`** to flip back and forth in RAM with zero stack overhead.

## 2. How `SPEAC + ITPRA` Drives Form
When **`SPEAC ON`** is active:
- Every phrase boundary advances the **HSMM + SPEAC** tension state (`STMT → EXT → ANT → CLMX → CONS`).
- On the **final bar `N-1`** of each phrase, **`ts_rt.auto_fill`** engages automatically (Huron 2006 ITPRA expectation), firing any track events gated with `FILL` / `!FILL`.
- Section changes flag `ts_rt.gen_dirty_mask` so `AUTO-S` tracks evolve cohesively.

## 3. Patching All 32 Live Cords & Per-Track Commit/Undo
- All **32 cords** run live (`TS_CORD_LIVE = 32`), paginated as `1–16` / `17–32` on the Core LCD and selectable from `CORD #1/32` in Studio.
- **TIDE 1..3** use a **4-stage Runge-Kutta (`RK4`)** Sprott jerk chaotic attractor with centered bipolar output and deterministic reset on play.
- **SWARM 1..8** use irrational golden-ratio ($\varphi = 1.618034$) spacing so the LFOs never collapse into repetitive lockstep.
- When you love a live phrase, tap **`CMT 1B..64B`** to commit it into that track's Step Sequencer. **`UNDO`** is strictly **per-track** — rolling back `T1` never touches `T2..T8`.

## Next Steps
- Customize `QUAD 4×4`, `ROW12`, `AWAKE`, and `FORM` blueprints in [Tutorial 39c — Universal `FL-GEN-EDIT`](39c_universal_gen_editor_fl_code_grid_table.md).

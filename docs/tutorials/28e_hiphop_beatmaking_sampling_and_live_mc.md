# Tutorial 28e: Hip-Hop Beatmaking, Sampling, Inharmonics & Live MC Bus

**Applies to:** FrankenLucca Unleashed & FrankenLucca Studio (evergreen guide)  
**Engines Highlighted:** `#13 SLICE`, `#50 GRNSM`, `#10 DRUM`, `#34 DRUM-X`, `#40 HEX`, `#59 BS-MONO`, `#54 LYRIC-VOX`, `#86 COLLIDE-NL` (`STK-SLP`), `#90 ADDITIVE-64`  
**Insert FX Highlighted:** `#51 IT_INHARM`, `#59 IT_HTUNE` (60 total insert FX)

---

## 1. Sampling & Lazy Chop in `#13 SLICE`

`SLICE` expands manual chop tables from `USR1..3` to **`RAM1..4`** (`SLC_MAN_SLOTS = 7`). Each of the 32 slices now carries independent per-pad configuration:

- **Pitch (`-24..+24 st`)** — applied inside `slice_render()` on both ADPCM and `RAM1..4` PCM16 paths.
- **Gain (`0..127`, `100` = unity)** — level-balances weak ghost hits or booming kicks per chop.
- **Reverse (`0/1`)** — flip individual chops backwards without affecting neighbors.
- **Choke Group (`0..4`)** — assign overlapping vocal chops, rides, or 808 tails to the same group for clean de-clicked cutoffs.
- **TIME-LOCK** — zero-heap dual-grain Hann overlap-add pitch shifter preserves loop timing on `RAM1..4` when repitching chops.

### Lazy Chop Workflow
1. Load a break or vocal loop into `RAM1..4`.
2. Switch the Studio 4×4 RGB Pads to **`SLICE`** mode.
3. Enable **SAVE** (Lazy Chop arm), tap **Pad S1** to arm (`op 37 act 7, cmd=1`), then tap any other pad on the downbeats (`cmd=2`) to capture sorted chop markers live via lock-free double buffering.
4. Disable **SAVE** to trigger your chops with full `20..127` velocity dynamics.

`#50 GRNSM` also raises its host Signalsmith buffer (`GRN_W3_MAX_LEN = 262144`, ~5.94 s at 44.1 kHz) for longer bar captures.

---

## 2. Beatmaking: Note Repeat, Groove Templates & Simultaneous Ratchet + Nudge

- **Core BPM-Synced Note Repeat (`ul_note_repeat.h`, `op 37 act 4`):** Runs in the real-time audio block (`ul_nr_tick_block()`) locked to `song.g[G_BPM]` with `OFF`, `1/4`, `1/8`, `1/8T`, `1/16`, `1/16T`, `1/32`, `1/32T`, and `1/64` rates plus live velocity updates.
- **Named Groove Templates (`ul_groove_tpl.h`, `op 37 act 5`):** 8 non-destructive swing + 64-substep nudge templates: `STRAIGHT`, `MPC 54%`, `MPC 58%`, `MPC 62%`, `MPC 66%`, `DILLA`, `BOOMBAP`, and `TRAP BNC`.
- **Ratchet + Nudge Together:** `seq.c` now applies micro-timing nudge on ratcheted trap hi-hat steps simultaneously.
- **New Hip-Hop Kits, 808s, Vocal Tags & Step Patterns:**
  - `#10 DRUM`: `UK DRILL KIT`, `MEMPHIS PHONK KIT`
  - `#34 DRUM-X`: `NY DRILL SLIDE KIT`, `J-DILLA DUSTY KIT`
  - `#59 BS-MONO`: 6 new 808 / G-Funk glide bass presets (auto-configures `V_LEGATO` + `P_GLIDE`)
  - `#54 LYRIC-VOX`: `PRODUCER TAG`, `HYPE CHANT`, `RAP CHOP VOX`
  - Step Phrases: `BOOM-BAP 88`, `TRAP 140`, `UK DRILL 142`, `LO-FI 76`

---

## 3. Studio Pads & 8-Channel Mixer

- **4×4 RGB Pads (`PerformanceSurfaces.kt`):**
  - Full 8-track routing (`activePart.coerceIn(0, 7)`).
  - Ghost-note velocity range lowered from `56..127` to **`20..127`**.
  - New modes: **`SLICE`** (16 chops + Lazy Chop), **`16LVL`** (16 fixed velocities from `20` to `127`), and **`MUTE`** (8 track mutes + 8 scene launches).
- **8-Channel Mixer (`Mixer8ChDeckCard.kt`):**
  - Per-channel **`S` (Solo)**, **`PAN`** (`L/C/R`), and **`M` (Mute)**.
  - Compact **`MC BUS`** strip with **`MIC LIVE`**, **`HTUNE`**, **`THROW`**, and Master **`VINYL`** toggles.

---

## 4. Perform Effects, Master Vinyl Sim & Live MC Vocal Bus

- **SP-404 Perform Additions (`perform.c`, `op 37 act 10`):**
  - **`PF_DJFX`:** Rhythmic stutter looper with de-clicked edges.
  - **`PF_BRAKE`:** Turntable spin-down / spin-up power brake.
  - Fixed `perf_solo` mask and `pf.mg` initialization across all **8 tracks (`T1..T8`)**.
- **Master Vinyl Sim & Ducking (`fx_master_ul.c`, `op 37 act 9`):**
  - Toggleable wow/flutter + warm saturation + subtle dust/crackle (strictly bit-identical when OFF).
  - Configurable sidechain ducking release (`ul_duck_rel`) and per-track bypass bitmask (`ul_duck_bypass_mask`).
- **Live MC Vocal Bus (`ul_vocal_mc.h`, `op 37 act 8`):**
  - Continuous zero-note processing chain: `80 Hz HPF -> Noise Gate -> 6.5 kHz De-Esser -> Soft Comp -> optional #59 IT_HTUNE -> Dry + Delay/Reverb Throw send`.

---

## 5. Surgical Inharmonics & Dynamic Stick-Slip Friction

- **`#86 COLLIDE-NL` Topology `6: STK-SLP`:** Dynamic LuGre/Stribeck bristle friction model producing realistic rusty swings, unlubricated metal hinges, and creaking wooden joints across 5 new presets (`RUSTY SWING CREAK` through `OXIDIZED METAL JOINT`).
- **`#51 IT_INHARM`:** Fractional linear delay interpolation plus exact 4-stage allpass DC phase-delay subtraction eliminates pitch sag.
- **`#90 ADDITIVE-64`:** Continuous bipolar power-law `WARP` ($n^p, p \in [0.55, 2.0]$), real physical ratios on `BELL` (carillon minor 3rd), `METL` (Euler-Bernoulli/Bessel), `CHIM` (gamelan *ombak*), and `PRSM` (golden ratio), plus separate `dec_env[64]` so live modulation never re-energizes decayed partials.

# Tutorial 30 — FX Routing, DAHDSR + Poly LFO, Flagship ARP Pro & 72 Pattern Phrases (`59` Active Inserts / `60` Slots)

> **Updated:** `FrankenLucca Unleashed v5.39` · `FrankenLucca Studio 5.3.9` (`versionCode = 60`)  
> **Scope:** Portable C11 core (`ul_fx_route.h`, `ul_env_lfo_pro.h`, `ul_arp_v536.h`, `ul_v536_sysex.c`, `ul_seq_phrases.h`) + `STUDIO DECK` panels.

---

## 1. Per-Track FX Routing & 60 Insert Effects (`DECK › 5 · FX / BUS`)

Each track routes through 3 insert slots (`INS 1 / INS 2 / INS 3`, `0..59`) with 4 selectable topologies stored in `FXRT` project chunks (`ED_CRV op 94 sub 36`):

- **`SERIAL`:** `INS 1 → INS 2 → INS 3` (classic channel strip).
- **`PARALLEL`:** Parallel dry-wet blend across active inserts.
- **`M/S` (Mid/Side):** Independently processes center vs. stereo side energy.
- **`SPLIT` (LP/HP):** Frequency crossover (`80 Hz .. 6.4 kHz`) sending lows and highs through separate insert paths.

Global send-to-send routing (`CHO → DLY`, `DLY → REV`) feeds both the Q15 and float32 reverb buses identically, followed by Master Stereo Width (`0..127`, `64 = 100%`), a zero-cost-when-flat 3-band Master EQ (`120 Hz / 1.2 kHz / 7.5 kHz`, `±12 dB`), bass-mono, warm stage, compressor, and true-peak limiter.

### Highlighted Insert Architecture
- **`#45 SCMP` & `#56 NWDF`:** Zero-`NULL` `PE()` enum tables (`CLK`, `TRK 1..8`, `SUM` / `TWEED..FUZZ`), eliminating crash risk.
- **`#57 SHFDN`:** Upgraded to a true dual-grain Hann-windowed `+12 st` octave-up shimmer pitch shifter.
- **`#58 SPFRZ` & `#59 HTUNE`:** Full pool reset, 23-scale `ul_scale_mask_12()` lookup, 64-sample voiced crossfade, and `ins_desc()` labels through `#59`.

---

## 2. Universal DAHDSR + `BOUNCE` Curve, Polyphonic LFO & `SMAT 40` (`DECK › 4 · MOD / XYZ`)

- **ENV Pro (`ELPR` chunk, `op 94 sub 38`):** Adds per-track `Delay` (`0..127`), `Hold` (`0..127`), 5 curves (`LIN`, `EXP`, `LOG`, `S-CURVE`, **`BOUNCE`** decaying restitution parabola), `Vel → Atk`, and `Key → Dec` without changing `track_t` ABI.
- **Core LFO 1 / LFO 2 Pro (`op 94 sub 40`):** Adds `GLOBAL`/`POLY` per-voice phase, `One-Shot` trigger mode, `Delay`, and `Dotted` sync multipliers (`1/4D`, `1/8D`, `1/16D`).
- **Envelope Follower Pro:** Selectable source (`SELF`, `AUDIO-IN`, `TRK 1..8`) with Attack, Release, and Gain.
- **`SMAT 40` Extended (`SMX4` chunk, `op 94 sub 41`):** Full 40-slot backup bounds, per-slot `VIA`, `Key Lo/Hi`, 1-pole `Slew/Lag`, `ENV2` dependency tracking, and `ModMatrixOverlay` aligned 1:1 with firmware source/dest IDs.

---

## 3. Flagship ARP Pro, Poly Capture & 8 Snapshots (`DECK › 6 · SEQ / AI`)

- **Zero-Drift Timing & Swing:** Fixed even/odd swing polarity (`even +sw`, `odd -sw`), subtractive `arp_pos -= dur` accumulator, and micro-ratchets executed before gate-off so rolls remain audible below 50% gate.
- **Velocity & Sync (`ARPS` chunk, `op 94 sub 42`):** Retains played held-key velocities (`held_vel[16]`) with 6 contours (`PLAYED`, `FLAT`, `CRESC`, `DECR`, `ACC4`, `HUMAN`), `KEY / BEAT / BAR` clock sync, `Legato Gate >100%`, Octave Styles (`UP / DN / BI / BOUNCE`), extended rates (`1/4D`, `1/8D`, `1/16D`, `1/64`), and variable Euclidean `N=1..32` with rotation `0..31`.
- **Polyphonic `ARP → STEP` Capture:** Records up to 4-voice `AM_CHORD` events, rests, ties, and accents directly into the `1024`-step sequencer.
- **8 Hardware Snapshots:** Both the Studio `ARP PRO & 8 SNAPSHOTS` card and `4×4 RGB Pads` (`ARP` sub-mode) save/recall via collision-free **`ED_CRV op 94 sub 42`** (replacing legacy `CC 90`).

---

## 4. 72 Pattern Phrases Across 8 Genres (`ul_seq_phrases.h`)

The factory library expands from `16` to **`72` 100% original / traditional / PD phrases** (`32..128` steps, `~24 KiB` const ROM, `0 B` RAM) filterable by 8 genre chips in `DECK › 6 · SEQ / AI`:

1. `ELECTRO` · 2. `HIP-HOP` · 3. `FUNK-POP` · 4. `ROCK-MTL` · 5. `JAZZ-DUB` · 6. `LATIN` · 7. `WORLD` · 8. `CLASSIC`

Loading any phrase leaves the active engine, preset, FX, LFOs, envelopes, and `SMAT 40` untouched.

---

## 5. `#86 COLLIDE-NL` Loudness & Bass Parity

`#86 COLLIDE-NL` was re-balanced with `topo_gain = 4.40f` (keeping `STK-SLP` at `2.15f`) and surgical per-preset trims (`UL_TRIM_QDB[3105..3141]`): `AVG_LU = -15.14 LUFS`, `SPREAD = 3.25 dB`, `PRE_PK = 0.5998`, `SAT% = 0.00%`, `hot_pre = 0`, `hot_lu = 0`, `clip = 0`.

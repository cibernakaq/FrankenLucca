# Tutorial 29 — Flagship Sequencing, Polyrhythm, Canon & FL-PAT (Unified `SEQ` Architecture)

Welcome to the unified **Sequencing Architecture** (with native `SEQ > UTIL` via `OCT+`) shared identically across **FrankenLucca Unleashed** (`v5.54`, Core C11, DAW plugins, WebAssembly `/demo/`, Linux ARM64 SBC) and **FrankenLucca Studio** (`5.5.8`).

---

## 1. Unified Architecture & Global Transport

- **`FAM_SEQ` Page 1..2:** `STEP` and **`PATTERN`** (`LEN`, `DIV`, `SWING`, `GATE`) sit together at the front of `SEQ`. Duplicate `PHRASES` was removed from `SAVE`.
- **True Pause / Resume:** Pressing `PAUSE` freezes playhead, `ARP`, `Capture`, `Song Chain`, and `TAPE MOT` without wiping latched ARP chords, showing a clear **`PAUSED`** badge on both the `800×600` LCD and the persistent **DECK Global Transport Bar**.
- **Full 1024-Step Addressing:** `ED_CRV op 94 sub 30` gives Studio and Web Emu direct 10-bit access to steps `0..1023` (`PG 1..64`) with full 4-note chords, `1×..8×` ratchets, `1/64` microtiming, and `12` trigger conditions.

## 2. The 7 New Frontier Sequencing Modules (`seq_pro/`)

1. **Step Modifiers & Stochastic Chains (`op 94 sub 31`):**
   - Per-step modifiers: `JUMP`, `HOLD`, `SKIP`, `RESET`, `RECUR 4B` (4-bar bitmask), `INTERVAL ±12st`, `VEL RAMP`, and `OCT BOUNCE`.
   - **Stochastic Chains:** Link Step `A -> B` so firing Step A shifts Step B's probability or switches its pitch on the fly.
2. **Chord Conductor (`op 94 sub 32`):**
   - Global 1–64 bar chord lane with 18 chord qualities and 8 starter progressions (`NEO-SOUL`, `CITY POP`, `JAZZ 251`, `PHRYG MTL`, `LYDIAN`, `HUAYNO`, `LO-FI`, `BLUES 12`).
   - Harmonizes any subset of Tracks `T1..T8` non-destructively via `STRICT`, `NEAREST`, or `BASS_ROOT` voice leading.
3. **Canon 4-Playhead (`op 94 sub 33 sub 0..1`):**
   - Drive up to **4 simultaneous playheads** over the same pattern with independent speeds (`0.25×..2×`), directions (`FWD/REV/PING`), start offsets, and transpositions (`-24..+24 st`).
4. **True `M:N` Polyrhythm Clock (`op 94 sub 33 sub 2`):**
   - Bresenham rational ratios (`3:2`, `5:4`, `7:4`, `9:8`, `4:3`, up to `16:16`) layered directly on top of polymetric `P_SLEN`.
5. **Per-Note MPE Step Lanes (`op 94 sub 33 sub 3`):**
   - Sparse 1,024-record expression pool storing per-step Pitch Slide, Timbre (`CC 74`), and Pressure.
6. **`FL-PAT` Mini-Notation (`op 94 sub 34`):**
   - Type concise algorithmic strings directly into `SEQ STUDIO › GEN / FL-PAT`:
     - Euclidean drums: `"bd(3,8) sn(2,8,2)"`
     - Probabilities & repeats: `"hh*4 hh*2 hh*8 hh?0.6"`
     - Chords: `"(c4,eb4,g4) ~ (f4,ab4,c5) ~"`
   - Includes **12 one-tap musical recipes**.
7. **Portable C11 `AI SEQ` & Non-Destructive Groove Feel (`op 94 sub 35`):**
   - Deterministic symbolic generator (4 roles × 8 genres) now runs natively inside the portable C11 core on all platforms.
   - **Groove Feel** applies 12 non-destructive microtiming + velocity feel profiles (`STRAIGHT`, `BOOM-BAP`, `DILLA`, `MPC 58%`, `MPC 64%`, `TRAP BNC`, `NEO-SOUL`, `SAMBA`, `AFROBEAT`, `CITY POP`, `NU METAL`, `JAZZ SWG`) via a lock-free seqlock tensor ready for optional NPU acceleration with explicit **`[NPU LIVE]` / `[CPU FALLBACK]`** UI status.

## 3. Studio `SEQ STUDIO` Quick Guide

Open **`SEQ STUDIO`** from the persistent **DECK Global Transport Bar** to access all 5 unified tabs:
- **`STEP & P-LOCK`** — 1024-step synced pager, Step Modifiers, Stochastic Chains & MPE sliders.
- **`PIANO ROLL`** — Touch melodic grid, Chord Conductor strip & Canon 4-Playhead toggle.
- **`DRUM & GROOVE`** — 8-lane TR grid, Groove Feel selector, `M:N` Polyrhythm ratios & Note Repeat.
- **`SONG & MIDI`** — Unified Linear MIDI Player, MIDI Library Manager & 4×4 Scene Matrix.
- **`GEN / FL-PAT`** — Live `FL-PAT` compiler + 12 recipes, C11 `AI SEQ` & Pattern Spice/Dice (`op 59`).

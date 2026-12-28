# Tutorial 34c — Deep Engine Parity: 9-Drawbar B3, Subharmonics, Wave Sequencing, Slicing & Vector/Seeds

**Reading time:** ~7 minutes · **Level:** Intermediate → Advanced · **Surfaces:** Core `800×600` LCD & Studio `DECK`

Every major synthesis engine now exposes **full end-to-end editing** on both the Core `800×600` LCD and Studio **`DECK`**, backed by lossless `.f12` project persistence. Factory presets keep their exact original sound until you enable custom overrides.

---

## 1. `#7 TONEWHEEL` — 9 Individual Drawbars, C/V & Leslie Mic (`GR_B3_BARS`)

Factory presets stay bit-identical until you tap **`CUSTOM: ON`** (or drag any drawbar). Open **`EDIT → B3 BARS`** (Core LCD) or **`DECK` → `B3 BARS`** (`ED_CRV op 94 sub 67`, `.f12` **`B3CW`**):

- **9 real Hammond drawbars:** `16'`, `5⅓'`, `8'`, `4'`, `2⅔'`, `2'`, `1⅗'`, `1⅓'`, `1'` (levels `0..8`, draggable directly on the Core LCD bars).
- **`C/V` scanner override:** `AUTO`, `OFF`, `V1–V3`, `C1–C3`.
- **`LESLIE` mic distance:** `AUTO`, `CLOSE` (wide swish), `MID`, `FAR` (roomy soft treble).

---

## 2. `#75 SUBHARM` — 4 Independent Integer Dividers (`GR_SUBH_DIV`)

Open **`EDIT → SUBH DIV`** or **`DECK` → `SUBHARM`** (`op 94 sub 68`, `.f12` **`SHDV`**) to override the 16 fixed divider presets with **4 independent subharmonic ratios (`÷1 .. ÷16`)** and individual mix levels (`0..127%`)—ideal for Mixtur-Trautonium chords and Subharmonicon-style polyrhythms.

---

## 3. Hidden Deep Sequencers & Envelopes Unlocked

| Engine | Core LCD Page | `DECK` Drawer | Key Controls | `.f12` Chunk |
|---|---|---|---|---|
| **`#17 WSEQ`** | `WSEQ USR` | `WSEQ USR` | `USR1–USR4`, tempo `sync_div` (`1X..FREE`), `LEN 1..16`, per-step wave/semi/lvl/XF/dur (`op 94 sub 64`) | `WSEQ` |
| **`#13 SLICE`** | `SLICE PRO` | `SLICE PRO` | Per-slice `PITCH (-24..+24)`, `GAIN`, `REV`, `CHOKE (0..4)`, `TIME-LOCK`, `LAZY CHOP` arm/tap (`op 37 sub 6/7`) | `SLCF` |
| **`#57 SEEDS`** | `SEEDS PRO` | `SEEDS` | 4 custom waypoints (`WP1–WP4`), `TRAJ` (`ONCE/LOOP/PING`), `ENV` (`CLOUD/PLUCK/SWELL/SPARK`), `DECAY`, `SPREAD` (`op 94 sub 65`) | `SEED` |
| **`#22 VECTOR`** | `VEC ENV` | `VEC ENV` | Always-on 4-stage XY envelope (`ONCE/LOOP/PING`), per-stage `X/Y (-64..+63)` and duration `10..4000 ms` (`op 94 sub 66`) | `VEC4` |

---

## 4. Eight Additional Native `800×600` LCD Parity Pages

Switch to any of these engines on the Core LCD to edit parameters previously available only via Studio drawers:

- **`SURGE SCN`** (`#53 SURGE`) — Dual-Scene A/B mode (`SNGL/DUAL/KSPL/CSPL`), split key, A↔B mix, Scene B cutoff.
- **`VOX SATB`** (`#52 VOX PRO`) — `SOLO / SATB / SATB8`, register, articulation, and physiological humanize.
- **`MODX BAY`** (`#88 MODULAR-X`) — 16-cord patchbay (`CORD`, `SRC`, `DST`, `AMT -100..+100`).
- **`FAUNA EXT`** (`#62 FAUNA+`) — `BRTH/F`, `RATTLE`, `TRACT`, and `WIDE` Bio-Lab controls.
- **`VTL WARPB`** (`#61 VITALIS`) — Dual-Warp B mode, amount, cubic smoothing, and `A>B / B>A` chain order.
- **`MRD TRAJ`** (`#96 MORPHO-RD`) — Impact depth, trajectory (`EVOLV/PING/SINE/MAN`), manual position, and reset.
- **`J106 PRO`** (`#26 J-106`) — Chorus (`OFF/I/II/I+II`), VCA (`ENV/GATE`), VCF polarity (`POS/INV`), LFO delay.
- **`GTR ARTIC`** (`#51/#37/#95`) — Technique (`ALT..DEAD`), pick position, depth, and Latch/AT/MW/Keyswitch flags.

---

## Try This Right Now

1. Load **`#7 TONEWHEEL`**, open **`DECK` → `B3 BARS`**, dial **`888000000`** (`16'`, `5⅓'`, `8'` at `8`), set **`C/V = C3`** and **`LESLIE = CLOSE`**, and play a classic jazz-blues stab.
2. Switch to **`#75 SUBHARM`**, open **`SUBH DIV`**, turn **`CUSTOM: ON`**, and set `÷N` to **`2, 3, 5, 7`** for a shimmering Just-Intonation undertone stack.
3. Open **`#13 SLICE` → `SLICE PRO`**, enable **`TLOCK: ON`**, drop Slice 1 by `-5 st` and reverse Slice 3 (`REV: ON`), then save the project—every custom setting recalls cleanly from `.f12`.

---

[← Tutorial 34b](34b_wavescan_hyper8_vitalis_and_additive512.md) | [Tutorials Hub](00a_workstation_fundamentals_signal_flow.md) | [Tutorial 34d →](34d_mosaic_perceptual_npu_forge_v2_and_hoa2_daw.md)

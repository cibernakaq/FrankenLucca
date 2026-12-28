# Tutorial 35c — Live Modulation Rings, `Tap-to-Map` & Touch `MSEG`

> **Prev:** [35b — Global Voice `FLAVOUR` & Per-Note Locks](35b_voice_flavour_and_per_note_locks.md) | **Hub:** [MANUAL.md](../MANUAL.md)

Modern software flagships like Pigments 6 and Serum 2 make complex modulation readable at a glance. **`FrankenLucca Studio 5.5.0`** pairs the portable C core's live telemetry with three tactile `DECK` tools.

---

## 1. Live Modulation Rings (`ED_CRV op 112 sub 12`)

- Query **`GET_MOD_RINGS`** (`[112, 12, trk]`) to read 16 signed 7-bit modulation deltas (`64 = neutral`) covering **`E0..E7`**, **`CUT`**, **`RES`**, **`SHP`**, **`PIT`**, **`ATK`**, **`DEC`**, **`LVL`**, and **`PAN`**.
- `DeckHardwareKnob` renders a real-time glowing cyan arc from the knob's base position to its effective modulated value directly inside `DrawScope` (zero Compose recomposition overhead!).

---

## 2. Two-Tap **`TAP-TO-MAP`** (`SMAT 40`)

Inside **`DECK > MOD`**, the **`TAP-TO-MAP (SMAT 40)`** bar removes menu diving:
1. Tap a modulation source chip (**`LFO1`**, **`LFO2`**, **`ENV2`**, **`MSEG`**, **`VEL`**, **`AT`**, **`MOD`**).
2. Tap any destination chip (**`CUT`**, **`RES`**, **`SHP`**, **`PIT`**, **`PAN`**, **`AMP`**, **`E1`**, **`E2`**).
3. Studio automatically claims the first free slot in **`SMAT 40`** at **`+45%`** depth and confirms the assigned slot (`M1..M40`).

---

## 3. Interactive 8-Point Touch **`MSEG`** Canvas

Inside **`DECK > MOD`**, **`MSEG 8-POINT TOUCH CANVAS`** lets you draw evolving multi-segment envelopes directly with one finger:
- Choose mode: **`OFF`**, **`1-SHOT`**, **`LOOP`**, or **`PING`** (ping-pong).
- Drag any of the **8 nodes** vertically to set level (`-100..+100`).
- Adjust **`CURVE P1..P8`** below the canvas to bend each segment from exponential to logarithmic.
- Every drag streams live to the Core via `ED_CRV op 94 sub 41`.

> **Prev:** [35b — Global Voice `FLAVOUR` & Per-Note Locks](35b_voice_flavour_and_per_note_locks.md) | **Hub:** [MANUAL.md](../MANUAL.md)

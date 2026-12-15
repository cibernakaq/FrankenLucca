# Tutorial 23a — `#85 TAPE-TRON`: Dual-Bank Virtual Analog Tape Replay & Mechanical Flutter

Prev: [22c — Mythical Hybrids & Bio-Lab](22c-fauna-mythical-hybrids-biolab.md) | [Manual Hub](../MANUAL.md) | Next: [23b — COLLIDE-NL Nonlinear Physics](23b-collide-nl-nonlinear-physics.md)

**Learning Goal:** Sculpt authentic Mellotron/Chamberlin-style electro-mechanical tape voices using **`#85 TAPE-TRON`**, crossfade two independent multi-head tape strips, dial in capstan wow/flutter, tape hiss, and saturation, and choose between `8S STOP` mechanical run-out or seamless `LOOP` playback across **`32` factory presets**.

![#85 TAPE-TRON EDIT 1](../images/fw_tapetron.png)

> **Try this right now (Authentic 8-Second Tape Run-Out vs. Endless Pad):**
> 1. Load **`#85 TAPE-TRON`** and select preset **`0: 3-VIOLINS`**. Hold a slow triad with `STRIP = 8S STOP`: just like classic `M400` hardware tape strips, the bow texture breathes organically and stops cleanly when the 8-second strip hits the pinch roller.
> 2. Switch **`STRIP` (`K8`)** to `LOOP` or `8S FADE`, then slowly raise **`A/B MIX` (`K3`)** to blend `TAPE A` (`3-VIOLINS`) into `TAPE B` (`8-VOX CHOIR` or `MKII FLUTE`).
> 3. Turn **`WOW/FLT` (`K5`)** to `38` and **`HISS/SAT` (`K6`)** to `30` to add subtle dual-capstan pitch drift and warm oxide tape saturation.

---

## 1. Signal Architecture

```text
  Note Trigger ─▶ Strip Transport FSM (LOOP | 8S STOP | 8S FADE)
                     │
         ┌───────────┴───────────┐
         ▼                       ▼
   Bank TAPE A (0..9)      Bank TAPE B (0..9)    ──▶ A/B MIX Crossfader
         └───────────┬───────────┘
                     ▼
        Pinch-Roller Attack Chiff (MECH/CHF) + Dual-LFO Capstan WOW/FLT
                     │
                     ▼
        Oxide Saturation & Tape Hiss (HISS/SAT) ─▶ Warm Head Filter (TONE) ─▶ Stereo Out
```

`#85 TAPE-TRON` synthesizes clean multi-head analog tape strips in real time in `float32`, eliminating heavy samplepacks while preserving mechanical transport physics, bow scrape, breath chiff, and per-voice flutter decorrelation.

---

## 2. Ten Multi-Head Tape Strips & Three Transport Modes

| Parameter | Option Values / Range | Timbral Role |
| --- | --- | --- |
| **`TAPE A`** / **`TAPE B`** (`0..9`) | `3-VIOLINS`, `MKII FLUTE`, `M400 CELLO`, `8-VOX CHOIR`, `BOYS CHOIR`, `MKII BRASS`, `COMB STRINGS`, `VIBES/CELEST`, `CHAMBER REED`, `MANDOLIN/GTR` | Selects any two tape banks to layer or morph continuously across the keyboard. |
| **`STRIP`** (`0..2`) | `LOOP`, `8S STOP`, `8S FADE` | `LOOP` crossfades endlessly for pads; `8S STOP` reproduces authentic tape end-stop; `8S FADE` tapers gracefully at the roller limit. |

---

## 3. Panel Controls (`TAPE` & `MECH` Pages)

| Page | Knob | Parameter | Sound-Design Role |
| --- | --- | --- | --- |
| **`TAPE`** | `K1` | **`TAPE A`** (`0..9`) | Primary tape bank source strip. |
| **`TAPE`** | `K2` | **`TAPE B`** (`0..9`) | Secondary tape bank for octave/timbre layering. |
| **`TAPE`** | `K3` | **`A/B MIX`** (`0..127`) | Crossfade balance (`0` = pure `TAPE A`, `64` = 50/50 duet, `127` = pure `TAPE B`). |
| **`TAPE`** | `K4` | **`TONE`** (`0..127`) | Warm magnetic playback head roll-off (`80–105` bright tape; `40–65` dark vintage). |
| **`MECH`** | `K5` | **`WOW/FLT`** (`0..127`) | Combined slow capstan speed drift (`wow`) and fast tension ripple (`flutter`). |
| **`MECH`** | `K6` | **`HISS/SAT`** (`0..127`) | Magnetic hysteresis saturation plus pre-head oxide hiss floor. |
| **`MECH`** | `K7` | **`MECH/CHF`** (`0..127`) | Key-down pinch-roller mechanical thump and tape-head contact transient. |
| **`MECH`** | `K8` | **`STRIP`** (`LOOP/8S STOP/8S FADE`) | Tape transport behavior per note. |

---

## 4. Three Curated Sound-Design Recipes

| Preset Reference | `TAPE A` + `TAPE B` | Key `MECH` Settings | Musical Result |
| --- | --- | --- | --- |
| **`1: STRAWBERRY FLUTE`** | `MKII FLUTE` + `COMB STRINGS` (`A/B MIX = 14`) | `WOW/FLT = 36`, `MECH/CHF = 42`, `8S STOP` | Classic 1967 psychedelic woodwind lead with subtle mechanical head transient. |
| **`2: WATCHER CHOIR`** | `8-VOX CHOIR` + `3-VIOLINS` (`A/B MIX = 26`) | `TONE = 78`, `WOW/FLT = 28`, `LOOP` | Dense prog-rock choral wash with slow stereo shimmer (`MOD -> WOW/FLT`). |
| **`31: SYMPHONIC TAPE`** | `COMB STRINGS` + `MKII BRASS` (`A/B MIX = 58`) | `TONE = 92`, `HISS/SAT = 34`, `LOOP` | Full studio string/brass ensemble with analog tape glue for ambient chords. |

**Next:** [23b — `COLLIDE-NL` Nonlinear Physics](23b-collide-nl-nonlinear-physics.md) — Excite colliding plates, rattling strings, and cross-track sidechain percussion.

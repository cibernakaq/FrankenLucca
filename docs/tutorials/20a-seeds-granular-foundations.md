# Tutorial 20a — `SEEDS` Foundations: Particle Cloud Architecture, Scatter & Stereo Spread

Prev: [19d — `HYPER8` Flagship Patches](19d-hyper8-flagship-presets.md) | [Manual Hub](../MANUAL.md) | Next: [20b — Formant, Pitch & Texture](20b-seeds-formant-pitch-texture.md)

**Learning Goal:** Master `SEEDS`'s 4-seed waypoint architecture (`S0..S3` across `A → B → C → D`), sculpt harmonic scatter and stereo grain spread, and balance the `DUST` particle exciter with the `2×` oversampled `ZDF SVF`.

**`#57 SEEDS`** is a **16-voice polyphonic Waypoint Sub-Oscillator & Particle Texture synthesizer** running at **`2×` oversampling (`88.2 kHz`)** in `float32`. Each voice animates four antialiased sub-oscillators ("seeds" `S0..S3`) through four morphable harmonic waypoints (`A → B → C → D`) paired with a resonant stereo `DUST` particle stage.

> **Try this right now (Sweep `MORPH`, `SCATTR` & `DUST`):**
> 1. Select **`#57 SEEDS`** using **`< ENG | ENGINE | ENG >`** and load **`0: MORP PAD`**.
> 2. Hold a sustained chord and sweep **`MORPH` (`K1`)** from `0` to `127` to travel smoothly across all four harmonic waypoints (`A → B → C → D`).
> 3. Switch to **`5: DUST ATM`**, raise **`SCATTR` (`K3`)** and **`DUST` (`K4`)**, and hear stereo micro-impulses and detuned seed partials bloom across the stereo stage.

---

## 1. Per-Voice 4-Seed & Waypoint Architecture (`S0..S3`)

Every voice in `SEEDS` executes four phase-staggered seed oscillators (`S0..S3`), a probabilistic `DUST` particle resonator, and a nonlinear-damped `2×` ZDF SVF before `ADAA2` `tanh` protection and `HIIR` halfband decimation:

```text
4 Seed Sub-Oscillators (S0..S3 · SINE / TRI / SSAW / HARM · Waypoints A→B→C→D)
   │  ├── TOPO: ADD | RM | FM | HYBRD
   │  ├── SCATTR: Per-Seed Detune + Ratio Drift + Phase Stagger
   ▼
DUST Micro-Impulse Resonator (Stereo L/R Sparkle) + DC-Blocked FEEDB Loop
   │
   ▼
2× Oversampled Key-Tracked ZDF SVF (TONE / RES) + Stereo Side-SVF (SEED_PAN)
   │
   ▼
RMS-Stabilized AGC + ADAA2 tanh + HIIR Decimation ──▶ Track FX (TWIN FLT · MI FX · Sends)
```

- **Zero Aliasing & Clean Headroom:** Triangle waves use `PolyBLAMP`, supersaw blends use `PolyBLEP`, harmonic stacks taper upper partials near Nyquist, and an internal RMS-tracking AGC keeps levels consistent across all `24` built-in presets.

---

## 2. All `8` Core `EDIT 1` & `EDIT 2` Controls

| Page | Knob | Control | Range / Options | Sound-Design Role |
| --- | --- | --- | --- | --- |
| **`EDIT 1`** | `K1` | **`MORPH`** | `0..127` | Scans smoothly across Waypoints `A → B → C → D` (interpolates ratios, amplitudes, mod depth, and color). |
| **`EDIT 1`** | `K2` | **`TOPO`** | `ADD`, `RM`, `FM`, `HYBRD` | Chooses how `S0..S3` interact (additive, ring-mod pairs, FM cascade, or sync+FM+RM hybrid). |
| **`EDIT 1`** | `K3` | **`SCATTR`** | `0..127` | Applies asymmetric detune cents + partial ratio spread across `S0..S3`, staggers phases, and widens stereo spread. |
| **`EDIT 1`** | `K4` | **`DUST`** | `0..127` | Generates stereo micro-impulses and air noise filtered through a pitched SVF sparkle resonator. |
| **`EDIT 2`** | `K5` | **`TONE`** | `0..127` | Key-tracked ZDF SVF lowpass cutoff (`38 Hz` base tracking note pitch). |
| **`EDIT 2`** | `K6` | **`RES`** | `0..127` | Nonlinear-damped SVF resonance + subtle upper-harmonic color presence. |
| **`EDIT 2`** | `K7` | **`FEEDB`** | `0..127` | DC-blocked, `tanh`-saturated cross-seed feedback (`fb_z`) adding wavefold edge or metallic density. |
| **`EDIT 2`** | `K8` | **`WAVE`** | `SINE`, `TRI`, `SSAW`, `HARM` | Antialiased waveform across all 4 seeds (`HARM` sums fundamental + 2nd + 3rd harmonics). |

---

## 3. Pitch Scatter, Stereo Spread & Seed Articulation

- **Harmonic Seeding & Scatter (`SCATTR`):**
  - At `SCATTR = 0`, `S0..S3` lock strictly to each waypoint's harmonic ratios (`0.5×`, `1×`, `1.5×`, `2×`, `3×`, `5×`, `7×`, etc.).
  - Raising `SCATTR` adds asymmetric cents detune (`-0.25`, `+0.55`, `-0.95`, `+1.30` × `28 ct`), fractional ratio spread (`+0.7%`, `-1.0%`, `+1.5%`), and staggered note-on phase offsets (`0.13 + 0.19 × scatter`) so single notes bloom like a multi-voice cluster.
- **True Stereo Grain Spread:**
  - Seeds `S0..S3` pan across fixed stereo offsets (`-0.68`, `+0.36`, `-0.36`, `+0.68`) summed through a dedicated side-channel ZDF SVF (`stereo_spread` scaled by `SCATTR` and `DUST`).
  - Meanwhile, `DUST` particle impulses alternate randomly (`±0.85` L/R) for wide binaural sparkle without washing out mono compatibility.
- **Per-Seed Contour & Waypoint Trajectories:**
  - Internally, `SEEDS` supports four per-seed articulation behaviors (**`CLOUD`** sustained shimmer, **`PLUCK`** staggered per-seed decay, **`SWELL`** cascading bloom across `S0..S3`, and **`SPARK`** `DUST`-retriggered particle grains) plus editable `A/B/C/D` trajectories (`ONCE`, `LOOP`, `PING-PONG`, `20..4000 ms`).

---

## 4. Selecting the Right `WAVE` Base for Your Cloud

| `WAVE` | Harmonic Density | Best Pairing |
| --- | --- | --- |
| **`SINE`** | Pure fundamental | Clean glassy chimes, sub beds, and transparent FM cascades without intermodulation mud. |
| **`TRI`** | Gentle odd partials | Warm wooden mallets, soft string pads, and mellow electric-piano keys. |
| **`SSAW`** | Rich saw + sine anchor | Lush supersaw pads, aggressive acid leads, and thick growl basses. |
| **`HARM`** | 1st + 2nd + 3rd stack | Choir reeds, cosmic bells, and dense particle clouds rich enough to filter heavily with `TONE`. |

---

## 5. Quick Starting Drill: From Static Pad to Living Cloud

1. Load **`0: MORP PAD`** (`TOPO = ADD`, `WAVE = SINE`) and play a slow C minor 9th chord.
2. Raise **`SCATTR` (`K3`)** from `42` to `68` to hear the four seeds spread wider in stereo pitch and phase.
3. Slowly increase **`DUST` (`K4`)** from `18` to `55` to introduce stereo sparkle particles on top of the sustained cloud, then trim **`TONE` (`K5`)** around `82` so the top end stays silky.

---

Prev: [19d — `HYPER8` Flagship Patches](19d-hyper8-flagship-presets.md) | [Manual Hub](../MANUAL.md) | Next: [20b — Formant, Pitch & Texture](20b-seeds-formant-pitch-texture.md)

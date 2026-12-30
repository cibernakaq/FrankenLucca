# Tutorial 23b — `#86 COLLIDE-NL`: Nonlinear Multi-Body Collisions & Sidechain Physics

Prev: [23a — TAPE-TRON Tape Replay](23a-tapetron-analog-tape-replay.md) | [Manual Hub](../MANUAL.md) | Next: [23c — SWARM-3D Binaural Spatial](23c-swarm3d-binaural-spatial.md)

**Learning Goal:** Master **`#86 COLLIDE-NL`**, explore its **`7`** physically coupled resonator topologies (including `STK-SLP` stick-slip friction), shape Duffing spring tension and nonlinear impact chatter, and inject live audio from another synth track via **`SC EXCITE`** across **`37` factory presets**.

![#86 COLLIDE-NL EDIT 1](../images/fw_collide_nl.png)

> **Try this right now (From Crisp Gamelan to Rattling Tectonic Metal):**
> 1. Load **`#86 COLLIDE-NL`** with preset **`0: GAMELAN COLLIDE`** (`PLT-BAR`). Play rapid minor thirds to hear crisp metallic overtones coupled between a vibrating plate and an elastic bar.
> 2. Switch to preset **`3: TAKO SPRING`** (`CHN-SPR`) and slowly raise **`NL SPRING` (`K4`)** from `40` to `105`: pitch bends organically on high-velocity hits (`Duffing` cubic hardening) and blooms into rich inharmonic partials.
> 3. Load preset **`30: COLLISION PAD SC`** or raise **`SC EXCITE` (`K7`)** above `45` while playing a drum groove on another track (`T1..T8`) so external rhythm hits physically vibrate the virtual plate!

---

## 1. Coupled Collision Signal Path

```text
  Strike Impulse + Continuous Bow/Wind + Live Sidechain Bus (SC EXCITE)
                    │
                    ▼
     Body A Resonator (Modal Plate / Membrane / Wire Matrix)
           │                          ▲
           ▼  Nonlinear Spring &      │ Feedback Contact Force
           │  Rectified Impact Gap    │ (COLLISION + NL SPRING)
           ▼                          │
     Body B Resonator (Secondary Bar / Hull / Chime) ──▶ STEREO W Out
```

Unlike linear modal banks, `#86 COLLIDE-NL` models **unilateral physical impacts**: when Body A's displacement exceeds the gap threshold against Body B, the two resonators bounce off each other (`COLLISION`), transferring bursts of high-frequency energy with realistic pitch-dependent stiffness (`STIFFNESS`) and hardening spring tension (`NL SPRING`).

---

## 2. Topologies & Panel Controls (`COLLIDE` & `PHYSICS`)

Seven physical coupling geometries define how resonators interact:
- **`PLT-BAR`** (Plate to Suspended Bar): Tuned bells, gamelan, and stiff industrial chimes.
- **`TWN-PLT`** (Twin Plates): Wide metallic thunder sheets, gongs, and layered cymbals.
- **`RAT-STR`** (Rattling String): Sitar jawari bridge buzz, preparation rattles, and snapping wires.
- **`ABY-HUL`** (Abyssal Hull): Heavy low-mass sub-oceanic bulkheads, pressure creaks, and tectonic swells.
- **`TEC-BEM`** (Tectonic Beam): Massive architectural beams and granite monolith resonances.
- **`CHN-SPR`** (Chain & Spring): Bouncing spring tanks, coiled wires, and dark mechanical percussion.
- **`STK-SLP`** (Stick-Slip Friction): Dynamic LuGre/Stribeck bristle friction for rusty hinges, creaking joints, and strained mechanical groans.

| Page | Knob | Parameter | Sound-Design Role |
| --- | --- | --- | --- |
| **`COLLIDE`** | `K1` | **`TOPOLOGY`** (`0..6`) | Selects one of the 7 coupled multi-body mechanical systems. |
| **`COLLIDE`** | `K2` | **`MASS`** (`0..127`) | Inertia of Body B relative to Body A (low = nimble rattle; high = booming sub mass). |
| **`COLLIDE`** | `K3` | **`STIFFNESS`** (`0..127`) | Material dispersion pushing upper partials higher in pitch. |
| **`COLLIDE`** | `K4` | **`NL SPRING`** (`0..127`) | Cubic Duffing spring nonlinearity creating velocity-sensitive pitch glide and shimmer. |
| **`PHYSICS`** | `K5` | **`COLLISION`** (`0..127`) | Contact bounce intensity; drives crisp buzzes, chatter, and metallic bursts. |
| **`PHYSICS`** | `K6` | **`DAMPING`** (`0..127`) | Internal friction (`10–30` long ringing sustain; `70–110` damped wood/drum muting). |
| **`PHYSICS`** | `K7` | **`SC EXCITE`** (`0..127`) | Sidechain audio injection level from active tracks (`ul_trk_sc_ring`) or live audio input. |
| **`PHYSICS`** | `K8` | **`STEREO W`** (`0..127`) | Left/right separation of Body A vs. Body B modal outputs. |

---

## 3. Three Practical Sound-Design Recipes

| Target Sound | Preset Base | Key Dial Tweaks | Performance Tip |
| --- | --- | --- | --- |
| **Prepared Marimba** | **`1: DUFFING MARIMBA`** | `PLT-BAR`, `MASS=34`, `DAMPING=58`, `NL SPRING=48` | Velocity modulates mallet force into `NL SPRING` for expressive pitch bark. |
| **Abyssal Submarine Hull** | **`29: SONAR HULL PING`** | `ABY-HUL`, `MASS=108`, `COLLISION=54`, `DAMPING=18` | Play C1–G2 with Long Hall reverb for colossal structural sonar creaks. |
| **Sidechain Percussion Plate** | **`30: COLLISION PAD SC`** | `TWN-PLT`, `SC EXCITE=96`, `COLLISION=72` | Hold a silent chord on `COLLIDE-NL` while running a drumbeat on `T8 DRUM`. |

**Next:** [23c — `SWARM-3D` Binaural Spatial Swarm](23c-swarm3d-binaural-spatial.md) — Fly `24` independent particles around a virtual binaural head with Doppler and air absorption.

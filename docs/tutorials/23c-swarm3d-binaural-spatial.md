# Tutorial 23c — `#87 SWARM-3D`: Binaural HRTF Spherical Swarms & Spatial Atmospheres

Prev: [23b — COLLIDE-NL Nonlinear Physics](23b-collide-nl-nonlinear-physics.md) | [Manual Hub](../MANUAL.md) | Next: [24a — RAVE-AI v2 & PHASE-VOC v2 Sidechain](24a-rave-ai-phase-voc-sidechain.md)

**Learning Goal:** Sculpt enveloping three-dimensional binaural swarms using **`#87 SWARM-3D`**, moving virtual listener coordinates around `24` concurrent spatial particles with physical Doppler shift, atmospheric air absorption, and natural/cosmic presets.

> **Try this right now (Headphone Spatial Test):**
> 1. Put on headphones, select **`#87 SWARM-3D`**, and load **`3: ORBITING CHOIR 3D`** or **`32: 3D THUNDERCELL`**.
> 2. Slowly sweep **`MIC MOVE` (`K7` on `EDIT 2`)** and raise **`STEREO 3D` (`K8`)** while holding a triad: individual particles fly behind, above, and across your head with smooth ITD/ILD localization.

![Engine #87 SWARM-3D 800x600 UI](../images/fw_swarm3d.png)

---

## 1. Signal Architecture (`24`-Particle Spatial Pool & Binaural Renderer)

```text
  8-Voice Polyphony ─▶ 24 Concurrent 3D Particles (1..8v smooth handoff)
                             │
                             ▼
     6 3D Trajectories (ORBIT · VORTEX · FLOCK · FLY-THRU · ABYSSAL · RAIN 3D)
                             │
                             ▼
     Movable Virtual Mic ─▶ Radial Doppler ─▶ Distance Roll-Off + Air LPF ─▶ ILD + Head-Shadow + Hermite ITD (±0.65 ms)
```

- **Zero-Click Dynamic Pool:** Plays `24` simultaneous particles on a single held note, `6` particles per note on a 4-note chord, and `3` per note at `8`-voice polyphony with smooth crossfade handoffs.
- **Physical Propagation:** Radial velocity relative to the movable listener drives `DOPPLER` pitch shift (`0.72×..1.38×`), while distance drives `AIR ABS` TPT low-pass damping, contralateral head-shadow filtering, and 4-point Hermite fractional ITD delays (`±28.7` samples at `44.1 kHz`).
- **Speaker Compatibility:** Lower **`STEREO 3D` (`K8`)** (or engage Mono master) when auditioning on single-speaker wedges so binaural delays collapse cleanly without phase cancellation.

---

## 2. Core Controls (`EDIT 1` & `EDIT 2`)

| Page | Knob | Parameter | Spatial Sound Design Role |
| :--- | :---: | :--- | :--- |
| **`EDIT 1`** | `K1` | `MOTION` | Selects 1 of `6` trajectories: `ORBIT`, `VORTEX`, `FLOCK`, `FLY-THRU`, `ABYSSAL`, `RAIN 3D` |
| **`EDIT 1`** | `K2` | `TIMBRE` | Selects 1 of `6` Nyquist-safe particle generators: `SUB MASS`, `VOX FORM`, `METAL FM`, `FLUID DRP`, `CHITIN`, `CHOIR CLD` |
| **`EDIT 1`** | `K3` | `DENSITY` | Controls active swarm spread, cloud thickness & harmonic fill |
| **`EDIT 1`** | `K4` | `SCALE` | Expands physical orbit radius and angular swirl velocity |
| **`EDIT 2`** | `K5` | `DOPPLER` | Scales relativistic radial frequency shift during fast pass-bys |
| **`EDIT 2`** | `K6` | `AIR ABS` | Attenuates distant particles via high-frequency atmospheric damping |
| **`EDIT 2`** | `K7` | `MIC MOVE` | Moves virtual listener position & yaw angle inside the swarm sphere |
| **`EDIT 2`** | `K8` | `STEREO 3D` | Controls binaural ILD + ITD head-related width (`0` = mono center) |

---

## 3. Curated Presets Across Cosmic, Synth & Natural Phenomena (`40` Presets)

- **Cosmic & Colossal Entities (`0..11`):** **`0: COSMIC:DEITY SCALE`**, **`1: COSMIC:LEVIATHAN 3D`**, **`2: COSMIC:VOID VORTEX`**, and **`9: KRAKEN TRENCH BASS`** combine `ABYSSAL` thermal convection and wide orbital scales for massive subterranean pressure.
- **Vocal, Pluck, Lead & Chord Swarms (`12..31`):** Includes **`12: ANGELIC HEADSPACE`**, **`17: CELESTIAL CHIME 3D`**, **`23: LOCUST PLUCK 3D`**, and **`28: 3D CLOUD CHORDS`**.
- **Natural & Atmospheric Phenomena (`32..39`):** **`32: 3D THUNDERCELL`**, **`33: 3D BLIZZARD SWIRL`**, **`34: 3D WATERFALL CAVE`**, **`35: 3D AURORA CURTAIN`**, **`36: 3D DUST STORM`**, **`37: 3D OCEAN DEPTHS`**, **`38: 3D METEOR SHOWER`**, and **`39: 3D RAINFOREST CANOPY`**. For discrete `FOA`/`HOA2` Ambisonics and `VBAP` DAW bus routing, see [Tutorial 33c](33c_spatial_foa_vbap_and_daw_bus.md).

---

## 4. Three Progressive Recipes

1. **Simple (`30-Second Swirling Choir`):** Load **`3: ORBITING CHOIR 3D`**, switch `MOTION` (`K1`) between `ORBIT` and `FLOCK`, and map **`AFTERTOUCH` -> `SCALE` (`SMAT 40`)** so pressing keys accelerates the vocal vortex around your ears.
2. **Moderate (`Fly-By Blizzard Wind`):** Load **`33: 3D BLIZZARD SWIRL`**, set `DOPPLER` (`K5`) to `96+` and `AIR ABS` (`K6`) around `54`, then assign a slow `PERLIN` LFO (`0.08 Hz`) to `MIC MOVE` (`K7`) so gusts shift perspective unpredictably.
3. **Complex (`Abyssal Giant + Texture Stack`):** Layer Track `T1` (`#87 SWARM-3D`, **`37: 3D OCEAN DEPTHS`**) with Track `T2` (`#73 TEXTURA`) and route `FX > DLY` + **`CLOUD` Reverb** for endless sub-surface dimensionality.

---

**Prev:** [23b — `COLLIDE-NL` Nonlinear Physics](23b-collide-nl-nonlinear-physics.md) | **Next:** [24a — `RAVE-AI v2` & `PHASE-VOC v2` Sidechain](24a-rave-ai-phase-voc-sidechain.md)

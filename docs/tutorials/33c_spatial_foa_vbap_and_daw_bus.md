# Spatial Audio: `FOA` / `VBAP`, `FDN8` Ambisonic Reverb & DAW Bus

> **Prev:** [33b — `NPU Studio Forge` Offline AI Packs](33b_npu_studio_forge_offline_ai_packs.md) | **Hub:** [MANUAL.md](../MANUAL.md) | **Next →** [00a — Workstation Fundamentals](00a_workstation_fundamentals_signal_flow.md)

Move beyond simple left-right panning: **`FX > SPATIAL`** turns any track into a 3D positioned sound source using **First-Order Ambisonics (`ACN/SN3D` + MagLS)** or equal-power **`VBAP`**, feeds a live **4-channel `ul_foa_bus`**, and projects **`FDN8` reverb tails** into full 360° diffuse space.

---

## 1. Choosing a Spatial Mode (`FX > SPATIAL`)

Open **`FX` → `SPATIAL`** (`GR_SPATIAL`) on any track to inspect the **360° polar radar** and **ACN/SN3D `W/Y/Z/X` energy bars**:

| Mode | Signal Path | Best For |
| :--- | :--- | :--- |
| **`STD`** | Classic stereo pan (`ul_pan_q12`) | Punchy mono basses, center leads, minimal CPU |
| **`FOA`** | **First-Order Ambisonics (`ACN/SN3D`)** → **MagLS** binaural stereo (or native 4-ch DAW bus) | Headphones, immersive ambient beds, 3D DAW mixing |
| **`VBAP`** | Equal-power **2D/3D Vector Base Amplitude Panning** (`Σ gᵢ² = 1.0`) | Wide speaker/stage panning with constant loudness |

Use **`AZIM`** (azimuth angle around the head/room), **`ELEV`** (elevation tilt), and watch **`FOA W`** to verify live omnidirectional energy on the active bus.

---

## 2. Live Modulation with `SMAT 40` (`SPATAZ`)

You can animate a track's azimuth continuously at audio/block rate without touching the radar:

1. Open **`LFO` → `MOD 40`**.
2. Choose any source (`LFO1`, **`PATHX`**, **`LORENZ`**, or **`CC 1`** Mod Wheel).
3. Select destination **`SPATAZ` (`116`)**.
4. Dial depth (`+30%` for gentle stereo sway, `+100%` for full 360° orbits).

---

## 3. How `FDN8` Projects Reverb Into Ambisonic Space

When **`FDN8`** reverb runs alongside `FOA` sources, its 8 mutually decorrelated delay-line taps (`y[0..7]`) are projected directly onto the 4 **ACN/SN3D** channels inside `reverb_alt.c` using an orthogonal **Walsh-Hadamard 8→4 matrix** scaled by `1/√8 ≈ 0.35355339`:

```text
W = ( y0 + y1 + y2 + y3 + y4 + y5 + y6 + y7 ) × 0.35355 × 0.25
Y = ( y0 - y1 + y2 - y3 + y4 - y5 + y6 - y7 ) × 0.35355 × 0.25
Z = ( y0 + y1 - y2 - y3 + y4 + y5 - y6 - y7 ) × 0.35355 × 0.25
X = ( y0 + y1 + y2 + y3 - y4 - y5 - y6 - y7 ) × 0.35355 × 0.25
```

Because each row is mutually orthogonal, dry `FOA` sources and diffuse `FDN8` tails occupy the **same coherent 3D room** with zero phase collapse or artificial mono-ization.

---

## 4. Routing the 4-Channel FOA Bus in Native DAW Plugins

In **`VST3`**, **`CLAP`**, and **`LV2`** host integrations (`daw/`), call:

```c
fl_daw_get_foa_block(ctx, out_w, out_y, out_z, out_x, num_frames);
```

- **Multi-Channel Ambisonic Workflows:** Route `(W, Y, Z, X)` directly into a third-party HOA/Binaural decoder, 5.1/7.1.4 bed, or dome speaker array (remembering **ACN channel order** and **SN3D normalization**).
- **Stereo-Only Hosts & Tablets:** The core automatically decodes `ul_foa_bus` to stereo via **MagLS** (preserving low-frequency ITD while eliminating high-frequency comb filtering) with a clean Mid/Side fallback whenever pure stereo compatibility is needed.

---

## 5. Try This Right Now

### Recipe A — Orbiting Binaural Pad (Headphones)
1. Put on headphones and load an evolving pad on **`T1`**.
2. Open **`FX` → `SPATIAL`**, switch **`MODE`** to **`FOA`**, and set **`ELEV`** to `+20°`.
3. In **`MOD 40`**, route **`LFO1`** (slow sine, `0.15 Hz`) → **`SPATAZ`** (`+100%`).
4. Add a touch of **`FDN8`** reverb send (`35%`) and watch the `W/Y/Z/X` bars breathe evenly around the radar.

### Recipe B — Wide Stage `VBAP` Lead with Centered Bass
1. Keep your bass track (**`T1`**) in **`STD`** mode dead center for maximum sub-bass phase integrity.
2. Switch your synth lead (**`T2`**) and plucks (**`T3`**) to **`VBAP`** at `-45°` and `+45°`.
3. Compare toggling **`MODE`** between `STD` and `VBAP` while keeping master RMS locked — notice the wide separation without volume dips.

> **Prev:** [33b — `NPU Studio Forge` Offline AI Packs](33b_npu_studio_forge_offline_ai_packs.md) | **Hub:** [MANUAL.md](../MANUAL.md) | **Next →** [00a — Workstation Fundamentals](00a_workstation_fundamentals_signal_flow.md)

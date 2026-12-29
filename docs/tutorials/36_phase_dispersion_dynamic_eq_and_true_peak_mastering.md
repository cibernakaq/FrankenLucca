# Tutorial 36 — Phase Dispersion (`#60 DISPR`), Dynamic EQ (`#61 DYNEQ`) & 4× FIR True-Peak Mastering

> **Prev:** [35c — Live Mod Rings, Tap-to-Map & MSEG](35c_live_mod_rings_tap_to_map_and_mseg_touch.md) | **Hub:** [Manual Hub](../MANUAL.md) | **Next →** [04 — Effects Chain](04_effects_audio_chain.md)

Sharp transients, stubborn resonant peaks, and hidden inter-sample clipping can ruin an otherwise great patch. This guide shows how to sculpt punch with **`#60 IT_DISPR`**, tame narrowband harshness transparently with **`#61 IT_DYNEQ`**, and finish cleanly through the **ITU-R BS.1770-4 49-tap 4× FIR True-Peak Master Limiter**.

---

## 1. Where They Sit in the Signal Flow

Every track runs through three flexible insert slots before stereo track color, global sends, and the master bus:

```text
Synth Engine (73 models)
  └─▶ INSERT 1 ─▶ INSERT 2 ─▶ INSERT 3   (SERIAL / PARALLEL / M-S / SPLIT)
        ├─ #60 DISPR  (phase dispersion — punch & laser chirp)
        └─ #61 DYNEQ  (zero-latency dynamic EQ — resonance control)
  └─▶ Stereo Track Color (TUBE RACK / DUELL VA / FEM 3D)
  └─▶ Sends (Chorus / Delay / Reverb / FOA·HOA2 Spatial)
  └─▶ Master Bus ─▶ 49-Tap 4× Polyphase FIR True-Peak Limiter (-1.0 dBTP)
```

- **Why order matters:** Place **`#60 DISPR`** *before* distortion or compression to shape the transient waveform cleanly. Place **`#61 DYNEQ`** *after* resonant filters, wavefolders, or convolution IRs to catch only narrow spikes without dulling the core tone.

---

## 2. `#60 IT_DISPR` — Cascaded Allpass Phase Disperser

A pure allpass cascade passes every frequency at **exact unity magnitude (`|H(e^{jω})| = 1.0`)**, so steady notes never lose volume. Instead, it shifts **group delay** around `FREQ`, spreading a sharp impulse out in time to produce elastic, laser-like bass transients and liquid percussion.

| Knob | Range | Musical Role |
|---|---|---|
| **`FREQ`** | `60 Hz – 8 kHz` | Center frequency where phase rotation and chirp delay peak |
| **`PNCH`** | `r = 0.25 – 0.94` | Pole radius ("pinch") — higher values concentrate delay into a tighter sweep |
| **`STAG`** | `4 – 32` stages | Number of cascaded 2nd-order allpass stages (pure series, zero comb notches) |
| **`MIX`** | `0 – 100%` | `100%` = pure flat-magnitude dispersion; `~50%` = phaser-comb notch textures |

> **Live Group-Delay Readout & Quick-Jump:** Both Core **`800×600` LCD** (`FX > INS`, all `61` insert labels wired) and Studio **`DECK › 5 · FX / BUS`** draw the live analytical **group-delay curve** $\tau(\omega)$ (`ED_CRV op 112 sub 13`). Jump straight to **`#60 DISPR`** from any screen via **`JUMP`** in the `DECK` header (`op 112 sub 14`).

### Try This Right Now
1. **Laser Sub-Bass Punch (`#59 BS-MONO`):**
   - Load **`#60 DISPR`** in **`DECK › 5 · FX / BUS`** (`INS 1`).
   - Set **`FREQ = 42`**, **`PNCH = 88`**, **`STAG = 96`**, **`MIX = 127`**.
   - Play staccato notes on `C1–G2`: the sub weight stays intact while each attack acquires a snappy, rubbery pitch-chirp thump.
2. **Liquid Snare / Kick Snap (`#10 DRUM`):**
   - Set **`FREQ = 58`**, **`PNCH = 78`**, **`STAG = 64`**, **`MIX = 100`**.
   - Toggle `MIX` between `127` (pure dispersion) and `64` (hollow resonant metallic sweep) for instant layered variation.

---

## 3. `#61 IT_DYNEQ` — Zero-Latency 8-Band SIMD Dynamic EQ

Unlike a static EQ that cuts a frequency even when it is not offending, **`#61 IT_DYNEQ`** continuously analyzes **8 constant-Q bands** relative to the track's broadband average energy (vectorized `2×4` via `fl_simd.h`). When a narrow resonance jumps above the threshold (`T = 2.5 dB`, soft knee `W = 6.0 dB`), a minimum-phase peaking EQ smoothly attenuates only that spike (up to `-12 dB`).

When no band is peaking — or when **`DPTH = 0`** — every filter sits at exact **`0.0 dB` identity bypass** with **zero sample latency**, making it 100% phase-safe inside **`PARALLEL`** and **`M/S`** insert routing.

| Knob | Range | Musical Role |
|---|---|---|
| **`DPTH`** | `0 – 127` | Maximum suppression strength (`0` = exact bypass; `127` = up to `-12 dB` cut) |
| **`FREQ`** | `250 Hz – 6 kHz` | Center of the 8 geometrically spaced detection/EQ bands |
| **`SHRP`** | `Q = 2.5 – 9.0` | Band selectivity — lower for broad warmth control, higher for surgical whistling |
| **`MIX`** | `0 – 100%` | Linear dry/wet blend for parallel tonal smoothing |

> **Live 8-Band GR Meter:** Both Core **`800×600` LCD** (`FX > INS`) and Studio **`DECK › 5 · FX / BUS`** render live **8-band hanging gain-reduction bars** (`0..-12 dB`) and the active suppressed-band count (`ED_CRV op 112 sub 13`).

### Try This Right Now
1. **Tame Screaming Filter Sweeps (`#56 VA PRO`):**
   - Put **`#61 DYNEQ`** in `INS 2` after your drive/filter stage.
   - Set **`DPTH = 96`**, **`FREQ = 68`**, **`SHRP = 84`**, **`MIX = 127`**.
   - Sweep cutoff with high resonance: whistling spikes stay controlled while harmonics and bass remain open.
2. **Polish Acoustic & Vocal Harshness (`#51 PHYS 2` / `#52 VOX PRO`):**
   - Set routing topology to **`M/S`** (or `SERIAL` `INS 2` right after `#47 CONVL`).
   - Dial **`DPTH = 56`**, **`FREQ = 72`**, **`SHRP = 64`**, **`MIX = 110`** to remove brittle mid-high buildup gently.

---

## 4. ITU-R BS.1770-4 4× FIR True-Peak Mastering (`-1.0 dBTP`)

Digital sample peaks can look safe at `-0.5 dBFS` while the reconstructed analog waveform between samples clips by up to **`+3.01 dB`** (classic `fs/4` worst-case sine). The master bus (`ul_ebur128.h` / `fx_master_ul.c`) uses a **49-tap 4× Hann-windowed sinc polyphase FIR interpolator** matching **ITU-R BS.1770-4 Annex 2** (`-0.04 dB` error at `fs/4`, exact `1.0000` DC gain) to catch inter-sample peaks *before* your DAC or Bluetooth codec ever sees them.

- **Strict linearity below ceiling:** Normal mixes stay completely untouched (zero THD waveshaping).
- **Protected headroom:** Lookahead limiting caps True-Peak excursions at **`-1.0 dBTP`** (`0.8912`), eliminating crackle on dense 8-track chords and transient percussion.

### 3-Step Clean Loudness Check
1. Open **`FX > MASTER`** (or **`DECK › 5 · FX / BUS`**) and play your loudest 8-track section.
2. Check **`FX > FFT SPEC`** on the Core LCD and the persistent **`4× FIR TRUE-PEAK`** (`dBTP` / `LUFS M` / `GR`) strip in **`DECK › 5 · FX / BUS`** (`ED_CRV op 112 sub 13`) while balancing track levels.
3. Aim for dynamic headroom rather than pinning the limiter — use **`#61 DYNEQ`** on individual harsh tracks instead of crushing the whole master bus.

---

> **Prev:** [35c — Live Mod Rings, Tap-to-Map & MSEG](35c_live_mod_rings_tap_to_map_and_mseg_touch.md) | **Hub:** [Manual Hub](../MANUAL.md) | **Next:** [04 — Effects Chain](04_effects_audio_chain.md)

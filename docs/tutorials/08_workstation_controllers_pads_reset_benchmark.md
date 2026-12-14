# Tutorial 08 — Workstation Surfaces, MIDI Controllers, 4×4 RGB Pads, Reset & Benchmark

Prev: [07 — Flagship Sound Design](07_spectral_wavetables_physical_dark_engines.md) | [Manual Hub](../MANUAL.md) | Next: [09 — Sound Lab, Vitalis & Fauna Live Workflow](09_sound_lab_vitalis_fauna_live_workflow.md)

**FrankenLucca Studio** (`5.0.0`, `versionCode = 37`) turns a capable **Android tablet** and an affordable **3+ octave USB MIDI controller** into a clean, sticker-free hardware/software workstation — running **69 consolidated engines across 8 families** (`NENGINES = 85`) over **32 shared `float32` voices**, **native `800×600` HD UI** with **32-char preset names**, and **8 disableable tracks (`T1..T4` ON / `T5..T8` auto-enable on tap, `0%` idle CPU when OFF)** with **`NATIVE MC`** adaptive multi-core processing.

![FrankenLucca Studio Workstation Home](../images/tablet_ws_home.png)

---

## 1. Studio Rig Setup, `Display Tone` & Low-Glare Themes

1. **Native Multi-Core Engine (`NATIVE MC`):** Look for the green **`NATIVE MC`** badge and live CPU meter at the top-left of **FrankenLucca Studio** (`org.frankenlucca.studio`) — confirming adaptive multi-core ARM64 `float32` execution (`libfm1core_frankenlucca.so`) with Big/Prime core pinning and ADPF.
2. **Low-Eye-Strain Studio Themes & `Display Tone (SOFT_STUDIO)`:**
   - Choose **`Dark Slate`**, **`Warm Graphite`**, or **`Nocturne Ash`** for the Studio chassis palette.
   - Set **Display Tone (`SOFT_STUDIO`)** to **`Soft`**, **`Night`**, or **`Vivid`** in **`Sound Lab` (`LAB`)** or **`MENU > DISPLAY > TONE`** (paired with the **`SOFT SLATE`** LCD palette) for glare-free dark-room or stage visibility.
3. **USB-C MIDI (`ROUTE_FOLW`):** Connect any USB-MIDI controller over USB-C; MIDI Channel 1 follows your active track (`T1..T4`) or `PARTS` stack, while Channels `2..4` address `T2..T4` individually.

---

## 2. `WS`-Only Faceplate (`1×` Scale), `DECK` Toggle, `PARAM 8` Rings & 5 Playing Surfaces

![Edge-to-Edge 6-Tab Hardware Studio Deck](../images/tablet_studio_deck.png)

- **Unified `WS`-Only Faceplate (`1×` Default Scale) + `DECK` Toggle:**
  - **`WS` (Sole Workstation View):** Centers the **`800×600` HD** LCD at **`1×` default display scale** beside transport, **`T1..T4` / `5-8` (`T5..T8` tap auto-enables disabled tracks)**, `< ENG | ENGINE | ENG >`, **`LAB`**, **`RST`**, **`MUTATE` (`⚙`)**, `UNDO`, `Compare A/B`, `HELP`, and `PANIC` (`CC 123`).
  - **`DECK` Toggle Beside `HIDE KB`:** Replaces the legacy `CTRL` split view with a 1-tap **`DECK`** pill directly beside `HIDE KB`, opening the **Edge-to-Edge 6-Tab Animated Hardware Studio Deck** (`1 · SRC / OSC`, `2 · FLT / EQ`, `3 · ENV`, `4 · MOD / LFO + XYZ`, `5 · FX / BUS`, `6 · MUTATE / SEQ / MIDI`).
- **`PARAM 8` Live Modulation Rings & `JOIN` Arrows (`op 118`):**
  - Switch under the LCD between **`PARAM 8`** (`KN1..K8` via `op 113`) and **`MACROS 1–8` (`CC 56..63`)**.
  - Live outer **modulation rings** display real-time LFO/Envelope/Matrix deltas, and with **`TAKEOVER = JOIN`** active, directional **catch arrows** guide physical or touch knobs smoothly to the stored value without abrupt jumps.
- **5 Playing Surfaces (`KEYS | 2ROW | PADS | SKIFF | XYZ`) + `HIDE KB`:** Switch anytime between single-row **`KEYS`** + `RibbonStrip`, dual-row 8-octave **`2ROW`**, **`PADS`** (`4×4 RGB Pads`), **`SKIFF`** (`16-Step Skiff` w/ `StepPLockOverlay` + `GEN LAB` pill), and capacitive **`XYZ 3D`** (`VECTOR`, `GRIDS`, `WAYPNTS`, `MOSAIC`, `CC 85-88`, `MPE/AT`, `TONNETZ`, `BOIDS`, `PLATE-2D`). Use **`HIDE KB`** alongside external MIDI controllers while keeping left/right OLED utility rails visible.

---

## 3. `4×4 RGB Pads` (`SCALE | DRUM | SMPL | FX | ARP | WP`) & `HOLD = FX`

![4x4 RGB Pads Surface](../images/tablet_pads_4x4.png)
![HOLD=FX 4x4 Punch-In FX & Track Sends](../images/fw_hold_fx.png)

Switch pad modes directly above the **16 velocity-sensitive RGB pads**:
- **`SCALE` / `DRUM` / `SMPL`:** Play scale-locked chords & degrees (`C3 MAJ`, `LED:RNB`), drum kits (`DRUM`/`DRUM-X`/`HEX`), or sample slices.
- **`FX` (`ED_CRV op 117`):** Mirrors the 16 **`HOLD = FX`** Punch-In FX (`REPEAT 1/8..1/32`, `REVERSE`, `LPF`, `HPF`, `TAPE STOP`, `FREEZE`, `OCT UP/DN`, `FLANGER`, `PHASER`, `REV/ECHO THROW`, `VIBRATO`, `PITCH DIVE`) with momentary **`HOLD`** vs **`LATCH`** and **`ALL FX OFF`**.
- **`ARP` / `WP`:** Trigger Arp Snapshots (`SV 1..8`) or `WAYPNTS` favorites (`FAVS 1-8`).

---

## 4. 8 Plug-and-Play MIDI Controller Profiles

| Profile | Typical Hardware | Auto-Mapped Controls |
| --- | --- | --- |
| **1. Novation Launchkey MK4** | Launchkey 25/37/49/61 MK4 | 8 encoders (`KN1..K8`/Macros), transport, `T1..T4`, Pad & Arp modes |
| **2. Arturia MiniLab 37** | MiniLab 3 / MiniLab 37 | 8 encoders (`KN1..K8`), 4 faders (`T1..T4` levels/sends), pitch/mod, pads |
| **3. Arturia KeyLab Essential** | KeyLab Essential 49/61/88 MK3 | 9 faders/encoders, transport, track/part selection, chord/arp controls |
| **4. Akai MPK** | MPK Mini / MPK249 / MPK261 | 8 Q-Link knobs (`KN1..K8`), MPC drum pads, transport |
| **5. M-Audio Oxygen Pro** | Oxygen Pro 25 / 49 / 61 | 8 knobs, 9 faders, 16 RGB pads, transport & bank switching |
| **6. Nektar Impact** | Impact LX+ / GX | 8 pots (`KN1..K8`), 9 faders, transport & preset step |
| **7. Novation Launchpad X** | Launchpad X / Mini MK3 | `8×8` / `4×4` RGB scale & Punch-In FX grid, `T1..T4` mute/solo |
| **8. Generic MIDI** | Any class-compliant keyboard | `ROUTE_FOLW` Ch 1, `CC 56..63` Macros, `CC 71/74` Filter, `CC 64/66` Pedals |

### Conservative Class-Compliant Controller Mapping & Universal MIDI Learn

Connect any USB-C or Bluetooth MIDI controller and enable **Settings › MIDI & audio › Universal MIDI Learn** (`Knobs from MIDI › Learn`) to assign **every standard UI control** (`KN1..K8`, Macros, Pitch/Mod wheels, Transport, Track levels, and `#63 USER DSP` `UDSP1..UDSP8`) cleanly without unstable vendor-exclusive handshakes. Pitch Bend, Modulation Wheel (`CC 1` — defaulting to expressive Vibrato/Rotary/Tremolo), and external octave shifts synchronize visually with the Studio UI.

---

## 5. 1-Tap `RST` Reset (`op 116`) & Tablet Stress Benchmark

- **1-Tap Baseline Reset (`[ENV] + [HOME]` / `RST`):** Every preset load captures a baseline (`ul_preset_base_t`). Tap **`RST`** (`mode 0` active page, `mode 1` active family, `mode 2` full track) to revert cleanly, or tap **`UNDO`** to restore your edits immediately.
- **Tablet Stress Benchmark:** Run the built-in **Tablet Stress Benchmark** inside Studio Settings to test heavy 32-voice multi-track polyphony, inspect CPU headroom, and verify zero buffer underruns before live shows. Pair with `HOME > PARTS 2` to keep unused tracks at `0%` CPU.

---

Prev: [07 — Flagship Sound Design](07_spectral_wavetables_physical_dark_engines.md) | [Manual Hub](../MANUAL.md) | Next: [09 — Sound Lab, Vitalis & Fauna Live Workflow](09_sound_lab_vitalis_fauna_live_workflow.md)

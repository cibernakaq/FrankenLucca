# Tutorial 34a — `HOME` 8-Control Flagship Surface, Live Scopes & `CORE PAGES`

**Reading time:** ~5 minutes · **Level:** Beginner → Intermediate · **Surfaces:** Core `800×600` LCD & FrankenLucca Studio `DECK`

FrankenLucca replaces the legacy 4-knob `HOME` view with a **two-row, 8-control flagship layout** inspired by modern hardware workstations. Every engine's primary timbre parameters are right under your fingers from boot—with zero menu diving.

---

## 1. Choose Your `HOME` Control Mode

On the native `800×600` `HOME` screen, the top-left panel stacks **Row 1 (`K1–K4`)** above **Row 2 (`K5–K8`)**. Tap the mode pill in the top-right bar to cycle between three layouts (`ED_CRV op 112 sub 8`):

| Mode | Row 1 (`K1–K4`) | Row 2 (`K5–K8`) | Best For |
|---|---|---|---|
| **`8 ENG`** *(default)* | Engine params `E1–E4` | Engine params `E5–E8` | Deep single-track sound design |
| **`4+4`** | Engine params `E1–E4` | `ATK`, `REL`, `DIST`, `REV` | Fast live sculpting & transitions |
| **`MIX`** | Engine params `E1–E4` | Track levels `T1–T4` | Live multi-timbral balancing |

Beside the mode pill, three draggable quick bars give instant access to **`LVL`**, **`REL`**, and **`REV`** on the active track—no page change required.

---

## 2. Cycle the Live Visualizer (`SCOPE | FFT | 3D`)

The wide lower-left area below Row 2 hosts the live visualizer. **Tap directly inside the scope** to cycle through three modes:

1. **`SCOPE`** — Time-domain stereo waveform for transient and phase checks.
2. **`FFT`** — 24-bar real-time spectrum analyzer for filter sweeps and resonance spotting.
3. **`3D`** — Animated 3D harmonic ribbon view for evolving pads and wavetables.

---

## 3. Mirror Every Engine Page in Android `DECK`

Open **`DECK` → `SRC / OSC`** in FrankenLucca Studio:

- **`OSC CORE (E1–E8)`** displays a synchronized **4×2 knob bank** mapped to the exact same `K1–K8` parameters as Core `HOME` (`op 113` telemetry).
- Tap **`CORE PAGES ↗`** to open the universal **`DynamicCorePagesDeckCard`** (`op 112 sub 9/10/11`). It queries every visible `FAM_EDIT` page for the active engine—covering `#32 P5`, `#48 POLY-600`, `#12 FM6`, `#29 WAVE+`, `#35 PLAITS+`, `#38 BRAIDS+`, `#56 VA PRO`, `#69 ATTRACTOR`, drum `LANES`, and every deep parity page.

```mermaid
flowchart LR
  H["Core 800x600 HOME\n(8 ENG | 4+4 | MIX)"] <-->|"ED_CRV op 112/113"| D["Studio DECK\nOSC CORE (4x2)"]
  P["Core FAM_EDIT Pages\n(185 total pages / 157 GR_*)"] <-->|"ED_CRV op 112 sub 9..11"| C["CORE PAGES Drawer\n(Dynamic Mirror)"]
```

---

## Try This Right Now

1. Load any `#55 HYPER8` or `#61 VITALIS` preset on Track 1.
2. On **`HOME`**, stay in **`8 ENG`** and sweep `K5–K8` to hear parameters previously buried on Page 2.
3. Tap the top-right mode pill to switch to **`4+4`**, hold a chord, and sweep `REL` and `REV`.
4. Tap the waveform box to switch from **`SCOPE`** → **`FFT`**, watching harmonic peaks rise as you open the filter.
5. In Studio **`DECK`**, tap **`CORE PAGES ↗`**, select any pill, and turn the 4 mirrored knobs—the Core LCD updates live.

---

[← Tutorial 33c](33c_spatial_foa_vbap_and_daw_bus.md) | [Tutorials Hub](00a_workstation_fundamentals_signal_flow.md) | [Tutorial 34b →](34b_wavescan_hyper8_vitalis_and_additive512.md)

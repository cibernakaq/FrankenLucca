# Workstation Fundamentals 3/4 — Filters, Envelopes, `SMAT 40 VIA` & the 61-FX Chain

> **Prev:** [00b — Engines & Presets](00b_workstation_fundamentals_engines_presets.md) | **Hub:** [MANUAL.md](../MANUAL.md) | **Next →** [00d — Sequencing & Live](00d_workstation_fundamentals_sequencing_live.md)

Once your engine produces raw harmonic energy, FrankenLucca Unleashed shapes it with analog-modeled filters, multi-stage modulation, and a triple serial insert chain plus global sends.

## Sculpting Tone & Contour

- **Filters (`EDIT > FILTER` & `TWIN FLT`):** Edit cutoff, resonance, drive, and filter envelope with a live Bode plot. You can also paint a custom 16-band curve with **`DRAW FLT`** or stack a second parallel/serial **Twin Filter F2**.
- **Envelopes (`ENV`):** Shape amplitude and filter contour with `ATK / DEC / SUS / REL`, plus **`EG2`**, looping **`MSEG`** (8-point multi-segment envelope), and **`TIDES 2`** cyclic envelopes.
- **LFOs (`LFO`):** Use **`LFO1`**, **`LFO2`**, **`LFO STEP`**, **`PATH 2D`**, and chaotic **`LORENZ` / `ROSSLER`** modulators to keep pads, leads, and wavetables breathing.

## `SMAT 40 VIA` — The 40-Slot Modulation Matrix

Tap **`MOD`** in `WS` (or open **`LFO > MOD 40`**) to connect **`60` sources** to **`117` destinations** with `5` response curves (`LIN`, `EXP`, `LOG`, `S-CRV`, `STEP`), `4` polarities (`BI`, `UNI`, `ABS`, `GATE`), and per-slot **`VIA`** secondary depth control (for example, `LFO1 -> PITCH` scaled **`VIA MOD WHEEL`**).

- **Expressive Mod Wheel rule:** The on-screen **Mod Wheel never snaps back** on finger release — it stays exactly where you leave it until you move it, tap `RST`, or change engine/preset.
- **`XYZ 3D` Floating Pad:** Open `XYZ` to sweep `X`, `Y`, and `Z` axes simultaneously across up to `9` assignable targets with optional `HOLD`.

## Effects Chain (`FX`): Triple Inserts + Global Sends

Every track passes through **three flexible Insert FX (`INS 1 → INS 2 → INS 3`)** in `SERIAL`, `PARALLEL`, `M-S`, or `SPLIT` routing drawn from **`61` active insert models** (`IT_N = 62` incl. `OFF`), followed by stereo **Track Color**, **Chorus**, **Delay** (incl. `RE-201` tape echo), **Reverb**, and the **ITU-R BS.1770-4 49-tap 4× FIR True-Peak Master Limiter (`-1.0 dBTP`)**.

| Featured Insert | ID | Signature Sound |
|---|---|---|
| **`914FB`** | `#54` | 14-band Moog 914 Fixed Filter Bank with smooth vertical drag in `DECK > 5·FX` |
| **`SPRNG`** | `#55` | Physical dispersive 6-stage allpass spring reverb |
| **`NWDF`** | `#56` | Lipschitz-bounded Neural Wave Digital circuit & amp modeler (`TWEED / BRIT / NEVE / TAPE / FUZZ`, NPU morph when available) |
| **`SHFDN`** | `#57` | 8-channel lossless Hadamard nonlinear shimmer FDN |
| **`SPFRZ`** | `#58` | 16-band spectral freeze & blur |
| **`HTUNE`** | `#59` | Scale-locked real-time auto-tune / hard-tune |
| **`DISPR`** | `#60` | Cascaded 4–32 stage allpass phase disperser (`FREQ / PNCH / STAG`) — flat magnitude chirp punch |
| **`DYNEQ`** | `#61` | Zero-latency 8-band SIMD dynamic EQ / resonance suppressor (`DPTH / FREQ / SHRP`) |
| **`OTT3B`** | `#53` | 3-band dynamic multiband compressor with auto-makeup gain |

## Try This Right Now

1. Open **`DECK → 5·FX / BUS`**, tap **`#60 DISPR`** (`FREQ=42, PNCH=88, STAG=96, MIX=127`) on a bass or snare, then try **`#61 DYNEQ`** (`DPTH=84, FREQ=68, SHRP=84`) to tame resonant peaks with zero latency.
2. Switch to **`#56 NWDF`** and cycle `TWEED → BRIT → NEVE → TAPE → FUZZ` while playing a rhodes or bass riff.
3. Tap **`MOD`**, route `SM_SRC_MODW -> SM_DST_CUT` (`+38%`), slide the Mod Wheel up halfway, release your finger, and hear the filter stay locked open.

See **[Tutorial 36 — Phase Dispersion, Dynamic EQ & 4× FIR True-Peak Mastering](36_phase_dispersion_dynamic_eq_and_true_peak_mastering.md)** for full recipes.

> **Prev:** [00b — Engines & Presets](00b_workstation_fundamentals_engines_presets.md) | **Hub:** [MANUAL.md](../MANUAL.md) | **Next:** [00d — Sequencing & Live](00d_workstation_fundamentals_sequencing_live.md)

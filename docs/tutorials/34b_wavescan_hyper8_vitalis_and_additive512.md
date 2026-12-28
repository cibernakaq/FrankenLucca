# Tutorial 34b — 8-Slot WaveScan Morphing (`HYPER8` & `VITALIS`) & `ADDITIVE-512` NEON

**Reading time:** ~6 minutes · **Level:** Intermediate · **Engines:** `#55 HYPER8`, `#61 VITALIS`, `#90 ADDITIVE-64`

This guide shows how to chain **8 distinct wavetable shapes** into a single continuously morphable **WaveScan** instrument, and how to unlock **256- and 512-partial NEON additive synthesis** with acoustic Sethares inharmonicity.

---

## 1. Build an 8-Slot WaveScan Chain

Both **`#55 HYPER8`** (96 catalog waveforms) and **`#61 VITALIS`** (64 wavetable positions) share the same 8-slot WaveScan engine, synchronized between Core **`GR_WAVESCAN`** and Studio **`DECK` (`WaveScanDeckSection`)** via `ED_CRV op 94 sub 46` (15-byte extended state reply).

| Control | Range | Role |
|---|---|---|
| **`SCAN`** | `OFF / ON` | Enables the 8-slot WaveScan interpolator |
| **`S1–S8`** | `0..95` (H8) / `0..63` (VTL) | Selects the waveform assigned to each of the 8 chain slots |
| **`POS`** | `0..127` | Manual scan position across `S1 → S8` |
| **`MOD`** | `-64..+63` | Bipolar modulation depth from LFO / ENV / SMAT / Ribbon |

**Tip:** Projects store WaveScan chains automatically in `.f12` chunks **`WSH8`** (`HYPER8`) and **`WSVT`** (`VITALIS`).

### Modulate WaveScan Expressively
- **Ribbon Strip (`MORPH` mode):** Sends `op 94 sub 53` directly to WaveScan `POS` whenever Cross-Morph is off.
- **SMAT 40 Matrix:** Assign any envelope, LFO, Aftertouch, or Mod Wheel source to destination **`112` (`WSCAN`)** for evolving pads and aggressive basslines.

---

## 2. Unlock `ADDITIVE-256` & `ADDITIVE-512` NEON (`GR_ADD_PRO`)

Engine **`#90 ADDITIVE-64`** keeps its classic 64-partial mode for vintage clarity and adds two vectorized NEON tiers (`32` track-isolated voices across 8 tracks):

- **`64P` (Legacy):** Classic harmonic bank up to partial 64.
- **`256P` (NEON):** Extends low bass notes (`C1 ≈ 32.7 Hz`) past `8.3 kHz`.
- **`512P` (NEON):** Full studio-grade upper harmonic spectrum up to `~16.7 kHz`, Nyquist-guarded (`< 0.48 × FS`) with smooth `0.35` amplitude slew.

Open **`EDIT → ADD PRO`** on the Core LCD (`GR_ADD_PRO`) to control:

| Card | Parameter | Effect |
|---|---|---|
| `K1` **`DENS`** | `64P / 256P / 512P` | Selects partial bank density (persisted in `.f12` `ADD5`) |
| `K2` **`SETHRS`** | `OFF / ON` | Enables Sethares spectral stretching for bell/metallic tones |
| `K3` **`PARTLS`** | Readout | Displays active rendered partial count below Nyquist |
| `K4` **`TILT`** | `0..127` | Adjusts spectral slope (`P_E1`) across all active partials |

The left graph displays a live **32-bar partial spectrum** reflecting the current density and tilt.

---

## Try This Right Now

1. Select **`#55 HYPER8`**, open **`DECK` → `HYPER8`**, scroll to **`WAVESCAN · #55 HYPER8 (8 SLOTS)`**, and tap **`SCAN: ON`**.
2. Set `S1 = 0` (pure), `S4 = 38` (bright), `S8 = 72` (metallic), then drag **`POS`** slowly while holding a low `C3`.
3. Set **`MOD = +48`** and sweep the **Ribbon Strip** in `MORPH` mode (or route `LFO1 → WSCAN` in `SMAT 40`).
4. Switch to **`#90 ADDITIVE-64`**, open Core page **`ADD PRO`**, set **`DENS = 512P`** and **`SETHRS = ON`**, and play a `C2` chord—listen to the shimmering upper partials stay crystal-clean without aliasing.

---

[← Tutorial 34a](34a_home_8control_surface_and_scopes.md) | [Tutorials Hub](00a_workstation_fundamentals_signal_flow.md) | [Tutorial 34c →](34c_engine_deep_parity_b3_subharm_wseq_slice_seeds_vector.md)

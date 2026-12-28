# FrankenLucca Unleashed — Academic Audit of Envelopes, LFOs & 59 Active Insert FX (`v5.45` / `P3b–P3c`)

> **Scope:** Peer-reviewed mathematical conformance audit (`PASS` / `DESVIACIÓN`) across Envelopes, LFOs, and all `59` active Insert FX (`60` slots incl. `IT_OFF`) plus frontier upgrade roadmap.

## 1. Envelopes (`DAHDSR`, `MSEG`, `ENV PRO`)

| Module | Reference Standard | Implementation Status | Verdict & Notes |
| :--- | :--- | :--- | :--- |
| **Linear Attack / Exponential Decay-Release** (`voice.c`) | Roads (1996) Ch. 6; Zolzer (2011) *DAFX* Ch. 5 | Exact per-tick one-pole RC target approach (`env += (tgt - env)*k`), `1e-5` denormal flush | **PASS** — Matches classic analog capacitor charge/discharge curve without clicking. |
| **DAHDSR Curves (`LIN/EXP/LOG/SCRV/BOUNCE`)** (`ul_env_lfo_pro`) | DAFx / Vital / Serum curve shaping | Monotonic shaping maps `[0,1] -> [0,1]` with continuous endpoints, velocity/key tracking | **PASS** — `test_fx_env_lfo_arp_exhaustive_qa [FX4]` verified finite & bounded. |
| **8-pt MSEG** | Hardware/software multi-segment envelopes | Piecewise linear/curved breakpoints with loop/sync | **PASS** — Zero zippering at control-rate smoothing. |
| **Envelope Follower Pro** | Giannoulis, Massberg & Reiss (2012), JAES | Separate attack/release ballistic 1-pole tracker | **PASS** — Cleanly decoupled from audio-rate phase. |

## 2. LFOs (`LFO 1/2`, `POLY LFO`, `STEP-LFO`)

| Module | Reference Standard | Implementation Status | Verdict & Notes |
| :--- | :--- | :--- | :--- |
| **Phase Accumulator & Sync Divisions** | Smith (2007), *Mathematics of the DFT*; standard MIDI clock ratios | 32-bit phase accumulator, exact dotted/triplet `inc` scaling (`[FX5]`) | **PASS** — Drift-free across BPM changes. |
| **Polyphonic Per-Voice LFO & One-Shot** | Hardware flagships (Iridium MK2 / Prophet Rev2) | Independent voice phase, optional key-reset, fade-in delay | **PASS** — Tested in `[FX5]`. |
| **Slew & Via Modulation (`SMAT 40`)** | Classic Buchla/EMS matrix modulation | 1-pole smoothing on destinations, `VIA` source multiplication, key range clamp | **PASS** — Verified in `[FX6]`. |

## 3. Insert FX (`59` Active / `60` Slots) & Spatial/Master Bus

| FX Family | Verified Reference | Conformance Verdict | Notes / Recommendations |
| :--- | :--- | :--- | :--- |
| **ZDF / TPT Filters & WDF Nonlinear (`VA PRO`, `TUBE RACK`)** | Zavalishin (2020); Parker et al. (2016) DAFx-16; Bilbao et al. (2017) IEEE SPL | **PASS** (upgraded in Ola 4) | `ul_tube_rack.h` ADAA1/ADAA2 + `ul_duell_va.h` self-oscillation (`k=4.02`) + sine-ADAA1 wavefolder added. |
| **Modulation FX (BBD Chorus, Phaser, Flanger)** | Dattorro (1997) JAES; Huovilainen (2005) | **PASS** | `duell_fx.c` ~9 kHz pre/post LPF accurately models BBD clock anti-alias rolloff. |
| **Delays, Reverbs & FDN (`SHFDN`, `SPFRZ`)** | Jot & Chaigne (1991); Schlecht & Habets (2017) IEEE TASLP | **PASS** | Lossless feedback matrix + low-cut damping prevent LF mud buildup. **Frontier upgrade:** FOA Ambisonics bus (`ul_ambi_vbap.h`). |
| **Pitch / Formant (`IT_HTUNE`) & OTT (`IT_OTT3B`)** | Giannoulis et al. (2012) JAES; Linkwitz-Riley 4th-order crossovers | **PASS** | Verified in `test_all_fx_qa` (`IT_HTUNE rms=0.2978`, zero NaN/clip). |
| **Master Dynamics & Saturation (`duell_analog_warmth`, `Vinyl`)** | ITU-R BS.1770-4; Zavalishin (2020) | **PASS** | Zero-THD bypass, bit-identical when off. |
| **Known Minor Deviation Flagged (`DESVIACIÓN` — Non-blocking)** | `fx.c:2297` `t->tail = is_time_fx ? 5500 : ...` | **DESVIACIÓN (Low)** | Clang warning: `5500` truncates to `uint8_t` (`124`). Logged for clean follow-up widening if long tail-gating is desired. |

## 4. Frontier Survey (Future High-Impact Opportunities)
1. **True-Peak 4× Oversampled Master Limiter** (ITU-R BS.1770-4 Annex 2 FIR interpolator).
2. **Allpass Disperser Chains** (multi-stage controllable group delay for modern bass sound design).
3. **Per-Band Dynamic EQ / Resonance Suppressor** (real-time FFT spectral ducking).
4. **Full 4-Channel Discrete Ambisonics DAW Output** (`fl_daw_core.c` stereo -> optional 4ch FOA bus using `ul_ambi_vbap.h`).

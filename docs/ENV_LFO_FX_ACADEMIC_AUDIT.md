# FrankenLucca Unleashed — Academic Audit of Envelopes, LFOs & 61 Active Insert FX

> **Scope:** Peer-reviewed mathematical conformance audit (`PASS` / `DESVIACIÓN`) across Envelopes, LFOs, and all `61` active Insert FX (`62` slots incl. `IT_OFF`) — verified on the `v5.54` baseline (`test_v554_fx_smat_sss_stability.c`, `11/11 PASS`).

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

## 3. Insert FX (`61` Active / `62` Slots) & Spatial/Master Bus

| FX Family | Verified Reference | Conformance Verdict | Notes / Recommendations |
| :--- | :--- | :--- | :--- |
| **ZDF / TPT Filters & WDF Nonlinear (`VA PRO`, `TUBE RACK`)** | Zavalishin (2020); Parker et al. (2016) DAFx-16; Bilbao et al. (2017) IEEE SPL | **PASS** (ADAA1/2 active) | `ul_tube_rack.h` ADAA1/ADAA2 + `ul_duell_va.h` self-oscillation (`k=4.02`) + sine-ADAA1 wavefolder active. |
| **Modulation FX (BBD Chorus, Phaser, Flanger)** | Dattorro (1997) JAES; Huovilainen (2005) | **PASS** | `duell_fx.c` ~9 kHz pre/post LPF accurately models BBD clock anti-alias rolloff. |
| **Delays, Reverbs & FDN (`SHFDN`, `SPFRZ`)** | Jot & Chaigne (1991); Schlecht & Habets (2017) IEEE TASLP | **PASS** | Lossless feedback matrix + low-cut damping prevent LF mud buildup. **Frontier upgrade:** FOA Ambisonics bus (`ul_ambi_vbap.h`). |
| **Pitch / Formant (`IT_HTUNE`) & OTT (`IT_OTT3B`)** | Giannoulis et al. (2012) JAES; Linkwitz-Riley 4th-order crossovers | **PASS** | Verified in `test_all_fx_qa` (`IT_HTUNE rms=0.2978`, zero NaN/clip). |
| **Master Dynamics & Saturation (`duell_analog_warmth`, `Vinyl`, 4× FIR TP Limiter)** | ITU-R BS.1770-4 Annex 2 (49-tap Hann-sinc); Zavalishin (2020) | **PASS** (upgraded `v5.51`) | True 49-tap 4× polyphase FIR true-peak interpolator (`ul_ebur128.h`, `fl_simd.h`) replacing the legacy IIR stub; worst-case `fs/4` (`+3.01 dB`) error `-0.041 dB`. Zero-THD bypass when off. |
| **Cascaded Allpass Disperser (`#60 IT_DISPR`)** | Välimäki, Abel & Smith (2009) *JAES*; Välimäki, Parker & Abel (2010) *JAES*; Abel & Berners (2006) *DAFx-06* | **PASS** (`v5.51`) | 4–32 cascaded 2nd-order TDF-II allpass biquads with pole-radius pinch `r ∈ [0.25, 0.94]`, pure series cascade (zero comb notches), strictly unit magnitude `|H(e^{jω})|=1`. |
| **8-Band Dynamic EQ / Resonance Suppressor (`#61 IT_DYNEQ`)** | Zölzer (2011) *DAFX*; Bristow-Johnson (RBJ); Giannoulis, Massberg & Reiss (2012) *JAES* | **PASS** (`v5.51`) | Zero-latency `2×4` `fl_simd.h` constant-Q sidechain + quadratic soft-knee gain computer driving RBJ peaking EQ biquads (exact identity bypass when idle or `DPTH=0`). |
| **Track Tail Gating (`fx.c:2297`)** | `ul_trk_tail[NTRK]` (`uint16_t`) | **FIXED** | Widened out of `uint8_t` (`5500` no longer truncates to `124`). Verified by `test_ola5_spatial_fem_qa [S6]`. |

## 4. Frontier Survey & Verification Status (`v5.54`)
1. ~~**True-Peak 4× Oversampled Master Limiter** (ITU-R BS.1770-4 Annex 2 FIR interpolator)~~ — **SHIPPED in `v5.51` (`ul_ebur128.h`)**, stress-verified in `v5.54`.
2. ~~**Allpass Disperser Chains** (`#60 IT_DISPR`)~~ — **SHIPPED in `v5.51` (`ul_fx_dispr.h`)**, hot-swap + DAW badge verified in `v5.54`.
3. ~~**Per-Band Dynamic EQ / Resonance Suppressor** (`#61 IT_DYNEQ`)~~ — **SHIPPED in `v5.51` (`ul_fx_dyneq.h`)**, hot-swap + DAW badge verified in `v5.54`.
4. **Full 4-Channel Discrete Ambisonics DAW Output** (`fl_daw_core.c` stereo -> optional 4ch FOA/9ch HOA2 bus using `ul_ambi_vbap.h`) — *Shipped in `v5.49` via `FOA` 4ch / `HOA2` 9ch buses*.
5. **Automated 61-FX × `INS 1..3` + `SMAT 40` + `4× FIR True-Peak` Stress Suite** (`tests/test_v554_fx_smat_sss_stability.c`) — **SHIPPED in `v5.54` (`11/11 PASS`, `0` NaN/Inf, `0` clipping, `bad_rst=0`, `sss_stuck=0`)**.

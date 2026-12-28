# FrankenLucca Unleashed — Engine Academic References & Technical Critiques (`v5.37`)

> **Companion guides:** [ENGINE-SPEC-GUIDE.md](ENGINE-SPEC-GUIDE.md) · [WORKSTATION-MANUAL.md](WORKSTATION-MANUAL.md) · [MANUAL.md](MANUAL.md)

This reference catalogs all **73 active selectable synthesis engines** across Families 1–8 in **FrankenLucca Unleashed `v5.37`**, pairing each engine with foundational peer-reviewed literature, DSP standards, and a frank technical critique of the current implementation (including limitations and `v5.37` Tier A/B mathematical conformance upgrades).

> [!IMPORTANT]
> **Disclosure on `#84 RAVE-AI`:** `#84 RAVE-AI` is **NOT** a port of IRCAM's RAVE variational autoencoder (`Caillon & Esling, 2021`). It is a lightweight, zero-heap, clean-room **DDSP-inspired 10→12→21 Tanh-MLP + 16-harmonic complex-phasor + 4-band SVF noise + lock-free `<atomic>` seqlock latent hook** designed for optional frame-rate NPU/LiteRT tensor injection on mobile tablets.

---

## Family 1 — Classic Analog, Virtual Analog & Subtractives

| ID | Engine | Foundational Academic References | Technical Critique & `v5.37` Status |
| :--- | :--- | :--- | :--- |
| `#0` | **ANALOG** | Välimäki & Huovilainen (2006), *Oscillator Algorithms for Real-Time Digital Synthesis*, IEEE Signal Process. Mag.; Stilson & Smith (1996), *Analyzing the Moog VCF*, ICMC. | Clean PolyBLEP oscillators + ZDF filter; `v5.37` wired `m->fine` into `cents_inc` for detuned OSC 2. |
| `#1` | **SUPER** | Brandt & Dannenberg (1998); Välimäki et al. (2010), *Perceptually Informed Synthesis of Bandlimited Waveforms*, IEEE TASLP. | Detuned supersaw stack; low aliasing below C6, CPU-efficient stereo spread. |
| `#2` | **ACID** | Stinchcombe (2006), *Analysis of the TB-303 Diode Ladder Filter*; D'Angelo & Välimäki (2014), *Generalized Moog Ladder Filter*, IEEE/ACM TASLP. | Authentic asymmetric diode resonance squash; crisp slide/accent envelope coupling. |
| `#12` | **PROPHET** | Zavalishin (2012–2018), *The Art of VA Filter Design*; Werner et al. (2015), *Wave Digital Modeling of Analog Filters*. | Prophet-5-style dual-osc sync/X-Mod; `v5.37` fixed `p5_dsp.c` half-angle bilinear warping and sync BLEP `inc=0`. |
| `#19` | **JUNO** | Huovilainen (2004), *Non-Linear Digital Implementation of the Moog Ladder Filter*, DAFx; D'Angelo (2014), *BBD Chorus Modeling*. | Crisp DCO + sub + iconic stereo chorus character; minimal aliasing. |
| `#20` | **CS80** | Rossum (1992); Zavalishin (2018), *VA Filter Design* (dual HP/LP cascade). | Expressive poly-AT dual-layer brass/string pads; faithful dual-filter architecture. |
| `#22` | **OB** | Oberheim / Sem-SVF topology; Zavalishin (2018), *TPT State Variable Filter*. | Smooth LP↔BP↔HP morphing; classic wide analog voice allocation. |
| `#25` | **MONO** | Stilson & Smith (1996); Välimäki & Huovilainen (2007), *Antialiasing Oscillators in Subtractive Synthesis*, IEEE SPM. | Snappy mono bass/lead envelope and glide response. |
| `#27` | **P5-SAADET** | Zavalishin (2018); Välimäki & Huovilainen (2006). | Extended P5 voice voicing; `v5.37` aligned sync PolyBLEP `before`/`after` arguments. |
| `#33` | **BS-MONO** | Zavalishin (2018); Parker, Zavalishin & Le Bivic (2016), *Reducing the Aliasing of Nonlinear Waveshaping Using Continuous-Time Convolution (ADAA)*, DAFx. | Classic bass station mono; `v5.37` locked steady 2× OS (eliminates `1×↔2×` switch click) and scaled BP tap. |
| `#34` | **VA PRO** | Werner et al. (2015), *WDF Modeling*; D'Angelo & Välimäki (2014), *Newton-Raphson Diode/Ladder Solvers*, IEEE/ACM TASLP. | Flagship analog modeling; `v5.37` fixed `ul_nr2_diode_tick` 1-sample feedback delay, `OB-OTA` `mode_i` arg, `2*FS` WDF setup, exact half-angle `g_2x`, hard-sync BLEP, and canonical `fm_tri_blamp`. |
| `#53` | **SURGE** | Surge Synth Team (open-source architecture); Zavalishin (2018); Välimäki (2006). | Flagship multi-filter VA/WT; `v5.37` upgraded `LADDER`, `K35`, and `DIODE` to exact zero-delay feedback loop solves (`S`, `G^4`). |

---

## Family 2 — FM, Phase Distortion, Waveshaping & Additive

| ID | Engine | Foundational Academic References | Technical Critique & `v5.37` Status |
| :--- | :--- | :--- | :--- |
| `#3` | **FM** | Chowning (1973), *The Synthesis of Complex Audio Spectra by Means of Frequency Modulation*, JAES 21(7). | Classic 4-op FM; clean integer scaling and low CPU cost. |
| `#6` | **FM6** | Chowning (1973); Bristow-Johnson / Dexed clean-room DX7 lineage; Bilbao (2009) phase-modulation stability. | Full 6-op DX7/DX1-inspired FM; strong polyphony headroom after aftertouch/trim polish. |
| `#9` | **CZ** | Ishibashi (1984), *Phase Distortion Synthesis* (US Patent 4,658,691); Le Brun (1979), *Digital Waveshaping Synthesis*, JAES. | Authentic DCW resonant sweeps; lightweight fixed-point path. |
| `#10` | **TONE** | Chowning (1973); Roads (1996), *The Computer Music Tutorial*. | Hybrid FM/additive tone generator; musical percussion and punchy basses. |
| `#11` | **OP4** | Chowning (1973); Moorer (1977), *Signal Processing Aspects of Computer Music*, Proc. IEEE. | Compact 4-op FM alternative with fast algorithm switching. |
| `#28` | **FMS** | Schottstaedt (1977), *The Simulation of Natural Instrument Tones Using FM with a Double Modulating Wave*, CMJ. | Extended FM/sub-carrier textures. |
| `#44` | **TZFM-LPG** | Hutchins (1975), *Through-Zero FM*; Parker & D'Angelo (2013), *A Digital Model of the Buchla Lowpass-Gate*, DAFx. | West-Coast core; `v5.37` replaced anti-saturating `s2_nl` feedback with stable `v1_nl` damping and removed raw aliased `os_mod_last` stereo leak. |
| `#55` | **HYPER8** | Chowning (1973); Parker et al. (2016) ADAA; NEON SIMD batched operators. | 8-op flagship hybrid FM/WT with 13 envelopes; heavy NEON vectorization keeps mobile CPU headroom healthy. |
| `#75` | **SUBHARM** | Sala / Trautonium subharmonic synthesis (1930s); Välimäki & Huovilainen (2006) PolyBLEP. | Rare subharmonic Trautonium/Mixturtrautonium niche; expressive stacked divisors. |
| `#77` | **CHEBYSHEV** | Le Brun (1979), *Digital Waveshaping Synthesis*, JAES 27(4); Arfib (1979), *Digital Synthesis of Complex Spectra by Nonlinear Processing*, JAES. | Pure polynomial spectral sculpting; `v5.37` implemented exact 2nd-kind Chebyshev quadrature $U_{n-1}(\cos\theta)\sin\theta$ in `ch_eval_cheby8_4`. |
| `#90` | **ADDITIVE-64** | Risset (1969); McAulay & Quatieri (1986); Sethares (1998), *Tuning, Timbre, Spectrum, Scale*, Springer. | 64-partial additive with Sethares inharmonic stretch; `v5.37` fixed Balinese gamelan `ombak` pairing `(k >> 1) + 1`. |
| `#91` | **WASSERSTEIN** | Peyré & Cuturi (2019), *Computational Optimal Transport*, Found. Trends ML; Henderson et al. (2022) optimal-transport spectral morphing. | Transport-inspired harmonic envelope morphing; `v5.37` parenthesized `phash` and keeps clean SIMD harmonic loop. |
| `#93` | **ITER-MOD** | Di Scipio (1990), *Composition by Exploration of Nonlinear Dynamic Systems*; Lazzarini & Timoney (2010), *New Perspectives on Distortion Synthesis for Virtual Analog Oscillators* (ModFM), CMJ. | Functional Iteration Synthesis + ModFM + wavelet-packet PM under 4× OS + ADAA2. |

---

## Family 3 — Wavetable, Spectral, Vector & Morphing

| ID | Engine | Foundational Academic References | Technical Critique & `v5.37` Status |
| :--- | :--- | :--- | :--- |
| `#8` | **WAVE** | Palm (1981) PPG Wave; Bristow-Johnson (1996), *Wavetable Synthesis 101*, AES. | Classic wavetable playback with mipmaps and PPG step character. |
| `#14` | **VECTOR** | Smith / Prophet VS (1986); Korg Wavestation lineage. | 4-corner vector joystick morphing; `v5.37` uses independent PRNG draws for `VM_RND` `tx`/`ty` and preserves bias in `VM_ENV4`. |
| `#17` | **WSEQ** | Korg Wavestation Wave Sequencing (1990); Roads (1996). | Rhythmically sequenced wave steps; `v5.37` upgraded `WSEQ_XF_EQPWR` to true equal-power quarter-sine curve and applied polyrhythmic `P_E4`. |
| `#29` | **WAVE+** | Palm (1981); D'Angelo & Välimäki (2014) ladder filters; Bristow-Johnson (1996). | Extended PPG-24/Diode wavetable workstation engine with sub-to-pos audio-rate FM. |
| `#57` | **SEEDS** | Roads (1996); Välimäki & Huovilainen (2006) BLAMP; Parker et al. (2016). | Multi-seed organic synth engine; `v5.37` adopted canonical `fm_tri_blamp` and 1× Side SVF coeffs. |
| `#61` | **VITALIS** | Tytel / Vital spectral warping lineage; Zavalishin (2018); Parker et al. (2016) ADAA1. | Modern spectral-warp wavetable; `v5.37` removed undocumented Mid-only 2.33 kHz LPF, removed bogus `SQUEEZ` BLAMP, and added `vtl_side_dc` Side DC blocker. |
| `#70` | **SPECTRA** | Serra & Smith (1990), *Spectral Modeling Synthesis*, CMJ 14(4); McAulay & Quatieri (1986), IEEE TASSP. | Sinusoidal+residual SMS model; `v5.37` fixed erroneous `- (64 << 8)` bias on 0-centered `m->cutoff`. |
| `#81` | **PHASE-VOC** | Flanagan & Golden (1966); Laroche & Dolson (1999), *Improved Phase Vocoder Time-Scale Modification of Audio*, IEEE TSAP. | Spectral freeze/shift/morph; check peak phase-lock tuning if future pitch-shift artifacts appear. |
| `#94` | **QUANTUM** | Feit, Fleck & Steiger (1982), *Solution of the Schrödinger Equation by a Spectral Method (SSFM)*, J. Comput. Phys.; Miranda (2022) Quantum Computer Music. | Split-Step Fourier Method 64-pt wavepacket; `v5.37` wired `P_E6` TILT, fixed `uint32_t pot_cached` key, reordered `f0` init, and added 64-pt FFT Nyquist bandlimiting. |
| `#96` | **MORPHO-RD** | Turing (1952), *The Chemical Basis of Morphogenesis*; Pearson (1993) Gray-Scott RD, Science; Wolfram (1983) 1D CA; Beauchamp (1975) Walsh-Hadamard. | 2D reaction-diffusion + cellular automata + FWHT wavetable; `v5.37` fixed linear interpolation `fr` in `traj != 0u` A↔B branch. |

---

## Family 4 — Samples, Granular, Concatenative & Lo-Fi Organs

| ID | Engine | Foundational Academic References | Technical Critique & `v5.37` Status |
| :--- | :--- | :--- | :--- |
| `#4` | **SAMPLE** | IMA (1992) ADPCM; SoundFont 2.04 spec; Smith (2007) windowed-sinc interpolation. | Multi-zone ADPCM + SF2/SFZ PCM; `v5.37` removed duplicate ADPCM LP/deadzone and widened `stepq` to 64-bit. |
| `#7` | **TONEWHEEL** | Hammond (1934) electro-mechanical tonewheel; Abel et al. (2004) / Pekonen et al. (2011) Leslie Doppler rotor modeling, DAFx. | B3 drawbars + C/V + Leslie; `v5.37` removed redundant per-voice overdrive so the post-bus 122 tube stage handles authentic chord intermodulation. |
| `#13` | **SLICE** | Recycle / beat-slicing DSP; Bello et al. (2005), *A Tutorial on Onset Detection in Music Signals*, IEEE TSAP. | Transient auto-slicer with per-slice pitch/gain/reverse/choke. |
| `#50` | **GRNSM** | Roads (1988, 2001), *Microsound*, MIT Press; Gabor (1947). | Multi-mode granular/live-in engine with ADAA1 feedback. |
| `#60` | **GRIMM** | Jot & Chaigne (1991), *Digital Delay Networks for Designing Artificial Reverberators*, AES; Dattorro (1997) FDN reverb. | Dark ambient/dungeon synth FDN; `v5.37` replaced discontinuous single-tap shimmer with click-free dual-tap 180° Hann-windowed pitch tap. |
| `#68` | **MOSAIC** | Schwarz (2006), *Concatenative Sound Synthesis: The Early Years*, JNMR; Ross et al. (1974) AMDF. | Audio-follow corpus-based synthesis; `v5.37` removed `- (64 << 8)` cutoff bias, upgraded AMDF to lag step `1`, and fixed `d_amp` divisor `(float)n`. |
| `#78` | **GLISSON** | Roads (2001), *Microsound* (Ch. 3 Glisson synthesis); Xenakis (1992). | Gliding-frequency granular clouds; distinct microsound niche. |
| `#85` | **TAPE-TRON** | Bradley / Chamberlin / Mellotron (1963) magnetic tape replay; Valimäki et al. (2010) wow/flutter modeling. | Authentic tape wobble/capstan sag; `v5.37` eliminated multicore race on `pm->capstan_sag`. |

---

## Family 5 — Physical Modeling, Strings, Winds, Brass & Percussion

| ID | Engine | Foundational Academic References | Technical Critique & `v5.37` Status |
| :--- | :--- | :--- | :--- |
| `#16` | **STRINGS** | Solina / divide-down string ensemble; Välimäki et al. (2010). | Ensemble strings; `v5.37` guarded `4'` `inc << 2` against uint32 overflow. |
| `#36` | **ELEM** | Gillet (2015) Mutable Instruments Elements (MIT); Bilbao (2009), *Numerical Sound Synthesis*, Wiley. | Exciter-resonator modal engine; `v5.37` upgraded `em_fasttan` to exact clamped `tan(π f)` on float hosts. |
| `#37` | **RINGS** | Gillet (2015) Mutable Instruments Rings (MIT); Karplus & Strong (1983); Jaffe & Smith (1983), CMJ. | Gold-standard 6-mode modal/sympathetic/inharmonic resonator (64-mode, zero-artifact baseline). |
| `#38` | **BRAIDS** | Gillet (2013) Mutable Instruments Braids (MIT); Välimäki & Huovilainen (2006). | 48-shape macro-oscillator; `v5.37` upgraded 2× downsampler to exact 2-stage HIIR halfband matching `dsp_float.h`. |
| `#51` | **PHYS 2** | Smith (1992), *Physical Modeling Using Digital Waveguides*, CMJ 16(4); Välimäki et al. (1996); Bank & Sujbert (2005). | Dual-course acoustic/electric waveguides (incl. Electro-Charango & Yaybahar); `v5.37` negated `ap_a_q14` dispersion sign so stiff steel HF travels faster + added 1-pole LP phase-delay compensation. |
| `#66` | **SCANNED** | Verplank, Mathews & Shaw (2000), *Scanned Synthesis*, ICMC; Bilbao (2009) symplectic Verlet. | 4-topology sub-rate mass-spring scanner with Hermite4 readout & ADAA2 body warmth. |
| `#72` | **WIND-BOW** | McIntyre, Schumacher & Woodhouse (1983), JASA 74(5); Smith (1986) bowed string; Fletcher & Rossing (1998), *Physics of Musical Instruments*. | Coupled jet/reed/lip/bow waveguides; `v5.37` negated `c_disp` dispersion sign and hoisted anti-imaging SVF coefficients outside the sample loop. |
| `#74` | **BRASS-LIP** | Adachi & Sato (1996), *Trumpet Sound Simulation Using a Two-Dimensional Lip Vibration Model*, JASA 99(2); Bilbao & Chick (2013). | 8-mute brass bore/bell model; `v5.37` added Adachi-Sato pressure-difference $\Delta P$ + Bernoulli flow $\propto x_{\text{open}}\sqrt{|\Delta P|}\operatorname{sgn}(\Delta P)$ and hoisted anti-imaging/8-sample mute SVF coeffs. |
| `#82` | **PLATE-2D** | Bilbao (2009), *Numerical Sound Synthesis* (Ch. 12 Kirchhoff Plates); Chaigne & Lambourg (2001), JASA. | 20×20 2D FDTD plate/membrane (NEON SIMD); `v5.37` added circular free-rim ghost mirroring, exact circular fundamental eigenvalue `0.0755`, and `fm_fabsf`. |
| `#86` | **COLLIDE-NL** | Bilbao (2009); Avanzini & Rocchesso (2001), *Controlling Material Properties in Physical Models of Sounding Objects*, ICMC. | Nonlinear collision/impact modeling; strong metallic/spring transients. |
| `#89` | **PIANO-PM** | Bank & Sujbert (2005), *Generation of Longitudinal Vibrations in Piano Strings*, JASA; Chaigne & Askenfelt (1994), JASA. | Coupled piano string/hammer/soundboard; `v5.37` reversed cubic Lagrange taps (`d_int-1..+2`) and added exact `lp_pd` phase-delay compensation. |
| `#92` | **PHISEM** | Cook (1997), *Physically Informed Sonic Modeling (PHISEM): Synthesis of Percussive Sounds*, CMJ 21(3). | Complete `v5.37` overhaul: removed 176 Hz Poisson floor, added Cook's 2nd envelope (`snd_level`), independent L/R 4-mode SIMD bandpass banks, FS-invariant decays, and 24 diverse presets incl. dry one-shots. |
| `#95` | **PORT-HAM** | van der Schaft & Jeltsema (2014), *Port-Hamiltonian Systems Theory*; Bilbao, Ducceschi & Webb (2019), *Large-Scale Real-Time Modular Physical Modeling*, DAFx. | Complete `v5.37` overhaul: 6 distinct PHS ODEs (`DUFF STR`, `GONG NL`, `MEMB CAV`, `MAG FLUX`, `BOW NL`, `DBL PEND`), implicit-midpoint integration, 2× HIIR decimation, `f0`-independent damping, and 26 diverse presets. |

---

## Family 6 — Voice, Speech, Bioacoustics & Environmental Noise

| ID | Engine | Foundational Academic References | Technical Critique & `v5.37` Status |
| :--- | :--- | :--- | :--- |
| `#52` | **VOX PRO** | Klatt (1980), *Software for a Cascade/Parallel Formant Synthesizer*, JASA 67(3); Fant, Liljencrants & Lin (1985) LF glottal model; Rodet (1984) FOF. | Singing/choral/Khoomei formant engine with DIPH/SATB controls. |
| `#54` | **LYRIC-VOX** | Stylianou (2001), *Applying the Harmonic Plus Noise Model in Concatenative Speech Synthesis*, IEEE TSAP; Fant, Liljencrants & Lin (1985), *A Four-Parameter Model of Glottal Flow (LF)*, STL-QPSR 26(4); Klatt (1980, 1990), JASA 67(3) & 87(2); Sundberg (1974), *Articulatory Interpretation of the Singing Formant*, JASA 55(4); Hillenbrand et al. (1995), JASA 97(5); Delattre, Liberman & Cooper (1955), JASA 27(4); Boersma (1993) HNR; Taal et al. (2011) STOI; Kubichek (1993) MCD. | **v5.46 Upfront Verification & Overhaul Plan:** Previously used a zero-phase Dirac comb (`cos(k*θ)`) through an uncompensated 5-pole cascade + extra 3.1 kHz LPF (`tilt = -23.8 dB/oct`, `SFDR = -20 dB`, `IMD = 0.808`), dead `g_db[4]`, `14 ms` `SPH_SIL` cutouts between intra-word syllables, unsmoothed `+84/-107 cents` prosody jumps, raw unfiltered sine `CHOIR`/`GROWL`, 12 ms hard note-off, `SING_NH = 36` cap, and `24`-entry text wrap for presets `24..26`. **v5.46 equation-to-code fixes:** (1) Fant LF glottal spectral tilt $G(f) \propto (1 + (f/f_g)^2)^{-1/2} \cdot (1 + (f/f_a)^2)^{-1/2}$ + soft phase dispersion feeding a hybrid cascade/parallel 6-formant tract applying `SING_PH_TBL[].g_db[4]` + Fant higher-pole correction $+12\text{–}15\text{ dB}$ at 3–4 kHz + Sundberg Singer's Formant cluster (`2.8–3.2 kHz`); (2) remove intra-word `SPH_SIL` so Delattre-Liberman CV/VC locus glides stay continuous; (3) one-pole slewed prosody bounded to `±15 cents` + physiological F0 drift + delayed `5.4 Hz` vibrato; (4) formant-filtered `CHOIR`/`GROWL` + glottal-phase-modulated aspiration; (5) honor track `P_REL`, `SING_NH = 72`, and 27 native lyric texts (`VOXSING_NPRESETS_TXT = 27`). Validated by 7-gate `--profile vocal` (`V1..V7`). |
| `#62` | **FAUNA** | Mindlin & Laje (2005), *The Physics of Birdsong*, Springer; Fletcher (1992), *Acoustic Systems in Biology*, Oxford; Titze (1988) 2-mass vocal fold. | 47 bioacoustic/mythic species (Hopf/Bogdanov-Takens syrinx, 2-mass roar, cicada rib buckling). |
| `#64` | **NOISE PRO** | Perlin (1985, 2002) gradient noise; Välimäki et al. (2013), *A Perceptual Approach to Velvet Noise*, IEEE TASLP; Kellet pink filter. | Texture & ambient noise engine; `v5.37` fixed `NP_VELVET` wrap re-randomization so it emits true velvet noise instead of a pitched impulse buzz. |

---

## Family 7 — Drums, Chiptune, Glitch, Stochastic & Bytebeat

| ID | Engine | Foundational Academic References | Technical Critique & `v5.37` Status |
| :--- | :--- | :--- | :--- |
| `#5` | **DRUM** | Roland TR-808/909 analog drum circuit modeling; Kurt & D'Angelo (2019), DAFx. | Classic punchy drum kit engine; reliable GM lane mapping. |
| `#23` | **SID** | MOS 6581/8580 SID datasheet; Dag Lem / reSID 6581 MOSFET nonlinearity modeling. | Authentic chiptune combined waveforms; `v5.37` added `m->fine` on `inc2` and 8× OS on `sync`. |
| `#39` | **DRUMX** | Werner et al. (2015) analog percussion circuits; Bilbao (2009) membrane modes. | Extended drum kit synthesizer with richer tonal shaping. |
| `#40` | **HEX** | FM/analog hybrid drum synthesis; Chowning (1973). | 6-lane hex drum kit; `v5.37` fixed **uninitialized `tune_semi`** stack variable in `hex_note_on()`. |
| `#58` (`#67` slot) | **FRODHES** | Bilbao, Torin & van Walstijn (2015), *Physical Modeling of the Fender Rhodes Electric Piano*, DAFx/IEEE lineage; Desvages & Bilbao (2016) coupled beam/tine models; Faraday induction $V(t) = -d\Psi_B/dt$ magnetic pickup nonlinearity; inspired by `leonardoMirabal/frodhes` (GPL-3.0-only). | `v5.37` fixed continuous 1,378 Hz release damper buzz (`damper_fired`). `v5.41` eliminated preset-switch clicks via per-sample `mono_d_cur`/`pan_d_cur` depth smoothing + full voice-state flush on preset change, and recalibrated `pickup_drv`/`asym_bias` + output limiter headroom to a physics-aligned linear→bark curve. |
| `#76` | **GENDYN** | Xenakis (1992), *Formalized Music* (Ch. 9 Dynamic Stochastic Synthesis), Pendragon Press; Hoffman (2000), CMJ. | Complete `v5.37` overhaul: damped 2nd-order velocity walks, non-cancelling barriers, chord-length non-uniform Hermite, `vel01` wired, and 26 diverse presets. |
| `#80` | **BYTEBEAT** | Heikkilä / viznut (2011), *Algorithmic Symphonies from One Line of Code*; Roads (1996). | Live-editable formulaic expression synthesis; unique algorithmic/chiptune niche. |

---

## Family 8 — Modular, Neural/AI, Spatial & User-Programmable

| ID | Engine | Foundational Academic References | Technical Critique & `v5.37` Status |
| :--- | :--- | :--- | :--- |
| `#63` | **USER DSP** | Orlarey et al. (2009) Faust; Enzien Audio Heavy (`hvcc`); Haas et al. (2017) WebAssembly; `wasm3` v0.5.0 (MIT). | 3-ABI sandbox (`fl_dsp_*`, `hvcc`, Faust `-lang wasm-i`) + `SYNTH-DSL`; `v5.37` synced Android `UserDspWasm.cpp`, bundled 4 clean-room PlugData `hvcc` modules, and fixed `.json` sidecar auto-loading. |
| `#69` | **ATTRACTOR** | Lorenz (1963), *Deterministic Nonperiodic Flow*, J. Atmos. Sci.; Matsumoto (1984) Chua circuit; Rössler (1976); Sprott (2010). | Chaotic ODE synth + 6-dest Lorenz modulator; `v5.37` added dedicated `sub_ph` and wired `pitch_drift` into `ATT_GRAY_RD`. |
| `#83` | **WAVELET** | Daubechies (1992), *Ten Lectures on Wavelets*, SIAM; Mallat (1989), IEEE TPAMI; Donoho & Johnstone (1994) soft thresholding. | Multi-resolution wavelet-packet synthesis (NEON SIMD accelerated). |
| `#84` | **RAVE-AI** | Engel et al. (2020), *DDSP: Differentiable Digital Signal Processing*, ICLR (inspirational); **NOT** Caillon & Esling (2021) IRCAM RAVE (see disclosure above). | Zero-heap 10→12→21 Tanh-MLP + 16h complex-phasor + NPU seqlock; `v5.37` upgraded seqlock fences to `__atomic_thread_fence` acquire/release. |
| `#87` | **SWARM-3D** | Reynolds (1987), *Flocks, Herds, and Schools: A Distributed Behavioral Model* (Boids), SIGGRAPH; Woodworth (1938) ITD model. | 24-particle NEON SIMD spatial flock; `v5.37` corrected Woodworth `itd_max = 0.00033 * fs`, smoothed `FLUIDDRP` envelope, and replaced `CHITIN` step window with raised cosine. |
| `#88` | **MODULAR-X** | Moog (1965) Modular; Rob Hordijk (2009) Benjolin/Rungler; Whitwell Turing Machine; Moog 914 FFB. | Lightweight modular patchbay; `v5.37` alternated odd bandpass polarities in `ul_ffb914.h` (true Moog 914 response). |

---

## Cross-Engine Core DSP References

- **Filter Topology:** Zavalishin, V. (2018). *The Art of VA Filter Design* (rev. 2.1.0). Native Instruments.
- **Anti-Aliased Nonlinearities (ADAA):** Parker, J., Zavalishin, V., & Le Bivic, E. (2016). *Reducing the Aliasing of Nonlinear Waveshaping Using Continuous-Time Convolution*. DAFx-16.
- **PolyBLEP / PolyBLAMP:** Välimäki, V., & Huovilainen, A. (2006). *Oscillator Algorithms for Real-Time Digital Synthesis*. IEEE SPM 23(2); Esqueda, F., Välimäki, V., & Bilbao, S. (2016). *Rounding Corners with BLAMP*. DAFx-16.
- **Dual-Regime Loudness Gate:** ITU-R BS.1770-4 (2015). *Algorithms to Measure Audio Programme Loudness and True-Peak Audio Level*.
- **Oversampling Halfband IIR:** Valenzuela, R. A., & Constantinides, A. G. (1983). *Digital Signal Processing Schemes for Efficient Interpolation and Decimation* (HIIR polyphase allpass).

---

## `v5.38` Peer-Reviewed Mathematical Verification & Revisions

| ID | Engine | Verified Academic Model & Governing Equations | Follow-up Critiques & `v5.38` Fixes |
| :--- | :--- | :--- | :--- |
| `#4` | **SAMPLE** | IMA ADPCM 4-bit quantization noise shaping (`22.05 kHz`); Smith (2011). | Restored quadratic tail-hiss gate (`\|s\| < 96`) and gentle 2-tap anti-hiss LP strictly on ADPCM 4-bit paths (16-bit SF2 PCM untouched). |
| `#7` | **TONEWHEEL** | Hammond/Leslie acoustic rotor modulation; Smith (2010), *Physical Audio Signal Processing*. | Replaced ungated continuous `560 Hz–22 kHz` white-noise `wind_air` (`-46.4 dBFS`) with voice-envelope-gated `120–480 Hz` bandpass rotor air (~`-70 dBFS`), removed audio-rate noise ring-mod, and lifted horn LPF ceiling. |
| `#18` | **CS-POLY** | Yamaha CS-80 (1977) dual-layer architecture; Zavalishin (2018) series HPF→LPF TPT SVF. | Wired per-key Poly-AT (`ul_v_poly_at`, fallback `t->at`) to brilliance/level/vibrato, decoupled `fenv` from HPF to preserve brass lows, continuous Ring Mod wet + pitch-sweep env, free-running VCO phase drift, and Studio CS-80 Relative-Zero Ribbon toggle. |
| `#36` | **ELEM** | Bilbao (2009), *Numerical Sound Synthesis*; Zavalishin (2018) SVF Q28 fixed-point bounds. | Fixed `v5.37` `em_fasttan()` `int32_t` Q28 overflow (`tan(pi*0.49555)` wrapped `r+g` negative at `E5` mode #11 creating a `7.83 kHz` runaway pole); capped `fd <= 0.425` and `EM_HR_TOP = 0.42` with `int64_t` saturation. |
| `#51` | **PHYS 2** | Verge et al. (1994), *Jet formation in a flue pipe*, JASA 95(2); Fletcher & Rossing (1998) Helmholtz ocarina; Schelleng (1973), *The bowed string and the player*, JASA 53(1). | Removed raw white noise `nz_w>>2` from ocarina chiff and lowered sustain air to `-28..-32 dB`; cut `WG_BOW` `rosin_nz` ~4.5× with `1.1–2.2 kHz` LP (`HNR >= +22 dB`) and mapped bowed strings to warm wooden body profile. |
| `#56` | **VA PRO** | Zavalishin (2018), *The Art of VA Filter Design*, ch. 3–4 (TPT bilinear transform at `2*FS`). | Removed duplicate half-angle transform `g_2x = g/(1+sqrt(1+g^2))` after `ul_vapro_wdf_setup(..., 2*FS)` (restores 1 full octave of cutoff / `+537 Hz` avg centroid). |
| `#63` | **USER DSP** | Orlarey et al. (2009) Faust; Enzien Heavy (`hvcc`); Haas et al. (2017) WebAssembly (`wasm3`). | Unified Core + Android with `FL_USERDSP_WASM=1` in `libfm1core_frankenlucca.so`; added `UDSP_WASM = 9` embedding 12 curated Faust (8) + PlugData `hvcc` (4) modules as factory presets `22..33`. |
| `#72` | **WIND-BOW** | Välimäki & Karjalainen (1994), *Improving the digital waveguide model of a conical bore*, ICMC; Benade (1976); Fletcher & Rossing (1998). | Replaced non-inverting conical reflection with truncated-cone reflection ($R_{\text{cone}}(0) = -1$) and pitch-tracked spherical-wave pole. `v5.43` added FS-invariant 1-pole viscothermal reed HF bore loss (`5.2–9.4 kHz`) to tame Nyquist glare on `TOKYO ALTO SAX`, `TARKA`, and `BASS CLARINET`. |
| `#73` | **TEXTURA** | Minnaert (1933); van den Doel (2005), *Physically based models for liquid sounds*, ACM TAP. | Disabled mid-waveform slot-stealing in `RAIN`/`STORM`, smoothed `LEAF_TIN`/`SNAP` ($C^1$ onset, no `0.72` cliff), bounded `TX_EV_BUBBLE` chirp to `1.3×–1.85×`, and reduced `bed_velvet_w` to `0.08/0.06`. |
| `#75` | **SUBHARM** | Sala Mixtur-Trautonium (1930s); Välimäki & Huovilainen (2006) PolyBLEP. | Fixed crushing pre-ADAA overdrive (`1.65*4.50` -> clean Trautonium at low `DRIVE`), lowered fixed dry/body dominance, and expanded `26 -> 38` diverse alphabetical presets. |
| `#78` | **GLISSON** | Roads (2001), *Microsound* (Glisson synthesis); Shepard (1964). | Fixed `GL_DIR_DOWN` double-negative bug, decoupled `fenv` from `P_E2` glide direction, preserved exact chord/octave intervals in `GL_DIR_CHORD`/Shepard, and tamed AGC/tanh saturation. |
| `#81` | **PHASE-VOC** | Dolson (1986); Laroche & Dolson (1999), *Improved phase vocoder time-scale modification*, IEEE TSAP. | Decayed `PV_SRC_SONAR` noise floor with ping envelope and floor-weighted formant-shift ratio gain (fixes `+26.6 dB` noise inversion on `ALIEN FORMANT`). |
| `#89` | **PIANO-PM** | Chaigne & Askenfelt (1994), *Numerical simulations of piano strings I & II*, JASA 95(2)–(3); Bensa et al. (2003), JASA 114(2). | Pitch-scaled hammer contact time ($T_c \propto f_0^{-0.65}$) with null-free asymmetric pulse (`vs->h_pow`), frequency-compensated loop damping above `B5`, attenuated direct hammer feed to soundboard modes, and reverted `+7.6 dB` v5.37 over-boost. |
| `#91` | **WASSERSTEIN** | Solomon et al. (2015), *Convolutional Wasserstein Distances*, SIGGRAPH; Peyré & Cuturi (2019). | Added time-varying `A↔B` morph sweep (`vs->sc_env` + `shape`/`cutoff`/`mw`/`at`), filtered air noise for `NOIS AIR`, and sharper spectral contrast. |
| `#94` | **QUANTUM** | Feit, Fleck & Steiger (1982), *Solution of the Schrödinger equation by a spectral method*, J. Comput. Phys. 47(3). | Slowed SSFM to `15–75 Hz` with linear wavetable crossfade, properly scaled barrier height $V_0$ vs $k_0^2/2$ for true `BARRIER ECHO` reflection, and converted `TILT` to spectral shaping. |
| `#95` | **PORT-HAM** | Bilbao (2009), ch. 7; Falaize & Hélie (2016), *Applied Sciences* 6(10); Schelleng (1973). | Moved Stribeck bow friction inside the 2× implicit-midpoint loop using updated `p1`, widened playability window, added soft rail-guard for `DBL PEND`/`MAG FLUX`, and fixed `ul_preset_rigs.h` indices. |
| `#48` | **POLY-600** | Sequential Circuits Prophet-600 (1982), CEM3320 4-pole ladder; Zavalishin (2018), ch. 5. | `v5.43` added physically motivated CEM3320 HF slew-rate / parasitic feedback damping above `cut ~10 kHz` (tapers `k` down toward `15800` Q12) preventing `18 kHz` rail-to-rail self-oscillation scream on `GLIGLI CLAVINET`, `VIDEOGAMES`, `CLOCK TICK`, and `SONAR PING`. |
| `#18` | **CS-POLY** | Yamaha CS-80 (1977) ring modulator & dual-layer SVF. | `v5.43` trimmed `CS BELL` ring-mod wet (`92→68`) & LPF (`92→76`) to curb Nyquist foldover while keeping bell shimmer. |
| `#96` | **MORPHO-RD** | Turing (1952); Wolfram (1983) Elementary CA; Pearson (1993) Gray-Scott; FitzHugh (1961). | Removed redundant stacked CA smoothing passes, wired `FEED` to CA rule mutation/XOR depth, raised endpoint `B` evolution to `16` PDE steps / opposite CA rule, and removed static `wt_a` anchor drag. |

---

## v5.39 — Targeted Forensic Ear-Test Conformance & Fixes

| ID | Engine | Verified Academic Model & Governing Equations | Follow-up Critiques & `v5.39` Fixes |
| :--- | :--- | :--- | :--- |
| `#13` | **SLICE** | Varispeed ADPCM/PCM16 slicer; standard hardware sampler bus dynamics (soft-knee transient shaving). | Added integer rational Padé transient soft-knee (`1.375×` body lift, soft ceiling `±25000` above `±16384`) on both RAM PCM and ADPCM paths so high-crest drum breaks reach `-15.8 LUFS` parity with `#53 SURGE` without clipping. |
| `#36` | **ELEM** | Bilbao (2009), *Numerical Sound Synthesis*; Gillet (2014) Mutable Instruments Elements modal + banded waveguide bow. | Cleared stale 8-waveguide bow delay lines on pitch change with a 48-sample linear crossfade and slew-smoothed `el_flow_tick` telegraph flips (`>>3`) to eliminate `BOW CELLO` clicks; added above-`C4` `sqrt(f0/f_C4)` energy compensation (`1.0–2.25×`) on `BOUNC`/`PICK` to counter `1/cut` exciter and `EM_HR_TOP` mode-count rolloff (`BOUNCE BAR`). |
| `#73` | **TEXTURA** | Minnaert (1933), *On musical air-bubbles*, Phil. Mag. 16; van den Doel (2005), *Physically based models for liquid sounds*, ACM TAP. | Added non-chirping bandpass `TX_EV_DROPLET` splash (`1.2–4.6 kHz`), removed `TX_EV_BUBBLE` from `STORM`/`OCEAN`/`FOREST` (`0%`), reduced to `3%` in `RAIN` and `12%` in `STREAM`, damped bubble amplitude (`0.52→0.20`) and chirp (`0.14–0.30`), and blended `25%` splash noise. Verified by automated 10 ms sliding-DFT chirp-blip detector in `test_v539_targeted_fixes_qa.c`. |
| `#86` | **COLLIDE-NL** | Bilbao (2009), ch. 8; Ducceschi & Bilbao (2022), *Non-iterative simulation of nonlinear collisions*, J. Sound Vib. | Removed broadband `n_lp` noise injected in parallel into `mono_sig` via `contact_buzz` (leaving only modal-coupled `tanh(F_cpl/k_ref)` energy), lowered `n_lp` cutoff (`0.35→0.08`, ~`600 Hz`), cut bow noise (`0.025→0.005`), and softened velocity-derivative pickup (`0.14→0.08` / `0.12→0.07`). |
| `#94` | **QUANTUM** | Tannor (2007), *Introduction to Quantum Mechanics: A Time-Dependent Perspective*; Feit, Fleck & Steiger (1982) SSFM. | Replaced identical Gaussian seeds with potential-specific initial wavefunctions (`HARMONIC`, asymmetric `DBL WELL`, super-Gaussian `QUARTIC`, Bloch `LATTICE`, high-`k0` `BARRIER`, radial nodal `COULOMB`), added probability-density fringes `ρ = |ψ|² - 1/N`, dedicated 1-pole LP/HP `TILT`, increased `dt_scl` (`0.14–0.56`) / `k_f` (`0.22`), and re-voiced all 24 presets across full `TILT 8..118`. |
| `#96` | **MORPHO-RD** | Wolfram (1983), *Statistical mechanics of cellular automata*, Rev. Mod. Phys. 55(3); Pratt (2007) Walsh-Hadamard sequency. | Assigned Wolfram-authentic seeds (`R30` single-bit chaos, `R90` Sierpinski fractal, `R110` sparse gliders, `R150` tri-symmetric parity), fixed `mrd_note_on` state pollution after endpoint-`B` synthesis, added rule-distinct Walsh-sequency shaping masks (`R90` odd/dyadic, `R110` popcount-tracked formant window, `R150` tri-parity metallic clusters), and re-voiced all 8 `CA RULE*` / `CELLULAR*` presets. |

---

## v5.45 — Ola 4 Upfront Academic Mathematical Verification (Pre-Implementation Gate)

Recorded **before** writing any DSP code for **WaveScan (`#55 HYPER8`, `#61 VITALIS`)**, **TUBE RACK (clean-room HellRaiser)**, **DUELL v1.6-inspired VA polish**, and **Hi-Density Additive (`256–512` partials NEON)**, fulfilling the Academic Mathematical Verification Rule:

| Feature / Engine | Verified Primary Citations (IEEE / DAFx / JASA / AES) | Governing Equations & Equation-to-Code Correspondence | Published Critiques, Pitfalls & Deliberate Design Decisions |
| :--- | :--- | :--- | :--- |
| **WaveScan (`#55 HYPER8`, `#61 VITALIS`)** | Lane, Hoory, Martinez & Wang (1997), *Modeling Analog Synthesis with Bandlimited Wavetables*, IEEE Workshop/ICASSP; Roads (1996), *The Computer Music Tutorial*, Ch. 4; Välimäki & Huovilainen (2007), *Antialiasing Oscillators in Subtractive Synthesis*, IEEE SPM 24(2); Stilson & Smith (1996), *Analyzing the Moog VCF* / *Alias-Free Digital Synthesis of Classic Analog Waveforms*, ICMC. | **3-axis bandlimited mipmap lookup:** given normalized phase $\phi \in [0, 1)$, continuous scan position $s \in [0, M-1]$ across $M = 8$ catalog wave slots, and pitch-dependent octave band $b = \max(0, \lfloor \log_2(f_0 / f_{\text{base}}) \rfloor)$: $y(\phi, s, b) = (1 - \alpha) \cdot L_b(\phi, s) + \alpha \cdot L_{b+1}(\phi, s)$, where $L_b(\phi, s) = (1 - \mu) T_{b, i}(\phi) + \mu T_{b, i+1}(\phi)$ with $i = \lfloor s \rfloor$, $\mu = s - i$, and harmonic cutoff $K_b = \lfloor f_s / (2 f_0^{(b)}) \rfloor$. **Time-domain phase-aligned linear/cubic morphing** is exact when all 8 slots share a common zero-phase fundamental alignment (DFT bin-0 DC removed, bin-1 phase rotated to $\sin$). | **Critique:** Naive crossfading of arbitrary-phase frames creates destructive fundamental cancellation (volume dip at $\mu = 0.5$); high-rate scan modulation introduces sidebands above Nyquist. **Decision:** Normalize and phase-align each slot to zero-phase fundamental at mipmap build time; crossfade adjacent bandlimited octave mipmaps (`K_b` truncated via DFT/IFFT or direct harmonic sum) and smooth scan coordinate $s$ via 1-pole slew ($\tau \approx 1.5\text{ ms}$) to suppress zippering and sideband aliasing. |
| **TUBE RACK (clean-room HellRaiser)** | Parker, Zavalishin & Le Bivic (2016), *Reducing the Aliasing of Nonlinear Waveshaping Using Continuous-Time Convolution*, DAFx-16 (ADAA1); Bilbao, Esqueda, Parker & Välimäki (2017), *Antiderivative Antialiasing of Memoryless Nonlinearities*, IEEE SPL 24(10) (ADAA2); Yeh, Abel & Smith (2010), *Automated Physical Modeling of Nonlinear Audio Circuits*, IEEE TASLP 18(4); Koren (1996), *Improved Vacuum-Tube Models for SPICE Simulations*, AES. | **ADAA1 for odd/asymmetric saturation $f(x) = \tanh(x + b) - \tanh(b)$:** $F_1(x) = \ln\cosh(x + b) - x\tanh(b)$, $y[n] = \frac{F_1(x[n]) - F_1(x[n-1])}{x[n] - x[n-1]}$ for $|x[n] - x[n-1]| > \epsilon$ ($\epsilon = 10^{-5}$), else $f(\frac{x[n]+x[n-1]}{2})$. **ADAA2 (quadratic antiderivative $F_2$)** uses $y[n] = \frac{2}{x_0 - x_2}\left(\frac{F_2(x_0)-F_2(x_1)}{x_0-x_1} - \frac{F_2(x_1)-F_2(x_2)}{x_1-x_2}\right)$ for near-quadratic alias attenuation. **Power-supply sag:** envelope follower $v_{\text{sag}}[n] = (1 - \alpha_{\text{sag}}) v_{\text{sag}}[n-1] + \alpha_{\text{sag}} |x[n]|$ modulates rail headroom $g_{\text{rail}} = \frac{1}{1 + \beta v_{\text{sag}}}$. | **Critique (Bilbao et al. 2017):** ADAA1 adds 0.5-sample group delay and slight HF droop above 10 kHz; ill-conditioned denominator near $x_0 \approx x_1$ causes catastrophic cancellation in float32. **Decision:** Use exact `double` accumulation only in ill-conditioned fallback threshold ($\epsilon = 10^{-4}$ for ADAA2, $\epsilon = 10^{-5}$ for ADAA1) with midpoint fallback $f(\frac{x_0+x_1}{2})$; zero heap, zero branch spikes, 5 distinct tube transfer curves (Triode Warm, Pentode Push, Grid Clip, Starved Bias, Dual Cascode). |
| **DUELL-inspired VA Polish (Self-Oscillation, Pre-Filter ADAA Wavefold, Bass Guard, 4×–5× Unison)** | Huovilainen (2004), *Non-Linear Digital Implementation of the Moog Ladder Filter*, DAFx-04; Zavalishin (2012–2020), *The Art of VA Filter Design*, v2.1.2 (TPT/ZDF); Esqueda, Pöntynen, Välimäki & Parker (2017), *Virtual Analog Buchla 259e Wavefolder*, DAFx-17; Stilson & Smith (1996), *Analyzing the Moog VCF with Considerations for Digital Implementation*, ICMC. | **TPT/ZDF 4-pole ladder:** $g = \tan(\pi f_c / f_s)$, $G = g / (1 + g)$, $G_4 = G^4$, $S = G^3 s_1 + G^2 s_2 + G s_3 + s_4$, $u = \frac{x - k S}{1 + k G_4}$, self-oscillation exact at $k = 4$ (poles on unit circle in bilinear $z$-plane). **Bass Guard (passband gain compensation):** $x_{\text{comp}} = x \cdot (1 + c_{\text{bass}} \cdot k)$, $c_{\text{bass}} \in [0, 0.5]$ compensating the $1/(1+k)$ DC attenuation of the ladder feedback loop. **Sine-wavefolder ADAA1:** $f(x) = \sin(x)$, $F_1(x) = -\cos(x)$, $y[n] = \frac{-\cos(x_0) + \cos(x_1)}{x_0 - x_1}$ (zero trig pole issues, exact closed form!). | **Critique (Zavalishin 2020; Will Pirkle 2019):** Full $c_{\text{bass}} = 1.0$ with high drive clips internal ladder stages; naive `k > 4` explodes without saturation. **Decision:** Cap $k_{\max} = 4.02$ with $\tanh$ stage limiter in the feedback path, cap `BASS GUARD` compensation at `0.5` ($+6\text{ dB}$ max DC lift) with soft gain trim so loudness stays within BS.1770 bounds, and detune 4×/5× unison spreads symmetrically with equal-power $1/\sqrt{N}$ normalization. |
| **Hi-Density Additive (`256–512` partials NEON)** | Serra & Smith (1990), *Spectral Modeling Synthesis: A Sound Analysis/Synthesis System Based on a Deterministic Plus Stochastic Decomposition*, CMJ 14(4); Moorer (1977), *Signal Processing Aspects of Computer Music*, Proc. IEEE 65(8); Freed, Rodet & Depalle (1993), *Synthesis and Control of Hundreds of Sinusoidal Partials on a Desktop Computer*, ICMC. | **Coupled-form quadrature phasor recurrence (4-wide SIMD / NEON):** for each partial $k = 1 \dots N$ ($N \in \{64, 128, 256, 512\}$) with angular increment $\omega_k = 2\pi f_k / f_s$, skip strictly if $f_k \ge 0.48 f_s$ (exact alias-free truncation!); advance $(c_k, s_k)$ via $c_k' = c_k \cos\omega_k - s_k \sin\omega_k$, $s_k' = s_k \cos\omega_k + c_k \sin\omega_k$, with periodic radius renormalization $r = 1.5 - 0.5(c_k^2 + s_k^2)$ every 64 samples to prevent float32 amplitude drift. **Spectral tilt & inharmonic stretch:** $f_k = f_0 \cdot k \cdot \sqrt{1 + B k^2}$ (Fletcher 1964 stiff-string dispersion), $A_k = k^{-\gamma} \cdot \text{comb}(k)$. | **Critique:** Unnormalized phasor recurrence drifts in amplitude over long notes (growing >1.0 or decaying to 0); calling `sinf()` 512×/sample wastes >4× CPU. **Decision:** Use `fl_simd.h` 4-lane NEON/SSE2/scalar quadrature recurrence with exact Newton-Raphson radius renormalization (`1.5 - 0.5*(c^2+s^2)`) every 64 samples and strict Nyquist cutoff `f_k < 0.48*fs`, capping active loops at `K_nyq` so high notes cost almost nothing. |

---

## v5.45 — Ola 5 Spatial & 3D FEM Modal Academic Verification (`P2`, `P3`)

| Module | Verified Primary Citations | Governing Equations & Correspondence | Critiques & Decisions |
| :--- | :--- | :--- | :--- |
| **`P2` Ambisonics FOA (ACN/SN3D + MagLS) & VBAP** (`ul_ambi_vbap.h`) | Schörkhuber, Zaunschirm & Höldrich (2018), DAGA; Zotter & Frank (2019), *Ambisonics*, Springer; Pulkki (1997), JAES 45(6). | ACN/SN3D: $W = m$, $Y = m\sin\theta\cos\phi$, $Z = m\sin\phi$, $X = m\cos\theta\cos\phi$. MagLS split at $\sim 1.5\text{ kHz}$ preserves LF cardioid/ITD while restoring HF diffuse-field magnitude ($+1.28\times$). 2D/3D VBAP: $\mathbf{g} = \mathbf{L}^{-1}\mathbf{p}$, $\mathbf{g}_{\text{norm}} = \mathbf{g} / \|\mathbf{g}\|_2$. | Low-order complex least-squares HRTF fitting causes HF comb filtering; MagLS relaxes HF phase constraint to eliminate coloration. |
| **`P3` 3D Acoustic Cavities (FEM Modal Banks)** (`ul_fem_cavity3d.h`) | O'Brien, Shen & Gatchalian (2002), ACM SCA; Bilbao (2009), *Numerical Sound Synthesis*, Wiley. | Parallel 2-pole damped eigenmode resonators: $y_k[n] = 2r_k\cos\omega_k y_k[n-1] - r_k^2 y_k[n-2] + b_{0,k} x[n]$ with $r_k = e^{-\sigma_k d_m / f_s}$, $f_k = f_{0,k} / s_{\text{scale}}$. | Full real-time 3D FDTD exceeds tablet ARM64 thermal budget; precomputed 16-mode banks parameterized by scale & material damping run 4-wide NEON at minimal CPU. |

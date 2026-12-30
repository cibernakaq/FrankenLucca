# Sequencer Academic References & Mathematical Conformance

This document records the authoritative peer-reviewed literature, governing equations, equation-to-code correspondences, and published critiques behind **FrankenLucca Unleashed**'s sequencing, rhythmic, microtonal, macro-composition, and generative subsystems (`v5.62 LTS` / `Studio 5.5.17`).

All core sequencing engines live in portable C11 inside `firmware/src/` with zero heap allocation, zero locks, and deterministic seeding. External microtonal tuning (`MTS-ESP`) lives strictly inside the native DAW wrapper (`daw/`) to preserve zero platform-header leakage.

---

## 1. Timing, Groove, Meter & Micro-Expression

### 1.1 Tempo-Dependent Swing — Friberg & Sundström (2002)
- **Citation:** Friberg, A., & Sundström, A. (2002). *Swing ratios and ensemble timing in jazz performance: Evidence for a common rhythmic pattern.* Music Perception, 19(3), 333–349.
- **Model:** Empirical jazz swing ratio (*beat-upbeat ratio*, BUR = $L / S$) decreases linearly with tempo from approximately `2.8:1`–`3.0:1` at slow tempi (`~70–100 BPM`) toward `1.0:1` (straight) above `~220 BPM`, keeping the short upbeat duration near a perceptual minimum (`~95–100 ms`).
- **Equation-to-Code (`firmware/src/unleashed/seq_pro/ul_aksak.h`, `ul_fs2002_swing_delta`):**
  $$r(\text{BPM}) = \mathrm{clamp}\!\left(1.0 + \max(0,\; 220 - \text{BPM}) \cdot 0.012,\; 1.0,\; 3.0\right)$$
  $$\Delta = \text{base\_period} \cdot \frac{(r - 1) \cdot s}{2 (r + 1) \cdot 100}$$
  Even steps play at `base_period + Δ`, odd steps at `base_period - Δ`, preserving exact bar duration.
- **Critique / Refinement:** Classic fixed-percentage MPC swing ignores tempo scaling and feels robotic at fast tempos or sluggish at ballads. Enabling `FS2002` adaptive swing fixes this while preserving classic linear swing as the opt-out default.

### 1.2 Non-Isochronous Additive Meters (Aksak) — Arom (1991) & London (2012)
- **Citations:**
  - Arom, S. (1991). *African Polyphony and Polyrhythm*. Cambridge University Press.
  - London, J. (2012). *Hearing in Time: Psychological Aspects of Musical Meter* (2nd ed.). Oxford University Press.
- **Model:** Non-isochronous additive cycles combine short (`2`) and long (`3`) metrical units (e.g., `7/8 = 2+2+3` Rachenitsa, `3+2+2` Kalamatianos, `9/8 = 2+2+2+3` Karsilamas, `11/8 = 2+2+3+2+2` Kopanitsa, `8/8 = 3+3+2` Tresillo).
- **Code (`ul_aksak.h`, `ul_aksak_step_len`):** Uses 64-bit integer scaling `base_len * unit * cycle_len / cycle_sum`, keeping total cycle length invariant and avoiding floating-point phase drift across arbitrarily long loops.

### 1.3 Canonical Euclidean Rhythms — Toussaint (2005)
- **Citation:** Toussaint, G. (2005). *The Euclidean algorithm generates traditional musical rhythms.* Proceedings of Bridges: Mathematical Connections in Art, Music, and Science, 47–56.
- **Model:** Maximally even distribution of $k$ onsets across $n$ slots with rotation $r$:
  $$p = (i + n - (r \bmod n)) \bmod n, \qquad \text{hit}(i) \iff (p \cdot k) \bmod n < k$$
- **Code (`firmware/src/unleashed/seq_pro/ul_flpat.h`, `ul_euclid_hit`):** Guarantees exact onset placement at step `r` (`0` when unrotated). Earlier phase-offset approximations placed the initial accent off beat 1; `ul_euclid_hit()` removes that discrepancy.

### 1.4 Temporal Canons & Continuous Phase Drift — Nancarrow & Reich
- **Citations:**
  - Gann, K. (1995). *The Music of Conlon Nancarrow*. Cambridge University Press.
  - Reich, S. (1968). *Music as a Gradual Process*. Writings on Music.
- **Code (`firmware/src/unleashed/seq_pro/ul_canon.h`):** 4 independent Q16 sample-accurate polyphonic playheads supporting `10` ratios (`1/4×, 1/2×, 3/4×, 1×, 1.5×, 2×, 4:5, 5:4, √2, φ`) plus continuous `drift_pct` (`-100..+100%`) and explicit note-off tracking via `last_notes[4]` on transport stop (`ul_canon_reset_rt()`).

### 1.5 Symbolic Groove AI (`P7`) — Gillick et al. (2019) & Witek et al. (2014)
- **Citations:**
  - Gillick, J., Roberts, A., Engel, J., Eck, D., & Bamman, D. (2019). *Learning to Groove with Inverse Sequence Transformations (GrooVAE).* ICML 2019.
  - Witek, M. A. G., Clarke, E. F., Wallhagen, M., Kringelbach, M. L., & Vuust, P. (2014). *Syncopation, body-movement and pleasure in groove music.* PLoS ONE, 9(4), e94446.
- **Code:** `tools/forge_packs/build_p7_symbolic_groove.py` (trained FP32 TFLite model, pure `FULLY_CONNECTED` + `TANH` ops), `firmware/src/unleashed/seq_pro/ul_symbolic_groove.h` (lock-free seqlock tensor ingestion + portable C11 fallback `ul_sg_humanize_groove` / `ul_sg_inpaint` preserving unmasked steps bit-for-bit).
- **Hardware Policy:** Runs on **LiteRT 2.4.1 GPU (Adreno/Mali) + XNNPACK CPU**. Hexagon NPU execution is intentionally deferred pending open-source licensing resolution.

---

## 2. Live-Coding Algebra (`FL-PAT v2`)
- **Citation:** McLean, A. (2014). *Making programming languages to dance to: Live coding with Tidal.* Proceedings of FARM 2014, ACM.
- **Code (`ul_flpat.h`, `ul_flpat_compile_ex`):** Supports note/drum tokens, chords `(c4,e4,g4)`, canonical Euclid `x(k,n[,r])`, ratchet `*N`, cycle slow-down `/N`, sub-step grouping `[a b]`, cycle alternation `<a b c>`, probability `?p`, and reversal `rev`.

---

## 3. All 40 `GEN LAB PRO` Generative Sequencer Engines

### 3.1 Classic & Foundational (`0..6`)
| ID | Name | Primary Reference | Core File |
|---:|---|---|---|
| 0 | `GRIDS` | Gillet, É. (2013), Mutable Instruments Grids 5×5 topographic drum map | `seq_gen.c` |
| 1 | `MARBL` | Gillet, É. (2018), Marbles *Déjà Vu* Bernoulli shift-register sampling | `seq_gen.c` |
| 2 | `TB3PO` | Vestal, C. / `djphazer` (2020), acid 303 pattern constraints | `seq_gen.c` |
| 3 | `HARM` | Antonucci, J. I., multi-track functional bass/chord/lead voice-leading | `seq_gen.c` |
| 4 | `CA 1D` | Wolfram, S. (1983), *Statistical mechanics of cellular automata* (Rules 30, 90, 110, 184) | `seq_gen.c` |
| 5 | `EUCMK` | Toussaint (2005) + Markov chain interval transitions | `seq_gen.c` |
| 6 | `CNTPT` | Fux, J. J. (1725), *Gradus ad Parnassum* (contrary, parallel, canon, suspension) w/ exact scale-mask projection | `seq_gen.c` |

### 3.2 Theory, Spatial & Dynamical (`7..17`)
| ID | Name | Primary Reference | Core File |
|---:|---|---|---|
| 7 | `TONNTZ` | Cohn, R. (1998), *Introduction to Neo-Riemannian Theory*, JMT 42(2) (`P/L/R/N/S/H`) | `seq_gen_theory.c` |
| 8 | `L-SYS` | Lindenmayer, A. (1968) / Prusinkiewicz & Lindenmayer (1990), *The Algorithmic Beauty of Plants* (512-token stochastic L-system) | `seq_gen_theory.c` |
| 9 | `TINTN` | Pärt, A. (1976), *Tintinnabuli* M-voice + T-voice triad pairing | `seq_gen_theory.c` |
| 10 | `SIEVE` | Xenakis, I. (1992), *Formalized Music*, ch. 11 (residual congruences & Boolean ops) | `seq_gen_math.c` |
| 11 | `MESSN` | Messiaen, O. (1944), *Technique de mon langage musical* (7 Modes of Limited Transposition & palindromes) | `seq_gen_math.c` |
| 12 | `V-LDR` | Tymoczko, D. (2011), *A Geometry of Music*, Oxford Univ. Press (voice-crossing & parallel 5th/8th penalties) | `seq_gen_math.c` |
| 13 | `LIFE2` | Gardner, M. (1970), Conway's Life 16×16 toroidal grid + HighLife/DayNight/Seeds | `seq_gen_spatial.c` |
| 14 | `PENDL` | Strogatz, S. H. (1994), coupled phase oscillators | `seq_gen_spatial.c` |
| 15 | `BOIDS` | Reynolds, C. W. (1987), *Flocks, herds and schools*, SIGGRAPH | `seq_gen_spatial.c` |
| 16 | `RUNGL` | Hordijk, R. (2009), *The Blippoo Box*, Leonardo Music Journal (shift-register chaos) | `seq_gen_chaos.c` |
| 17 | `GENET` | Biles, J. A. (1994), *GenJam*, ICMC (interactive evolutionary breeding with locked steps & ratings preserved per elite) | `seq_gen_chaos.c` |

### 3.3 Academic Expansion (`18..26`, `firmware/src/unleashed/gen/seq_gen_acad.c`)
| ID | Name | Primary Reference & Equation Notes |
|---:|---|---|
| 18 | `ORACL` | Assayag, G., & Dubnov, S. (2004), *Using Factor Oracles for Machine Improvisation*, Soft Computing 8(9); Pachet (2003). Incremental automaton over scale-degree symbols with suffix links `slink[]` and longest repeated suffix `lrs[]` gating recombination. |
| 19 | `VITER` | Raphael, C., & Stoddard, J. (2004), *Functional Harmonic Analysis Using Probabilistic Models*, CMJ 28(3). Exact log-space Viterbi DP over 12 major/minor tonic/dominant/subdominant hidden states driven by melody pitch-class emission likelihoods. |
| 20 | `PCFG` | Rohrmeier, M. (2011), *Towards a Generative Syntax of Tonal Harmony*, J. Math. & Music 5(1). Bounded-depth recursive derivation (`T → T D T`, `D → S D`, secondary dominants) ensuring cadential closure without heap growth. |
| 21 | `WITEK` | Longuet-Higgins, H. C., & Lee, C. S. (1984) + Witek et al. (2014). Metric-weight syncopation scoring `sgen_witek_score()` optimizes step placement toward the inverted-U pleasure peak. |
| 22 | `XRONO` | Milne, A. J., Bulger, D., Herff, S. A., & Sethares, W. A. (2016), *Perfectly balanced rhythms*, J. Math. & Music 9(1). Generates Well-Formed (MOS), Perfectly Balanced, and Nested Euclidean cycles. |
| 23 | `SCHIL` | Schillinger, J. (1941), *The Schillinger System of Musical Composition*. Minor resultant $r_{a:b}$ (period $a \cdot b$ union of impulses spaced by $a$ and $b$) and major resultant variations. |
| 24 | `HAWKS` | Hawkes, A. G. (1971), *Spectra of some self-exciting and mutually exciting point processes*, Biometrika 58(1). Conditional intensity $\lambda(t) = \mu + \sum_{t_i < t} \alpha e^{-\beta(t - t_i)}$ clamped to stability $\alpha / \beta < 1$. |
| 25 | `XENAK` | Xenakis, I. (1971/1992), *Formalized Music*. Poisson/Weibull inter-onset interval (IOI) sampling paired with Cauchy heavy-tailed pitch dispersion around the active tonic. |
| 26 | `1/F` | Voss, R. F., & Clarke, J. (1975), *'1/f noise' in music and speech*, Nature 258; Voss-McCartney 8-octave summing algorithm for correlated long-range melodic contour. |

### 3.4 Frontier Expansion (`27..30`, `firmware/src/unleashed/gen/seq_gen_frontier.c`)
| ID | Name | Primary Reference & Equation Notes |
|---:|---|---|
| 27 | `MAPEL` | Mouret, J.-B., & Clune, J. (2015), *Illuminating search spaces by mapping elites*, arXiv:1504.04909. Maintains a `6×6` Quality-Diversity archive indexed by `(Density Bin, Witek Syncopation Bin)` storing highest-fitness rhythmic/melodic elites in `.pool`. |
| 28 | `CHIMR` | Abrams, D. M., & Strogatz, S. H. (2004), *Chimera states for coupled oscillators*, PRL 93; Izhikevich, E. M. (2003), *Simple model of spiking neurons*, IEEE TNN 14(6). Dual-mode Kuramoto non-local phase coupling and spiking neural membrane dynamics. |
| 29 | `HILBR` | Hilbert, D. (1891) / Skilling (2004). Locality-preserving `d2xy(order, d)` curve mapping 1D step index across a 2D Tonnetz pitch × velocity/cutoff surface. |
| 30 | `PETRI` | Haus, G., & Sametti, A. (1991), *SCORESYNTH*, Computer Music Journal 15(4). Concurrent 12-place token-passing Petri Net producing polyrhythmic interlocking phrases with stochastic transition firing. |

### 3.5 Unified Live Stream Engines (`31..39`, `firmware/src/unleashed/tessera/ts_gen.c` & `ul_gen_unified.c`)
All nine live generators keep deterministic seeds, run in `< 2 µs/step` with zero heap allocation, and are mapped to `GEN LAB PRO` IDs `31..39` alongside legacy Tessera aliases (`ATLAS -> GRIDS`, `EUCLID -> EUCMKV`, `MARKOV -> ORACL`, `CHORD -> VOICELDR`):

| ID | `GEN LAB PRO` / Tessera | Primary Reference, Equation & v5.57 Fixes / Critiques |
|---:|---|---|
| 31 | `TURNG` / `TURING` | **Whitwell, T. (2012)**, *Music Thing Turing Machine*. Upgraded to a full **32-bit shift register** (`r->reg` `uint32_t`). Feedback probability `0%` = locked loop, `50%` = maximum entropy, `100%` = $2\times$ inverted cycle. Unbiased 8-bit DAC readout `(dac8 * 7 * span) >> 8` removes earlier modulo bias. |
| 32 | `BOUNC` / `BOUNCE` | **Tabachnikov, S. (2005)**, *Geometry and Billiards*, AMS. Replaced integer $L_1$ velocity formula (which lost $29.3\%$ speed at $45^\circ$ and prevented ergodic orbits) with continuous `float32` unit-norm elastic billiards (`bvx = cosf(rad)`, `bvy = sinf(rad)`, $\|v\|_2 = 1.0$). |
| 33 | `CNSTL` / `CONSTEL` | **Whitney, J. (1980)**, *Digital Harmony*, McGraw-Hill. Added **Mode 1 (`cs_auto == 2`)** differential polar harmonic orbits $\phi_k(n+1) = (\phi_k(n) + \omega_k) \bmod 1$ emitting notes on phase wrap, plus 64-note capture ring. |
| 34 | `SERIS` / `SERIES` | **Nørgård, P. (1959)**, *Infinity Series* (*Uendelighedsrækken*, **OEIS A004718**: $a(0)=0,\; a(2n)=-a(n),\; a(2n+1)=a(n)+1$). Fixed negative modulo discontinuity via centered reflective mirror folding around `span_deg / 2`. Added **Mode 1 (`sr_start >= 64`)** 12-tone $P/R/I/RI$ matrix row quantized to scale per **Lerdahl, F. (1988)**, *Cognitive constraints on compositional systems*. |
| 35 | `ANSWR` / `ANSWER` | **Eno, B. (1978)**, *Music for Airports* (expanded `AN_ENO[3][8]` distinct prime tape lengths across all 8 tracks: `{5,7,11,13,17,19,23,29}` up to `{23..53}`). Added **Mode 2 (`an_mode == 2`)**: live suffix-linked reply over a 64-note ring inspired by **Pachet, F. (2003)**, *The Continuator*, IEEE CGA, and **Assayag & Dubnov (2004)** Factor Oracle. |
| 36 | `MORPH` / `MORPH` | **Toussaint, G. (2005/2013)**, *The Geometry of Musical Rhythm*, CRC Press. Replaced Bernoulli coin-flip interpolation (which broke onset density) with deterministic **1D Optimal Transport / Necklace Swap-Distance** interpolation between rhythmic onset indices. |
| 37 | `AWAKE` / `AWAKE` | **Crabtree, B. (2018)**, *Monome Norns Awake*. Dual coprime phase loops (`awake_a`, `awake_b`, lengths `1..16`) exposed directly via `FL-TABLE` (`ul_gedit_set_table` kinds `1`/`2`). |
| 38 | `QUAD` / `QUAD` | True **`4×4` matrix** (`ul_gen_quad[ti][row][col]`) with column rotation (`qcol`), directional modes (forward/back/pendulum/random), and cross-track link bitmask; row 0 mirrors to legacy `ts_quad.grid`. |
| 39 | `POLY` / `POLY` | **Pressing, J. (1983)**, *Cognitive isomorphisms between pitch and rhythm in world musics*, Studies in Music; **London, J. (2004)**, *Hearing in Time*. Fixed mono round-robin collapse by emitting **up to 4 simultaneous polyphonic voices** on metric coincidences. |

---

## 4. Organic Modulation & Macro-Composition Architecture (`TESSERA ARCHITECT`)

### 4.1 Chaotic Jerk Attractor (`TIDE 1..3`) — Sprott (1997/2000)
- **Citations:**
  - Sprott, J. C. (1997). *Simplest dissipative chaotic flow.* Physics Letters A, 228(4–5), 271–274.
  - Sprott, J. C. (2000). *Simple chaotic systems and circuits.* American Journal of Physics, 68(8), 758–763.
- **Equation-to-Code (`firmware/src/unleashed/tessera/ts_cords.c`, `ts_sprott_deriv`):**
  $$\dddot{x} + 0.6\ddot{x} + \dot{x} = |x| - 1$$
  Upgraded from first-order Euler to **4-stage Runge-Kutta (`RK4`)** with clamped `dt <= 0.12`, deterministic reset of `sloth_due[tr][c]` on play, full `(x, y, z)` divergence guard, and centered bipolar readout $x / 1.85$.

### 4.2 Anti-Synchronous LFO Bank (`SWARM 1..8`) — Hurwitz Golden Ratio $\varphi$
- **Citation:** Hurwitz, A. (1891). *Über die angenäherte Darstellung der Irrationalzahlen durch rationale Brüche*, Math. Ann. 39.
- **Code (`ts_cords.c`, `TS_OCHD_S[8]`):** Replaced rational `1.600` spacing with **irrational golden-ratio scaling** $\varphi = (1+\sqrt{5})/2 \approx 1.61803399$ (`{64.0, 39.5542, 24.4458, 15.1083, 9.3375, 5.7709, 3.5666, 2.2043} s`) so the 8 free-running LFOs remain maximally phase-decorrelated.

### 4.3 Macro-Composition & Form Engine (`ts_longform.c`)
| Mechanism | Primary Academic Literature | Implementation Notes |
|---|---|---|
| Hierarchical Phrase Form | **Lerdahl, F., & Jackendoff, R. (1983)**, *A Generative Theory of Tonal Music (GTTM)*, MIT Press. | `TS_FORMS` (`AB..AABC`) × `PB[5] = {4, 8, 16, 32, 64}` bars with deterministic section memory (`A/A'/B/C`). |
| Functional Tension Arcs | **Cope, D. (1987–2005)**, *Experiments in Musical Intelligence*, A-R Editions (**SPEAC**). | Tracks live `speac_state` (`0=STMT, 1=EXT, 2=ANT, 3=CLMX, 4=CONS`) alongside HSMM dwell counters. |
| Cadential Anticipation Fill | **Huron, D. (2006)**, *Sweet Anticipation: Music and the Psychology of Expectation*, MIT Press (**ITPRA**). | Triggers `ts_rt.auto_fill = 1` on final bar `N-1` of every phrase when `speac_en == 1`, routing cleanly into `FILL`/`!FILL` conditions. |
| Multi-Agent Density Budget | **Eigenfeldt, A., & Pasquier, P. (2010–2013)**, *Negotiated Content / Musical Metacreation*. | Role-aware 8-track `ENTRIES` layering (incl. `ENGI_PHISEM`, `ENGI_PLATE_2D`, `ENGI_COLLIDE_NL`) never drops active tracks to zero. |
| Comparative Frontier Context | **Conklin (2010)**; **Pachet & Roy (2011)** *Markov Constraints*; **Herremans & Chew (2016/2019)** *MorpheuS*, IEEE TAC; **Dai et al. (2021)** *MusicFrameworks*, ISMIR; **Shih et al. (2022/2023)** *Theme Transformer*, IEEE TMM; **Wang et al. (2024)** *Whole-Song Cascaded Diffusion*, ICLR. | Surveyed as architectural reference benchmarks: FrankenLucca executes deterministic, zero-heap real-time structural orchestration on constrained CPU/MCU budgets without offline diffusion latency. |

### 4.4 Universal Formal Editor (`FL-GEN-EDIT`, `ul_gen_editor.c`)
- **Xenakis Sieve Grammar (`FL-CODE`):** Recursive-descent zero-`malloc` parser evaluating `expr := term ('|' term)*`, `term := unary ('&' unary)*`, `unary := '!' unary | '(' expr ')' | uint '@' uint` over 64 steps with explicit syntax/range/paren error codes and column positions.
- **L-Systems, Cellular Automata & Form Blueprints:** Validates `F/f/+/-/[/]/A/B/:` rules (`L-SYS`), `R0..255` (`CA1D`), `B.../S...` (`LIFE2D`), `PCFG` tokens, and `A:8 B:4 A:4 C:4` `FORM` blueprints writing directly to `ts_cfg.lf.ch_form` and `ch_rep[0..3]`.

---

## 5. Microtonal Tuning Client (`MTS-ESP`)
- **Citation / Spec:** ODDSound Ltd., *MTS-ESP Microtuning Client Library* (`0BSD` license).
- **Boundary:** `daw/third_party/mts_esp/libMTSClient.{h,cpp}` is compiled **exclusively** inside native DAW plugins (`VST3`/`CLAP`/`LV2`). Per-note retuning deltas flow into portable C11 through the header-clean array `ul_mts_esp_retune_c10[128]` (`firmware/src/unleashed/lote13/ul_scala.c`).

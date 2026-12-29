# Tutorial 38 — Academic, Algorithmic & Frontier Sequencing (`31` `GEN LAB` + `Tessera` + `P7` AI)

**Reading time:** ~6 min | **Level:** Intermediate → Research-Grade  
**Navigation:** [← Tutorial 37](37_modern_sequencing_ux_flpat_v2_midi_out_and_mts_esp.md) | [Academic References](../SEQUENCER_ACADEMIC_REFERENCES.md) | [Docs Hub](../MANUAL.md)

---

## The Big Picture
FrankenLucca combines three complementary generative engines — all running natively in portable C11 on Core, DAW, WebAssembly, and Android:

1. **`GEN LAB` (`31` engines, `0..30`)**: Four families — **Classic** (`GRIDS..CNTPT`), **Theory** (`TONNTZ..GENET`), **Academic** (`ORACL..1/F`), and **Frontier** (`MAPEL..PETRI`).
2. **`Tessera` (`DECK → TESSERA`)**: 13 live algorithmic generators + 15-style 8-track **Long-Form Piece** generator with one-tap commit to Step Sequencer.
3. **`AI SEQ` + `P7 Symbolic Groove`**: Masked melodic inpainting & expressive micro-timing running on **LiteRT GPU (Adreno/Mali) / XNNPACK CPU** with a portable C11 fallback. *(Hexagon NPU execution is deferred pending open-source licensing resolution.)*

---

![GEN LAB PRO 800x600 HD Interface](../images/fw_gen_lab_pro.png)

## 1. Browsing the 4 `GEN LAB` Families
Open **Sound Lab → GEN LAB** (or **Core LCD `SEQ > GEN`**):
- Use the family filter bar (`ALL 31`, `CLASSIC`, `THEORY`, `ACADEMIC`, `FRONTIER`).
- Adjust the 3 engine-specific sliders + `SEED`, audition in real time, then tap **PRINT → STEP** to freeze into the track's 1024-step buffer.

### Academic Highlights (`18..26`)
| Engine | Best Musical Use | Key Tip |
|---|---|---|
| `ORACL` (Factor Oracle) | Live improvisation echoing a reference track | Seed `T2` with a motif, set `REF TRK = 1`, raise `RECOMB %` |
| `VITER` (HMM + Viterbi) | Automatic functional harmony under any melody | Toggle `STYLE` between Classical & Jazz transitions |
| `PCFG` (Rohrmeier Grammar) | Cadential multi-bar chord phrases | Raise `SEC DOM%` for chromatic turnaround tension |
| `WITEK` (Inverted-U Groove) | Scientifically balanced syncopation | `SYNC %` around `50–65%` hits peak perceived groove |
| `XRONO` (MOS / Balance) | Asymmetric rhythmic rings & nested Euclid | Switch `MODE` between `MOS`, `BAL`, and `NEST` |
| `SCHIL` (Resultants) | Classic interlocking polyrhythmic cycles | `4` vs `3` yields the canonical 12-step resultant `{0,3,4,6,8,9}` |
| `HAWKS` (Self-Exciting) | Clustered drum fills & organic bursts | Keep `EXCITE% < DECAY%` for crisp rhythmic breathing |
| `XENAK` (Poisson/Weibull) | Stochastic clouds & cinematic texture | Use `WEIB` shape to morph from tight clusters to sparse drops |
| `1/F` (Voss-McCartney) | Long-arc human-like melodic contours | Set `BETA %` near `55%` for classic pink-noise balance |

### Frontier Highlights (`27..30`)
- **`MAPEL` (MAP-Elites `6×6` Archive):** Tap any `(Density × Syncopation)` cell in the interactive 6×6 grid to jump between evolved high-fitness patterns occupying that exact rhythmic niche.
- **`CHIMR` (Kuramoto Chimera / Izhikevich SNN):** Switch `MODE` between non-locally coupled phase chimera waves and spiking neural membrane bursts.
- **`HILBR` (Hilbert Tonnetz):** Walks a locality-preserving Hilbert space-filling curve across a 2D pitch × velocity/cutoff map.
- **`PETRI` (Haus Petri Net):** Passes concurrent tokens across 12 places to generate interlocking polyrhythmic parts.

---

## 2. Live Pieces with `Tessera` (`DECK → TESSERA`)
1. Pick a track (`T1..T8`) and select any of the **13 live generators** (`TURING`, `EUCLID`, `MARKOV`, `MORPH`, `ATLAS`, `BOUNCE`, `AWAKE`, `POLY`, `QUAD`, `CONSTEL`, `SERIES`, `CHORD`, `ANSWER`).
2. Or pick one of the **15 Long-Form styles** (`DRONE..CINEMA`), tap **GENERATE PIECE**, and watch all 8 tracks arrange themselves automatically.
3. Tap **COMMIT → STEPS** whenever you want to capture the live generative stream into editable steps.

---

## 3. `P7` Symbolic Groove (`AI SEQ`)
1. Open **DECK → AI SEQ** (or **Studio Forge**) and tap **DL P7** to install `frankenlucca-ai_pack-p7_symbolic_groove.zip` (`Apache-2.0`, ~8 KB FP32 TFLite).
2. Choose **GROOVE2G** (timing + velocity humanization) or **INPAINT** (masked melodic filler that leaves unmasked steps **bit-for-bit untouched**).
3. Tap **PREVIEW** to audition your *actual* previewed buffer on Core without overwriting it, **PUSH CORE** to update the lock-free seqlock groove tensor (`op 94 sub 35`), or **COMMIT TO STEP**.

# FrankenLucca Unleashed `v5.55` — Release Notes

**Paired Android Host:** [FrankenLucca Studio `v5.5.9`](https://github.com/cibernakaq/FrankenLucca-Studio/releases/tag/v5.5.9) (`versionCode = 80`)  
**Companion AI Pack:** `frankenlucca-ai_pack-p7_symbolic_groove.zip` (`Apache-2.0`, LiteRT 2.4.1 FP32 GPU/CPU)

---

## Highlights

### 1. Classic, Modern & Generative Sequencer Bug Fixes (Wave 1)
- **8-Track Tessera Long-Form:** Expanded `STYLE_MODES[15][8]`, fixed `ENG_POOL` IDs, `sd_src`/`live_src` for `T1..T8`, full `5×5` `TS_ENG_ATLAS` coverage, and canonical `TS_ENG_TURING` lock (`0%`) / inverted 2× loop (`100%`).
- **Voice, Modulation & Arpeggiator:** Fixed Q12 `FLAVOUR` decay scaling and stereo pan offset, moved `ul_spice_voice_mod()` into `ul_modseq_state.h` (strictly zero at `spice=0`), fixed `arp_add` phase index, `arp_fire` legato overlap, `arp_step` `ext_rate`, `ul_smod_eval` armed chains, and sample-accurate Q16 `ul_canon` (`1.5×/2×/4:5/5:4/√2/φ` + Reich drift + stop note-off cleanup).
- **Linear MIDI, Phrases, Automation & Persistence:** Fixed `lmid_chase_state()` (forwarding `lmid_dispatch_event`), `qdiv 0..3 -> P_SDIV 0..3`, GM bus `CC1`/`CC11`, `.flpat` pack/unpack v2 (`P_SGATE` + `sk_step`), `FL-AUTO` virtual `CUT/RES/DRV` (`250..252`) + retired-engine exclusion + SPSC single-producer fix, `.f12` Groove Feel restore, and MPC zero double-swing.

### 2. Academic Upgrades & `FL-PAT v2` (Wave 2)
- **`FL-PAT v2` Algebraic Live-Coding Compiler:** Canonical Toussaint/Bjorklund `ul_euclid_hit()` (onset at step 0), `[a b]` grouped ratchets, `<a b c>` cycle alternation, `*N` ratchets, `/N` slow-down, and `rev`.
- **Unified Portable C11 Symbolic Groove:** `ul_aiseq_generate_ex` honors active `scale_mask`, real polyphonic `CHORD` voicings, and 8 distinct genres; `ul_sg_inpaint` preserves unmasked steps bit-for-bit; `ul_sg_humanize_groove` runs deterministically in C11.
- **Improved Existing Generators:** Exact scale projection (`SGEN_CNTRPT`), Tymoczko/Fux penalties (`SGEN_VOICELDR`), `512`-token stochastic `SGEN_LSYS`, 23-scale tables, and elite-bound `next_ratings[]` in `SGEN_GENETIC`.

### 3. Modern Performance, Timing & `MTS-ESP` DAW Client (Wave 3)
- **Elektron Conditions (`NCOND = 17`):** Added `PRE`, `!PRE`, `1ST`, `!1ST`, `NEI`, and `!NEI`.
- **Friberg & Sundström (2002) Tempo-Dependent Swing:** Empirical jazz beat-upbeat ratio decreasing monotonically from ~`2.8:1` (`70 BPM`) to straight `1.0:1` (`>= 220 BPM`).
- **Aksak Non-Isochronous Additive Meters:** Exact cycle-preserving `7/8`, `8/8`, `9/8`, and `11/8` meters (`2+2+3`, `3+2+2`, `2+3+2`, `2+2+2+3`, `3+2+2+2`, `3+3+2`, `2+2+3+2+2`).
- **USB-MIDI Clock Out & Track MIDI Note Out:** Emits `0xF8`/`0xFA`/`0xFC`/`0xF2` CIN `0x0F` packets and per-track Note On/Off (`op 94 sub 55`).
- **Per-Step Gate Override & Motion Slew:** `ul_step_gate[8][1024]` (`0..127`, `127=TIE`) and live `ul_motion_smooth` wired to `ul_mlane_cfg.smooth`.
- **Official `0BSD` ODDSound `MTS-ESP` Client:** Isolated cleanly inside `daw/` (`VST3`/`CLAP`/`LV2`) with zero platform-header leakage into `firmware/src/`.

### 4. `31` `GEN LAB` Engines (`SGEN_N = 31`, Wave 4A + 4B)
Added **13 new zero-heap portable C11 engines** wired end-to-end across `ED_GEN op 98`, `ED_CRV op 87 ns=2 sub=2`, Core `800×600` LCD (`ui_gen.c`), and Android `GenLabInteractiveCard`:
- **Academic (`18..26`):** `ORACL` (Factor Oracle), `VITER` (HMM + Viterbi), `PCFG` (Rohrmeier Harmony), `WITEK` (Inverted-U Syncopation), `XRONO` (XronoMorph MOS/Balance/Nested), `SCHIL` (Schillinger Resultants), `HAWKS` (Hawkes Self-Exciting), `XENAK` (Poisson/Weibull/Cauchy), `1/F` (Voss-McCartney Pink Noise).
- **Frontier (`27..30`):** `MAPEL` (6×6 MAP-Elites Archive), `CHIMR` (Kuramoto Chimera / Izhikevich SNN), `HILBR` (Hilbert Tonnetz), `PETRI` (Haus 12-place Petri Net).

### 5. Trained `P7` Symbolic Groove AI Pack (Wave 5)
- Shipped **`frankenlucca-ai_pack-p7_symbolic_groove.zip`** (`TFL3` + `SHA-256` + `SPDX` verified, trained on Friberg–Sundström 2002 + Witek 2014 + 5-genre curves).
- Executes on **LiteRT 2.4.1 GPU (Adreno/Mali) + XNNPACK CPU**. Hexagon NPU execution remains explicitly deferred pending open-source licensing resolution (logged in `docs/ROADMAP.md`).

### 6. Documentation & QA Suite
- New **[`docs/SEQUENCER_ACADEMIC_REFERENCES.md`](SEQUENCER_ACADEMIC_REFERENCES.md)**.
- New **[Tutorial 37 — Modern Sequencing UX, `FL-PAT v2`, MIDI Out & `MTS-ESP`](tutorials/37_modern_sequencing_ux_flpat_v2_midi_out_and_mts_esp.md)** and **[Tutorial 38 — Academic, Algorithmic & Frontier Sequencing](tutorials/38_academic_algorithmic_and_frontier_sequencing_guide.md)**.
- New **`tests/test_seq_academic_and_bugs_qa.c`** registered in `audit` & `quick`.

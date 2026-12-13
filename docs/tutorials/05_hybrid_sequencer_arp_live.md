# Tutorial 05 — Hybrid `Skiff + Tessera` Sequencer, Modern Arpeggiator & Live Performance

Prev: [04 — Effects Chain](04_effects_audio_chain.md) | [Manual Hub](../MANUAL.md) | Next: [06 — Surge Data Pack](06_surge_data_pack_guide.md)

**FrankenLucca Unleashed** pairs **Skiff's deterministic step engine** with **Tessera's generative intelligence** in a two-layer live sequencer engineered for both precision composition and responsive stage accompaniment.

![SEQ STEP Piano Roll](../images/fw_seq_step.png)

- **Step 4 — Interactive Visual Tessera Modulation (`EVOLVE`, `CORDS`, `MATRIX`, `TWEAK`, `LOGIC`, `LANDSCPE`):**
  - Tap **`[SCOPE]`** on **`CORDS`** to switch between multi-track cord routing web and a real-time dual **`SRC vs OUT`** transfer oscilloscope; use **`[EDIT CORD]`** on **`MATRIX`** to patch and tweak any of the 16 modular cords directly from the 4×4 track grid.
  - Drag the **4-quadrant XY pad** directly on **`TWEAK`** and **`LOGIC`**, launch real trajectories in **`EVOLVE`**, toggle **`CONSTEL` / `FALL`** views, and sculpt generative **Landscape landmarks & rain ripples** in **`GLO > LANDSCPE`**.

| Interactive Tessera `CORDS` (`[SCOPE]`) | Landscape Landmarks & Topology (`LANDSCPE`) |
| :---: | :---: |
| ![Tessera Cords Routing & Scope](../images/ts_cords_480.png) | ![Tessera Landscape Topology](../images/ts_land_480.png) |

---

## 1. Hybrid Sequencer: `Skiff` Base + `Tessera` Generative Layer (`SEQ MIX`)

`Skiff` anchors your rhythmic and melodic foundation (rendering a dedicated `VEL / RATCHET / LOCK` lane on `STEP`, paired with `PARAM 8`, `T1..T4`, `LATCH`, `TAP`, `Compare A/B`, and `RST`), while `Tessera` layers on top through 4 blend modes in **`SEQ > SEQ MIX`** (between `SPICE` and `LIVE GEN`):

### Step 1: Build Your Base Track (`Skiff`)
- **`STEP` / `DETAIL`:** Program up to **`512` steps** (`32` bars) per track, with **independent per-note ties**, step conditions (`1:4`, `FILL`, `CHANCE`), **ratchets `x1..x8`**, and micro-timing **`NUDGE` (`-32..+31`)**.
- **`NOTES` / `FEEL`:** Resize spans beyond 256 steps, add **`FLAM` (2 ms)**, record human micro-timing with **`REC FEEL`**, or set playback direction (`FWD`, `REV`, `PING`, `RAND`).
- **`TAKE` (`FREE TAKE`):** Play freely without a metronome — the phase-vector beat tracker computes BPM (`40..240`) and commits quantized steps preserving feel and ties.
- **`MOD LNS` & `SPICE`:** Draw `4 × 512`-step parameter automation lanes plus non-destructive **`SPICE` (`0..100%`)** variation that cleanly reverts when dialed back to `0`.

### Step 2: Layer Generative Composition on Top (`SEQ > SEQ MIX`)
Enable any generator in **`LIVE GEN`** (`EUCLID`, `TURING`, `MARKOV`, `ATLAS` Grids, `CHORD`, `ANSWER`) and switch back to **`SEQ MIX`**:
- **`K1 LAYER` (`OVR` | `FILL` | `HARM` | `ACMP`):**
  - **`OVR` (*Override*):** Classic Tessera takeover replacing steps.
  - **`FILL` (*Fill Rests*):** Keeps all your programmed `Skiff` hits, ties, and accents **untouched**, filling only the **rests**.
  - **`HARM` (*Harmony*):** Preserves your melody or bassline and adds scale-locked **harmonic counterpoint** plus rest ornaments.
  - **`ACMP` (*Live Accompaniment*):** Preserves your base groove and **listens live to your keyboard/MIDI**, transposing and re-harmonizing accompaniment around your lead line.
- **`K2 KEYS<-` (`SELF` | `TRK1..4` | `ANY`):** Selects which track or keyboard input drives `ACMP` (e.g., set `T2` bass/arp to follow `TRK1` while soloing live on `T1`).

### Step 3: Commit Ideas Back into Steps (`COMMIT` & `ADD>SQ`)
On **`SEQ MIX`**:
- **`K3 COMMIT`:** Choose **`OVR`** (overwrite N bars), **`ADD`** (*Merge — Recommended*, keeps `Skiff` steps intact and inserts new notes in rests/harmonies), or **`APPND`** (appends immediately after pattern end up to `512` steps).
- **`K4 ADD>SQ`:** Turn right (`>`) to commit into `STEP`, or turn left (`<`) to **`UNDO`**.

- **Step 4 — Interactive Visual Tessera Modulation (`EVOLVE`, `CORDS`, `MATRIX`, `TWEAK`, `LOGIC`, `LANDSCPE`):**
  - Tap **`[SCOPE]`** on **`CORDS`** to switch between multi-track cord routing web and a real-time dual **`SRC vs OUT`** transfer oscilloscope; use **`[EDIT CORD]`** on **`MATRIX`** to patch and tweak any of the 16 modular cords directly from the 4×4 track grid.
  - Drag the **4-quadrant XY pad** directly on **`TWEAK`** and **`LOGIC`**, launch real trajectories in **`EVOLVE`**, toggle **`CONSTEL` / `FALL`** views, and sculpt generative **Landscape landmarks & rain ripples** in **`GLO > LANDSCPE`**.

| Interactive Tessera `CORDS` (`[SCOPE]`) | Landscape Landmarks & Topology (`LANDSCPE`) |
| :---: | :---: |
| ![Tessera Cords Routing & Scope](../images/ts_cords_480.png) | ![Tessera Landscape Topology](../images/ts_land_480.png) |

---

## 2. Modern Arpeggiator (`ARP` .. `ARP TAP`)

Each `ARP` page includes a dedicated live visualizer (**Euclidean ring + `SV 1..8` Snapshots in `ARP PRO`**, **transposable step timeline in `ARP SEQ`**, and **animated tempo/swing pendulum + groove grid in `ARP TAP`**):
- **`26` Arpeggiator Modes (`ARP > K1 MODE`):** Classic modes (`OFF..CHORD`, `TURING`, `INCL`, `TRILL`, `OROSHI`) plus **`STRUM`** (#25, MW/AT chord strum), **`ROAM`** (`0..100%` octave/inversion wander), **`POLY`**, **`EUCLID`**, **`MARKOV`**, **`BROKEN`**, and **`HOLLOW`**.
- **`8 Arp Snapshots` (`SV 1..8`):** Instant recall/save via `ARP PRO` touch strip or MIDI `CC89`/`CC90`.
- **`SEQARP` (`24` in `ARP > MODE`) & `ARP SEQ`:** Loops an entire pitch + velocity + ratchet pattern (`TRK SEQ`, Factory Pattern `0..31`, or `.u1p` sequence) and **live-transposes** relative to the pressed key (`LOWEST`, `FIRST`, or `C4 FIXED` root), with **`SYNC`**, **`S.LOCK`**, **`OFFSET`**, **`ENTROPY`**, and **`LATCH`**.
- **`ARP PRO`:** Dial **`RATCH%`**, **`OCT+%`**, scale-locked **`MUTAT%`**, and turn **`K4 ARP>SEQ`** right (`>`) to capture the last 16 live steps straight into `STEP` (or left `<` to undo).
- **`ARP TAP`:** Rhythmic **`TAP`** pattern capture paired with **`DRIFT %`** (`step_drift` micro-timing humanization).

- **Step 4 — Interactive Visual Tessera Modulation (`EVOLVE`, `CORDS`, `MATRIX`, `TWEAK`, `LOGIC`, `LANDSCPE`):**
  - Tap **`[SCOPE]`** on **`CORDS`** to switch between multi-track cord routing web and a real-time dual **`SRC vs OUT`** transfer oscilloscope; use **`[EDIT CORD]`** on **`MATRIX`** to patch and tweak any of the 16 modular cords directly from the 4×4 track grid.
  - Drag the **4-quadrant XY pad** directly on **`TWEAK`** and **`LOGIC`**, launch real trajectories in **`EVOLVE`**, toggle **`CONSTEL` / `FALL`** views, and sculpt generative **Landscape landmarks & rain ripples** in **`GLO > LANDSCPE`**.

| Interactive Tessera `CORDS` (`[SCOPE]`) | Landscape Landmarks & Topology (`LANDSCPE`) |
| :---: | :---: |
| ![Tessera Cords Routing & Scope](../images/ts_cords_480.png) | ![Tessera Landscape Topology](../images/ts_land_480.png) |

---

## 3. `G3:GEN LAB` (`18` Algorithmic Modes) & `Sound Lab › AI SEQ` (`v4.00`)

Beyond **`G1:STEP`** (`10` Skiff pages) and **`G2:TESSERA`** (`9` Tessera pages), **`G3:GEN LAB`** spans **4 dedicated pages (`GEN 1`–`GEN 4`)** with **`18` non-destructive algorithmic generators** persisted inside `.f12` (`"GENL"`):
- **Music Theory & Math (`GEN 3`, 6 modes):** **`TONNETZ`** (Neo-Riemannian `P`/`L`/`R`/`N`/`S`/`H` triad lattice), **`L-SYSTEM`** (Lindenmayer grammar strings), **`TINTIN`** (Arvo Pärt M+T-voice tintinnabuli), **`SIEVES`** (Xenakis residual congruences), **`MESSIAEN`** (7 Modes of Limited Transposition + palindromic rhythms), and **`VOICELDR`** (parsimonious 4-voice leading).
- **Spatial & Evolutionary (`GEN 4`, 5 modes):** **`LIFE 2D`** (interactive $16\times16$ Conway matrix), **`PENDULUM`** (RK4 double pendulum chaos), **`BOIDS`** (Reynolds flocking attractor), **`RUNGLER`** (shift-register stepped chaos), and **`GENETIC`** (8-individual tournament evolutionary breeder w/ step locks & rating).
- **Android Interactive `GEN LAB` & `AI SEQ` (`4.0.0`):** Tap the **`GEN LAB`** pill in `4×4 Pads` or `16-Step Skiff` to steer `TONNETZ`, tap `LIFE 2D` cells, or breed `GENETIC` patterns in real time; open **Sound Lab › `AI SEQ`** to humanize grooves (**`GROOVE2G`** across `MPC` / `NEO-SOUL` / `RUBATO` / `TECHNO` / `GINGA`) or fill masked note regions bit-exact (**`INPAINT`**) using `symbolic_groove_int8.tflite` on LiteRT.

![Sound Lab AI SEQ LiteRT](../images/tablet_ai_seq.png)

---

## 4. Live Stage Checklist

1. **Load & switch sounds fast across `69` engines (`8` families):** Step with **`< ENG | ENGINE | ENG >`** or **`STEP-1`** / OLED flank buttons, or open **Preset Browser (`PRST`)** for **`2,341` catalog presets** + **`3,563` Surge XT** patches + **`.f12` meta-presets**.
2. **Instant scene recall & panel sync (`Sound Lab`):** Store 4 live states in **`Quick Recall 1–4` (`Q1–Q4`)** inside **`Sound Lab` (`LAB`)**, and tap **`MANUAL`** whenever you want to snap all live panel knobs directly onto the active track.
3. **Glitch-free MIDI patch changes:** Address external controllers and DAWs cleanly via **`Bank Select (CC 0 / CC 32) + Program Change` (`30 ms` debounce)** so bank + program pairs resolve in one seamless switch.
4. **Route & perform cleanly (`ROUTE_FOLW`):** Keep MIDI Channel 1 following `T1..T8`, toggle layers in **`PARTS 2`**, and drop instant transitions with **`HOLD = FX`**, **`4×4 RGB Pads`**, **`XYZ 3D` (`9` targets)**, or **`MI FX` `FREZ`**.

---

Prev: [04 — Effects Chain](04_effects_audio_chain.md) | [Manual Hub](../MANUAL.md) | Next: [06 — Surge Data Pack](06_surge_data_pack_guide.md)

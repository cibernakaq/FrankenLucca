# Tutorial 28a — Cross-Engine Morphing (`CROSS-MORPH`) & `#96 MORPHO-RD` Impact / `A↔B`

**Applies to:** FrankenLucca Unleashed & FrankenLucca Studio (evergreen guide)  
**Engines & Features:** `#96 MORPHO-RD`, `CROSS-MORPH` (`Track A ↔ Track B`), `ED_CRV op 96 & 97`, `FL-SCRIPT`.

---

## 1. What You Will Build

In this tutorial you will learn two complementary ways to create dramatic, living timbre evolution in FrankenLucca:

1. **Inside a single engine (`#96 MORPHO-RD`):** Crank up morph **`IMPACT`** (`0..127`) and switch from free-running `EVOLVE` into oscillating **`PING-PONG A↔B`**, **`SINE A↔B`**, or **`MANUAL A↔B`**.
2. **Between any two engines (`CROSS-MORPH`):** Morph continuously from **Track A** (for example, an electric rock guitar on `#51 PHYS 2`) into **Track B** (for example, bowed strings on `#37 RINGS` or a drum kit on `#10 DRUM`) — and automatically return back to **A**.

---

## 2. Sculpting Bold Evolution in `#96 MORPHO-RD`

Load **`#96 MORPHO-RD`** on Track 1 and pick **`GRAY-SCOTT PAD`** or **`HADAMARD CHOIR`**.

1. Open **`DECK → 1 · OSC`**. When `#96 MORPHO-RD` is active, the **`MORPHO-RD · IMPACT & A↔B TRAJECTORY`** card appears right below the harmonic scope.
2. **Dial `Impact` (`0..127`, default `88`):**
   - **Low (`10–35`):** Anchors strongly to the initial wavetable snapshot `A` with a subtle, polite shimmer.
   - **High (`95–127`):** Removes the static fundamental anchor, widens the 2D toroidal orbital pickup head, boosts Gray-Scott/FHN PDE contrast, and unlocks unmistakable continuous spectral transformation.
3. **Select a Trajectory (`Traj`):**
   - **`EVOLVE`:** Free-running 2D reaction-diffusion / cellular-automata evolution.
   - **`PING-PONG`:** Triangle LFO oscillating smoothly **`A → B → A`** on every held chord.
   - **`SINE`:** Raised-cosine oscillation between darker endpoint `A` and contrasting brighter endpoint `B`.
   - **`MANUAL`:** Sweeps directly with the **`Pos A↔B`** slider (ideal for live touch performance or automation).

### Controlling `#96 MORPHO-RD` with `FL-SCRIPT`

```text
patch "DRAMATIC TORUS" {
  engine MORPHO-RD
  e0 = 0; e1 = 72; e2 = 52; e3 = 88; e4 = 78; e7 = 96
  impact = 122
  traj = 1
  env attack=120ms decay=600ms sustain=96% release=820ms
  fx1 SHFDN a=52 b=58 c=76 mix=34%
}
```

---

## 3. Cross-Engine Morphing (`CROSS-MORPH`: Track A ↔ Track B)

Traditional scene morphing can only interpolate parameters when **Track A** and **Track B** share the same engine. **`CROSS-MORPH`** removes that restriction by operating in real time on the stereo `float32` output buses of **any two tracks** while automatically mirroring MIDI notes from `Track A → Track B` and muting the duplicate raw `Track B` bus so you hear a single seamless hybrid instrument.

### Quick Setup: Electric Guitar ↔ Sympathetic Strings

1. **Track 1 (`A`):** Load `#51 PHYS 2` → **`CLASSIC MARSHAL CR`** (or **`LEAD SUSTAIN SOLO`**).
2. **Track 2 (`B`):** Load `#37 RINGS` → **`SYMPATHETIC`** (or `#85 TAPE-TRON` → **`VIOLIN + CHOIR`**).
3. Open **`DECK → 6 · SEQ → X-MORPH`** (`CrossMorphDeckCard`).
4. Verify **`SOURCE TRACK A = T1`**, **`TARGET TRACK B = T2`** (Track 2 is automatically enabled!).
5. Keep **`MIDI MIRROR ON`** so playing Track 1 triggers Track 2 simultaneously with zero recursion.
6. Choose one of the **4 Real-Time Morph Modes**:
   - **`EQ-PWR`:** Transparent constant-power crossfade (zero loudness dip).
   - **`SPEC-4B`:** 4-band staggered Linkwitz-Riley crossover — upper air morphs into Instrument `B` first while the low-end fundamental of Instrument `A` lingers longer.
   - **`WASSER-OT`:** 16-band Bark-spaced energy-CDF optimal-transport spectral morph — smoothly shifts spectral brightness and weight along a Wasserstein barycenter.
   - **`X-VOC`:** 12-band dual cross-vocoder — peaks at `50%` midpoint by imprinting Instrument `B`'s spectral envelope onto `A` and vice versa!
7. Choose a **Trajectory**:
   - **`MANUAL`:** Direct sweep via `POS A↔B`.
   - **`PING-PONG`:** Triangle `A → B → A` cycle controlled by `RATE` and `DEPTH`.
   - **`SINE`:** Smooth raised-cosine `A ↔ B` oscillation.
   - **`NOTE ABA`:** One-shot per-note envelope that transforms `A → B → A` on every key press and cleanly returns to the original instrument!
8. Tap **`ACTIVE`** to engage.

### Wild Cross-Family Pairings to Try

- **Rock Guitar (`T1: #51 PHYS 2`) ↔ Arena Drum Kit (`T2: #10 DRUM`):** Set `X-VOC` + `NOTE ABA` so every power chord briefly morphs into resonant rhythmic percussion before snapping back to guitar.
- **Hammond B3 (`T1: #7 TONEWHEEL`) ↔ 2D Morphogenesis (`T2: #96 MORPHO-RD`):** Set `WASSER-OT` + `PING-PONG` (`RATE = 32`).
- **Piano (`T1: #89 PIANO-PM`) ↔ Sung Choir (`T2: #52 VOX PRO`):** Set `SPEC-4B` + `SINE` for blooming film-score transitions.

---

## 4. SysEx Control Reference

- **`ED_CRV op 96` (`#96 MORPHO-RD`):** `[96, 1, trk, impact(0..127), traj(0..3), manual_pos(0..127)]`
- **`ED_CRV op 97` (`CROSS-MORPH`):** `[97, 1, en(0..1), trk_a(0..7), trk_b(0..7), mode(0..3), traj(0..3), mirror(0..1), pos(0..127), rate(0..127), depth(0..127)]`

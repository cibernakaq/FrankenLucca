# Tutorial 37 — Modern Sequencing UX, `FL-PAT v2`, MIDI Out & `MTS-ESP`

**Reading time:** ~5 min | **Level:** Intermediate → Pro  
**Navigation:** [← Tutorial 36](36_phase_dispersion_dynamic_eq_and_true_peak_mastering.md) | [Academic References](../SEQUENCER_ACADEMIC_REFERENCES.md) | [Tutorial 38 →](38_academic_algorithmic_and_frontier_sequencing_guide.md)

---

## What You Will Build
A tight, non-quantized 7/8 Balkan groove driving both internal voices and external hardware via MIDI Clock Out, sculpted with **Friberg–Sundström tempo-dependent swing**, **`FL-PAT v2` live coding**, **Elektron conditional trigs**, and **live `MTS-ESP` microtuning** in your DAW.

---

![SEQ STEP 800x600 Interface](../images/fw_seq_step.png)
![ARP PRO Euclidean & Snapshots 800x600](../images/fw_arp_pro.png)

## 1. Non-Destructive Step & Drum Editing (`SEQ STUDIO`)
Open **DECK → SEQ STUDIO** and choose the **STEP & P-LOCK** or **DRUM & GROOVE** tab:
- Tapping a drum pad toggles only that lane's hit bit without wiping the other 7 lanes on the same step.
- Tapping a melodic step toggles active/rest while remembering its last note pitch.
- Need fast 1024-step parameter automation? Open **DECK → MOTION**, step across pages **PG 1–64** (`0..1023`), and toggle **SLEW ON** for smooth block-rate interpolation.

## 2. Friberg–Sundström Swing, Aksak Meters & Metric Modulation
In **SEQ STUDIO → DRUM & GROOVE**:
1. Enable **FS2002 ON** instead of **LIN SWG**. Swing automatically relaxes as BPM rises (`~2.8:1` ballad feel at `70 BPM`, tightening naturally near `1.0:1` above `220 BPM`).
2. Tap an **AKSAK** meter preset (`2+2+3`, `3+2+2`, `2+3+2`, `2223`, `3222`, `3+3+2`, `22322`). Bar length stays exact with zero cumulative drift.
3. Tap **METRIC** ratios (`3:2`, `2:3`, `4:3`, `3:4`) during live transitions to shift tempo proportionally on the fly.

## 3. Elektron Conditional Trigs & Per-Step Gate Override
Long-press any step `1..1024` to open **Step P-Lock**:
- Cycle **Cond** through all **17 conditions**: `1:2..4:4`, `FILL` / `!FL`, `PRE` / `!PRE`, `1ST` / `!1ST`, and `NEI` / `!NEI`.
- Drag **Gate Ovr** (`TRK` = inherit track gate, `1..126%` = explicit step gate, `127 / TIE` = legato hold into the next step).

## 4. `FL-PAT v2` Algebraic Mini-Notation
Switch to **SEQ STUDIO → GEN / FL-PAT**, type an expression, and tap **COMPILE → T1**:

| Expression | Result |
|---|---|
| `bd(3,8) sn(2,8,2)` | Canonical Euclidean beat — kick always lands on step 1 |
| `<c4 e4 g4>` | Alternates one note per bar cycle |
| `hh*4 hh*2 hh*8 hh?0.6` | Sub-step ratchets + 60% probabilistic hi-hat |
| `[c4 e4] c4/2` | Grouped ratchet burst + note firing every 2nd cycle |
| `c4 e4 g4 rev` | Reverses the compiled phrase |

## 5. External Hardware Sync (MIDI Clock & Note Out)
In **SEQ STUDIO → DRUM & GROOVE**:
- Toggle **CLK OUT** to emit real-time USB-MIDI Clock (`0xF8`), Start (`0xFA`), Stop (`0xFC`), and Song Position Pointer (`0xF2`).
- Toggle **MIDI OUT** per track to mirror sequenced/arpeggiated notes directly to external synths or DAW tracks.

## 6. Global Microtuning via `MTS-ESP` (Native DAW Plugins)
In the **VST3 / CLAP / LV2** builds, an embedded **ODDSound MTS-ESP** client (`0BSD`) listens automatically to any active master tuning plugin in your DAW session. Enable your tuning master (e.g., MTS-ESP Mini or Scala-backed host) and every FrankenLucca voice retunes live without touching core firmware settings.

---

## Try This Right Now
1. Set BPM to `108`, pick **AKSAK `2+2+3`**, and enable **FS2002 ON**.
2. Compile `bd(3,8) ~ sn(2,7,2)` on `T1` and hit **Play**.
3. Open **Step P-Lock** on step `5`, set **Cond** to `PRE` and **Gate Ovr** to `TIE`, and toggle **CLK OUT** to drive an external analog synth in tight sync.

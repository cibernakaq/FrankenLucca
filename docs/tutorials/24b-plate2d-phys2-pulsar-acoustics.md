# Tutorial 24b — `#82 PLATE-2D`, `#51 PHYS 2` & `#65 PULSAR v2`: World Physical Acoustics & Microsound

Prev: [24a — RAVE-AI v2 & PHASE-VOC v2](24a-rave-ai-phase-voc-sidechain.md) | [Manual Hub](../MANUAL.md) | Next: [24c — Atmospheric Soundscapes](24c-atmospheric-soundscapes-noisepro-textura-mosaic.md)

**Learning Goal:** Sculpt tuned 2D membranes & Peruvian Afro-Andean percussion in **`#82 PLATE-2D`**, harness the 2-stage realistic breath curve in **`#51 PHYS 2`** (`70` presets), and synthesize dense formant-train microsounds in **`#65 PULSAR v2`** (`40` presets).

| `PLATE-2D` 2D Membrane | `#65 PULSAR` Microsound | `#10 DRUM` Afro-Peruvian Kit |
| --- | --- | --- |
| ![PLATE-2D](../images/fw_plate2d.png) | ![PULSAR](../images/fw_pulsar.png) | ![Afro-Peruvian DRUM](../images/fw_drum_afropr.png) |

> **Try this right now (Compare 2-Stage Flute Realism & Play 2D Membranes):**
> 1. Load **`#51 PHYS 2`** (`AIRJET`) and compare preset **`5: CONCERT FLUTE`** against **`6: BAMBOO PANPIPE`** and **`13: ANDEAN QUENA`**: notice how orchestral flutes open with a realistic `65–110 ms` chiff burst before settling into a pure woody tone, while bamboo flutes retain expressive breath edge.
> 2. Load **`#82 PLATE-2D`**, pick **`39: CHAJCHAS RATTLE`**, **`40: BOMBO LEGUERO`**, or **`41: CAJA CHAYERA`**, then open the tablet **`XYZ 3D`** pad to sweep **`STRIKE POS` (`K4`)** and **`MALLET HRD` (`K5`)** live while tapping rhythm patterns.

---

## 1. `#82 PLATE-2D` (`44` Presets) — 2D Kirchhoff Plates & Peruvian Percussion

`#82 PLATE-2D` solves 2D modal membrane & plate differential equations across **`10` `MATERIAL` models**:
`STEEL`, `BRONZE`, `GLASS`, `MYLAR`, `CALFSKIN`, `GONG`, `TAKO`, `CYMBAL`, `WOODBX`, and `RATTLE`.

- **Clean Multi-Core Note Transitions:** Crossfades and damping cleanup ensure rapid melodies and dense rolls stay pure and noise-free from Note 1 onward.
- **Afro-Peruvian & Andean Collection:** Includes tuned presets for `CAJON PERUANO` (`WOODBX`), `QUIJADA DE BURRO` (`RATTLE`), `CHAJCHAS RATTLE`, `BOMBO LEGUERO`, `CAJA CHAYERA`, `BOMBO ANDINO ARO`, and `RONCADORA CAJA`.
- **Key Sculpting Pair:** Raise **`INHARMON` (`K6`)** for bronze gongs/bell plates, or sweep **`STRIKE POS` (`K4`)** (`0` = dead center warm fundamental; `100` = edge rim harmonics).

---

## 2. `#51 PHYS 2` (`70` Presets) — World Instruments & 2-Stage Breath Flutes

`#51 PHYS 2` runs five waveguide physical models (**`STRBOW`**, **`AIRJET`**, **`PLUCK+`**, **`BARBEL`**, **`OCARNA`**) across `70` curated Western and global acoustic instruments (`ERHU SILK`, `SHONA MBIRA`, `GAMELAN GENDER`, `MONGOLIAN MORIN KHUUR`, `CHINESE XIAO FLUTE`, `IRISH TIN WHISTLE`, `QUENA`, `SIKU ANTARA`):

- **2-Stage Jet Excitation (`AIRJET`):** Key-on launches a brief acoustic edge chiff (`ex_rem` attack turbulence burst) that tapers smoothly by `~6 dB` into steady-state tone, controlled dynamically via **`TIMB` (`K6`)** and **`EXCT` (`K2`)**.
- **Orchestral vs. Traditional Wind Calibration:** Lower **`TIMB` (`26–38`)** yields pure classical woodwinds (`CONCERT FLUTE`, `PICCOLO`), whereas higher **`TIMB` (`52–82`)** emphasizes breathy bamboo edge tone (`SHAKUHACHI`, `XIAO`).

---

## 3. `#65 PULSAR v2` (`40` Presets) — Formant Trains & Stochastic Masking

- **`MODE` (`K1`):** Selects pulsar wavepacket geometry (pure Gaussian windows, multi-formant vocal bells, stochastic glitch bursts, saw-train).
- **`DUTY` (`K2`) & `FORMANT` (`K3`):** `DUTY` narrows each pulse width inside the fundamental period while **`FORMANT`** shifts internal packet resonance independently of keyboard pitch (`VOWEL MORPH 3F`, `DIDG PULSAR`, `GLASS HARMONICA`).
- **`MASK` (`K5`) & `JITTER` (`K6`):** Skips rhythmic pulses probabilistically and adds analog period timing jitter for animated granular patterns (`GLITCH CLOUD`, `ALIEN INSECT`).

**Next:** [24c — Atmospheric Soundscapes (`NOISE PRO`, `TEXTURA` & `MOSAIC v2`)](24c-atmospheric-soundscapes-noisepro-textura-mosaic.md) — Generate procedural blizzards, volcanic fissures, rainforest monsoons, and tactile grain atmospheres.

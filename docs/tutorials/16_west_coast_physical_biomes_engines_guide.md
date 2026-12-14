# Tutorial 16 — West Coast, Physical Brass/Plate, Chebyshev, Biome & LPC Engines

Prev: [15 — Plugdata (`hvcc`) & Faust WASM](15_plugdata_hvcc_faust_wasm_guide.md) | [Manual Hub](../MANUAL.md) | Next: [17 — Spectral, Stochastic & Neural Engines](17_spectral_stochastic_neural_engines_guide.md)

**FrankenLucca Unleashed** pairs West Coast through-zero synthesis and physical waveguide/2D-FDTD resonance with natural environmental soundscapes across seven flagship engines (`#71 TZFM-LPG`, `#72 WIND-BOW`, `#73 TEXTURA`, `#74 BRASS-LIP`, `#77 CHEBYSHEV`, `#79 LPC-BEND`, `#82 PLATE-2D`).

![Home Overview](../images/fw_home.png)

---

## 1. Engine Matrix & Exact `EDIT 1` / `EDIT 2` Controls

| # | Engine | Architecture | `EDIT 1` (`K1..K4`) | `EDIT 2` (`K5..K8`) | Signature Presets |
| --- | --- | --- | --- | --- | --- |
| **71** | **`TZFM-LPG`** | West Coast Through-Zero PM + wavefolder + vactrol LPG (`24`) | `RATIO`, `DETUNE`, `FM IDX`, `MORPH` | `FOLD`, `ASYM`, `LPG MOD`, `VACTROL` | `BUCHLA PLK`, `TZFM BASS`, `BONGOS WC` |
| **72** | **`WIND-BOW`** | Coupled conical/cylindrical bore wind & bowed waveguide (`28`) | `MODEL`, `PRESS`, `BORE`, `POS` | `DISP`, `TONE`, `BODY`, `TURB` | `ANDEAN QUENA`, `SHAKUHACHI`, `OCARINA PRO` |
| **73** | **`TEXTURA`** | Multi-layer procedural nature & weather biome synth (`32`) | `BIOME`, `DENS`, `TONETRK`, `ATMOS` | `BODY`, `RESO`, `MOTION`, `SPREAD` | `GENTLE MIST`, `MONSOON THNDR`, `TEMPEST CHOIR` |
| **74** | **`BRASS-LIP`** | Bidirectional lip-reed pressure ODE + conical flare (`26`) | `PRESSURE`, `LIP TENS`, `BORE SHP`, `BELL FLR` | `MUTE`, `BREATH`, `OVERBLOW`, `HALL W` | `FRENCH HORN`, `SYMP TRUMPET`, `VELVET FLUGL` |
| **77** | **`CHEBYSHEV`** | Bandlimited Chebyshev $T_n(x)$ polynomial shaper (`26`) | `BANK`, `MORPH`, `DRIVE`, `ODD/EVEN` | `TILT`, `ENV->DRV`, `DETUNE`, `STEREO W` | `POLY BELL`, `CHEBY BRASS`, `EP TINES` |
| **79** | **`LPC-BEND`** | Linear Predictive Coding vocal formant filter bank (`26`) | `WORD/PHN`, `SPEED`, `BEND`, `FORMANT` | `UNVOICED`, `BUZZ SHP`, `BITGLITCH`, `SPACE W` | `RETRO TALK`, `TUVAN THRT`, `TALKBOX LD` |
| **82** | **`PLATE-2D`** | Bilinear 2D FDTD Kirchhoff plate (`10` materials incl. **`WOODBX` Cajon & `RATTLE` Quijada**, `34` presets incl. `8` Afro-Peruvian) | `MATERIAL`, `STIFFNESS`, `DAMPING`, `STRIKE POS` | `MALLET HRD`, `INHARMON`, `PICKUP`, `STEREO W` | `BURMESE GONG`, `HANG HANDPAN`, `Peruvian Cajon Bordon`, `Quijada de Mula Scrape` |

---

## 2. West Coast & Harmonic Shaping (`#71 TZFM-LPG`, `#77 CHEBYSHEV`)

- **`#71 TZFM-LPG`:** Turn `FM IDX` and `FOLD` together while sweeping `RATIO` for hollow wooden plucks (`WOOD LPG`, `BUCHLA PLK`) or rubbery sub basses (`TZFM BASS`). Switch `LPG MOD` (`PING`, `LPF`, `BOTH`) and raise `VACTROL` to lengthen the natural organic vactrol decay tail.
- **`#77 CHEBYSHEV`:** Dial `ODD/EVEN` toward negative for clarinet-like hollow odd harmonics or positive for warm brassy even harmonics (`CHEBY BRASS`), then feed `ENV->DRV` so velocity accents open upper Chebyshev partials without harsh aliasing.

> **Try this right now (Buchla Percussive Groove):** Select **`#71 TZFM-LPG`**, load **`BONGOS WC`**, push `FOLD` (`52`) and `ASYM` (`28`), and patch `LFO 1` (`RAND`) subtly to `E2` (`DETUNE`) in `MOD 40`.

---

## 3. Acoustic Physical Models (`#72 WIND-BOW`, `#74 BRASS-LIP`, `#82 PLATE-2D`)

- **`#72 WIND-BOW` & `#74 BRASS-LIP`:** Start on `ANDEAN QUENA` or `FRENCH HORN`. Use `Mod Wheel` (`CC 1`), Aftertouch, or `PRESS` / `PRESSURE` to transition smoothly from airy sub-tone breath (`BREATH` / `TURB`) into bright overblown resonance (`OVERBLOW`, `BELL FLR`). Engage `MUTE` on `#74 BRASS-LIP` for classic Harmon/straight jazz trumpet colors (`MUTED JAZZ`).
- **`#82 PLATE-2D` + `XYZ 3D` + Afro-Peruvian Materials:** Pick **`Peruvian Cajon Dry`**, **`Peruvian Cajon Bordon`** (`MATERIAL = WOODBX`), or **`Quijada de Mula Golpe` / `Scrape`** (`MATERIAL = RATTLE`), or on Android **FrankenLucca Studio**, open the **`XYZ`** surface and pick **`PLATE-2D`** to sweep `STRIKE POS` (`X`), `MALLET HRD` (`Y`), and `DAMPING` (`Z`) directly across the capacitive 2D plate.

![Engine #82 PLATE-2D Afro-Peruvian](../images/fw_plate2d.png)
![XYZ 3D Capacitive Surface](../images/tablet_xyz_3d.png)

---

## 4. Living Biomes & Formant Bending (`#73 TEXTURA`, `#79 LPC-BEND`)

- **`#73 TEXTURA`:** Pick any biome preset (`GENTLE MIST`, `HARMONIC RAIN`, `VOLCANIC RMBL`). Raise `TONETRK` to follow keyboard chords pitch-musically inside `HARMONIC RAIN` or `TEMPEST CHOIR`, and widen `ATMOS` + `SPREAD` for immersive stereo soundbeds.
- **`#79 LPC-BEND`:** Sweep `WORD/PHN` and `FORMANT` in real time (`VOWEL CHOR`, `TUVAN THRT`), throttle `SPEED` for frozen rhythmic syllables, or dial up `BEND` and `BITGLITCH` (`CIRCT BEND`) for jagged speak-and-circuit glitches.

---

Prev: [15 — Plugdata (`hvcc`) & Faust WASM](15_plugdata_hvcc_faust_wasm_guide.md) | [Manual Hub](../MANUAL.md) | Next: [17 — Spectral, Stochastic & Neural Engines](17_spectral_stochastic_neural_engines_guide.md)

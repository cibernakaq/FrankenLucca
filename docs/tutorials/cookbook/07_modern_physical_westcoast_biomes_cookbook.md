# Sound Design Cookbook — Volume 7: West Coast, Physical Brass/Plate, Chebyshev & Biomes (`6` Engines)

Prev: [Vol 6 — Drums & Percussion](06_drums_percussion_cookbook.md) | [Cookbook Hub](00_sound_design_cookbook_hub.md) | Next: [Vol 8 — Spectral, Experimental & Neural AI](08_spectral_experimental_ai_cookbook.md)

Progressive three-level recipes across `#71 TZFM-LPG`, `#72 WIND-BOW`, `#73 TEXTURA`, `#74 BRASS-LIP`, `#77 CHEBYSHEV`, and `#82 PLATE-2D` — blending West Coast vactrol punch, acoustic brass & plate resonance, polynomial waveshaping, and procedural environmental soundscapes.

| Engine | Poly | Signature Architecture | `EDIT 1` / `EDIT 2` |
| --- | --- | --- | --- |
| **`#71 TZFM-LPG`** | 16 | Through-Zero PM + wavefolder + vactrol LPG | `RATIO`, `DETUNE`, `FM IDX`, `MORPH` / `FOLD`, `ASYM`, `LPG MOD`, `VACTROL` |
| **`#72 WIND-BOW`** | 16 | Coupled cylindrical/conical bore wind & bowed waveguide | `MODEL`, `PRESS`, `BORE`, `POS` / `DISP`, `TONE`, `BODY`, `TURB` |
| **`#73 TEXTURA`** | 16 | Multi-layer procedural nature & weather biome engine | `BIOME`, `DENS`, `TONETRK`, `ATMOS` / `BODY`, `RESO`, `MOTION`, `SPREAD` |
| **`#74 BRASS-LIP`** | 16 | Bidirectional lip-reed pressure ODE + bell flare | `PRESSURE`, `LIP TENS`, `BORE SHP`, `BELL FLR` / `MUTE`, `BREATH`, `OVERBLOW`, `HALL W` |
| **`#77 CHEBYSHEV`** | 32 | Le Brun Chebyshev $T_n(x)$ polynomial shaper | `BANK`, `MORPH`, `DRIVE`, `ODD/EVEN` / `TILT`, `ENV->DRV`, `DETUNE`, `STEREO W` |
| **`#82 PLATE-2D`** | 12 | Bilinear 2D FDTD Kirchhoff plate resonator (`10` materials incl. **`WOODBX` Cajon** & **`RATTLE` Quijada**) | `MATERIAL`, `STIFFNESS`, `DAMPING`, `STRIKE POS` / `MALLET HRD`, `INHARMON`, `PICKUP`, `STEREO W` |

---

## 1. `#71 TZFM-LPG` — West Coast Through-Zero PM + Buchla Folder (`24` Presets)
- **🌱 Simple (`BUCHLA PLK`):** Load `BUCHLA PLK`. Turn `FM IDX` (`38 → 78`) and `FOLD` (`24 → 64`) on `EDIT 1/2` to open glassy West Coast partials while `VACTROL` keeps transients woody.
- **🎛️ Moderate & Expressive (`BONGOS WC`):** Load `BONGOS WC` (`LPG MOD = PING`). Assign `VEL` → `E3` (`FM IDX`) and `ENV 2` → `E5` (`FOLD`) in `MOD 40`, then route `DLY 3 (RE-201 H1+2)` for organic kinetic percussion.
- **🚀 Complex & Fascinating (`TZFM BASS`):** Dial `TZFM BASS` (`RATIO = 0`, `ASYM = -18`). Layer `ENG B = SAWS` (`LYR`, `MIX = 28%`), insert `DRAW FLT` low-shelf boost, and modulate `MORPH` via `TIDES 2` (`LOOP`).

## 2. `#72 WIND-BOW` — Coupled Waveguide Winds & Bowed Strings (`28` Presets)
- **🌱 Simple (`ANDEAN QUENA`):** Load `ANDEAN QUENA` or `SHAKUHACHI`. Ride `Mod Wheel` (`CC 1`) and `PRESS` (`45 → 88`) to bloom naturally from airy breath noise (`TURB`) into focused overtones.
- **🎛️ Moderate & Expressive (`CONCERT FLUTE`):** Load `CONCERT FLUTE`. Route `AFTT` → `E6` (`TONE`) and `LFO 1` (`SIN`, 5 Hz) → `E2` (`PRESS`) for lifelike vibrato swell into `REVERB = HALL`.
- **🚀 Complex & Fascinating (`OCARINA PRO` / Strings):** Pick `OCARINA PRO` or `CLARINET WOOD`, layer `ENG B = PRISM` (`VLKY`), add `INSERT 1 = ORBIT360` + `INSERT 2 = CONVL` (`WOOD ROOM`), and drive legato slides on `RibbonStrip`.

## 3. `#73 TEXTURA` — Procedural Environmental Biomes (`32` Presets)
- **🌱 Simple (`GENTLE MIST`):** Load `GENTLE MIST` or `TIN ROOF DRIZ`. Hold one low drone note and sweep `DENS` (`35 → 80`) and `SPREAD` (`90`) to fill stereo air effortlessly.
- **🎛️ Moderate & Expressive (`HARMONIC RAIN`):** Dial `HARMONIC RAIN` (`TONETRK = 75`). Play open 9th chords while modulating `RESO` and `MOTION` with `LFO 2` (`PERLIN`) for melodic rainfall choirs.
- **🚀 Complex & Fascinating (`MONSOON THNDR` + `GEN LAB`):** Trigger `VOLCANIC RMBL` or `MONSOON THNDR` from `G3:GEN LAB` (`BOIDS`), route `INSERT 1 = MBSPLT` (`DUCK`) + `AFTERBURNER`, and pan layers slow with `PATH 2D`.

## 4. `#74 BRASS-LIP` — Lip-Reed Pressure ODE & Conical Flare (`26` Presets)
- **🌱 Simple (`FRENCH HORN`):** Load `FRENCH HORN` or `VELVET FLUGL`. Play velocity-layered fifths while adjusting `PRESSURE` (`64`) and `BELL FLR` (`52`) for warm orchestral brass glow.
- **🎛️ Moderate & Expressive (`MUTED JAZZ`):** Load `MUTED JAZZ` (`MUTE` engaged). Map `VEL` → `E7` (`OVERBLOW`) and `CC 1` → `E6` (`BREATH`) in `MOD 40`, paired with `DLY 2 (ANLG)` + `PLATE`.
- **🚀 Complex & Fascinating (`SYMP TRUMPET` Section):** Stack `SYMP TRUMPET` (`T1`) + `TROMBONE` (`T2`) + `SYMP TUBA` (`T3`) in `PARTS = LAYER`, switch `VOICE PRO = SWARM`, and feed `TAPE+` + `HALL` reverb.

## 5. `#77 CHEBYSHEV` — Bandlimited Polynomial Harmonic Shaper (`26` Presets)
- **🌱 Simple (`CHEBY BRASS`):** Load `CHEBY BRASS` or `POLY BELL`. Sweep `MORPH` (`20 → 96`) to morph smoothly across polynomial harmonic tables without harsh digital foldback.
- **🎛️ Moderate & Expressive (`VOWEL MORPH`):** Start on `VOWEL MORPH`. Automate `ODD/EVEN` (`-40 → +40`) via `MSEG` and push `ENV->DRV` (`42`) for formant-like vocal lead swells.
- **🚀 Complex & Fascinating (`WEST SHAPER`):** Pair `WEST SHAPER` with `TWIN FLT = DIODE` (`K1` audio-rate `FLTFM` from `ENG B = FM2`), add `INSERT 1 = FOLD` + `INSERT 2 = JUNO (I+II)`, and sequence with `AI SEQ` `MPC`.

## 6. `#82 PLATE-2D` — Bilinear 2D FDTD Kirchhoff Plate & Afro-Peruvian Percussion (`34` Presets)

![Engine #82 PLATE-2D Afro-Peruvian](../../images/fw_plate2d.png)

- **🌱 Simple (`HANG HANDPN` & `Peruvian Cajon Dry`):** Load `HANG HANDPN` (`BRONZE`), `STEELPAN`, or **`Peruvian Cajon Dry`** (`MATERIAL = WOODBX`). Adjust `STRIKE POS` (center Helmholtz thump vs upper-edge *tapa* slap) and `DAMPING` (`32–42`) to sculpt pure resonant body vs crisp wooden snap.
- **🎛️ Moderate & Expressive (`Peruvian Cajon Bordon` & `Quijada de Mula`):** Load **`Peruvian Cajon Bordon`** (`WOODBX` w/ nonlinear *bordón* wire buzz) or **`Quijada de Mula Golpe` / `Quijada de Mula Scrape`** (`MATERIAL = RATTLE` w/ PhISEM jawbone rattle). Map `VEL` → `E5` (`MALLET HRD`) and `E7` (`PICKUP`) in `MOD 40` so soft ghost strokes stay warm while accents trigger metallic/jawbone buzz.
- **🚀 Complex & Fascinating (`BURMESE GONG` / `Cajita` + `XYZ 3D`):** Pick `BURMESE GONG` or **`Cajita Afroperuana`** (`WOODBX`), switch Studio's performance deck to **`XYZ` → `PLATE-2D`**, sweep `STRIKE POS` (`X`), `MALLET HRD` (`Y`), and `DAMPING` (`Z`) live while feeding `CONVL` (`WOOD ROOM`) or `SHIMR` + `AFTERBURNER`.

## 7. `#86 COLLIDE-NL` — Nonlinear Collision Physical Model (`32` Presets)

![Engine #86 COLLIDE-NL](../../images/fw_collide_nl.png)

- **🌱 Simple (`GAMELAN COLLIDE`):** Load `GAMELAN COLLIDE` (`TOPOLOGY = PLT-BA`). Sweep `COLLISION` (`28 → 74`) and `NL SPRING` (`50`) to hear metallic plate-on-bar impact bounces bloom dynamically with key velocity.
- **🎛️ Moderate & Expressive (`CRACKING ICE SHEET`):** Load `CRACKING ICE SHEET` (`TOPOLOGY = MEM-RG`). Raise `STIFFNESS` and `DAMPING` slowly to sculpt tectonic groans, crisp fracture transients, and shimmering spatial decays.
- **🚀 Complex & Fascinating (`CTHULHU COLLISION` + Live Sidechain Bus):** Dial any heavy bass or drum track on `T2`, select `#86 COLLIDE-NL` on `T1`, raise **`SC EXCITE` (`0 → 84`)** so `ul_trk_sc_ring` physically strikes the virtual colliding plates from live track audio, and drive through `INSERT 1 = ORBIT360` + `CLD:SP`.

---

Prev: [Vol 6 — Drums & Percussion](06_drums_percussion_cookbook.md) | [Cookbook Hub](00_sound_design_cookbook_hub.md) | Next: [Vol 8 — Spectral, Experimental & Neural AI](08_spectral_experimental_ai_cookbook.md)

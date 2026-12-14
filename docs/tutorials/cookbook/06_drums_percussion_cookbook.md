# Sound Design Cookbook — Volume 6: Drums & Percussion (`3` Engines)

Prev: [Vol 5B — Vocal, Drone, Grimm & Noise](05b_vocal_drone_grimm_noise_cookbook.md) | [Cookbook Hub](00_sound_design_cookbook_hub.md) | Next: [Vol 7 — West Coast, Physical & Biomes](07_modern_physical_westcoast_biomes_cookbook.md)

Craft punchy analog/digital kits, A↔B morphing percussion, LXR-inspired metallic hits, sidechain pumping (`SCMP`), `SLICER` fills, and live `HOLD = FX` drops across Family 6 (`#10`, `#34`, `#40`).

| Engine | Poly | Signature Architecture | `EDIT 1` / `EDIT 2` & Deep Pages |
| --- | --- | --- | --- |
| **`#10 DRUM`** | 8 | **58 8-lane GM kits** (`STD`, `X909`, `X808`, `KAWA`, `PLAITS`, **`AFROPR`**, `USR`) | `KIT`, `TUNE`, `TONE`, `DECY` / `SNAP`, `ACC`, `KICK`, `DRV` + `LANES 1..2` / `LANE MIX` |
| **`#34 DRUM-X`** | 8 | Quantum Microtonic A↔B morphing + GW-1 Trap models | `MRPH`, `TUNE`, `TONE`, `DECY` / `NOIS`, `FM`, `FOLD`, `DRV` |
| **`#40 HEX`** | 8 | Erica Synths LXR-02 derived 8-lane digital drums (`5` kits) | `KIT`, `TUNE`, `DECY`, `CUT` / `RES`, `DRV`, `CRSH`, `SNAP` |

---

## 1. `#10 DRUM` — 58-Kit 8-Lane Drum Synthesizer (`8` Voices, incl. `AFROPR`)

![Engine #10 DRUM AFROPR Kit](../../images/fw_drum_afropr.png)

- **🌱 Simple (Classic X0X & Tight Kits):**
  Load `X0X 909`, `X0X 808`, or `TIGHT KIT` (`KIT` on `EDIT 1`). Toggle `KICK = PUNCH` vs `ROUND`, nudge `DECY` (`56`) for tighter club rooms, and add `DRV` (`16`) for warm analog punch.
- **🎛️ Moderate & Expressive (`AFROPR` Afro-Peruvian *Festejo* / *Landó* / *Marinera*):**
  Set `KIT = AFROPR` for 8 dedicated physical-acoustic Afro-Peruvian lanes (`CAJON`, `BORDO`, `QUIJG`, `QUIJR`, `CAJIT`, `CHECO`, `CAMPA`, `ZAPAT`). Balance `CAJON` bass resonance (`TUNE`, `DECY`) against `BORDO` snare-wire buzz and `QUIJG`/`QUIJR` PhISEM jawbone rattle using `SNAP`, then dial `SEQ > FEEL` (`SWG` `58%` + `NUDGE`) for authentic *Landó* 6/8 or *Festejo* pocket.
- **🚀 Complex & Fascinating (Hybrid `PLAITS` / `KAWA` / `AFROPR` & Parallel Grit):**
  Select `KIT = PLAITS`, `KAWA` (`X9 TECH`, `X8 TRAP`), or `AFROPR`, add `ENG B = FM2` (`FLTFM` on `TWIN FLT = K35` for crisp transient snaps), and chain `INSERT 1 = COMP` → `INSERT 2 = EXCIT` → `INSERT 3 = TAPE+` (or `CONVL = WOOD ROOM` on `AFROPR`).

---

## 2. `#34 DRUM-X` — Continuous A↔B Morphing Drum Engine (`8` Voices)
- **🌱 Simple (Trap & Microtonic Basics):**
  Load `TRAP GW-1` or `QUANTUM X`. Turn `MRPH` (`0`→`64`) to glide the entire 8-lane kit between classic analog weight and sharp digital transients.
- **🎛️ Moderate & Expressive (FM & Wavefolder Percussion):**
  Start on `MICROTONIC` or `FM PERC X`. Sweep `NOIS` (`64`), `FM` (`28`), and `FOLD` (`20`), then automate `MRPH` and `TUNE` per step in `SEQ > AUTOMATION` or `MOD LNS` for evolving IDM fills.
- **🚀 Complex & Fascinating (Industrial Glitch Matrix):**
  Load `INDUSTRIAL` (`FOLD = 44`, `DRV = 42`), assign `S&H` (`STEP` curve) to `E1` (`MRPH`) and `LFO 2` (`CHAO`) to `E6` (`FM`) in `MOD 40`, then smash with `INSERT 1 = OTT` → `DLY 2` (`PING` on snares and hats).

---

## 3. `#40 HEX` — 8-Lane Digital Drum Synth (LXR-02 Derived, `8` Voices)
- **🌱 Simple (5 Instant Digital Kits):**
  Pick `HEX BOOM`, `HEX ACID`, `HEX METAL`, `HEX GLITCH`, or `HEX ROOM` (`KIT`: `BOOM`, `ACID`, `METL`, `GLCH`, `ROOM`). Dial `SNAP` (`78`) and `TUNE` (`60`) for crisp club impact.
- **🎛️ Moderate & Expressive (Resonant Acid & Dub Kits):**
  Load `HEX TECHNO` (`CUT = 72`, `RES = 74`, `DRV = 24`) or `HEX DUB` (`DECY = 78`, `CUT = 52`). Map `VEL` to `E4` (`CUT`) and `E8` (`SNAP`) in `MOD 40` so ghost-note hits stay dark while accents cut through.
- **🚀 Complex & Fascinating (Crushed Metallic Poly-Groove):**
  Load `HEX CRUSH` (`CRSH = 48`), insert `TWIN FLT = COMB` (`PARA`) modulated by `TIDES 2` (`LOOP`), pair `INSERT 1 = ORBIT360` + `INSERT 2 = MAXM`, and send snares into `REVERB = SPRING`.

---

## 4. Groove & Mix Production Recipes (`SLICER`, `SCMP`, Hi-Hats & `HOLD = FX`)

| Technique | Signal Chain & Knob Setup | Musical Result |
| --- | --- | --- |
| **Sidechain Pump (`SCMP`)** | Put **`DRUM` on `T1`**. On `T2` (Bass/Pad), set **`INSERT 1 = SCMP`**, `SRC = TRK 1` (or `CLK`), `DUCK = 85`, `REL = 42`. | Classic French-touch & club breathing synchronized to your live kick. |
| **`SLICER` Rhythmic Fills** | Open **`FX > SLICER`** on your drum or perc track: set `SLCR = STUT`, `PAT = 11` (or draw `USER #17`), `RATE = 1/16` or `16T`, `DEPTH = 90`. | Instant glitchy drum fills and build-ups locked tightly to global BPM & swing. |
| **Expressive Trap/House Hi-Hats** | On `SEQ > AUTOMATION` (`HATCL`/`HATOP`), add `CHANCE` (`1:4` conditions), `RATCH` (`x1..x4`), `NUDGE`, `VEL`, plus `MOD LNS` on `TONE` / `DECY`. | Rolling 32nd-note hat ratchets with human micro-timing and velocity dynamics. |
| **Live `HOLD = FX` Drops** | Hold **`FX`** (or use Studio **`4×4 RGB Pads`**): tap **`E4 TAPE STOP`**, **`F3/G3/A3 REPEAT 1/8..1/32`**, **`C4 LPF`**, or **`E5 ECHO THROW`** (`LATCH` for hands-free transitions). | Zero-latency live DJ/performer breaks across `T1..T4` without touching the sequencer. |

---

## 5. GM Note Map (`35–56`) & Master Bus Polish

| MIDI Note | Drum Lane | Sound Design Tip |
| --- | --- | --- |
| **35 / 36** | `KICK` | Use `KICK = PUNCH` for 909 attack or `ROUND` for subby 808 weight; mono-anchor via `MASTER > BMONO`. |
| **38 / 40 / 39** | `SNARE` / `CLAP` | Boost `SNAP` (`75`) + light `REVERB = SPRING` or `PLATE` (`LOCUT` `60%`) to keep lows clean. |
| **42 / 44 / 46** | `HATCL` / `HATOP` | Open `HATOP` chokes cleanly with `HATCL`; animate `TONE` via `MOD LNS` or `LFO` (`RAND`). |
| **37 / 41–50 / 56** | `RIM` / `TOM` / `BELL` | Pan `TOM` and `BELL` via `LANE MIX` or `INSERT 1 = ORBIT360` for wide stereo fills. |

---

## 6. `HOLD = FX` Live Pad Map & Full 4-Track Beat Rig

| Pad Bank (`F3..G5`) | Signature Drum Performance Moves |
| --- | --- |
| **`F3` / `G3` / `A3` / `B3`** | `REPEAT 1/8`, `REPEAT 1/16`, `REPEAT 1/32`, `REVERSE` — instant drum fills & tape-spin transitions |
| **`C4` / `D4` / `E4` / `F4`** | `LPF`, `HPF`, `TAPE STOP`, `FREEZE` — DJ filter sweeps, turntable power-downs & tail holds |
| **`G4`..`G5`** | `OCT UP`, `OCT DN`, `FLANGER`, `PHASER`, `REV THROW`, `ECHO THROW`, `VIBRATO`, `PITCH DIVE` |

```text
T1: #40 HEX (HEX TECHNO) ─▶ INS1: COMP ─▶ INS2: EXCIT ─▶ MASTER: COMP (PUNCH) + WARM + -2 dBFS Limiter
T2: #34 DRUM-X (FM PERC X) ─▶ FX > SLICER (GATE / STUT) ─▶ DLY 3 (RE-201 H1+2)
T3: #59 BS-MONO / #28 ACID ─▶ INS1: SCMP (SRC = TRK 1, DUCK = 85) ─▶ BMONO (Mono Bass <140 Hz)
```

- **Studio Live Jam:** Launch `T1..T3` together, perform transitions on **`HOLD = FX`** (`4×4 RGB Pads`), and toggle `Compare A/B` or `RST` (`[ENV] + [HOME]`) to snap back cleanly after wild knob improvisations.

---

Prev: [Vol 5B — Vocal, Drone, Grimm & Noise](05b_vocal_drone_grimm_noise_cookbook.md) | [Cookbook Hub](00_sound_design_cookbook_hub.md) | Next: [Vol 7 — West Coast, Physical & Biomes](07_modern_physical_westcoast_biomes_cookbook.md)

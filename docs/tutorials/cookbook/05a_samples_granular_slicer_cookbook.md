# Sound Design Cookbook — Volume 5A: Samples, Granular & Beat Slicer (`6` Engines)

Prev: [Vol 4 — Mutable, Physical & Fauna](04_mutable_physical_fauna_cookbook.md) | [Cookbook Hub](00_sound_design_cookbook_hub.md) | Next: [Vol 5B — Vocal, Drone, Grimm & Noise](05b_vocal_drone_grimm_noise_cookbook.md)

Transform ROM instruments, SNES-style BRR echoes, transient breaks, 24-grain clouds, PaulStretch glaciers, and `.sfz` multi-samples across Family 5A (`#4`, `#14`, `#13`, `#8`, `#30`, `#50`).

| Engine | Poly | Signature Strength | Key `EDIT 1` / `EDIT 2` Controls |
| --- | --- | --- | --- |
| **`#4 SAMPLE`** | 32 | Multi-zone CC0 instruments + `USR1..USR3` | `SET`, `TUNE`, `BITS`, `LOOP`, `CUT`, `DRV` |
| **`#14 ADPCM`** | 32 | 32 kHz 4-bit BRR Gaussian + 8-tap FIR echo | `INST`, `TUNE`, `SR`, `NOISE`, `ECHO`, `DELAY`, `FDBK`, `FIR` |
| **`#13 SLICE`** | 32 | Transient/manual break slicer (`4..32`, `AUTO`, `MAN`) | `SRC`, `DIV`, `START`, `PTCH`, `MODE`, `REV`, `DCAY`, `TONE` |
| **`#8 GRAIN`** | 8 | 24-grain sample cloud with random spray | `SRC`, `POS`, `SIZE`, `DENS`, `PTCH`, `SPRD`, `RAND`, `TONE` |
| **`#30 STRETCH`** | 8 | 4096-pt PaulStretch real-FFT time freezer | `SRC`, `POS`, `STRCH`, `SMEAR`, `TONE`, `SUB`, `SHIM`, `BLUR` |
| **`#50 GRNSM`** | 32 | 8-mode Sampler/Granular/WSOLA/`LIVEIN` + `SFZ1` | `MODE`, `SRC`, `START`, `SIZE`, `DENS`, `CUT`, `RES`, `FBK` |

---

## 1. `#4 SAMPLE` — Multi-Zone Sample Player (`32` Voices)
- **🌱 Simple (Warm Lo-Fi Rhodes/Piano):**
  Set `SET = PIANO` (or `VIBES`), dial `BITS` (`32`–`54`) for vintage 12-bit grit, and soften highs with `CUT` (`88`) + `DRV` (`18`).
- **🎛️ Moderate & Expressive (Tape-Worn Flute Lead):**
  Pick `SET = FLUTE` (`LOOP = ON`), route `LFO` (`PERLIN`) to `PITCH` (`FADE = 35`) and `ENV 2` to `E5` (`CUT`), then chain `INSERT 1 = VINYL` + `INSERT 2 = JUNO` (`I`).
- **🚀 Complex & Fascinating (Dual-Engine Sampled Brass):**
  Load `SET = HORNS`, layer `ENG B = VA` (`LYR` + `TWIN FLT = OBX24`), widen with `VOICE PRO` `SPRD = 70%`, and bounce through `DLY 3` (`RE-201` `H1+2`).

---

## 2. `#14 ADPCM` — 32 kHz 4-Bit BRR & 8-Tap FIR Echo (`32` Voices)
- **🌱 Simple (16-Bit Console Choir Echo):**
  Pick an atmospheric `INST`, enable `ECHO` (`65`), set `DELAY = 128 ms`, `FDBK = 36`, and `FIR = LOW` so repeats melt warmly into the background.
- **🎛️ Moderate & Expressive (Self-Oscillating BRR Dub):**
  Dial `SR` (`8`) for gradual hold decay, push `FDBK` to `52` with `FIR = BAND`, and map `MODW` to `E5` (`ECHO`) + `LFO` to `E2` (`TUNE`) in `MOD 40` for tape-warble sweeps.
- **🚀 Complex & Fascinating (Pitched Noise Percussion):**
  Raise `NOISE` (`14..24`) for SPC-style pitched noise bursts, engage `ARP = EUCLID` (`ARP PRO` `RATCH%`), run through `TWIN FLT = COMB`, and stereo-wash via `INSERT 1 = APAN` + `REVERB = SPRING`.

---

## 3. `#13 SLICE` — Beat & Transient Slicer (`32` Voices)
- **🌱 Simple (Instant Break Chop):**
  Load `CHOP` (`SRC = BREAK`, `DIV = 16`, `MODE = ONE`). Trigger adjacent white and black keys to rearrange kicks, snares, and hats live.
- **🎛️ Moderate & Expressive (Gated Reverse Groove):**
  Switch `MODE = GATE` and `DIV = AUTO`, flip `REV = ON` via `SEQ > AUTOMATION` on fill steps, and tighten tails with `DCAY` (`76`) + `TONE` (`96`).
- **🚀 Complex & Fascinating (Manual Micro-Sliced Break):**
  Load a sample in `USR1`, open `EDIT > SLICES`, move markers with `SLICE` / `POS`, `SPLIT` transients (`OCT+`), run `FX > SLICER` (`STUT` `1/16`), and slam with `INSERT 1 = OTT` → `INSERT 2 = SCMP` (`CLK`).

---

## 4. `#8 GRAIN` — 24-Grain Cloud Synthesizer (`8` Voices)
- **🌱 Simple (Vocal/Sax Cloud Pad):**
  Load `CLOUD PAD` (`SRC = SAX`, `POS = 50`, `SIZE = 92`, `DENS = 88`). Slowly turn `POS` to scrub across harmonic sweet spots.
- **🎛️ Moderate & Expressive (Pitch-Scattered Shimmer):**
  Set `SPRD = 80`, `RAND = 32`, and map `LFO` (`TRI`) to `E2` (`POS`) + `ENV 2` to `E5` (`PTCH` `+12` st) in `MOD 40`, smoothing edges with `TONE` (`92`).
- **🚀 Complex & Fascinating (Chaotic Granular Matrix):**
  Pair `ENG B = PRSM` (`WRPS` ring mod into `TWIN FLT = VOWEL`), modulate `E3` (`SIZE`) and `E4` (`DENS`) with `CORDS` (`TIDE 1` & `SWARM 1`), and feed `REVERB = CLD:ST` (`MI FX` `POS` + `FREZ`).

---

## 5. `#30 STRETCH` — 4096-Point PaulStretch FFT (`8` Voices)
- **🌱 Simple (Glacial Horizon):**
  Load `GLACIER` (`STRCH = 52`, `SMEAR = 127`). Hold one low fifth chord and let `TONE` (`110`) bathe the room in infinite overtones.
- **🎛️ Moderate & Expressive (Sub-Anchored Spectral Fog):**
  Load `FOG`, dial `SUB = 48` and `SHIM = 42` (+1 oct harmonic gleam), then assign `MSEG` (slow 8-node loop) to `E2` (`POS`) so the spectrum breathes imperceptibly.
- **🚀 Complex & Fascinating (Binaural Afterburner Cathedral):**
  Set `STRCH = 127`, `BLUR = 75`, add `INSERT 1 = ORBIT360` + `INSERT 2 = FREQS` (subtle Bode shift), send to `REVERB = SHIMR` (`LOCUT` `55%`), and sustain into `AFTER`.

---

## 6. `#50 GRNSM` — 8-Mode Sampler / Granular / WSOLA / `SFZ1` (`32` Voices)
- **🌱 Simple (Multi-Sampled `SFZ1` or `SCAN` Flute):**
  Load `FLUTE SCN` (`MODE = SCAN`, `SRC = FLUTE`), or select `MODE = SAMPLE` with `SRC = SFZ1` for clean-room 32-zone `.sfz` instruments from `/data/samples/`.
- **🎛️ Moderate & Expressive (Feedback Cloud & Splat):**
  Try `CLOUD PNO` (`MODE = CLOUD`) or `SPLAT BEL` (`MODE = SPLAT`), raise `FBK` (`32`) and `RES` (`26`), and map `POLY AT` / `AT` to `E3` (`START`) + `E6` (`CUT`) in `MOD 40`.
- **🚀 Complex & Fascinating (`LIVEIN` Audio Freezer):**
  Switch `MODE = LIVEIN`, `SRC = LIVEIN` (capturing host `ain1`), record live guitar or vocals, flip to `MODE = FREEZE`, stack `ENG B = VA` (`FLTFM` on `TWIN FLT = 8P-48`), and sculpt with `DLY 3` (`H1+R`) + `REVERB = BDS:VN`.

## 6B. `#85 TAPE-TRON` — Dual-Bank Virtual Tape Loop Synthesizer (`16` Presets)

![Engine #85 TAPE-TRON](../../images/fw_tapetron.png)

- **🌱 Simple (`3-VIOLINS` & `MKII FLUTE`):** Load `3-VIOLINS` (`TAPE A = 3-VIOL`) or `MKII FLUTE`. Dial `TAPE A / B MIX` (`9% → 50%`) to morph between vintage tape banks while `TONE` sets upper-mid warmth.
- **🎛️ Moderate & Expressive (`WOW/FLT` & `TAPE MOT`):** Add gentle `WOW/FLT` (`17%`) and `HISS/SAT` (`19%`), then trigger chords with `MECH/CHF = 27%` for subtle tape-head capstan bounce.
- **🚀 Complex & Fascinating (`STRIP = LOOP` + `VOX PRO v2`):** Pair `#85 TAPE-TRON` (`T1`) with `#52 VOX PRO v2` (`T2`, `AUTO-SATB`) through `TAPE+` + `DLY 3 (RE-201)` and `PLATE` reverb for hypnotic tape-orchestra cues.

---

## 7. Quick Tip — Building a 4-Track Sample & Granular Ecosystem
- **Track `T1` (`#13 SLICE`):** Chop `BREAK` at `DIV = 16`, tighten `DCAY`, and automate `REV = ON` on step 16.
- **Track `T2` (`#50 GRNSM`):** Set `SRC = SFZ1` or `PIANO` in `SCAN` mode for warm chord stabs sidechained by `INSERT 1 = SCMP` (`SRC = TRK 1`).
- **Track `T3` (`#30 STRETCH`):** Drone `GLACIER` softly underneath, sculpted with `WAYPNTS` and `REVERB = CLOUD`.
- **User Audio & `.sfz` Storage (`SAVE > FILES`):** Drop `.wav` files for `USR1..USR4` or clean-room `.sfz` patches into `/data/frankenlucca_unleashed/samples/` to expand every sample engine instantly.

---

Prev: [Vol 4 — Mutable, Physical & Fauna](04_mutable_physical_fauna_cookbook.md) | [Cookbook Hub](00_sound_design_cookbook_hub.md) | Next: [Vol 5B — Vocal, Drone, Grimm & Noise](05b_vocal_drone_grimm_noise_cookbook.md)

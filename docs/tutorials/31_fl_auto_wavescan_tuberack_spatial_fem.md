# Tutorial 31 — `FL-AUTO`, WaveScan, `TUBE RACK`, `DUELL VA`, Hi-Density Additive, `FOA/VBAP`, 3D FEM & `MOSAIC` Embeddings

This zero-to-expert guide covers every flagship automation, WaveScan, analog warmth, 3D modal cavity, and spatial workflow across **FrankenLucca Unleashed** and **FrankenLucca Studio**.

---

## 1. `FL-AUTO` Sandboxed Automation VM (`op 94 sub 45`)

`FL-AUTO` (`firmware/src/unleashed/ul_auto_vm.h/.c`) runs strictly inside the portable C11 core with zero OS, filesystem, network, or heap access. Events execute via a lock-free SPSC queue so audio never glitches, and rules persist inside `.f12` project files (`"AUTO"` TLV chunk).

### Quick Start (No-Code Rules)
1. Open **`DECK > MUTATE / SEQ / MIDI > FL-AUTO`**.
2. Set a trigger interval: **`BARS`** or **`SECS`** (`1..256`).
3. Pick a target track (`T1..T8`) and action (`NEXT PRST`, `PREV PRST`, `RAND PRST`, `LIST`, `NEXT ENG`, `RAND ENG`, or `PARAM`).
4. Toggle **`ON`** and press **`PLAY`**.

### Script Mode (`RULES -> SCRIPT`)
Write one command per line with a hard `128`-op/tick fuel guard:
```text
EVERY 4 BARS TRK 1 NEXT_PRST
EVERY 8 BARS TRK 1 LIST 0,5,12,24
EVERY 10 SECS TRK 2 PARAM CUT 96
EVERY 16 BARS TRK 1 PRESET 48:12
```
Invalid tokens are rejected immediately with the exact error line number.

---

## 2. 8-Slot **WaveScan** (`#61 VITALIS` & `#55 HYPER8 v2`, `op 94 sub 46`)

WaveScan morphs seamlessly across up to **8 wavetable frames** with band-limited mipmaps and continuous position slew smoothing (`diff` verified in `test_ola4_dsp_qa [O1]`):
- **In Studio:** Open `DECK > MUTATE / SEQ / MIDI > FL-AUTO` and locate **`WAVE SCAN · TUBE RACK · DUELL VA · ADD 512 · FOA/FEM`**, then toggle **`VTL`** (VITALIS) or **`H8`** (HYPER8) WaveScan.
- **Sound Design Tip:** Assign an LFO, `MSEG`, or the non-return **Mod Wheel** to scan position; subtle slew prevents zippering during fast rhythmic jumps while preserving crisp harmonic transitions.
- **Academic Basis:** See [`docs/ENGINE_ACADEMIC_REFERENCES.md`](../ENGINE_ACADEMIC_REFERENCES.md) (mipmapped BLIT/band-limited tables + phase-coherent morphing).

---

## 3. **`TUBE RACK`**, **`DUELL VA`** & **Hi-Density `ADDITIVE-512`** (`op 94 sub 47..49`)

- **`TUBE RACK` (`ul_tube_rack.h`):** Multi-model ADAA1/ADAA2 vacuum-tube preamp and power-amp sag processor wired cleanly into `fx.c` (`track_dist_f32()`) with bit-identical bypass when off and 4 performance macros (**Drive**, **Bias**, **Sag**, **Air**).
- **`DUELL VA` (`ul_duell_va.h`):** Self-oscillating resonant filter mode (`k = 4.02`) + sine-ADAA1 wavefolder for acidic sweeps and West-Coast harmonic folding without harsh Nyquist aliasing.
- **Hi-Density Additive (`ul_add512_neon.h`):** Scales `#90 ADDITIVE-64` up to **256 or 512 vector-accelerated partials** (ARM64 NEON / x86 SSE2 / scalar) while keeping legacy `add64_mem_t <= 34,816 B` intact.

> **Bug Fix Note (`fx.c:2297`):** Track tail gating now uses `static uint16_t ul_trk_tail[NTRK]`, preventing `5500`-block time-FX tails from truncating to `uint8_t` (`124`).

---

## 4. Spatial Audio: **FOA Ambisonics (`ACN/SN3D` + MagLS)** & **VBAP 2D/3D** (`op 94 sub 50`)

`#87 SWARM-3D` (`ul_ambi_vbap.h`) now supports three selectable spatialization modes per track:
- **`STD` (`0`):** Legacy stereo/binaural HRTF rendering.
- **`FOA` (`1`):** First-Order Ambisonics (`ACN/SN3D` energy identity `x²+y²+z² = w²`) with **MagLS binaural stereo decoding** on headphones AND discrete 4-channel bus export in DAW plugins via `fl_daw_get_foa_block(ctx, w, y, z, x, n)`.
- **`VBAP` (`2`):** Equal-power 2D/3D Vector Base Amplitude Panning (`Σ gᵢ² = 1.0`).

---

## 5. **3D FEM Modal Cavities** (`op 94 sub 51`)

`ul_fem_cavity3d.h` adds 6 pre-computed 3D acoustic body/enclosure banks selectable per track in **`WAVE SCAN · TUBE RACK · DUELL VA · ADD 512 · FOA/FEM`**:
- **`VIOLIN`**, **`DREAD`** (Dreadnought guitar), **`BELL`**, **`ORGAN`**, **`HALL`**, and **`MARIMBA`**.
- Use **`OFF`** for zero-cost bit-identical bypass. Scale/tuning shifts resonant modes cleanly without blowing up CPU on ARM64 tablets.

---

## 6. **`MOSAIC v2` 16-Dim Cosine Embeddings** (`op 94 sub 52`)

`ul_mosaic_embed.h` adds a lock-free 16-dimension normalized cosine similarity corpus index (`128` slots) inside `#68 MOSAIC v2`:
- **`SPEC` (`0`):** Classical spectral descriptor k-NN matching (default, zero NPU required).
- **`GPU/CPU` (`1`):** When populated by LiteRT ML Drift GPU (**Adreno** on Snapdragon / **Mali & Immortalis** on MediaTek) or **XNNPACK CPU** (`npu_ready == 1`; hardware NPU execution is inactive by default under `GPL-3.0-only`), `mosaic_knn_pick()` queries cosine similarity in real time — and **gracefully falls back** to classical spectral descriptors whenever `npu_ready == 0`.

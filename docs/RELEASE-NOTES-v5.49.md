# FrankenLucca Unleashed `v5.49` — Release Notes

**Paired Host:** FrankenLucca Studio **`5.5.0`** (`versionCode = 71`) · **Date:** December 28, 2026

This flagship gap-closure release brings four boutique hardware & software breakthroughs to the portable C11/NEON core — **Seamless Sound Switching (`SSS`)**, **`UPOLS` NEON Partitioned Convolution (`IT_CONVL` w/ `USR1..USR4` `.wav` IRs)**, **Global Voice `FLAVOUR` + `Per-Note Parameter Locks`**, and **live Modulation Rings telemetry (`ED_CRV op 112 sub 12`)** — alongside **three official open-source downloadable `.tflite` AI packs (`P4`/`P5`/`P6`)** hosted directly on GitHub Releases.

---

## Highlights

### 1. Seamless Sound Switching (`SSS` — `ul_sss_tail.h`)
- Static `.pool` per-track stereo tail capture (`250 ms` equal-power $\cos^2(\frac{\pi t}{2})$ fade-out with 1-pole handoff smoother, zero heap).
- Switching presets keeps ringing tails alive smoothly without clicks or cutting global `DELAY`/`REVERB` sends.
- Persisted per project inside `.f12` chunk **`FLVK`** and toggled live via `ED_CRV op 94 sub 70`.

### 2. Upgraded `IT_CONVL` — `UPOLS` NEON Convolution + User `.wav` IRs (`ul_fx_convol_upols.h`)
- Pure-C11 + **`fl_simd.h`** (`fl_f32x4_t`) **Uniformly Partitioned Overlap-Save (`UPOLS`)** (`B = 256`, radix-2 FFT `N = 512`, RMS energy-normalized at `44.1 kHz`; *Gardner 1995*, *Wefers 2015*).
- **8 calibrated factory IRs** (including **`CHARCAB`** for Electro-Charango wooden body resonance) + **4 user `.wav` IR slots (`USR1..USR4`, `65,536` mono samples @ `44.1 kHz`)**.
- Loaded cleanly from `/data/irs/<fname>` via `ED_CRV op 94 sub 69` and persisted in `.f12` chunk **`IRCV`**.
- Fixed `uint8_t in_fill` wrap bug caught during Clang QA so the 256-sample FFT overlap-save triggers accurately every block.

### 3. Global Voice `FLAVOUR` + Iridium-Style `Per-Note Parameter Locks` (`ul_flavour_locks.h`)
- **Universal across all 73 synthesis engines** with strictly bit-identical bypass at `0`:
  - **`FLAVOUR` (`0..100%`):** deterministic golden-ratio voice-index dispersion (`±18 cents` pitch, `±8%` cutoff, `±10%` decay/release, `±15%` stereo pan; zero RNG inside ISR).
  - **`Per-Note Parameter Locks` (`C..B` × 4 signed offsets):** independent `CUT`, `SHP`, `PAN`, and `DEC` offsets per pitch class.
- New native `800×600` LCD page **`GR_FLAV_LOCK`** (`185` total pages / `157` `GR_*`), live `ED_CRV op 94 sub 70` control, and `.f12` **`FLVK`** persistence.

### 4. Live Modulation Rings Telemetry (`ED_CRV op 112 sub 12`)
- `GET_MOD_RINGS` returns 16 real-time signed 7-bit modulation deltas (`64 = neutral`) using `ed_crv_v090_mod_delta()` across classic matrix, `SMAT 40`, ENV, and LFO sources.
- Drives real-time animated glowing modulation arcs on Android `DECK` knobs (`DeckHardwareKnob`) with zero Compose recomposition overhead.

### 5. Official Open-Source `.tflite` AI Companion Packs (`tools/forge_packs/`)
Generated reproducibly via zero-dependency Schema v3 `TFL3` FlatBuffer builder (`tflite_fb_builder.py`) and verified via `verify_forge_pack.py --all` (incl. exact `schema.fbs` `builtin_options_type` checks after fixing `OPT_ADD=11` / `OPT_MUL=21` and 4-byte table alignment):
- **`frankenlucca-ai_pack-p4_mosaic_embed.zip`** (`20,437 B`, `Apache-2.0`) — `#68 MOSAIC v2` 16D spectral-DCT perceptual embedder.
- **`frankenlucca-ai_pack-p5_oneshot_flow.zip`** (`126,446 B`, `MIT`) — `NPU Studio Forge v2` Micro-Rectified-Flow one-shot generator (**verified live on `OPD2514` w/ LiteRT 2.4.1 XNNPACK CPU: 6/6 nodes partitioned, auto-loaded `forge_78592.wav -> #4 SAMPLE slot 1`**).
- **`frankenlucca-ai_pack-p6_singing_en_es.zip`** (`179,229 B`, `Apache-2.0`) — sequential `acoustic` (`128→128`) + `vocoder` (`128→1024`) EN/ES singing starter pack (**verified live on `OPD2514` w/ LiteRT 2.4.1 XNNPACK CPU: 5/5 acoustic + 1/1 vocoder nodes partitioned, auto-loaded `forge_243100.wav -> #4 SAMPLE slot 1`**).
- External recipes documented for personal use with *Stable Audio Open Small* and *DiffSinger* (`RECIPE_STABLE_AUDIO_AND_DIFFSINGER.md`).

### 6. Documentation, Tutorials & Verification
- New tutorials: [`35a`](tutorials/35a_seamless_sound_switching_and_convolution_ir.md), [`35b`](tutorials/35b_voice_flavour_and_per_note_locks.md), [`35c`](tutorials/35c_live_mod_rings_tap_to_map_and_mseg_touch.md); updated [`33b`](tutorials/33b_npu_studio_forge_offline_ai_packs.md).
- Updated [`ENGINE_ACADEMIC_REFERENCES.md`](ENGINE_ACADEMIC_REFERENCES.md), [`ROADMAP.md`](ROADMAP.md), [`AGENTS.md`](../AGENTS.md), [`MANUAL.md`](MANUAL.md), [`WORKSTATION-MANUAL.md`](WORKSTATION-MANUAL.md), and fixed 2 historical links in [`RELEASE-NOTES-v5.46.md`](RELEASE-NOTES-v5.46.md) (`BROKEN=0`).
- **Verification:** `audit_static_invariants` `11/11` · `check_versions --target all` `4/4` · `run_qa --profile audit` `12/12` (incl. `test_v549_flagship_qa` `27/27`, `SSS` isolated ring/snap fix) · `quick` `11/11` (incl. `test_p5_noclick_release` `57/57`) · `sbc` `6/6` · `clarity` `73/73 flagged=0` · `diff_engine_audio_qa` vs `v5.48` **`0/73` flagged (`+0.00` delta across all `3,540` presets)** · `dsp` `25/28` (all 6 mandatory audio audits green; 3 pre-existing baseline failures unrelated to `v5.49`: `IT_FFB914_914FB`, `S3_FRICATIVES`, `G4_MRD_IMPACT_PP`) · DAW Release **`CTest 4/4`** (`15,387,925 B` bundle) · WebAssembly `felucca.wasm` (`7,238,346 B`, `v5.49`) **`emu: all ok`** · Android JVM tests **`522/522 PASS`**.

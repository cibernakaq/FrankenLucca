# FrankenLucca Unleashed `v5.29` — Patch Release Notes

**Paired Release:** `FrankenLucca-Unleashed v5.29` (`cibernakaq/FrankenLucca`) · Paired Host: `FrankenLucca Studio 5.2.9` (`versionCode = 50`, `cibernakaq/FrankenLucca-Studio`)

## Patch Fixes (`v5.29`)

- **`IT_OTT3B` (Insert FX #53) Headroom Normalization & Auto-Makeup Gain (`fx_ins_ul.c`):**
  - Normalized the internal `IT_OTT3B` 3-band detector against the track buffer's actual headroom (`ott_ref = 2.2f`) and replaced static makeup gain with dynamic square-root auto-makeup (`1 / sqrtf(avg_g)` when compressing downward).
  - Eliminated the `-4.0 dB` RMS drop on dense polyphonic chords (`ENGI_P5 [0]`, `IA=96/IB=88/IC=56/MIX=127`): **`rms = 0.2503 → 0.2176` (`-1.2 dB`), `pk = 0.6552`, `0` NaN / `0` clip**.
- **Automated `IT_OTT3B` Loudness Parity Check (Gate 9G):**
  - Extended `tests/test_v525_anti_whine_poly_qa.c` Gate 9G (`OTT3B_VIA_CAP`) to render `ENGI_P5 [0]` `OFF` vs `ON` and enforce `nan == 0`, `clip == 0`, `pk_on < 0.90f`, and `rms_on` within `[0.80×, 1.35×]` of `rms_off`.
- **Native DAW GUI & Agent Baseline Sync:**
  - Bumped DAW `DECK` header label to `DECK v5.29` (`daw/gui/fl_daw_gui_shared.hpp`) and refreshed `AGENTS.md` (core + `frankenlucca-devkit`) to the `v5.28`/`v5.29` baseline (`67` consolidated engines / `91` total, `53` FX).

## Verification (`v5.29`)

- `python tools/check_versions.py --target all`: **4/4 OK**.
- `python tools/run_qa.py --profile quick`: **11/11 PASS** (`0` lowercase / `3,139` presets, `0` header leaks, `0` RT violations / `637` files, `176` NEON `.4s` ops, `platform_ctest` `1/1`, SIMD+scalar, multicore `0` fails, `P5` `56/56`).
- `python tools/run_qa.py --profile dsp`: **14/14 PASS** (`3,200` slots, `0` NaN/clip/sat; Gate 9G `OTT3B_VIA_CAP` **`rms=0.2503->0.2176 pk=0.6552 nan=0 clip=0`**).
- `python tools/run_qa.py --profile sbc`: **6/6 PASS**.
- Native DAW bundle (`VST3`/`CLAP`/`LV2`): **4/4 CTests PASS**.

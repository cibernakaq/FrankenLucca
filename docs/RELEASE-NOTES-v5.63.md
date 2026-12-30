# FrankenLucca Unleashed `v5.63` — Release Notes

**Release Pairing:** `FrankenLucca Unleashed v5.63` + `FrankenLucca Studio 5.5.18` (`versionCode = 89`)  
**Scope:** Tier 1 Modularity, License Provenance & Pure C11 Kernel Isolation Refactoring (`Ola R1 + Ola R2 + Ola R3`), remaining under `GPL-3.0-only`.

## What's New

### Ola R1 — License Provenance Manifest, SPDX Hygiene & Layer-0 Gate
- Added [`PROVENANCE_MANIFEST.json`](../PROVENANCE_MANIFEST.json) in both Core and Studio repositories and [`tools/audit_provenance.py`](../tools/audit_provenance.py) (`--strict` / `--report`) wired into `tools/audit_static_invariants.py`.
- Added missing `SPDX-License-Identifier:` headers across **270** Core files (`261` Mutable Instruments `MIT`, `2` Public Domain hashes, `7` `GPL-3.0-only` tables) plus `daw/third_party/mts_esp/libMTSClient.{h,cpp}` (`0BSD`). Result: **`0` `NO_SPDX` files** across both repos (`Core=736`, `Studio=209`).
- Tagged isolated solo-authored portable infrastructure (`fl_simd.h`, `platform/fl_hal.h`, `platform/fl_mc_posix.{h,c}`) with `SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only` + `FL-Provenance: ORIGINAL_SOLO_AUTHORED`.
- Enforced strict one-way isolation on `firmware/src/fl_orig/`: zero includes of `core.h`, `dsp_float.h`, `ul_dsp_compat.h`, `felucca_tables.h`, or Felucca globals.

### Ola R3 — Pure C11 Zero-GPL DSP Kernel Contract & 10-Engine Pilot
- Defined portable multi-instance kernel API in `firmware/src/fl_orig/fl_orig_dsp.h` and IEEE-754 + Parker et al. (2016) ADAA1/ADAA2 + PolyBLAMP + TPT smoother + 4-coeff HIIR 2× halfband helpers in `firmware/src/fl_orig/fl_orig_math.h`.
- Extracted **10 original solo-authored engines** into standalone, zero-global pure C11 headers under `firmware/src/fl_orig/kernels/` and converted their `eng_*.c` files into thin Felucca adapters:
  - Wave 9: `#91 WASSERSTEIN`, `#92 PHISEM`, `#93 ITER-MOD`, `#94 QUANTUM`, `#95 PORT-HAM`, `#96 MORPHO-RD`
  - Wave 5: `#71 TZFM-LPG`, `#72 WIND-BOW`, `#73 TEXTURA`
  - Wave 7: `#84 RAVE-AI`
- **Bug fixes caught in extraction:**
  - Removed 3 file-scope static globals (`wst_air_rng`, `wst_air_lp1`, `wst_air_lp2`) in `eng_wasserstein.c` into per-voice state `fl_wst_voice_t` for true multi-instance safety.
  - Fixed `flm_fold_F2` periodicity (removed spurious `(-8/3)*k` secular drift) and upgraded `flm_tanh_adaa1` to double-precision conditioned evaluation.
- Added standalone isolation test `tests/test_fl_orig_kernels_standalone.c` (zero `core.h`/`dsp_float.h`, `-Wall -Wextra -Werror`, 2 concurrent instances at 220/440 Hz, determinism check) and wired it into CI:
  - `arm64-sbc-cross-compile` (Cortex-A76 NEON `-Werror`)
  - `linux-x64-asan-ubsan` (**6th** sanitizer suite)

### Provenance LOC Summary (`audit_provenance.py --strict --report`)
- **Core (`736` files, `390,416` LOC):** Bucket A Permissive `293` (`103,033` LOC, `26.4%`) · Bucket B Adapter on GPL `163` (`108,164` LOC, `27.7%`) · Bucket B Isolated Zero-GPL **`16` (`5,644` LOC, `1.4%`)** *(+12 files, +4,059 LOC)* · Bucket C LGPL Optional `1` (`272` LOC, `0.1%`) · Bucket C Third-Party GPL `263` (`173,303` LOC, `44.4%`).

### Companion Studio & DAW Parity
- Bumped native DAW plugins (`VST3`, `CLAP`, `LV2`) to `5.63.0`.
- Updated `tools/audit_static_invariants.py` to follow Studio's extracted `ui/faceplate/protocol/WorkstationSysEx.kt`.

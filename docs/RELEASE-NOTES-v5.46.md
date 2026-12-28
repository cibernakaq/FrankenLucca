# FrankenLucca Unleashed `v5.46` — Cumulative Release Notes

Flagship release pairing **FrankenLucca Unleashed `v5.46`** with **[FrankenLucca Studio `5.4.7` (`versionCode = 68`)](https://github.com/cibernakaq/FrankenLucca-Studio/releases/tag/v5.4.7)**.

> **Highlights:** `#54 LYRIC-VOX` academic synthesis overhaul (`72`-harmonic Fant-LF + parallel 5-formant vocal tract + `--profile vocal` 14-gate QA), systemic `ED_CRV` anti-hijack fixes restoring `HYPER8 v2`, 1-tap Smart `MUTATE`, `Linear MIDI`, `FAUNA v2`, `CROSS-MORPH` & Guitar Articulations, engine-aware `XYZ 3D` schema (`op 62 act=2/3`), unified `MORPH` ribbon (`op 94 sub 53`), true stereo post-insert Track Color stage (`TUBE RACK` / `DUELL VA` / 6 3D FEM cavities), float32 `PARALLEL` & `SPLIT_LH` insert routing, `.f12` persistence for 8 new TLV chunks, and the permanent North Star `docs/ROADMAP.md`.

## 1. DSP & Synthesis Breakthroughs (Cumulative `v5.45` → `v5.46`)
- **`#54 LYRIC-VOX` (`VOX SING`) Academic Overhaul ([`eng_voxsing.c`](../firmware/src/unleashed/lote12/eng_voxsing.c), [`ul_sing_g2p.c`](../firmware/src/unleashed/lote12/ul_sing_g2p.c)):**
  - Upgraded from `36` to **`72` harmonics** (`18×4` SIMD via `fl_simd.h`) with a **Fant-LF glottal source** (`fg_gl = 420 Hz`, modal return corner `fa_gl = 1850 Hz`) and a **parallel 5-formant vocal tract** with **Klatt-80 constant-peak bandwidth compensation** on `F2..F4` (`bw_r` capped at `2.8f`, zero `F1` inflation) and active `g_db[4]` scaling.
  - Added **Sundberg Singer's Formant** presence cluster (`~2.9 kHz`, damped on dark rounded back vowels), delayed `5.2 Hz` natural vibrato onset (`~220 ms`), `35 ms` slewed prosody bounded to `±14 cents`, glottal-phase-modulated aspiration breath, formant-preserving `CHOIR` stereo ensemble, and formant-filtered sub-harmonic vocal-fry `GROWL` (eliminating raw unfiltered sine leakage).
  - Removed `14 ms` intra-word `SPH_SIL` cutouts and expanded built-in G2P phrase coverage from `24` to **`27`** EN/ES presets (including Hip-Hop vocal phrases `24..26`).
  - **Before → After Objective Metrics (`#54 LYRIC-VOX`):**
    - `SFDR`: `-20.00 → +9.22 dB` (`+29.22 dB`)
    - Spectral tilt: `-23.80 → -8.27 dB/oct` (`clarity`), `-7.62 dB/oct` (`vocal` V3)
    - Chord `IMD`: `0.8080 → 0.0179` (`45×` cleaner)
    - High-air band (`b_hi_air`): `0.0038 → 0.0766` (`20×`)
    - Multi-octave/multi-tract vowel monotonicity (`S1_VOWEL_SPACE`): `mo_bad: 7 → 0` (**9/9 PASS**)
    - Surgical BS.1770-4 trim applied only to `#54` `RAP CHOP VOX` (`qdb[1846]: 24 → 32`, `-15.79 LUFS`) and `INIT` (`init[54]: 24 → 33`).
- **New Academic Vocal QA Suite (`--profile vocal`, `tests/test_vocal_academic_qa.c`):** 7-gate academic test (`V1..V7`: formant range, CPP/HNR, tilt + Singer's Formant, legato continuity, pitch accuracy, envelope modulation, inter-phrase log-spectral diversity) across `#52 VOX PRO` & `#54 LYRIC-VOX` (**14/14 PASS**).
- **Signal-Flow Coherence & Frontier DSP (`v5.45`–`v5.46`):**
  - Fixed `WaveScan` `256×` Q8 scaling bug in `#55 HYPER8` and `#61 VITALIS` (`/ 16384.0f`).
  - Lifted `64`-sample cap in `ul_fem_cavity3d.h` via chunked rendering.
  - Moved `DUELL VA`, `TUBE RACK` (ADAA1/2, checked via `.model != UL_TUBE_OFF`), and `6` 3D FEM modal cavities into a stereo post-insert **Track Color** stage (`ul_track_color_f32`), respecting `fx_all_off`.
  - Implemented true `float32` `UL_FXR_PARALLEL` and `UL_FXR_SPLIT_LH` routing inside `track_insert()`.
  - Added stereo partial spread (`ul_add512_render_block_spread`) for `ADDITIVE-512` NEON.
  - Retains all `v5.45` engines/FX: `SWARM-3D` Ambisonics FOA/MagLS & VBAP (`fl_daw_get_foa_block`), `MOSAIC v2` 16-dim cosine embeddings, `59` active insert FX (`60` slots incl. `IT_OFF`).

## 2. Systemic Control, Automation & Persistence Fixes
- **`ED_CRV` Anti-Hijack Fix (`editor_crv.c`):**
  - Narrowed `ul_modpro_sysex()` from `op 90..93` to `op 94..95` (with `op 94 sub 60..63` forwarding), immediately restoring live reachability for **`#55 HYPER8 v2` (`op 90`)**, **1-tap Smart `MUTATE` (`op 91`)**, **`Linear MIDI` (`op 92`)**, and **`#62 FAUNA v2` (`op 93`)**.
  - Guarded **`CROSS-MORPH` (`op 97`)** and **Guitar Articulations (`op 98`)** from `ul_wave3_fx_sysex()` interception.
  - Added **Check 11** (`check_ed_crv_no_opcode_hijack`) to `tools/audit_static_invariants.py`.
- **Engine-Aware `XYZ 3D` Schema (`ED_CRV op 62 act=2/3`):** Queries valid continuous `E1..E8` engine parameters (skipping enums/toggles/blanks) plus curated universal destinations (`CUTOFF`, `SHAPE`, `PITCH`, `AMP`, `DRIVE`, `REVERB`, `DELAY`, `CHORUS`, `PAN`, `FOLD`, `ATTACK`, `RELEAS`) and auto-applies optimal X/Y/Z defaults per engine (`trk[ti].eng_req`).
- **Unified `MORPH` Ribbon & Live `SPICE`/`DICE`:**
  - `ED_CRV op 94 sub 53` (`ul_v536_sysex.c`) drives `CROSS-MORPH` when active, or `WaveScan` position on `#55 HYPER8` / `#61 VITALIS`.
  - `DICE` (`op 59 act=2`) auto-arms `spice = 35%` when zero; `ul_spice_apply()` and `ul_spice_voice_mod()` now affect `SEQ`, `ARP` (`arp_fire`), and live expressive keyboard notes (`trk_note_on_direct`).
- **`.f12` Project Persistence (`project.c`):** Added TLV save/load chunks for `FXRT`, `XMRP`, `ELPR`, `ARPS`, `ARPP`, `SART`, `WSH8`, and `WSVT`.
- **Permanent North Star Roadmap (`docs/ROADMAP.md`):** Updated to *"Open-Source Swiss Army Knife of Classic, Modern & Frontier Sound Synthesis"*.

## 3. Documentation & New Tutorials
- Updated [`docs/MANUAL.md`](MANUAL.md), [`docs/WORKSTATION-MANUAL.md`](WORKSTATION-MANUAL.md), [`docs/ENGINE-SPEC-GUIDE.md`](ENGINE-SPEC-GUIDE.md), [`docs/ENGINE_ACADEMIC_REFERENCES.md`](ENGINE_ACADEMIC_REFERENCES.md), [`docs/ROADMAP.md`](ROADMAP.md), and [`site/index.html`](../site/index.html).
- Rewrote [Tutorial 25a — `#54 LYRIC-VOX`](tutorials/25a_lyric_vox_hnm6f_singing.md) for the `72`-harmonic Fant-LF/parallel-5F architecture.
- Added [Tutorial 32a — Engine-Aware `XYZ 3D` & `Z:BAR`](tutorials/32a_xyz_3d_engine_aware_and_zbar.md), [Tutorial 32b — `MORPH` / `SPICE` / `DICE` Ribbon & Smart `MUTATE`](tutorials/32b_ribbon_morph_spice_dice_and_mutate.md), and [Tutorial 32c — Customizable OLED Side Rails & Bluetooth Live Setup](tutorials/32c_oled_side_rails_and_bluetooth_live_setup.md).

## 4. Verification Matrix (`v5.46`)
| Gate / Platform | Result |
| --- | --- |
| `tools/audit_static_invariants.py` | **11/11 PASS** (incl. Check 11 anti-hijack) |
| `tools/check_versions.py --target all` | **4/4 OK** (`v5.46` / `5.4.7`, `code = 68`) |
| `run_qa.py --profile audit` | **6/6 PASS** |
| `run_qa.py --profile quick` | **11/11 PASS** (`fl_simd` SSE2+scalar, NEON Cortex-A76, `p5_noclick`) |
| `run_qa.py --profile sbc` | **6/6 PASS** (`platform/` CTest `1/1`) |
| `run_qa.py --profile speech` (`S1..S10`) | **3/3 PASS** (`mo_bad=0`, `total_failures=0`) |
| `run_qa.py --profile vocal` (`V1..V7`) | **3/3 PASS** (`14/14` gates, `total_failures=0`) |
| `run_qa.py --profile clarity` | **1/1 PASS** (`tested=73 flagged=0 strict=0`) |
| `master_qc --strict` (`3,540` presets) | **PASS** (`hot_pre=0`, `quiet_lu=0`, `hot_lu=0`, `s_sat=0`, `chord_sat=0`, `spec_bad=0`, `drywet_bad=0`, `dc_bad=0`, `nan=0`, `clip=0`) |
| `diff_engine_audio_qa.py` vs `v5.45` | **0 / 73 engines flagged** (`71/73` bit-identical `+0.00 dB`) |
| DAW Release (`VST3`/`CLAP`/`LV2`) | **CTest 4/4 PASS** |
| WebAssembly `/demo/` (`felucca.wasm`) | **PASS** (`7,150,602 B`, `emu_test.mjs: all ok` incl. `MUTATE`/`UNDO`) |

## 5. Included Release Assets
- `FrankenLucca-Unleashed-v5.46-native-daw-bundle.zip` (`VST3`, `CLAP`, `LV2`, POSIX MC SDK & ARM64 SBC CMake preset)
- `felucca_unleashed-surge_data_pack.zip`, `felucca_unleashed-surge_full_expansion_pack.zip`, `felucca_unleashed-soundfont_pack.zip`
- `demo_sine.wasm` + `SHA256SUMS.txt`

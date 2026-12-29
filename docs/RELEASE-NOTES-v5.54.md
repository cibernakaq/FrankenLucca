# FrankenLucca Unleashed `v5.54` — Release Notes

**Paired Host:** FrankenLucca Studio `5.5.8` (`versionCode = 79`)

## Highlights (6-Wave Stabilization, Bug-Hunting & Polish Release)

- **Wave 1 — Compiler Hygiene & UB Cleanup:**
  - Resolved all dangerous Clang warnings across `firmware/src/` and `firmware/bsp/`: 3× `-Wshift-negative-value` UB (`mod.c`, `duell_perf.c`, `ul_smat.c`), 4× `-Wtautological-constant-out-of-range-compare` (`editor.c`), 7× `-Wint-to-pointer-cast` (`fm1_xip.h`, `fm1_usb.h`), `-Wlogical-op-parentheses` (`ul_midi_file.c`), `-Wmacro-redefined` (`params.c`), 5× `-Wcomment` nested comments, and unused variable cleanup (`eng_attractor.c`, `eng_tzfm_lpg.c`, `editor_crv.c`, `ts_ui.c`, `ul_v230_ui_panels.h`, `ui_graph.c`, `ui_draw.c`).
- **Wave 2 — Preset Clarity & Near-Duplicate Elimination:**
  - Tamed resonant/overdrive peaks on `POLY-600` (`VIDEOGAMES`, `HARMONIC SWEEP`, `SONAR PING`), `FAUNA` (`RATTLESNAKE`), `WGUIDE` (`SHONA MBIRA`, `GAMELAN GENDER`), and `SURGE` (`DELAY POPS`).
  - Eliminated near-duplicate preset pairs across `POLY-600`, `SURGE`, and `DRUM`, and added `[NDUP]` diagnostic printing to `tests/test_preset_diversity_matrix.c`.
- **Wave 3 — Exhaustive FX / `SMAT 40` / `SSS` / `MUTATE → RST` / True-Peak QA (`tests/test_v554_fx_smat_sss_stability.c`):**
  - New automated suite hot-swapping all `61` active insert FX (`1..61`, incl. `#60 IT_DISPR`, `#61 IT_DYNEQ`, `IT_SPFRZ`, `IT_HTUNE`, `IT_CONVL` `UPOLS`, `IT_NWDF`, `IT_SHFDN`) across `INS 1..3` under polyphonic audio + `SMAT 40` slamming, sweeping `SSS` + `MUTATE → RST` across all `97` engines (`bad_rst=0`, `sss_stuck=0`), and validating ITU-R BS.1770-4 4× FIR True-Peak bounds (`11 PASS, 0 FAIL`).
- **Wave 4 — Exhaustive `.f12` & Sequencer Integrity QA (`tests/test_v554_f12_seq_integrity.c`):**
  - New automated suite verifying `.f12` TLV round-trip across `#60 DISPR`/`#61 DYNEQ` (`INS 1..3`), `FLVK`, `IRCV`, `WSH8`/`WSVT`, `ADD5`, `SMX4`, `TUBR`, `DLVA`, `SPAT`, `FEM3`, `1024`-step chords/ratchets (`0/255/256/512/1023`), `ARPS`/`ARPP`, and `AUTO`, plus `CLEAN ALL`, `ARP → STEP` (`OVERWRITE`/`APPEND`/Undo), `PHRASES` preview stop, `FL-AUTO` VM compile/tick/dequeue, and `PANIC`/`CC 123` (`22 PASS, 0 FAIL`).
- **Wave 5 — Targeted DSP/CPU Optimizations:**
  - `eng_tapetron.c`: replaced per-sample `fm_expf(-note_t / tau)` evaluations in `tt_eval_strip_sample` with exact block-hoisted exponential decay multipliers.
  - `eng_chebyshev.c`: 4-sample control decimation for smoother + `fm_tanhf`/`fm_exp2f`/`fm_powf` + Chebyshev weight interpolation.
  - `eng_pulsar.c`: replaced `1.0f / fm_powf(eff_span, 0.50f)` with `fm_rsqrtf(eff_span)` and `fm_cosf` window edges with `fm_sin_turns`.
  - `eng_iter_mod.c`: replaced `fm_cosf` with `fm_sin_turns` and added a mono fast-path skipping duplicate right-channel `itm_sample`/ADAA2 when `spread <= 1e-4f`.
- **Wave 6 — Native C++ DAW GUI Parity:**
  - Upgraded the shared DAW left-rail knobs `0..3` (`Win32 Direct2D` & `Linux X11/Cairo`) from `MASTER / SELECT / PRESETS / ALGO` to the **`Live Performance Quad`** (`MASTER · BPM · CUTOFF · RESO`) wired through `ED_CRV op 112 sub 15` (`PREF_BPM_LOCK` aware), and added live `#60 DISPR`, `#61 DYNEQ` (GR dB), and `TP4x` dBTP badges in the `FX` tab.

## Verification

- `check_versions.py --target all`, `run_qa.py --profile audit` (`14/14` incl. both new `v5.54` suites), `quick`, `sbc`, `dsp` (`master_qc --strict`), `diff_engine_audio_qa.py`, `clarity`, `diversity`, `bench`, native DAW Release (`CTest 4/4`), and Wasm `/demo/` (`emu: all ok`).

# FrankenLucca Unleashed `v5.43` — Cumulative Flagship Release Notes

**Paired Release:** `FrankenLucca-Unleashed v5.43` (`cibernakaq/FrankenLucca`) · Paired Host: `FrankenLucca Studio 5.4.3` (`versionCode = 64`, `cibernakaq/FrankenLucca-Studio`)

This cumulative milestone rolls up everything engineered and verified from `v5.40` through `v5.43` atop the `v5.39` 73-engine / 3,473-preset workstation: **native Core `GR_PATS` 50/50 split `PREVIEW`**, **Full Linear MIDI Player with direct `IMPORT -> STEP`**, **zero-hijack `LAYER_REC`/`LAYER_SEQ`**, **`PAUSE→PLAY` resume & `HOME` live telemetry**, **DSP clarity & anti-click polish (`#58 FRODHES`, `#48 POLY-600`, `#72 WIND-BOW`, `#18 CS-POLY`)**, **`P_APROB=127` arp drop fix**, **4-group `FAM_SEQ` contiguity (`28` pages)**, **`PATTERN` header overlap fix**, and the **`--profile clarity` QA gate**.

## Highlights (`v5.40` → `v5.43`)

### Sequencer, Pattern Phrases & Full Linear MIDI Player
- **True `PAUSE→PLAY` Resume & Live `HOME` Telemetry (`v5.40`):** Pausing and resuming the step sequencer now preserves the exact playhead position cleanly with distinct playhead vs edit-cursor hierarchy and live `HOME` playback step telemetry (`SQ14`, `ST X/32`).
- **Native Core `GR_PATS` 50/50 Split `PREVIEW` (`v5.41`):** Non-destructive audition of all **`72` Pattern Phrases across `8` genres** moved directly into the portable Core C `800×600` UI (`AUTO: OFF` default, `2×5` genre chips, mini step grid, `PREV` knob, `PREVIEW` / `AUTO: OFF` / `LOAD -> T1`, `SQ15`/`SQ16`).
- **Full Linear MIDI Player (`v5.41`):** Adds `PLAY/PAUSE/STOP`, `ALL`, **`SOLO: EXCL` default / `MULTI` toggle**, `MUTE_ALL`, `op 92 sub 10`, and HD `MIDI LIB` / `MIDI MIX` / `MIDI>SEQ` pages (`ML1`).
- **Direct `MIDI → STEP` Import (`v5.42`):** Adds `IMPORT -> STEP` (`->STEP ALL` GM Bus → `T1..T8` auto-map, `->STEP ACT` active solo track, `SEL->TSEL`), `UNDO_PAT` snapshot safety, existing `T1..T8` engine/preset preservation, and optional `mode` byte on `op 92 sub 26` (`ML2`).
- **100% Zero-Hijack `LAYER_REC` & `LAYER_SEQ` (`v5.41`):** Eliminates redundant keyboard LED hijacking and `kb_mask` overrides when holding `REC` or `SEQ` (`REC1a..REC1d`).
- **Real `P_APROB=127` Drop Bug Fix & `FAM_SEQ` 4-Group Contiguity (`v5.43`):** Fixes a legacy bug in `seq.c:655` and `ul_seq_arp.c:422` where 100% arp probability (`P_APROB == 127`) dropped ~1/128 notes when `(rng() & 127u) == 127u`. Updates `ul_seq_group()` so `PATTERN` (`GR_NONE`) and `PHRASES` (`GR_PATS`) sit cleanly inside `G1:STEP`, yielding **28 strictly contiguous `FAM_SEQ` pages** (`12 G1:STEP`, `9 G2:TESSERA`, `4 G3:GEN LAB`, `3 G9:MIDI`). Also eliminates the right-pane header collision on `SEQ > PATTERN` (`ui_graph.c:7579`).

### DSP Clarity, Anti-Click Polish & Academic Conformance
- **`#58 FRODHES` (`v5.41`):** Eliminates preset-switch clicks (`TRM DP 62->0` & same-model switches, `FR1`) and removes double-saturation drive distortion with surgical quarter-dB trims (`preset_trim_lut.h` indices `2091..2122` + `INIT`), raising mean loudness cleanly to `-17.80 LUFS` (`SAT%=0.000%`).
- **`#48 POLY-600` (`v5.43`):** Adds physically motivated CEM3320 HF slew-rate / parasitic feedback damping above `cut > (102 << 8)` (including inside audio-rate cutoff modulation) to eliminate `18 kHz` rail-to-rail self-oscillation scream (`101 GLIGLI CLAVINET` `dNYQ = -0.6965`, `248 CLOCK TICK` `dNYQ = -0.6731`, `219 HARMONIC SWEEP` `dNYQ = -0.2869`, `167 BEYOND JUPITER` `dNYQ = -0.1420`, `90 NOISE SCREAM` `dNYQ = -0.1233`) with surgical trims on indices `100`, `166`, and `218`.
- **`#72 WIND-BOW` (`v5.43`):** Adds FS-invariant 1-pole viscothermal reed bore HF loss (`5.2–9.4 kHz`) in `WB_MOD_REED`, taming Nyquist glare on `TOKYO ALTO SAX`, `TARKA SONIDO RAJADO`, and `BASS CLARINET`.
- **`#18 CS-POLY` (`v5.43`):** Refines `CS BELL` (`LPF 92→76`, `RING 92→68`) reducing centroid glare (`-10.9%`).
- **New `--profile clarity` QA Gate (`v5.42`–`v5.43`):** Adds `tests/test_engine_clarity_distortion_qa.c` (per-engine `C6` SFDR aliasing, `nyq_c6 >= 14 kHz` energy ratio, open-filter rolloff/tilt, `C4` THD-proxy, `C4+E4` IMD, calibrated `TONAL` vs `MODAL_COMP` profiles) + `tools/audit_audio_clarity.py`.
- **Academic References Updated:** [`docs/ENGINE_ACADEMIC_REFERENCES.md`](ENGINE_ACADEMIC_REFERENCES.md) updated for `#72 WIND-BOW`, `#48 POLY-600`, and `#18 CS-POLY`.

## Verification (`v5.43`)
- `python tools/run_qa.py --profile audit`: **6/6 PASS** (`audit_static_invariants` 10/10, `test_all_fx_qa`, `test_parallel_perf_qa` 4.7%–12.1% RT, `test_stress_bench_unit` 29.1% peak 32v, `test_sequencer_exhaustive_qa` incl. `SQ14..SQ16`/`ML1`/`ML2`/`FR1`, `test_fx_env_lfo_arp_exhaustive_qa`).
- `test_seq_all3_groups_exhaustive`: **72/72 PASS** (incl. `ARP RND`, `SEQARP empty STEP`, `FAM_SEQ` 28-page 4-group contiguity, `REC1a..REC1d`).
- `python tools/run_qa.py --profile sbc`: **6/6 PASS** (zero header leaks, 176 NEON `.4s` ops, `platform_ctest` 1/1, `check_versions` OK).
- `test_audio_quality_master_qc --strict`: **PASS** (`presets=3540`, `global_lufs=[-34.40..-14.37]`, `max_pre_pk=0.6215`, `hot_pre=0`, `quiet_lu=0`, `hot_lu=0`, `s_sat=0`, `chord_sat=0`, `spec_bad=0`, `drywet_bad=0`, `dc_bad=0`, `nan=0`, `clip=0`).
- `diff_engine_audio_qa.py` vs `v5.42` baseline: **69/73 engines 100.0% bit-identical**, intentional improvements on `#58 FRODHES`, `#48 POLY-600`, `#72 WIND-BOW`, and `#18 CS-POLY` with `SAT%=0.000%`.
- `python tools/run_qa.py --profile clarity`: **PASS** (`tested=73 flagged=0 strict=0`).
- `python tools/run_qa.py --profile diversity`: **73/73 PASS** (`low_div=0`).
- Native DAW Release (`VST3`/`CLAP`/`LV2`): **4/4 CTest PASS** · `FrankenLucca-Unleashed-v5.43-native-daw-bundle.zip` (`15,021,466` B).
- WebAssembly `/demo/`: `felucca.wasm` (`7,111,210` B, `17.8% RT`, `emu: all ok`).

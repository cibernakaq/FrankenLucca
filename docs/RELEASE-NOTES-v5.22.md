# FrankenLucca Unleashed `v5.22` — Patch Release Notes

**Paired Release:** `FrankenLucca-Unleashed v5.22` (`cibernakaq/FrankenLucca`) · Paired Host: `FrankenLucca Studio 5.2.2` (`versionCode = 43`, `cibernakaq/FrankenLucca-Studio`)

## Patch Fixes (`v5.22`)

- **De-Clicked Envelopes & Shortened Pad Tails (`#32 P5`):**
  - Added an exponential/SSM attack-step de-click cap in `p5s_env_tick()` (`~4.5 ms` amp / `~3.3 ms` filter floor) fixing onset clicks on crisp presets such as `P5 MARIMBA`, eliminated end-of-release cutoff snaps via smooth linear tail taper (`P5S_ENV_FADE_START/STEP`) + `p5s_done()` `amp_prev <= 0.0f` check + pre-VCA `P5S_COUPLE` bypass of post-VCA `voice_dc_clamp_block`, and tightened over-long pad releases (`SLOW SWEEP` `0.53 s`, `NOISE BREEZE` `0.57 s`, `P5 STRINGS` / `DARK CINEMA` / `DRIFT DRONE` ~`1.0 s`).
- **8-Track MIDI Release & External Octave Parity (`midi_control.c`):**
  - Widened `midi_sel_on[16][128]` from `uint8_t` to `uint16_t` under `FELUCCA_UNLEASHED` so tracks `T1..T8` and sustain-pedal holds track cleanly without bitmask truncation, paired with uniform `0..127` external MIDI routing in FrankenLucca Studio `5.2.2` eliminating `+1 octave` jumps across keybed boundaries during polyphonic passages.

## Verification (`v5.22`)

- `tests/test_p5_noclick_release`: **56/56 presets pass (`fails=0`)**, including rapid retriggers (`P16`, `P19`, `P20`) and descending F3-crossing 6-note chord (`6/6`).
- `test_audio_quality_master_qc --strict`: `3,260` slots across `72` engines (`0` single-note/chord saturation, `0` NaN, `0` clip, `#32 P5` `OK`).
- `test_all64_rms_audit`, `test_all_engines_melody_poly_audit`, `test_all69_preset_distinctness`, `test_all69_noclick_poly_seq`, and `test_multicore_voice_safety`: **0 failures**.
- Native DAW bundle (`VST3`/`CLAP`/`LV2`) `4/4` CTests and WebAssembly `/demo/` (`emu: all ok`) verified cleanly.

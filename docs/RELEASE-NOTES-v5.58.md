# FrankenLucca Unleashed `v5.58` Release Notes

**Release Pairing:** `FrankenLucca Unleashed v5.58` + `FrankenLucca Studio 5.5.12` (`versionCode = 83`).

## Highlights
- **Master Sequencer Verification Battery (`--profile seq-full`, 9/9 Checks):**
  - Added [`tests/test_seq_master_battery_qa.c`](../tests/test_seq_master_battery_qa.c) covering **7 end-to-end blocks (`29/29 PASS`)**:
    - **Block A:** All `40` `GEN LAB PRO` engines (`0..39`) with real audio-ISR `events_block()` + `mix_block()` PCM audio (`rms > 1e-4`, `nan == 0`, `clip == 0`, `hung == 0`) + `AUTO-S` dirty tracking.
    - **Block B:** All `15` `TESSERA ARCHITECT` styles × `4` meter modes (`60` pieces) with real multi-track PCM, double `ts_generate_swap()` round-trip, and HSMM/SPEAC/ITPRA `auto_fill` over 16 bars.
    - **Block C:** All `32` live `CORDS` (banks `0..15` & `16..31`), `TIDE` RK4 / `SWARM` φ, and `BUS A/B` lag routing.
    - **Block D:** `STEP/SKIFF` 1024-step (`0/255/512/1023`, gate `TIE` override, `FS2002` swing monotonicity, `CLEAN ALL`), all `29` active `ARP` modes (`AM_UP..AM_NEUCLID`) with real triad PCM via `arp_add()`/`arp_remove()`, and `LINEAR MIDI` Type-0 SMF load/play/pause/stop.
    - **Block E:** `.f12` `TSV2` + `GLAB` (`GLB1`) bit-exact round-trip plus synthesized legacy pre-`v5.57` unversioned `TESS` chunk load compatibility (zeroed Architect tail).
    - **Block F:** Deterministic fuzzing (`160+` edge/malformed inputs) across `FL-CODE` and `FL-PAT v2` parsers.
    - **Block G:** `800×600` / half-pane HD LCD rendering + knob/touch simulation across all 13 sequencer / `DX7` / `GEN EDIT` pages.
  - Registered `test_seq_master_battery_qa` inside `--profile audit`, `--profile quick` (enabling automatic execution in GitHub Actions CI), and the new dedicated `--profile seq-full` (`9/9 PASS`).
- **`P7` Symbolic Groove TFLite Pack Validator:** Added [`tests/test_p7_symbolic_groove_pack.py`](../tests/test_p7_symbolic_groove_pack.py) verifying `manifest.json`, SHA-256, `TFL3` header, GPU-safe op codes (`FULLY_CONNECTED`), tensor shapes `[1,24] -> [1,32]`, and zero `NaN`/`Inf` weights.
- **Clarity Overdrive Polish (4 Presets, `OVERDRIVE_UNINTENDED: 4 → 1`):** Surgically refined peak/drive/tone settings on `#48 POLY-600 #9 VIDEOGAMES` (`-16.20 LUFS`), `#48 POLY-600 #237 SONAR PING` (`-16.45 LUFS`, `Δnyq -0.150`), `#62 FAUNA #75 RATTLESNAKE`, and `#72 WIND-BOW #40 TOKYO ALTO SAX` (`-15.40 LUFS`, `sat=0.0%`, `Δnyq -0.119`, `Δcent -25.2%`, single borderline acoustic flag at `crest=2.99 dB`). Full `--profile dsp` `28/28 PASS`, `diff_engine_audio_qa` `0/73` flagged, `clarity` `73/73` (`flagged=0`), `diversity` `73/73` (`low_div=0`).
- **Documentation & Roadmap Sync:** Updated `docs/ROADMAP.md` (`v5.56`–`v5.58`) and bottom `README.md` status/target sections.

# FrankenLucca Unleashed `v5.53` — Release Notes

**Paired Host:** FrankenLucca Studio `5.5.4` (`versionCode = 75`)

## Highlights

- **Live Performance Quad Protocol (`ED_CRV op 112 sub 15`, `PERF_QUAD`):**
  - Replaces the legacy FM-1 `SELECT` / `PRESETS` / `ALGORITHM` faceplate knobs in **FrankenLucca Studio** with real-time **`BPM`**, **`CUTOFF`** (`P_CUT`), and **`RESO`** (`P_RES`) controls alongside **`MASTER`**.
  - Dedicated sub-opcode avoids `MENU > SELECT` mode conflicts and supports:
    - `act=0`: query active track `BPM` (`40..240`, 14-bit), `P_CUT`, `P_RES`, live modulation deltas (`ed_crv_v090_mod_delta`), and `PREF_BPM_LOCK`.
    - `act=1`: relative `BPM` delta respecting `PREF_BPM_LOCK` (`ok=0` + `"BPM LOCKED"` message when locked).
    - `act=2`: relative `P_CUT` delta (`0..127` clamped per track).
    - `act=3`: relative `P_RES` delta (`0..127` clamped per track).
  - All physical hardware encoder handlers (`EN_SELECT`, `EN_PRESET`, `EN_ALGO`) and external MIDI CC mappings remain 100% unchanged.

## Verification

- `audit_static_invariants.py`, `test_v549_flagship_qa` (section 8 covering `op 112 sub 15` query, BPM lock, track isolation, and VA `P_CUT` audio sweep), `quick`, `sbc`, `dsp`, Native DAW Release (`CTest 4/4`), and Wasm `/demo/` (`emu: all ok`).
- Zero unintended audio drift vs `v5.52` (`diff_engine_audio_qa.py`: `0 / 73` engines flagged).

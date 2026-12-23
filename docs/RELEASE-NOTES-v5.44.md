# FrankenLucca Unleashed v5.44 — MIDI LIB & Linear MIDI Patch

Patch release fixing `/data/midi/` discovery, long filename handling, and `LOAD & PLAY` auto-start in the native `SEQ › MIDI LIB` pages (`26/28..28/28`).

## What's Fixed
- **Automatic `/data/midi/` Scanning (`fs1_ul.c`, `ul_midi_lib.c`):**
  - Added Phase 7 to `fs1_sync_tick()` to scan `FS1_KIND_MIDI` automatically on boot/refresh.
  - Added lazy `fs1_start_list(FS1_KIND_MIDI)` trigger inside `ul_mlib_sync_from_fs1()` and immediate UI refresh (`ui.force = 1`) on list completion.
  - Added `"SCANNING /data/midi/..."` indicator while directory listing is in progress.
- **Long `.mid` Filename Support (`fs1_ul.c`, `ul_midi_lib.h`):**
  - Raised `FS1_NAME_LEN` to `64` on non-`__PI32V2__` targets (preserving `24` on embedded PI32V2), `job_path` to `96`, and `UL_MLIB_NAME_LEN` to `64`.
  - Filtered directory entries strictly to `.mid` / `.midi` (case-insensitive), ignoring metadata files (`_lists.flm`, `*.fmr`).
- **`LOAD & PLAY` & Host Tick Binding (`ul_midi_lib.c`, `fs1_ul.c`):**
  - Fixed `ul_mlib_load_selected()` to treat `fs1_start_read() > 0` (async request ID) as success instead of `== 0`, restoring `LOAD & PLAY` auto-playback.
  - Called `ul_lmid_host_ensure_bound()` before `fs1` MIDI reads and loads so `fx_lmid_tick_fn` is always bound even before any `op 92` SysEx frame.
  - Extracted basename in `fs1_on_read_done()` before `ul_mlib_add_song(base)` to prevent duplicate `/data/midi/...` list entries.

## Verification
- `python tools/audit_static_invariants.py`: **PASS (10/10)**
- `tests/test_midi_lib_qa.c`: **5/5 PASS** (including new `L5_LONG_NAME_FILTER_AND_BIND` regression test)
- Paired with **FrankenLucca Studio `5.4.5` (`versionCode = 66`)** and live-verified on `OPD2514`.

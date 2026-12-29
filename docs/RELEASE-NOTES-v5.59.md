# FrankenLucca Unleashed `v5.59` Release Notes

**Release Pairing:** `FrankenLucca Unleashed v5.59` + `FrankenLucca Studio 5.5.13` (`versionCode = 84`).

## Highlights
- **Final Clarity Overdrive Polish (`OVERDRIVE_UNINTENDED: 1 → 0`):**
  - `#72 WIND-BOW #40 TOKYO ALTO SAX` (`eng_wind_bow.c`): tuned `TONE 56→34`, `BODY 84→76`, `TURB 36→22` while keeping `PRESS=86` above reed threshold → `LUFS = -16.38`, `crest = 3.52 dB`, `air = 0.097`, `sat = 0.0%` (**zero `OVERDRIVE_UNINTENDED` flags across the entire 3,471-preset scan**).
  - `#48 POLY-600 #134 BRIGHT BRASS` (`p600_bank.h`): fixed accidental `CUT=0` (`31.8 Hz` mud) to `CUT=92`, `FENV=64` → `LUFS = -14.36`, `pk = 0.458`, `sat = 0.0%`, centroid lifted **7.4×** (`31.8 → 235.4 Hz`) while keeping its original octave register.
- **Automated Headless `800×600` HD Documentation Captures (`render_manual_screens.py --build-fb800`):**
  - Extended [`tools/render_fb800.c`](../tools/render_fb800.c) with 9 populated HD screens (`fw_gen_lab_pro`, `fw_tessera_generate`, `fw_tessera_cords32`, `fw_tessera_tide_swm`, `fw_gen_edit_code`, `fw_gen_edit_grid`, `fw_flav_lock`, `fw_fm6_dx7_bank`, `fw_arp_pro`), added reusable `--build-fb800` support to [`tools/render_manual_screens.py`](../tools/render_manual_screens.py) (with `daw/include` + `libMTSClient.cpp`), and saved manifest [`tools/shots_v559_seq_hd.txt`](../tools/shots_v559_seq_hd.txt).
  - Visually verified all 9 PNGs and embedded them across Tutorials `37`, `38`, `39a`, `39b`, `39c`, `seq_03`, and `docs/MANUAL.md`.
- **`docs/ROADMAP.md` Scorecard Sync:** Updated Section 1 & Section 2 (*10-Pillar Flagship Workstation Scorecard*) from `v5.55` to **`v5.59` / `Studio 5.5.13` (`code = 84`)** reflecting all shipped `v5.56`–`v5.59` milestones.

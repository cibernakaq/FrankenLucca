# FrankenLucca Unleashed `v5.10` Release Notes

**Release date:** 2026-12-14  
**Paired host:** [FrankenLucca Studio `5.1.0`](https://github.com/cibernakaq/FrankenLucca-Studio) (`versionCode = 39`, `NATIVE MC` `float32`, `WS`-only + Geometry A `STUDIO DECK`)  
**Browser Demo:** [FrankenLucca WebAssembly Studio (`/demo/`)](https://cibernakaq.github.io/FrankenLucca/demo/)

---

## Highlights in `v5.10` — Geometry A Exact `4:3` Full-Bleed Center-LCD Studio Deck, Floating Popup Drawers & C++ DAW Parity

`v5.10` upgrades the **Studio Deck** architecture across both the **Pure Native C++ Shared DAW GUI** (`VST3`/`CLAP`/`LV2`) and **FrankenLucca Studio `5.1.0`** around a dedicated hardware-accurate Center-LCD layout:

### 1. Geometry A Center-LCD Cockpit (`4:3` Exact Zero-Sidebar Screen + SBC / DIY 1:1 Layout)
- **Interactive Live `800×600` LCD at Center-Stage:** Keeps the live Unleashed framebuffer permanently active at the center of the cockpit inside a strict **`4:3` zero-sidebar frame** (`rectDeckCenterBox = 604×454` / `rectDeckLcd = 600×450` in the C++ DAW GUI; exact `4:3` `edgeToEdge` bezel on Android) flanked by the invariant **Left-Top `FIXED CORE NAV` bay** (`MASTER`, `SELECT`, `PRESETS`, `ALGORITHM`, `PG-/PG+/PR-/PR+`), **Tab `Bank A`**, symmetrical **Right Wings (`Bank B1 / B2`)**, and a full-width **8-Encoder `E1..E8` Context / `PARAM 8` / `MACROS` Strip**.
- **Externalized LCD Utility & Quick-Recall Bar:** Moves `LCD: <page>`, `MANUAL` / `Q1..Q4` / `SAVE`, `MUTATE`, `UNDO`, and `RST` cleanly **outside** the `800×600` LCD bezel so zero interior overlays reduce framebuffer legibility.
- **Bidirectional `LCD SYNC` Auto-Navigation:** Switching Studio Deck tabs (`1·OSC`..`6·SEQ`) automatically navigates the center Unleashed LCD to the matching firmware page (`EDIT`..`SEQ`), toggleable via **`LCD SYNC / LCD FREE`**.

### 2. Pure Native C++ Shared DAW GUI (`v5.10`) Parity
- Brings full Geometry A `DECK v5.10` parity (`rectDeckCenterBox`, `LCD SYNC`, `FIXED CORE NAV`, symmetrical `354px` `Bank A / B1 / B2` wings, `E1..E8` encoder strip, and externalized `MUTATE/UNDO/RST` utility header) to `daw/gui/fl_daw_gui_shared.hpp` for Windows Direct2D/DirectWrite & Linux X11/Cairo (`daw_gui_deck.png`, `daw_gui_studio.png`).

### 3. Spacious Floating Popup Deep Studio Drawers (`90% × 86%`)
- Deep specialized editors (**`VOX PRO v2`**, **`HYPER8 v2`**, **`SEEDS`**, **`VITALIS`**, **`SURGE XT`**, **`VA / JN-80`**, **`PARAM 8`**, **`LINEAR MIDI`**, **`SCENES`**, **`DSP/AI`**, **`AUDIO→MIDI`**, and **`AI SEQ`**) open in a dedicated, full-height floating anodized popup drawer (`deck-floating-drawer`, dismissible via `✕ CLOSE` or backdrop tap) instead of squeezing into the lower half.

---

## Verification (`v5.10` / `5.1.0`)
- **All-Engine RMS & Melody/Poly Stress + Audio QC v5 Master Audit (`test_audio_quality_master_qc`):** **`69` selectable engines**, **`2,460` audited factory presets**, `global_lufs = [-31.35 .. -14.42]`, `max_pre_pk = 0.6247`, `0` single-note/chord saturations, `0` clipping, and `0` NaNs.
- **Native DAW & `UserDspWasm` CTest Suite (`ctest --test-dir build/daw`):** **`3/3` suites passing (`100%`)** — `test_daw_plugins`, `test_daw_core_mc`, and `test_userdsp_3abi`.
- **WebAssembly Studio `/demo/` (`build/emu/felucca.wasm`):** Verified **`v5.10`** (`800×600 HD`, `emu: all ok`, `0` browser console/network errors in `web_demo_ws_studio.png`).
- **Android Host (`5.1.0`, `versionCode = 39`):** `:app:testDebugUnitTest` passing + **`4/4` `UiControlsExhaustiveTest` passing (`0` failures, `0` skipped)** on physical `OPD2514` tablet with signed Release APK deployment (`NO DEBUGGABLE`).

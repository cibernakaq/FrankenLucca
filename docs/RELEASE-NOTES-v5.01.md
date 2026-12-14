# FrankenLucca Unleashed `v5.01` Release Notes

**Release date:** 2026-12-14  
**Paired host:** [FrankenLucca Studio `5.0.1`](https://github.com/cibernakaq/FrankenLucca-Studio) (`versionCode = 38`, `NATIVE MC` `float32`, `WS`-only + `DECK`)  
**Browser Demo:** [FrankenLucca WebAssembly Studio (`/demo/`)](https://cibernakaq.github.io/FrankenLucca/demo/)

---

## Highlights in `v5.01` — Clean Submodule Decoupling, Expanded `UserDspWasm` (`1V–16V` & Live Telemetry), Obsidian Controls Polish & `5.0.1` Studio Parity

`v5.01` refines and extends the `v5.00` workstation generation across repository hygiene, programmable `.wasm` DSP polyphony/telemetry, C++ DAW Studio Deck parity, and hardware cockpit visual uniformity:

### 1. Clean `firmware/engines` Submodule Decoupling (`ENG_LOFI_UL`)
- **Zero-Fork Upstream Submodule (`hugelton/Felucca-Engines`):** Moves Unleashed-specific LOFI extensions (`"PULSE LEAD"` in `UL_LOFI_PRESETS` + `ENG_LOFI_UL`) out of the upstream submodule into `firmware/src/unleashed/ul_lofi_bank.h` and wires slot `3` under `#if FELUCCA_UNLEASHED` in `firmware/src/engines.c`.
- Regenerates `data_pack/factory_catalog.json` cleanly while keeping `firmware/engines` untouched and synchronized with upstream.

### 2. Expanded `UserDspWasm` 3-ABI Polyphony, Dynamic CC Dispatch & Live Telemetry
- **`1V–16V` Configurable Polyphony (`1V | 2V | 4V | 8V | 16V`) & MPE Bend Range (`±2 / ±12 / ±24 / ±48 st`):** Replaces hardcoded MPE pitch bend (`48.0f`) with `fl_userdsp_wasm_set_mpe_bend_range` and scales voice allocation smoothly across Core, C++ DAW, and Android (`kMaxPolyVoices = 32`).
- **Dynamic MIDI CC Mapping & Rich JSON Telemetry:** Adds `fl_userdsp_wasm_set_param_cc` without requiring `.felucca_meta` metadata, and reports live `active_voices`, `mpe_bend_range`, and `param_ccs` inside `statusJson()`.
- **C++ DAW Plugin Studio Deck (`v5.01`) Parity:** Displays live `WASM · VOICES <active>/<poly>` telemetry inside the `6 · SEQ` DAW Studio Deck tab alongside updated `STUDIO DECK · v5.01` header branding (`daw_gui_studio.png`, `daw_gui_deck.png`).

### 3. Complete Obsidian Hardware Cockpit Controls Migration (Zero Material3 Sliders/Switches)
- **Unified Hardware Feel in FrankenLucca Studio `5.0.1`:** Replaces every remaining legacy Material3 `Slider` and `Switch` across `SoundLabPanel`, `SoundLabV100Panels`, `DeckMutateSeqMidiTab`, `SoundLabAiSeqPanel`, `GenLabInteractiveCard`, `AudioToMidiSheet`, and `StepPLockOverlay` with custom Obsidian `DeckSliderRow` faders and `DeckToggleSwitch` toggles (`0` Material3 sliders/switches left under `ui/faceplate/`).
- **`Sound Lab › DSP/AI` Expansion (`5.0.1`):** Adds `UserDspSafScanner` (recursive depth-2 SAF tree + `DataFolder` + local/shared `.wasm`/`.json` discovery with `8 MiB`/`512 KiB` safety bounds), `MOUNT SAF` / `RESCAN SAF`, filter chips, `RESET TRAP`, `1V–16V` poly selector, `MPE Bend` chips, and direct `CC <n>` + `LRN` MIDI Learn badges on `P1..P8`.

---

## Verification (`v5.01` / `5.0.1`)
- **All-Engine Audio Audits & Audio QC v5 Master Audit (`test_audio_quality_master_qc`):** **`69` selectable engines**, **`2,460` audited factory presets**, `global_lufs = [-31.35 .. -14.42]`, `max_pre_pk = 0.6247`, `0` single-note/chord saturations, `0` clipping, and `0` NaNs (`LOFI`: `6` presets, `0.00%` sat, `max_pre_pk = 0.5165`).
- **Native DAW & `UserDspWasm` CTest Suite (`ctest --test-dir build/daw`):** **`3/3` suites passing (`100%`)** — `test_daw_plugins`, `test_daw_core_mc`, and `test_userdsp_3abi` (extended with `active_voices`, `mpe_bend_range`, and `param_ccs` assertions).
- **Android Host (`5.0.1`, `versionCode = 38`):** Full JVM unit test suite (`:app:testDebugUnitTest`, incl. `UserDspSafScannerTest` & `WorkstationSysExTest`) passing + **`4/4` `UiControlsExhaustiveTest` end-to-end instrumentation tests passing (`0` failures)** on physical `OPD2514` tablet with signed Release APK deployment.

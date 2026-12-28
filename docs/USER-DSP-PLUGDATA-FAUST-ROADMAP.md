# Roadmap Note: Plugdata (`hvcc`) & Faust Compiled `.wasm` MIDI Host

> **Architectural Principle:** **FrankenLucca Unleashed / FrankenLucca Studio** must **never** bundle a `.pd`, `.dsp`, or C/C++ compiler on the Android/embedded host. Patch authors compile offline on PC/Web; the workstation validates, sandboxes (`wasm3`), and executes pre-compiled `.wasm` binaries with full real-time MIDI, MPE, Clock, and UI parameter integration.

---

## Current Baseline (`v2.30` / `Studio 2.3.1`)

- **Runtime Sandbox:** `UserDspWasm` (`RemoteFM1Android/native/rfmcore/UserDspWasm.cpp`) runs `.wasm` binaries inside `wasm3` with strict bounds checks, `SYNTH` / `INSERT` routing, `Bypass`, `8 ms` block trap protection, and 8 normalized parameters (`0..1`).
- **Offline Packager Helper (`tools/dsp2felucca.py`):** Compiles `.dsp` (via `faust -lang c`) or `.pd` (via `hvcc`) + Clang `--target=wasm32` to the `fl_dsp_init` / `fl_dsp_set_param` / `fl_dsp_process` ABI.
- **Current Gaps:**
  1. No MIDI/MPE/Clock event forwarding (`Note On/Off`, `Pitch Bend`, `CC`, `Channel/Poly Aftertouch`, `MPE`) reaches `wasm3` modules (`UserDspWasm::process` runs continuously on the bus).
  2. `_compile_hvcc()` and `_compile_faust()` wrappers in `tools/dsp2felucca.py` do not yet bind `fl_dsp_set_param` to Heavy `@hv_param` receivers (`hv_sendFloatToReceiver`) or Faust `UIGlue` zone pointers.
  3. Native exports produced directly by Heavy WASM (`hv_*`) or official Faust `-lang wasm` (`init`/`compute`/`setParamValue` + `env.*` math imports + JSON UI) are not auto-detected yet — only `fl_dsp_*` is accepted.
  4. Android UI (`Sound Lab › DSP/AI`) scans `filesDir/dsp/` only and lacks an SAF `.wasm` importer / `/sdcard/Documents/FrankenLuccaWorkspace/data/dsp/` scanner.

---

## Shipped Architecture (`v3.20` / `Studio 3.2.0` — All Goals Completed)

1. **Zero-Lock MIDI + MPE + Clock Bridge (`RFMEngine` -> `UserDspWasm`):**
   - **Shipped:** Lock-free SPSC ringbuffer delivers Note On/Off + Velocity, 14-bit Pitch Bend, CC `0..127`, Channel/Poly Aftertouch (`0xD0`/`0xA0`), MPE (`CC 74` Slide + RPN `00 00` Bend + `ALL | ACTIVE | CH 1..16 | MPE`), UDSP1..UDSP8 MIDI Learn targets, and fixed 1-byte `0xF8` Clock / Transport events directly before `UserDspWasm::process()`, with live `setPolyVoices(1/2/4)`.
2. **Multi-ABI Auto-Detection inside `wasm3` (`UserDspWasm.cpp`):**
   - **Shipped:** Auto-detects **Extended Felucca ABI** (`fl_dsp_*`, `fl_dsp_midi`, `fl_dsp_transport` synced in `tools/dsp2felucca.py`), **Standard Heavy (`hvcc`) WASM** (standard receivers incl. `__hv_notein`, `__hv_ctlin`, `__hv_bendin`, `__hv_touchin`, `__hv_polytouchin`, `__hv_clock`, `__hv_start`/`__hv_stop`/`__hv_continue`, `@hv_param`), and **Standard Faust (`faust -lang wasm`)** (`env.*` fast-math imports, `freq`/`gain`/`gate`, `[midi:ctrl]`, `[midi:clock]`).
3. **Android Tablet Import & Folder UX (`Sound Lab › DSP/AI`):**
   - **Shipped:** SAF `.wasm` + `.json` importer alongside `/sdcard/Documents/FrankenLuccaWorkspace/data/dsp/` scanning (legacy `felucca_unleashed/dsp/` fallback supported), `UDSP1..UDSP8` MIDI Learn, and channel/polyphony selectors.

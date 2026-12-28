# Tutorial 15 — Pre-Compiled Plugdata (`hvcc`) & Faust (`.wasm`) MIDI Instruments

Prev: [14 — `#68 MOSAIC`, `#69 ATTRACTOR`, `#70 SPECTRA`](14_mosaic_attractor_spectra_engines_guide.md) | [Manual Hub](../MANUAL.md) | Next: [16 — West Coast, Physical, Biome & LPC](16_west_coast_physical_biomes_engines_guide.md)

> **Zero On-Device Compiler:** **FrankenLucca Unleashed** and **FrankenLucca Studio** embed a unified **`UserDspWasm` (`wasm3` v0.5.0) 3-ABI runtime** across Core (`#63 USER DSP`), native DAW plugins (`VST3`/`CLAP`/`LV2` w/ Deck telemetry), and Android. Rather than compiling `.pd`, `.dsp`, or C++ patches on your tablet, you compile patches once on your PC/Web to optimized **WebAssembly (`.wasm`)**, import or SAF-scan them inside **`DECK` › `6 · SEQ` › `DSP / AI`**, and play them live inside the real-time `wasm3` sandbox with full MIDI, MPE, Velocity, Pitch Bend, Ribbon, direct `LRN`/`CC` learning, and Macro support.

---

## 1. Three Supported `.wasm` Formats (Auto-Detected)

| Source Workflow | How It Is Built Offline | Features Exposed Inside Studio |
| :--- | :--- | :--- |
| **Extended Felucca ABI (`fl_dsp_*`)** | `python tools/dsp2felucca.py patch.pd\|patch.dsp\|fx.c -o out.wasm --verify` | `.felucca_meta` custom section (no sidecar JSON needed), `fl_dsp_midi` (Note/Vel/Bend/CC/AT/MPE), `P1..P8` sliders |
| **Heavy (`hvcc`) / Plugdata WASM** | Plugdata / Heavy WASM export (`hv_*_new`, `hv_process`, `@hv_param`) | Standard Heavy MIDI receivers (`__hv_notein`, `__hv_ctlin`, `__hv_bendin`, `__hv_touchin`, `__hv_polytouchin`, `__hv_pgmin`) + `@hv_param` |
| **Official Faust (`faust -lang wasm`)** | `faust -lang wasm` / Faust IDE Export (`init`, `compute`, `setParamValue` + JSON) | Host `env.*` fast-math intrinsics, automatic `freq`/`gain`/`gate` **`1 / 2 / 4 / 8 / 16` voice** polyphony + `[midi:ctrl <cc>]` + `±2..±48 st` MPE bend range |

---

## 2. Building Efficient Modules on PC (Offline Creator Guide)

### Option A: One-File `.wasm` Packager (`tools/dsp2felucca.py`)
`tools/dsp2felucca.py` compiles `.pd` (via `hvcc`), `.dsp` (via `faust -lang c`), or `.c` using Clang `--target=wasm32 -O3 -flto -ffast-math -Wl,--strip-all` and embeds `.felucca_meta` directly inside the `.wasm`:

```bash
# Plugdata (.pd) -> single self-contained .wasm with MIDI + @hv_param
python tools/dsp2felucca.py my_door_knock.pd -o wood_knock.wasm --verify

# Faust (.dsp) -> single self-contained .wasm with freq/gain/gate + [midi:ctrl]
python tools/dsp2felucca.py my_leaf_wind.dsp -o leaf_wind.wasm --verify
```

### Option B: Native Plugdata / Faust Exports (`12` bundled `#63 USER DSP` presets `22..33`)
- **Faust IDE (`8` bundled):** Export as **Web / WASM** (`.wasm` + companion `.json`) or build with `faust -lang wasm-i` — Studio provides fast-math `env.*` / `env._*` imports directly inside `wasm3` and auto-loads `.json` sidecars.
- **Plugdata (`hvcc`, `4` bundled):** Clean-room examples ship in `RemoteFM1Android/app/src/main/assets/dsp/` (`pd_fm_bell_hvcc`, `pd_sub_acid_hvcc`, `pd_karplus_pluck_hvcc`, `pd_wind_chime_hvcc`, `.pd` + `.c` sources in `examples/plugdata/`). Avoid Pd externals or disk-streaming `[readsf~]`.

---

## 3. Importing & Playing on Your Android Tablet

1. **Direct Import & Recursive SAF Scan (`Sound Lab › DSP/AI`):** Copy compiled `.wasm` (+ optional `.json`) files anywhere on your tablet and pick with **`IMPORT .WASM`**, or tap **`MOUNT SAF`** / **`RESCAN SAF`** (`UserDspSafScanner`, recursive depth-2 scan) + **`ALL | FAUST | PLUGDATA | C-DSP | USER`** filter chips.
2. **Shared Folder Auto-Scan:** You can also drop `.wasm` files into `/sdcard/Documents/FrankenLuccaWorkspace/data/dsp/` (legacy `felucca_unleashed/dsp/` fallback supported) so they appear automatically in the User DSP picker.
3. **Choose Mode, MIDI Routing, Polyphony & Direct `LRN` / `CC`:**
   - **`SYNTH`** runs the `.wasm` as an expressive MIDI synthesizer/foley generator alongside internal tracks.
   - **`INSERT`** routes the active workstation audio bus through your `.wasm` effect (`Dry/Wet` adjustable `0..100%`).
   - **Channel Filter (`ALL` / `ACTIVE` / `CH 1` / `MPE`)**, **Polyphony (`1V | 2V | 4V | 8V | 16V`)**, and **MPE Bend (`±2 | ±12 | ±24 | ±48`)** adapt voice allocation and pitch-bend scaling in real time; tap **`CC <n>`** or **`LRN`** right beside **`P1..P8`** to bind hardware knobs immediately.
4. **Included Procedural Starter Bank (`12` Embedded Faust/PlugData WASM Instruments (`#63 USER DSP` presets `22..33`) + `RESET TRAP`):** Explore `Wood Knock`, `Leaf Wind`, `Glass Shatter`, `Exhausted Panting`, `Dog Whimper`, `Chalkboard Nails`, `Creaking Door`, `Thunder & Lightning`, `Rooster Crow`, `Child Giggle`, `Tin Roof Rain`, and `Bubbling Stream` right out of the box using your MIDI keyboard, `4×4 Pads`, `RibbonStrip`, or the `TRIG` audition button.

---

## 4. Real-Time Safety Guarantees

Every `.wasm` block runs inside `UserDspWasm` (`wasm3`) with:
- Isolated linear memory bounds checks before and after `compute` / `process`,
- **3-stage audio safety** (`NaN/Inf` purge, `tanh` soft clipping, and `5 Hz` DC blocker), and
- **8 ms per-block watchdog trap**: runaway infinite loops trip `Auto-Bypass` instead of hanging Oboe/ADPF audio.

# Faust, PlugData / Heavy & `wasm3` Sandbox Workflow

> **Prev:** [27d — `SYNTH-DSL` Live Coding](27d_algorithmic_dsl_synth_dsl_live_coding.md) | **Hub:** [MANUAL.md](../MANUAL.md) | **Next →** [MANUAL.md](../MANUAL.md)

FrankenLucca gives sound designers **three progressive tiers** of custom DSP authoring—all inside the portable C11/C++17 core, zero cloud required:

| Tier | Language / Tool | Ideal For | Setup Time |
| :--- | :--- | :--- | :--- |
| **1. `FL-SCRIPT`** | Declarative patch DSL | Scripting all `73` built-in engines, `SMAT`, and `57` FX | Instant (on-tablet) |
| **2. `SYNTH-DSL`** | Glicol / Faust-mini `>>` pipes | Quick live-coded oscillators, wavefolders, and comb plucks | Instant (on-tablet) |
| **3. `UserDspWasm`** | **Faust `-lang wasm`**, **Heavy (`hvcc`)**, or raw C **`fl_dsp_*`** | Full custom stereo DSP modules, physical models, and Pd patches | Build once → import `.wasm` |

## Choosing Between `SYNTH-DSL` and `UserDspWasm`

- Stay in **`SYNTH-DSL`** when your idea fits in `≤ 64` bytecode ops and `≤ 8` stateful nodes (filters/oscillators/combs). You get instant hot-reload right on your tablet.
- Move to **`UserDspWasm`** (`wasm3` v0.5.0 interpreter) when you need arbitrary loops, large delay buffers, FFTs, or an existing **Faust** or **Pure Data / PlugData** patch.

## The `3` Supported `.wasm` ABIs

`#63 USER DSP` auto-detects which ABI a loaded `.wasm` module exports:

1. **`fl_dsp_*` (Native C/Rust ABI)**
   - Exports `fl_dsp_init(float sr)`, `fl_dsp_note_on(int note, float vel)`, `fl_dsp_set_param(int idx, float val)`, and `fl_dsp_process(float *outL, float *outR, int frames)`.
2. **Faust (`-lang wasm`)**
   - Compile with `faust -lang wasm -a minimal.js my_synth.dsp -o my_synth.wasm` (or the Faust Web IDE).
   - Map `hslider` / `vslider` controls to FrankenLucca's macro knobs `P_E1..P_E7`.
3. **Heavy / PlugData (`hvcc`)**
   - Patch visually in **PlugData**, export via Heavy (`hvcc`) to C/Wasm, and load the resulting `.wasm` binary.

## Importing a Custom `.wasm` Module on Android

1. Place your compiled `.wasm` file (and optional matching `.json` sidecar) anywhere accessible by Android Storage Access Framework (for example `/sdcard/Documents/FrankenLuccaWorkspace/data/dsp/`).
2. Open **`Sound Lab › DSP/AI`** in FrankenLucca Studio — `#63 USER DSP · WASM SANDBOX` shows filter pills **`ALL | FAUST | PLUGDATA | C-DSP | USER`**.
3. Built-in assets include **`8` Faust `-lang wasm-i`**, **`4` clean-room PlugData (`hvcc` ABI)** (`pd_fm_bell_hvcc`, `pd_sub_acid_hvcc`, `pd_karplus_pluck_hvcc`, `pd_wind_chime_hvcc` — `.pd` + `.c` sources in `examples/plugdata/`), and **`13` Procedural C-DSP** modules; companion `.json` sidecars load automatically.
4. Select **`#63 USER DSP`** on any track (`T1..T8`), route MIDI/MPE/Mod Wheel, and layer it with **`FL-SCRIPT`** FX (`fx1 SHFDN`, `fx2 NWDF model=TAPE`).

## Combining All Three Tiers in One Performance

A signature FrankenLucca workflow chains **every layer together**:

```text
// Wrap a custom SYNTH-DSL or UserDspWasm voice with FL-SCRIPT modulation & FX
patch "HYBRID SCRIPT LAB" {
  engine USER_DSP
  e0 = 8            // UDSP_SCRIPT = 8 (switch to WASM slot if using .wasm)
  e1 = 42; e2 = 68; e3 = 54; e4 = 70
  env attack=12ms decay=360ms sustain=62% release=520ms
  smat MODW -> E2 +45%
  smat AT -> E4 +38%
  fx1 914FB a=52 b=64 c=58 mix=26%
  fx2 SHFDN a=48 b=60 c=74 mix=36%
  fx3 NWDF model=TAPE b=52 c=62 mix=28%
}
```

> **Tip:** Save both your `.txt` (`FL-SCRIPT` / `SYNTH-DSL`) recipes and `.wasm` binaries inside your project backup folder so your custom instruments travel across Android tablets, Linux ARM64 SBCs, and desktop DAW plugins (`VST3`/`CLAP`/`LV2`) identically.

> **Prev:** [27d — `SYNTH-DSL` Live Coding](27d_algorithmic_dsl_synth_dsl_live_coding.md) | **Hub:** [MANUAL.md](../MANUAL.md) | **Next →** [MANUAL.md](../MANUAL.md)

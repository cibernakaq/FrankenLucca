# `SYNTH-DSL` — Live-Coding Float32 DSP Graphs

> **Prev:** [27c — `FL-SCRIPT` Across All `73` Engines](27c_algorithmic_dsl_fl_script_73_engines.md) | **Hub:** [MANUAL.md](../MANUAL.md) | **Next →** [27e — Faust, PlugData & `wasm3` Workflow](27e_algorithmic_dsl_faust_plugdata_workflow.md)

**`SYNTH-DSL`** is FrankenLucca's built-in **Glicol / Faust-mini** live-coding language. Unlike `FL-SCRIPT` (which configures existing engines), `SYNTH-DSL` compiles **pipe expressions (`>>`)** into compact, zero-heap **`float32` bytecode** and executes them **polyphonically (`8` voices/track)** inside **`#63 USER DSP`** (algorithm **`UDSP_SCRIPT = 8`**, `"SCRIPT"`).

Open **`DECK → DRAWERS ↗ → SCRIPT`**, switch the toggle to **`SYNTH-DSL`**, edit an expression, and tap **`COMPILE & PLAY`**.

## Hard Real-Time Architecture

- **Zero heap, zero locks:** Programs live in fixed static BSS buffers (`UL_SDSL_MAX_OPS = 64`, `UL_SDSL_MAX_CONST = 32`, `UL_SDSL_MAX_STATE = 8` stateful nodes, `UL_SDSL_MAX_SRC = 512` chars).
- **Safe swapping:** Compiling parses into a stack bytecode struct first; the live track program is only swapped if syntax and limits pass with zero errors.
- **No audio dropouts:** Every voice owns its own phase accumulators, SVF states, and `4 × 128`-sample comb delay lines (`ul_sdsl_vstate_t`).

## The Pipe Operator (`>>`)

The pipe operator feeds the signal on the left as the **first implicit input** of the processor on the right:

```text
saw(f0) * 0.65 + tri(f0 * 0.5) * 0.35
  >> fold(1.0 + p1 * 3.5)
  >> lpf(220 + env * 3600 * (0.2 + p2), 0.25 + p3 * 0.6)
  >> tanh(1.1 + p4 * 1.8) * env * vel
```

Standard precedence applies: parentheses `( )`, unary minus `-x`, `*` and `/`, `+` and `-`, then `>>` pipes.

## Complete Node Reference

### Generators (Oscillators & Noise)
| Call | Output |
| :--- | :--- |
| `sin(f)` | Pure sine wave at `f` Hz |
| `saw(f)` | PolyBLEP-style anti-aliased sawtooth at `f` Hz |
| `tri(f)` | Triangle wave at `f` Hz |
| `sqr(f)` | Square wave at `f` Hz |
| `pulse(f, pw)` | Variable-width pulse (`pw` in `0.05..0.95`) |
| `noise()` | Deterministic white noise generator |
| `pm(f, mod)` | Phase-modulated sine carrier (`mod` in radians) |

### Processors (Used After `>>` or With Explicit Signal)
| Call | Effect |
| :--- | :--- |
| `lpf(cut, res)` | Resonant low-pass SVF (`cut` Hz, `res` `0..1`) |
| `hpf(cut, res)` | Resonant high-pass SVF |
| `bpf(cut, res)` | Resonant band-pass SVF |
| `fold(amt)` | West-Coast wavefolder (`amt ≥ 1.0`) |
| `tanh(drv)` | Smooth analog saturator |
| `clip(lvl)` | Hard clipper at `±lvl` |
| `comb(ms, fb)` | Feedback comb delay (`ms` delay time, `fb` feedback) |
| `gain(g)` | Linear amplitude multiplier |

### Live Performance Variables
| Variable | Meaning |
| :--- | :--- |
| `f0` | Current MIDI note fundamental frequency (Hz) |
| `vel` | Note velocity (`0..1`) |
| `env` | Track amplitude envelope (`0..1`) |
| `lfo` | Track LFO1 (`-1..+1`) |
| `modw` | Mod Wheel (`t->mw`, non-return!) |
| `at` | Channel / Poly Aftertouch (`t->at`) |
| `p1`..`p8` | Macro knobs (`USER DSP` `P_E1..P_E7` & `SHAPE`/`CUT`) |
| `pi` | Constant `3.14159265f` |

## The `6` Built-In `SYNTH-DSL` Factory Patches

`#63 USER DSP` ships with `6` ready-to-play `UDSP_SCRIPT` presets (`UL_SDSL_N_FACTORY = 6`):

1. **`GLICOL SAW FOLD`** — Saw + sub triangle into wavefolder, resonant LPF, and `tanh`.
2. **`WESTCOAST PM BELL`** — Ratio-scaled sine PM into warm LPF and saturation.
3. **`ACID PIPE 303`** — Classic resonant sawtooth acid filter sweep with `tanh` bite.
4. **`COMB PLUCK STRING`** — Noise/saw burst through pitch-tracked `comb(1000.0 / (f0 + 1.0), ...)`.
5. **`CHORD SUB DRIVE`** — Detuned dual-saw + sub square lead through SVF and drive.
6. **`CYBER NOISE RES`** — Noise + square blended through envelope-tracked BPF and wavefolder.

## Try This Right Now — Expressive Mod Wheel & Aftertouch

Paste this into **`SYNTH-DSL`**, tap **`COMPILE & PLAY`**, and ride your **Mod Wheel** (stays where you leave it!) plus **Aftertouch**:

```text
pm(f0, sin(f0 * 2.0) * (0.4 + modw * 4.0) * env)
  >> fold(1.0 + at * 3.0)
  >> lpf(300 + env * 3200 + p2 * 2400, 0.35 + p3 * 0.5)
  >> tanh(1.1 + p4 * 2.0) * env * vel
```

> **Prev:** [27c — `FL-SCRIPT` Across All `73` Engines](27c_algorithmic_dsl_fl_script_73_engines.md) | **Hub:** [MANUAL.md](../MANUAL.md) | **Next →** [27e — Faust, PlugData & `wasm3` Workflow](27e_algorithmic_dsl_faust_plugdata_workflow.md)

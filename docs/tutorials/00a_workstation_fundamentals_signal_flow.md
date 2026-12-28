# Workstation Fundamentals 1/4 — Signal Flow, Interface & 8-Track Architecture

> **Series:** [Hub (`MANUAL.md`)](../MANUAL.md) | **Next →** [00b — Engines & Presets](00b_workstation_fundamentals_engines_presets.md)

**FrankenLucca Unleashed** is a portable C11/C++17 polyphonic synthesizer workstation (`32` shared `float32` voices across `8` multitimbral tracks, **`73` consolidated engines**, **`3,473` calibrated factory presets**, **`59` active insert FX**, and **`185` LCD pages**) running inside **FrankenLucca Studio** (Android), native **DAW plugins** (`VST3` / `CLAP` / `LV2`), Linux **ARM64 SBCs**, and the **`800×600` WebAssembly demo**.

## Core Signal Flow

Every note you play follows one consistent left-to-right path across all `8` tracks:

```mermaid
flowchart LR
    MIDI["MIDI / Touch / SEQ / ARP"] --> ENG["Engine A (73 Choices) + Optional Dual-Eng B"]
    ENG --> FLT["Filter (ZDF / WDF / Twin F2) + ADAA Fold"]
    FLT --> ENV["Amp & Filter Envelopes / MSEG / LFO1–2 / SMAT 40"]
    ENV --> INS["Insert FX 1 → 2 → 3 (57 Models)"]
    INS --> SEND["Sends: Chorus · Delay · Reverb · Drive"]
    SEND --> MIX["8-Track Mixer + Master Bus Limiter"]
```

## Two Complementary Views: `WS` and `DECK`

| View | Best For | Key Elements |
|---|---|---|
| **`WS` (Workstation)** | Playing live, browsing, quick tweaks | Centered **`800×600` (`4:3`)** LCD (`1.50×` default), `PARAM 8 \| MACROS 1–8`, OLED side rails (`PAGE -/+`, `PRST -/+`, `VOC MIC`, `AUD FILE`), Pitch/Mod wheels (non-return Mod Wheel), `KEYS \| 2ROW \| PADS \| SKIFF \| XYZ` |
| **`DECK` (Studio Deck)** | Deep sound design, patching, scripting | Exact `4:3` center LCD flanked by 6 signal-flow tabs (`1·OSC` .. `6·SEQ`) + **`DRAWERS ↗`** floating deep editors (`VOX PRO`, `HYPER8`, `SEEDS`, `VITALIS`, `SURGE XT`, `MODULAR-X`, `GENO-DNA`, `SCRIPT DSL`, `LINEAR MIDI`, `DSP/AI`) |

## Managing the 8 Multitimbral Tracks (`T1..T8`)

- **Tap `T1..T4`** (or bank to **`5–8`**) to select the active track immediately.
- **Tapping a disabled `T5..T8` track auto-enables it** — disabled tracks consume **`0%` CPU**.
- **Long-press any track pill** to toggle it ON/OFF cleanly.
- Shared `32`-voice polyphony allocates voices dynamically across active tracks so chords never drop unnecessarily.

## Try This Right Now

1. Tap **`HOME`** and play a chord on **`T1`** while watching the live 8-track mixer and stereo VU meter.
2. Tap **`DECK`** beside `HIDE KB` to switch to the deep-edit cockpit without losing your `4:3` screen.
3. Long-press **`RST`** at any time to choose **Reset Page**, **Reset Group**, or **Reset Track Sound**.
4. Hold **`GLO` + tap `EDIT`** (or tap **`HELP`**) for instant context-sensitive help on any screen.

> **Prev:** — | **Hub:** [MANUAL.md](../MANUAL.md) | **Next:** [00b — Engines & Presets](00b_workstation_fundamentals_engines_presets.md)

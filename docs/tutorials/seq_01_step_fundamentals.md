# Zero-to-Expert Sequencer Guide — Part 1: STEP Fundamentals (`1024` Steps)

FrankenLucca Unleashed gives every track (`T1..T8`) an independent **`1024`-step** polyphonic sequencer with per-step parameter locks, ratchets, probability, micro-timing nudge, and undo.

![SEQ STEP 800x600 Interface](../images/fw_seq_step.png)
![HOME Live Playback Telemetry](../images/fw_home.png)

## Quick Start (First 60 Seconds)
1. Press **SEQ** to open `SEQ > STEP`.
2. Tap steps on the piano roll (or press **REC** and play your MIDI controller) to place notes.
3. Adjust **LEN** (`1..1024`), **DIV** (`1/4`..`1/32`), **SWING**, and **GATE** with the bottom knobs.
4. Press **PLAY** — notice **`PAUSE -> PLAY`** resumes from your exact playhead, and **`HOME`** displays live playback step telemetry.

## Keyboard-Free Editing (`SEQ > UTIL` & `CLEAN ALL`)
- Use **`SEQ > UTIL`** (`op 94 sub 44`) for `CLR`, `CPY`, `PST`, `SHF L/R`, `REV`, `x2`, `÷2`, and `UNDO` without pressing piano keys.
- In **Studio `DECK > SEQ/MIDI`**, tap **`CLEAN T<n>`** to clear one track's steps or double-tap **`CLEAN ALL`** (armed safety confirmation) to clear `T1..T8` steps while keeping all sounds & FX intact.

## Per-Step Expression
- **Velocity (`0..127`)**, **Chance (`0..100%`)**, **Ratchet (`1×..8×`)**, **Nudge (`-64..+63`)**, and **Condition Loops** (e.g. fire 1 of 4 loops).
- Motion parameter locks record knob sweeps per step cleanly without overwriting base patch settings.

> Next: [Part 2 — Phrases, Linear MIDI Player & Song Chain](seq_02_phrases_linear_midi_song_chain.md)

# `#54 LYRIC-VOX` — HNM-6F Singing & Lyric Synthesis Guide

> **Prev:** [00d — Sequencing & Live](00d_workstation_fundamentals_sequencing_live.md) | **Hub:** [MANUAL.md](../MANUAL.md) | **Next →** [25b — `MODULAR-X` & `914FB`](25b_modular_x_and_914_filter_bank.md)

**`#54 LYRIC-VOX`** is a portable, polyphonic singing and speech synthesizer built on a **`36`-harmonic HNM-6F DDSP model** (`9×4` SIMD via `fl_simd.h`), a `5`-formant Lorentzian vocal tract, a `3`-band stochastic consonant exciter, and an internal English/Spanish grapheme-to-phoneme (**G2P**) compiler.

## Architecture Overview

| Stage | Role | Musical Benefit |
|---|---|---|
| **G2P Phrase Compiler** | Converts EN/ES lyrics (`*.txt` in `/data/text/` or built-in phrases) into atomic phoneme streams | Clear medial consonants, proportional CV/VC glides, and natural function-word pacing |
| **Voiced Excitation (`HNM-6F`)** | `36` harmonic partials shaped by `5` Lorentzian formants | Clean pitched vowels from bass baritone to soprano with reduced nasal resonance |
| **Unvoiced & Plosive Burst** | `3`-band stochastic noise with short `P/T/K` and `B/D/G` burst timing | Crisp stops and fricatives without end-of-note hiss tails |
| **`11` Vocal Tracts** | Human, choir, monk, robotic, and creature tract scalings | Instant shift from natural singing to cinematic or sci-fi voices |

## Key Controls (`EDIT 1` / `EDIT 2`)

- **`TRACT` (`E1`):** Picks one of `11` vocal tract resonance profiles.
- **`MODE` (`E2`):** Switches between sustained vowels, syllable flow, phrase sing, and choir/robotic articulations.
- **`LANG` (`E3`):** Selects **English** or **Spanish** G2P pronunciation rules.
- **Filter & Envelopes:** Keep attack `10–35 ms` and release `120–320 ms` for natural phrasing without clipped consonants.

## Try This Right Now

1. Load **`#54 LYRIC-VOX`** and step through **`PHRASE CANTA LUZ`**, **`ENGLISH CHOIR`**, and **`SPANISH BARITONE`**.
2. Play single notes in `C3–G4` — lower registers highlight consonant clarity, while chords automatically balance headroom across voices.
3. Pair `LYRIC-VOX` with **`#57 SHFDN`** at low mix (`24–30%`) for cathedral choral shimmer without smearing the lyrics.
4. Place custom `.txt` lyric files inside `/data/frankenlucca_unleashed/text/` and assign them inside the Studio `LYRIC-VOX` controls.

> **Prev:** [00d — Sequencing & Live](00d_workstation_fundamentals_sequencing_live.md) | **Hub:** [MANUAL.md](../MANUAL.md) | **Next:** [25b — `MODULAR-X` & `914FB`](25b_modular_x_and_914_filter_bank.md)

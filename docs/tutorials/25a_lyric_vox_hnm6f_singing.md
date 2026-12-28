# `#54 LYRIC-VOX` — Fant-LF & 5-Formant Singing Synthesis Guide

> **Prev:** [00d — Sequencing & Live](00d_workstation_fundamentals_sequencing_live.md) | **Hub:** [MANUAL.md](../MANUAL.md) | **Next →** [25b — `MODULAR-X` & `914FB`](25b_modular_x_and_914_filter_bank.md)

**`#54 LYRIC-VOX`** (`VOX SING`) is a polyphonic singing and lyric synthesizer built around a **`72`-harmonic Fant-LF glottal source** (`18×4` SIMD via `fl_simd.h`), a **parallel 5-formant vocal tract** with **Klatt-80 constant-peak bandwidth compensation**, and an English/Spanish grapheme-to-phoneme (**G2P**) compiler.

This design keeps vowels intelligible from `C3` through `C5`, gives sung phrases natural breath and delayed vibrato, and avoids the muffled roll-off or harsh intermodulation typical of uncompensated cascade resonators.

## Signal Architecture

| Stage | How It Works | Musical Result |
|---|---|---|
| **G2P Phrase Compiler** | Converts built-in or custom `.txt` lyrics into atomic phoneme streams with zero intra-word silence cutouts | Legato phrasing across English and Spanish syllables, including consonants and diphthongs |
| **Fant-LF Glottal Source (`72` Harmonics)** | Warm glottal tilt (`fg = 420 Hz`, modal return corner `fa = 1850 Hz`) + lip radiation + subtle higher-pole lift | Natural human warmth with clear upper harmonics even on low baritone notes (`C2–C3`) |
| **Parallel 5-Formant Tract** | Five resonators with alternating polarity, active `g_db[4]` scaling, and Klatt-80 constant-peak bandwidth compensation on `F2..F4` | Balanced `F1/F2` vowel separation across octaves without inflating `F1` on high notes |
| **Singer's Formant & Vibrato** | Physiological `~2.9 kHz` presence cluster (softened on rounded `/o/` and `/u/`) + `5.2 Hz` vibrato entering after `~220 ms` | Sung notes cut smoothly through dense mixes and feel expressive instead of static |
| **Stochastic Consonant Branch** | `3`-band noise exciter with smooth raised-cosine plosive bursts (`P/T/K`, `B/D/G`) and glottal-phase-modulated breath | Crisp consonants without end-of-note hiss or rectangular click artifacts |
| **`CHOIR` & `GROWL` Color** | Formant-preserving stereo ensemble width for `CHOIR` and formant-filtered sub-harmonic vocal fry for `GROWL` | Rich unison choirs and throaty textures with zero raw unfiltered sine leakage |

```mermaid
flowchart LR
    T["Text / Built-in Phrase (27 EN/ES)"] --> G2P["G2P Phoneme Stream"]
    G2P --> GL["72-Harmonic Fant-LF Source"]
    GL --> PF["Parallel 5-Formant Tract + Klatt-80 BW Comp"]
    G2P --> NZ["3-Band Consonant & Breath Exciter"]
    PF --> SF["Singer's Formant (~2.9 kHz) + Prosody/Vibrato"]
    NZ --> MIX["Stereo Choir / Vocal-Fry Output"]
    SF --> MIX
```

## Key Controls & Registers

- **`TRACT` (`E1`):** Selects from `11` vocal tract profiles (`ALTO`, `TENOR`, `SOPRANO`, `BARITONE`, `MONSTER`, `ROBOT`, `SPECTRAL`, and more).
- **`MODE` (`E2`):** Switches between `SYLL` (sustained vowel), `WORD`, `PHON`, `AUTO` (looping phrase), and `WAV` (PSOLA sample singing).
- **`LANG` (`E3`):** Chooses **Spanish (`ESPA`)** or **English (`ENGL`)** pronunciation rules.
- **Envelope Tip:** Start with `ATK 10–35 ms` and `REL 120–320 ms` (`P_REL` scales the vocal release cleanly without cutting consonants off).

## Built-In Phrase Coverage (`27` Presets)

Presets `0..26` cover sustained vowels, solo EN/ES singing, choirs, Gregorian chant, robotic/spectral voices, and **3 native English Hip-Hop vocal presets (`24..26`)**:
- **`24 PRODUCER TAG`** — punchy melodic vocal tag
- **`25 HOOK AD-LIB`** — expressive call-and-response vocal hook
- **`26 RAP CHOP VOX`** — tight rhythmic vocal chop calibrated for beat layers

## Try This Right Now

1. Select **`#54 LYRIC-VOX`** and play **`PHRASE CANTA LUZ`**, **`ENGLISH CHOIR`**, and **`SPANISH BARITONE`** across `C3–G4`.
2. Switch **`MODE`** from `AUTO` to `SYLL` to lock onto a single vowel, then sweep **`XYZ 3D`** (`Z:BAR` for `REVERB` or `DRIVE`) to feel the Singer's Formant come forward.
3. Layer **`#54 LYRIC-VOX`** with **`#57 SHFDN`** at `24–30%` mix for wide cathedral choirs without smearing lyrics.
4. Load your own lyrics by placing UTF-8 `.txt` files inside `/sdcard/Documents/FrankenLuccaWorkspace/data/text/`.

> **Quality Note:** Verified by both the 10-gate speech suite (`python tools/run_qa.py --profile speech`) and the 7-gate academic vocal suite (`python tools/run_qa.py --profile vocal`), checking vowel space monotonicity (`C3–C5`), CPP/HNR, spectral tilt, legato continuity, pitch accuracy, and inter-phrase diversity.

> **Prev:** [00d — Sequencing & Live](00d_workstation_fundamentals_sequencing_live.md) | **Hub:** [MANUAL.md](../MANUAL.md) | **Next:** [25b — `MODULAR-X` & `914FB`](25b_modular_x_and_914_filter_bank.md)

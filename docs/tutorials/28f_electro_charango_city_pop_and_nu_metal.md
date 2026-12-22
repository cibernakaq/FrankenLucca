# Tutorial 28f — Electro-Charango (`WG_ECHAR`), City Pop & Nu Metal

> **Updated:** `v5.39` / FrankenLucca Studio `5.3.9` (`versionCode = 60`)

This guide covers the **Electro-Charango** physical waveguide model (`MODEL = 6: E-CHAR` inside **`#51 PHYS 2`**) alongside the dedicated **City Pop** and **Nu Metal** soundpacks and step phrases added in `v5.34`.

---

## 1. The Electro-Charango (`#51 PHYS 2` → `E-CHAR`)

Instead of simulating a single guitar string, **`WG_ECHAR`** splits each voice's `960`-sample waveguide memory into **two independent coupled courses (`480 + 480` samples, zero extra RAM)** down to `~92.6 Hz` (`F#2`). This models the Andean charango's **double courses**, **re-entrant octave 3rd course (`E5/E4`)**, **ronroco octave pairing**, and the full historical evolution from acoustic to modern solid-body electric.

### Parameter Map (`#51 PHYS 2` when `MODEL = E-CHAR`)

| Control | Parameter | Electro-Charango Function |
|---|---|---|
| `E0` | `MODEL` | `6: E-CHAR` |
| `E1` | `EXCT` | Pick/finger attack; **`>= 96`** (or `E-CHAR REPIQUE` pill in `DECK`) engages continuous alternating Andean **repique / tremolo** while held |
| `E2` | `DISP` | **5 Electrification Stages:** `0–25` Acoustic+Piezo · `26–51` Semi-Hollow P-90 · `52–76` Solid Single-Coil / Quack · `77–102` Solid Mini-Humbucker · `103–127` Active High-Gain + **Sustainiac / E-Bow** |
| `E3` | `POS` | Magnetic pickup position: `0` Bridge twang → `64` Dual-pickup Strat "quack" → `127` Warm neck |
| `E4` | `DAMP` | String material & tone: Nylon/Nylgut → Acoustic Bronze → Nickel-Steel electric |
| `E5` | `TIMB` | Course B tuning: `< 85` micro-detuned unison (`+1.5..+7.5 c`) · `>= 85` **re-entrant octave pair** (`-12 st` for charango, `+12 st` below `320 Hz` for ronroco) |
| `E6` | `BODY` | Acoustic Charango wooden bowl (`B_G_TAB[2]`) ↔ `1x12` Combo ↔ `4x12` Stack (`>= 112` bypasses wood body) |
| `E7` | `SYMP` | Sympathetic shimmer (stages 0–3) or **Sustainiac harmonic bloom** (stage 4, modulated by Mod Wheel) |

### 12 Evolutionary Presets (`#51 PHYS 2`, indices `113..124`)
- `E-CHAR PIEZO ACOUSTIC`, `E-CHAR HOLLOW P90`, `E-CHAR TELE TWANG`, `E-CHAR STRAT QUACK`, `E-CHAR JC120 CHORUS`, `E-CHAR MINI HUMBUCKER`, `E-CHAR CRUNCH ROCK`, `E-CHAR HIGH GAIN LEAD`, `E-CHAR FUZZ ANDEAN`, `E-CHAR REPIQUE LIVE` (auto-arms `TREM/DEAD` continuous repique), `E-CHAR RONROCO OCTAVE`, `E-CHAR SUSTAINIAC BOW`.

---

## 2. City Pop Live & Composition Rig (`112–122 BPM`)
- **Rhythm & Drums:** `#10 DRUM` → `CITY POP 80S KIT` (LinnDrum/707 feel with gated snare tail)
- **Bass:** `#51 PHYS 2` → `CITY POP SLAP BASS` or `#59 BS-MONO` → `TOKYO FUNK SLAP`
- **Keys & Pads:** `#12 FM6` (`TINE EP`, `DYNO KEYS`), `#58 FRODHES` (`GLASS DYNO EP`), `#56 VA PRO` (`CITY POP JUNO PAD`, `TOKYO FUSION LEAD`) + **`#18 IT_JUNO`** chorus
- **Guitar & Horns:** `#51 PHYS 2` → `CITY POP JC120 GTR`, `#74 BRASS-LIP` → `CITY POP HORN STAB`, `#72 WIND-BOW` → `TOKYO ALTO SAX`
- **Built-in Step Phrase:** **`CITY POP 116`** (`32`-step *Ōdō Shinkō* `IVmaj7–V7–iii7–vi7` progression)

---

## 3. Nu Metal Live & Composition Rig (`88–108 BPM`)
- **Drop-A 7-String & Clean Intro:** `#51 PHYS 2` → `NU METAL 7STR DROP-A` (auto-arms `PALM MUTE`, press Aftertouch to tighten chugs, raise Mod Wheel for pinch harmonics) and `DEFTONES CHORUS CLEAN`
- **Clank Bass:** `#51 PHYS 2` → `NU METAL CLANK BASS` or `#59 BS-MONO` → `FIELDY CLANK 5STR`
- **Drums & Turntable:** `#10 DRUM` → `NU METAL PICCOLO KIT`, `#34 DRUM-X` → `NU METAL GROOVE X`, `#55 HYPER8` → `DJ SCRATCH CUTS` + live `PF_DJFX` / `PF_BRAKE`
- **Built-in Step Phrase:** **`NU METAL 96`** (`32`-step syncopated Drop-A bounce riff with minor-2nd stabs)

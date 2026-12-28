# Tutorial 28b — Rock Workstation Pack (`+40` Presets) & 10 Guitar / String Articulations

**Applies to:** FrankenLucca Unleashed & FrankenLucca Studio (evergreen guide)  
**Engines & Features:** `#51 PHYS 2` (`WG_EGTR` / `WG_PLK`), `#37 RINGS`, `#95 PORT-HAM`, `#59 BS-MONO`, `#7 TONEWHEEL`, `#58 FRODHES`, `#89 PIANO-PM`, `#85 TAPE-TRON`, `#32 P5`, `#56 VA PRO`, `#10 DRUM`, `#34 DRUM-X`.

---

## 1. The 10 Physical Guitar & String Articulations

Playing electric or acoustic strings with a single static pluck never feels truly alive. FrankenLucca provides **10 real-time physical picking/strumming techniques** and a continuous **`PICK POS` (`BRIDGE ↔ NECK`)** control in portable C11:

| # | Technique | Physical Behavior | Best Rock / String Use |
|---:|---|---|---|
| 0 | **`PICK ALT`** | Alternates down/up plectrum polarity & micro pick position | Fast rock riffs, alternate-picked leads |
| 1 | **`FINGER`** | Softened rounded flesh pluck (warmer 2-pole excitation LP) | Blues intros, acoustic ballads, basslines |
| 2 | **`PALM MUTE`** | Damped bridge loop + shorter decay + tighter punch | Heavy metal, punk & hard rock chugs |
| 3 | **`STRUM D/U`** | Alternate down/up chord brush shimmer | Acoustic rock strums, open indie chords |
| 4 | **`RASGUEO`** | Rapid 4-stroke flamenco fan re-excitation burst | Spanish/acoustic rock drama, rhythmic fills |
| 5 | **`LEGATO`** | Reduced pick transient (hammer-on / pull-off feel) | Smooth melodic runs & fast solo lines |
| 6 | **`SLIDE`** | Smooth `-3` semitone upward pitch glide into target note | Southern slide guitar, blues bends |
| 7 | **`PINCH HRM`** | Bridge harmonic node + 3rd-harmonic squeal + bite | Zakk/80s hard rock lead accents |
| 8 | **`NAT HRM`** | Bell-pure 12th-fret harmonic excitation + ringing tail | Post-rock/prog chimes, clean intros |
| 9 | **`TREM/DEAD`** | Ultra-short muted ghost percussive pluck | Funk-rock scratch chords, dead-note chugs |

### Supported Engines
- **Full Physical Integration:** `#51 PHYS 2` (`WG_PLK` & `WG_EGTR`).
- **Light Resonator Integration:** `#37 RINGS` and `#95 PORT-HAM` (palm mute, fingerstyle, trem/dead, pinch & natural harmonics).

---

## 2. Triple-Way Live Control

You can trigger articulations in **three ways** depending on how you perform:

1. **1-Tap Bar (`DECK → 1 · OSC`) & Quick Pill (`WS`):**
   - When `#51 PHYS 2`, `#37 RINGS`, or `#95 PORT-HAM` is active, **`GuitarArticDeckCard`** appears inline inside `DECK → 1 · OSC` with all 10 buttons, `PICK POS` (`BRIDGE ↔ NECK`), `DEPTH`, and mode flags.
   - In **`WS`** view, a compact **`ART: <TECH>`** pill sits cleanly outside the `4:3` display for instant cycling while playing keys.
2. **Expressive Aftertouch & Mod Wheel:**
   - Enable **`AT→PALM MUTE`** (default ON): pressing harder into Aftertouch (`AT ≥ 82`) seamlessly chokes strings into a palm mute.
   - Enable **`MW→PINCH HRM`** (default ON): pushing the non-returning Mod Wheel (`MW ≥ 96`) brings in screaming pinch harmonics on leads.
3. **Optional MIDI Keyswitches (`C1..A1`, MIDI `24..33`):**
   - Toggle **`KEYSWITCH C1–A1`** ON (opt-in by default so low bass notes are never swallowed!). Notes `C1` (`24`) through `A1` (`33`) switch directly across techniques `0..9` without sounding a pitch.

### Configuring Articulations with `FL-SCRIPT`

```text
patch "THRASH CHUG" {
  engine PHYS 2
  e0 = 5; e1 = 124; e2 = 112; e3 = 12; e4 = 82; e5 = 84; e6 = 114
  artic = 2
  pick_pos = 18
  fx1 NWDF model=BRIT b=68 c=56 mix=32%
}
```

---

## 3. Complete `+40` Rock Workstation Preset Map

All 40 new presets are **ALL-CAPS English**, paired with curated Rock FX rigs (`#56 NWDF` amp/tape drive, `#55 SPRNG` tank reverb, `#54 914FB` resonant EQ):

- **Guitars (`#51 PHYS 2`, +18):** `ACOUSTIC ROCK STRUM`, `ALT ROCK JANGLE`, `ARENA POWER CHORD`, `BLUES ROCK OVERDRV`, `CLASSIC MARSHAL CR`, `DOOM SLUDGE FUZZ`, `GRUNGE SEATTLE DIST`, `HARD ROCK RIFF`, `HEAVY METAL STACK`, `INDIE CHORUS TELE`, `POST ROCK SWELL GTR`, `PROG ROCK LEAD`, `PSYCHEDELIC WAH GTR`, `PUNK POWER STRUM`, `SHOEGAZE WALL GTR`, `SOUTHERN SLIDE GTR`, `SURF TWANG SPRING`, `THRASH PALM CHUG`.
- **Rock Basses (`#59 BS-MONO`, +4):** `ROCK P-BASS PICK`, `ROCK FUZZ BASS`, `ROCK SUB FINGER`, `PROG RICK BASS`.
- **Rock Organs (`#7 TONEWHEEL`, +3):** `BLUES ROCK B3`, `HARD ROCK ORGAN`, `PROG ARENA B3`.
- **Rock Synths (`#56 VA PRO`, +3 & `#32 P5`, +1):** `ARENA ROCK LEAD`, `PROG MOOG SOLO`, `SYNTH ROCK BRASS`, `ARENA ROCK POLY`.
- **Rock Keys (`#58 FRODHES`, +2, `#89 PIANO-PM`, +2, `#85 TAPE-TRON`, +1):** `ROCK WURLI BARK`, `PROG CLAV DRIVE`, `HONKY TONK ROCK`, `ROCK BALLAD GRAND`, `PROG ROCK MELLOT`.
- **Rock Drum Kits (`#10 DRUM`, +3 & `#34 DRUM-X`, +3):** `ARENA ROCK KIT`, `CLASSIC ROCK KIT`, `PUNK GARAGE KIT`, `HEAVY ROCK X`, `IND ROCK X`, `PROG DRUM X`.

---

## 4. SysEx Control Reference

- **`ED_CRV op 98` (`ul_string_artic`):**
  - Query: `[98, 0, trk]`
  - Set: `[98, 1, trk, tech(0..9), pick_pos(0..127), depth(0..127), flags(bit0=LATCH, bit1=AT_PM, bit2=MW_PINCH, bit3=KEYSWITCH)]`
  - Momentary trigger: `[98, 2, trk, tech(0..9)]`

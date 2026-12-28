# Tutorial 35b — Global Voice `FLAVOUR` & Per-Note Parameter Locks

> **Prev:** [35a — `SSS` & `UPOLS` Convolution IRs](35a_seamless_sound_switching_and_convolution_ir.md) | **Hub:** [MANUAL.md](../MANUAL.md) | **Next →** [35c — Live `Mod Rings`, `Tap-to-Map` & Touch `MSEG`](35c_live_mod_rings_tap_to_map_and_mseg_touch.md)

Inspired by the Waldorf Iridium MK2 and Moog Muse, **FrankenLucca Unleashed** provides two universal expressiveness layers that work across **all 73 synthesis engines** with zero audio drift when set to `0`.

---

## 1. Global Voice `FLAVOUR` (`0..100%`)

Analog polyphonic synths breathe because no two voices share identical resistors or capacitors. **`FLAVOUR`** applies a deterministic golden-ratio voice-index hash (zero RNG inside the audio ISR):
- **Pitch:** up to `±18 cents` per voice
- **Cutoff:** up to `±8%`
- **Decay/Release:** up to `±10%`
- **Stereo Micro-Pan:** up to `±15%`

At **`0%`**, every offset is strictly `0` (bit-identical bypass for existing factory presets).

---

## 2. Per-Note Parameter Locks (`12` Pitch Classes `C..B`)

Give every pitch class in your chords or basslines its own distinct timbre and decay:
- Select any key **`C..B`** (on **`DECK > MOD`** inside **`VOICE FLAVOUR · PER-NOTE LOCKS`**, or on the native `800×600` LCD page **`GR_FLAV_LOCK`**).
- Toggle **`LOCK ON`** and sculpt 4 independent signed offsets (`-64..+63`):
  - **`CUT`** — filter cutoff brightness offset
  - **`SHP`** — wave/oscillator shape offset
  - **`PAN`** — stereo placement offset
  - **`DEC`** — envelope decay/release scaling
- Unlocked keys stay completely untouched.
- Controlled live via **`ED_CRV op 94 sub 70`** and persisted inside every `.f12` project via chunk **`FLVK`**.

### Quick Recipe — Organic Electric Piano + Wide Chord Spread
1. Load `#58 FRODHES` or `#89 PIANO-PM`.
2. Set **`FLAVOUR`** to **`28%`** for subtle vintage voice drift.
3. Lock **`C`** (`CUT -12`, `PAN -24`, `DEC +20`), **`E`** (`CUT +18`, `PAN +28`), and **`G`** (`SHP +15`, `CUT +8`).
4. Play a `C` major chord: every voice sits in its own analog pocket!

> **Prev:** [35a — `SSS` & `UPOLS` Convolution IRs](35a_seamless_sound_switching_and_convolution_ir.md) | **Hub:** [MANUAL.md](../MANUAL.md) | **Next →** [35c — Live `Mod Rings`, `Tap-to-Map` & Touch `MSEG`](35c_live_mod_rings_tap_to_map_and_mseg_touch.md)

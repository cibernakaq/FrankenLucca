# Inline `MORPH` Ribbon, Live `SPICE`/`DICE` & Smart `MUTATE`

> **Prev:** [32a — Engine-Aware `XYZ 3D` & `Z:BAR`](32a_xyz_3d_engine_aware_and_zbar.md) | **Hub:** [MANUAL.md](../MANUAL.md) | **Next →** [32c — OLED Side Rails & Bluetooth Live Setup](32c_oled_side_rails_and_bluetooth_live_setup.md)

Directly above the bottom keybed sits the **4-mode `RibbonStrip`** — built for one-finger expressive transitions while your other hand stays on the keys, pads, or mixer.

Combined with **1-tap Smart `MUTATE`**, these controls let you morph between instruments, inject organic variation into live grooves, and audition brand-new patches safely with instant undo.

## The 4 `RibbonStrip` Modes

Tap the mode chip on the left edge of the ribbon to cycle through **`PITCH`**, **`MOD`**, **`MORPH`**, and **`SPICE`**:

| Mode | Signal Path | Release Behavior | Best Musical Use |
|---|---|---|---|
| **`PITCH`** | 14-bit Pitch Bend (`-8192..+8191`) | Springs back to `CTR 0` | Solo bends, slides, CS-80 style **Relative-Zero** glides |
| **`MOD`** | `CC 1` Modulation Wheel (`0..127`) | **Sticky** (holds position) | Vibrato, growl, sustained filter/FX sweeps |
| **`MORPH`** | **`ED_CRV op 94 sub 53`** | **Sticky** (holds position) | Drives **`CROSS-MORPH` (`Track A ↔ B`)** when active, or **`WaveScan` position** on `#55 HYPER8` / `#61 VITALIS` |
| **`SPICE`** | **`ED_CRV op 59`** (`0..100%`) | **Sticky** (holds position) | Controls rhythmic, harmonic, and velocity variation across **`SEQ`**, **`ARP`**, and **live keyboard notes** |

> **Tip:** Both the ribbon's `SPICE` bar and the `DICE` button always target the **currently selected track** — never hardcoded to Track 1.

## How `SPICE` + `DICE` Work Together

- **Drag `SPICE` (`0..100%`):** Scales subtle timing, octave, probability, and velocity variations on your active track's step sequence, arpeggiator, and live note-ons (when `SPICE` is `0%`, live notes stay strictly untouched).
- **Tap `DICE` (`op 59 act=2`):** Generates a fresh musical variation immediately. If `SPICE` was still at `0%`, tapping **`DICE` automatically bumps it to `35%`** so you hear the change on the very first tap.
- **Long-Press `DICE` (`op 59 act=3`):** Reverts cleanly back to the previous pattern variation.

## 1-Tap Smart `MUTATE` (`ED_CRV op 91`)

Smart `MUTATE` gives you instant patch exploration without breaking playability:

- **1-Tap Quick Mutate:** Press **`MUTATE`** once on the faceplate to apply an intelligent, musically bounded shift immediately — no menu setup required.
- **Customize with `⚙` or Long-Press:** Open `MutateConfigPopover` to toggle **`8` target groups** (`OSC`, `FLT`, `ENV`, `MOD`, `FX`, `ARP`, `DEEP`, `SPACE`), dial **`5–100%` intensity**, and lock guardrails (**`KEEP PLAYABLE`**, **`LOCK PITCH`**, **`LOCK FX`**).
- **Zero-Risk Experimentation:** Step backward through **`4`-step LIFO `UNDO`**, compare against your original sound with **`A/B`**, or tap **`REVERT`** to snap straight back.

## Try This Right Now

1. **Cross-Engine Guitar → Choir Morph:** Enable `CROSS-MORPH` between `#51 PHYS 2` (Track 1) and `#54 LYRIC-VOX` (Track 2), switch the ribbon to **`MORPH`**, and slide slowly from `0` to `127` while holding a chord.
2. **Living `WaveScan` Lead:** Load `#55 HYPER8` or `#61 VITALIS` with `CROSS-MORPH` off, select **`MORPH`**, and park the ribbon mid-sweep to reveal hidden in-between wavetable colors.
3. **Evolving Beat or Arp Line:** Run a 16-step pattern on Track 3, switch the ribbon to **`SPICE`**, tap **`DICE`** once (`35%` auto-engaged), slide toward `70%` for wilder variations, then long-press **`DICE`** to return home.
4. **Safe Sound-Design Jam:** Lock `LOCK PITCH` + `LOCK FX` in `MUTATE ⚙`, tap **`MUTATE`** three times on a pad preset, compare **`A/B`**, and **`UNDO`** one step if you prefer the second variation.

> **Prev:** [32a — Engine-Aware `XYZ 3D` & `Z:BAR`](32a_xyz_3d_engine_aware_and_zbar.md) | **Hub:** [MANUAL.md](../MANUAL.md) | **Next:** [32c — OLED Side Rails & Bluetooth Live Setup](32c_oled_side_rails_and_bluetooth_live_setup.md)

# Engine-Aware `XYZ 3D` Matrix & Interactive `Z:BAR` Slider

> **Prev:** [31 — `FL-AUTO`, WaveScan & Spatial 3D](31_fl_auto_wavescan_tuberack_spatial_fem.md) | **Hub:** [MANUAL.md](../MANUAL.md) | **Next →** [32b — `MORPH`, `SPICE`/`DICE` & Smart `MUTATE`](32b_ribbon_morph_spice_dice_and_mutate.md)

The **`XYZ 3D`** pad turns a single square touch surface into an expressive **3-axis synthesizer controller** that adapts automatically to whichever synthesis engine is loaded on the active track.

With **`Z:BAR`** set as the default depth source, you get reliable, repeatable Z-axis control on any tablet screen — even if your display does not report dynamic finger pressure.

## How Engine-Aware `XYZ` Mapping Works

Whenever you switch tracks or load a different engine, Studio queries the core (`ED_CRV op 62 act=2`) to fetch the real **continuous** parameters of that engine:

- **Automatic Filtering:** Discrete enums, ON/OFF switches, blank slots, and tiny step ranges (`<= 3`) are skipped automatically so every axis produces smooth musical motion.
- **Curated Universal Targets:** Alongside the engine's continuous `E1..E8` controls, the `MAP` drawer offers non-destructive destinations: `CUTOFF`, `SHAPE`, `PITCH`, `AMP`, `DRIVE`, `REVERB`, `DELAY`, `CHORUS`, `PAN`, `FOLD`, `ATTACK`, and `RELEAS`.
- **Corner HUD Labels:** The pad corners display the **actual active parameter names** for your current engine rather than generic placeholders.
- **Auto-Apply Defaults (`op 62 act=3`):** One tap picks sensible X/Y/Z defaults tailored to the engine (for example, `DRIVE` on drum engines or `CUTOFF` / `REVERB` on melodic synths).

```mermaid
flowchart LR
    ENG["Switch Track / Engine"] --> QRY["Core Schema Query (op 62 act=2)"]
    QRY --> FIL["Continuous E1..E8 + 12 Universal Targets"]
    FIL --> HUD["Live XYZ Corner HUD & MAP Drawer"]
    HUD --> PAD["2D XY Touch Pad + Right-Side Z:BAR Slider"]
```

## Using the Interactive `Z:BAR` Vertical Slider

The vertical meter along the **right edge** of the `XYZ 3D` pad is a widened (`36–48 dp`), multi-touch slider with a live `%` readout:

- **Independent Two-Finger Control:** Hold or glide your left finger on the `XY` pad while adjusting `Z:BAR` up or down with your right thumb.
- **No Unwanted Snap-Back:** Release `Z:BAR` and the intensity stays parked where you left it — ideal for riding reverb throws, filter drive, or wave morph depth mid-performance.
- **Switchable Z Sources:** Tap the Z-source selector anytime to cycle between **`Z:BAR`** *(default)*, **`AUTO`** (pressure or contact area), **`AREA`**, **`PRES`** (pressure), and **`PNCH`** (two-finger pinch spread).

## Clean Non-Destructive Performance Targets

| Target | Routing Behavior | Why It Matters |
|---|---|---|
| **`VECTOR`** | `CC 85`, `CC 86`, `CC 87` | Classic 4-corner vector sweeps on `VECTOR`, `TERRAIN`, or any synth mapped via `SMAT 40` |
| **`GRIDS`** | `ED_CRV op 87 ns=2` SysEx | Steers `GEN LAB` Grids cleanly without hijacking `EN_K1..K3` (`CC 16..18`) |
| **`PLATE-2D`** | Non-destructive `CC 85..87` | Sweeps plate expression safely without permanently overwriting your patch's saved `E0..E2` values |
| **`WAYPNTS`** | `ED_CRV op 108` (`>= 12 ms` throttle) | Smooth bilinear `A/B/C/D` preset morphing with `CC 87` depth |
| **`MAP` (`XYZ` Custom)** | Engine-aware `SM_DST_*` matrix slots | Exact destinations (`OFF`, `PITCH`, `CUT`, `SHP`, `AMP`, `PAN`, `DIST`, `REV`, plus engine `E1..E8`) |

## Try These 3 Recipes

1. **Floating `XYZ` Over Your Keys:** Tap **`XYZ 3D`** on the **Right OLED Side Rail** to open the floating square drawer right beside your playable keys without losing keyboard access.
2. **Expressive `#54 LYRIC-VOX` Throw:** Load `#54 LYRIC-VOX`, keep `Z:BAR` at `0%` on `REVERB`, play a phrase, then push `Z:BAR` up to `75%` on the held final vowel.
3. **Evolving `#96 MORPHO-RD` Texture:** Open `XYZ` on `#96 MORPHO-RD`, drag `X/Y` slowly across the morphogenetic field, and use `Z:BAR` on `DRIVE` or `CUTOFF` to build tension cleanly toward a drop.

> **Prev:** [31 — `FL-AUTO`, WaveScan & Spatial 3D](31_fl_auto_wavescan_tuberack_spatial_fem.md) | **Hub:** [MANUAL.md](../MANUAL.md) | **Next:** [32b — `MORPH`, `SPICE`/`DICE` & Smart `MUTATE`](32b_ribbon_morph_spice_dice_and_mutate.md)

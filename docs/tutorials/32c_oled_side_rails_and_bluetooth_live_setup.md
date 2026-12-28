# Customizable OLED Side Rails & Bluetooth Live Setup

> **Prev:** [32b — `MORPH`, `SPICE`/`DICE` & Smart `MUTATE`](32b_ribbon_morph_spice_dice_and_mutate.md) | **Hub:** [MANUAL.md](../MANUAL.md) | **Next →** [33a — Native `800×600` LCD Pages & `SMAT 40` Bridges](33a_core_800x600_lcd_pages_and_smat_bridges.md)

The vertical **OLED Side Rails** flanking the centered `800×600` display put your 10 most-used live actions right under both thumbs — and every single slot can be rebound to match your personal workflow.

## Curated Default Layout (10 Slots)

Out of the box, the rails focus on everyday browsing, live muting, comparison, and vocoder control:

| Left Rail (Navigation & Favorites) | Right Rail (Live Performance & Tools) |
|---|---|
| **`PAGE −`** — step backward one LCD page | **`XYZ 3D`** — toggle floating square `XYZ` drawer |
| **`PAGE +`** — step forward one LCD page | **`MUTE`** — mute/unmute active track instantly |
| **`PRST −`** — previous preset (strictly inside active engine) | **`CLICK`** — toggle live metronome click |
| **`PRST +`** — next preset (strictly inside active engine) | **`CMP A/B`** — toggle Compare A/B (long-press saves A) |
| **`FAV ★`** — toggle favorite mark on current preset | **`VOC`** — compact popover for **`VOC MIC`** & **`VOC FILE`** |

## Customizing Any Slot (Long-Press Rebind)

1. **Long-press any button** on either the left or right OLED rail.
2. Pick a replacement from the **`17` available actions**:
   - **Navigation & Presets:** `PAGE −`, `PAGE +`, `PRST −`, `PRST +`, `FAV ★`, `MANUAL`
   - **Live & Expression:** `XYZ 3D`, `MUTE`, `CLICK`, `CMP A/B`, `LATCH`, `PANIC`
   - **Vocoder & Precision:** `VOC` (popover), `VOC MIC`, `VOC FILE`, `FINE`, `STEP-1`
3. Your custom mapping saves automatically in `SharedPreferences("rfm1")` and persists across restarts.

> **Tip:** If you use an external MIDI controller and tap **`HIDE KB`**, the on-screen keyboard hides to give you maximum screen clarity while **both OLED side rails stay visible and ready**.

## Bluetooth A2DP / BLE Speaker Auto-Routing

Connecting a Bluetooth speaker or headphones while Studio is open now routes audio automatically without manually toggling back and forth through the tablet speaker:

- **Automatic Detection:** Studio tracks real hardware output device IDs (no synthetic `id = 0` placeholder masking newly paired Bluetooth devices).
- **Safe Bluetooth Stream Profile:** Whenever a Bluetooth sink becomes active, `AudioControl` automatically selects `Shared` mode, `>= 4` bursts, `usbSafe = true`, and applies a `350 ms` A2DP/BLE transport settle delay before opening the stream.
- **Instant Manual Re-Open:** If a Bluetooth speaker sleeps or finishes reconnecting mid-session, open the top grabber sheet → **MIDI & audio** and **re-tap the already selected output** to trigger a clean `forceReopenAudio()`.

> **Latency Note:** Standard Bluetooth A2DP adds wireless transport latency (~100–250 ms) inherent to Bluetooth codecs. It is great for sketching, couch jamming, and casual playback; for tight live keyboard tracking, use wired headphones or a USB audio interface.

## Live Stage Pre-Flight Checklist

1. Confirm your active output in **Settings › MIDI & audio** (wired/USB for live performance, Bluetooth A2DP for wireless auditioning).
2. Verify your Left/Right OLED rail shortcuts — put **`PANIC`** or **`LATCH`** in a thumb slot if you perform without a laptop.
3. Check the top-bar `Cxx% Ryy%` pill and keep `T5..T8` disabled when unused (`0%` idle DSP cost).
4. Set **Presets › `PRESET FX`** to **`AUTHENTIC`** for faithful, clip-free level balance across songs.
5. Save your finished multi-track rig as a `.f12` project so `FXRT`, `XMRP`, `ARPS`, `SART`, and `WaveScan` states recall together identically.

> **Prev:** [32b — `MORPH`, `SPICE`/`DICE` & Smart `MUTATE`](32b_ribbon_morph_spice_dice_and_mutate.md) | **Hub:** [MANUAL.md](../MANUAL.md) | **Next:** [33a — Native `800×600` LCD Pages & `SMAT 40` Bridges](33a_core_800x600_lcd_pages_and_smat_bridges.md)

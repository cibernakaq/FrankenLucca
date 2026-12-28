# Zero-to-Expert Sequencer Guide — Part 4: `FL-AUTO` & Live Performance Mastery

## 1. What Is `FL-AUTO`?
`FL-AUTO` (`ul_auto_vm.h/.c`, `op 94 sub 45`) is a **strictly sandboxed automation engine** built right inside the portable C11 core — zero OS, Android, filesystem, network, or heap access. It executes via a lock-free SPSC action queue so your live audio never glitches.

## 2. Mode A — 8 No-Code Rules (Open `DECK > SEQ/MIDI > FL-AUTO`)
Configure up to 8 independent rules:
- **Trigger:** Every `N` **BARS** or `N` **SECS** (`1..256`)
- **Target:** Track `T1..T8`
- **Action:** `NEXT PRST`, `PREV PRST`, `RAND PRST`, `LIST` (ordered engine:preset playlist), `NEXT ENG`, `RAND ENG`, or `PARAM`
- Saved automatically inside `.f12` projects via the `"AUTO"` TLV chunk.

## 3. Mode B — Safe Script Compiler
Switch **`RULES -> SCRIPT`** and write human-readable automation lines:
```text
EVERY 4 BARS TRK 1 NEXT_PRST
EVERY 8 BARS TRK 1 LIST 0,5,12,24
EVERY 10 SECS TRK 2 PARAM CUT 96
EVERY 16 BARS TRK 1 PRESET 48:12
```
A hard **`128`-op/tick fuel limit** prevents infinite loops, and unknown tokens are rejected cleanly with the exact error line number.

## 4. Stage (`WS`) vs Studio (`DECK`) Live Workflow
- **Stage (`WS`):** Large unobstructed `4:3` `800×600` LCD, quick `T1..T8` track switching, non-return Mod Wheel, `PANIC`, `LATCH`, `TAP`, and `MUTATE`.
- **Studio (`DECK`):** Floating drawers (`LINEAR MIDI`, `DSP/AI`, `GENO-DNA`, `CROSS-MORPH`, `MICROTONAL`), `CLEAN ALL`, `FL-AUTO`, `WaveScan`, `TUBE RACK` macros, and `Taxonomy v2` Preset Browser w/ **`KEEP OPEN`**.

![SAVE PRESETS Taxonomy Browser](../images/fw_save_presets.png)
![FX Signal Chain & Tube Rack](../images/fw_fx.png)

> Deep dive on `FL-AUTO`, WaveScan, `TUBE RACK`, `FOA/VBAP`, 3D FEM & `MOSAIC` embeddings: [Tutorial 31](31_fl_auto_wavescan_tuberack_spatial_fem.md)

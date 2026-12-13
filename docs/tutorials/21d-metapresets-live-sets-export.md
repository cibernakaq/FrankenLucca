# Tutorial 21d — Live Sets, Studio Preset Browser, DAW Bundle & Portable Export

Prev: [21c — Macros, `MUTATE` & `Compare A/B`](21c-metapresets-routing-macros-fx.md) | [Manual Hub](../MANUAL.md) | Next: —

**Learning Goal:** Save, organize, and instant-recall `.f12` and `.u3p` Meta-Presets on the `fs1` virtual cartridge, navigate FrankenLucca Studio's Preset Browser and `SCENE MATRIX 4×4`, and transfer sets cleanly to desktop **`VST3` / `CLAP` / `LV2`** DAWs.

![FrankenLucca Studio Preset Browser](../images/tablet_preset_browser.png)

---

## 1. Saving & Organizing on Virtual Cart `fs1`

When FrankenLucca Studio is granted a Storage Access Framework (SAF) folder, `/data/` maps directly to `RemoteFM1/data/frankenlucca_unleashed/` on your device:

| Directory (`SAVE > FILES`) | Extension | Purpose |
| --- | --- | --- |
| **`/data/projects/`** | **`.f12`** (and `.f11`) | Complete 8-track Meta-Presets / workstation projects (`CORE`, `TRKS`, `SEQX`, `MODX`, `ENGX`). |
| **`/data/presets/`** | **`.u3p`** (and `.u1p` / `.ulb`) | Reusable `ULP3` multi-engine layered/split Meta-Presets with key/velocity zones and transpose. |
| **`/data/patterns/`** | **`.fpt`** | Standalone per-track `Skiff` patterns for swapping grooves under any Meta-Preset. |
| **`/data/midi/`** | **`.mid`** / **`.midi`** | Bidirectional Standard MIDI Files imported or exported cleanly from Patterns or Song Chains. |

- **Naming & Saving:** Stop transport first (`STOP TO SAVE`), open **`SAVE > PROJECT`** (for `.f12`) or **`SAVE > FILES`** (`PROJ` / `PRST`), name songs with clear setlist prefixes (`01_INTRO.f12`, `02_DROP.f12`), and confirm.

---

## 2. Instant Recall: Preset Browser, `Q1–Q4` & `SCENE MATRIX 4×4`

- **FrankenLucca Studio Preset Browser & `SAVE > PRESETS`:**
  - Filter cleanly by **`ALL`**, **`FAV`**, **`USER`**, or category (`BASS`, `LEAD`, `PAD`, `PLUCK`, `KEYS`, `DRUM`, `FX`, `INIT`), toggle **`SORT: A-Z`**, or search 4-character tags via **`SAVE > PRST FIND`**.
  - Stepping **`PRST -` / `PRST +`** after switching engines stays strictly inside the newly selected engine without jumping back to stale filters.
- **Zero-Latency Stage Recall (`Sound Lab › Q1–Q4` & `SCENE MATRIX 4×4`):**
  - Store four live performance states in **`Q1–Q4`** inside **`Sound Lab` (`LAB`)**, and set **`TAKEOVER = JOIN`** so knob sweeps catch smoothly without sudden jumps.
  - Inside `.f12` projects, **`SCENE MATRIX 4×4`** (`op 123`) stores all `4×4` clips and scenes with quantized launch (`OFF`, `1/4`, `1BAR`, `2BAR`, `4BAR`) so full song transitions fire on the downbeat.

| Stage Tool | Scope | Best Live Moment |
| --- | --- | --- |
| **`Q1–Q4` (`Sound Lab`)** | Active track snapshot | Instant verse → chorus timbre jumps without loading a new file. |
| **`SCENE MATRIX 4×4`** | `T1..T8` clip grid | Quantized section launches (`1BAR` / `4BAR`) during live electronic sets. |
| **`SAVE > FILES > PROJ`** | Full `.f12` reload | Switching between completely different multi-engine songs in a setlist. |

---

## 3. Native DAW Bundle (`VST3` / `CLAP` / `LV2`) & Portable Transfer

- **Chunked SysEx Bridge (`ED_CRV op 87 ns=0`):** FrankenLucca Studio and DAW hosts stream `.f12` (`sub 0..3`) and `.u3p` (`sub 4..5`) buffers over 7-bit SysEx (`256 KiB+` capacity) with IEEE-802.3 `CRC-32` verification.
- **Native DAW Plugins (`VST3` / `CLAP` / `LV2`):**
  - Build `FrankenLucca.vst3`, `FrankenLucca.clap`, and `frankenlucca.lv2` from `daw/` (`cmake -S daw -B build/daw && cmake --build build/daw`).
  - DAW sessions serialize full engine state and expose 12 automatable parameters (`MACRO0..MACRO7` / `CC 56..63`, `TRACK`, `ENGINE`, `MASTER`, `BPM`) plus `ED_CRV` host routing.
- **Cross-Platform Portability:** Copy `.f12` and `.u3p` files freely between Android tablets (`RemoteFM1/data/frankenlucca_unleashed/`), desktop DAWs, Linux ARM64 SBCs, and the browser [`/demo/`](https://cibernakaq.github.io/FrankenLucca/demo/).

> **Pre-Show Live Set Checklist:**
> 1. Verify the green **`NATIVE MC`** badge and **`TAKEOVER = JOIN`** in `Sound Lab`.
> 2. Confirm **`MENU > AUDIO > PRESET FX = AUTHENTIC`** and **`MENU > MIDI > MW DEFAULT = VIBRATO`**.
> 3. Back up your numbered `/data/projects/*.f12` setlist folder—every `SMAT 40`, `HYPER8 v2`, `SEEDS`, `GEN LAB`, and `SCENE MATRIX` state travels safely inside each `.f12` file.

---

## 4. Troubleshooting Portable Transfers & Live Recall

| Issue | Likely Cause | Quick Fix |
| --- | --- | --- |
| **`NO /data FOLDER` when saving `.f12`** | Android SAF storage folder not yet linked | Grant SAF folder access in FrankenLucca Studio Settings (`RemoteFM1/data/frankenlucca_unleashed/`). |
| **`STOP TO SAVE` message on screen** | Transport is still playing during save | Press **`STOP`** before saving `.f12` or `.u3p`, then resume **`PLAY`**. |
| **Custom wavetable/sample missing on new device** | External `.wt`/`.wav`/`.sf2` asset not copied | Copy companion `/data/wavetables/`, `/data/samples/`, and `/data/soundfonts/` alongside your `.f12`. |
| **Knob jump after loading `.f12` scene** | `TAKEOVER` set to `JUMP` | Switch **`Sound Lab > TAKEOVER`** to **`JOIN`** so knobs catch smoothly. |
| **Extra `T5..T8` tracks stay silent after load** | `PARTS 2` `off_mask` muted `T5..T8` | Check **`HOME > PARTS 2`** or long-press `T5..T8` pills to enable the tracks. |

---

## 5. Building a Clean Setlist Folder Structure

```text
RemoteFM1/data/frankenlucca_unleashed/
├── projects/     01_OPENER.f12 · 02_BALLAD.f12 · 03_ENCORE.f12
├── presets/      PAD_STACK.u3p · LEAD_SPLIT.u3p · BASS_LAYR.u3p
├── patterns/     GROOVE_A.fpt · BREAK_B.fpt
└── wavetables/   CUSTOM_WT.wt
```

---

Prev: [21c — Macros, `MUTATE` & `Compare A/B`](21c-metapresets-routing-macros-fx.md) | [Manual Hub](../MANUAL.md) | Next: —

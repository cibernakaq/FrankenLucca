# Tutorial 21a — Meta-Presets (`.f12`) & `ULP3` Basics: Full-State Multi-Part Snapshots

Prev: [20d — `SEEDS` Cinematic Soundscapes](20d-seeds-cinematic-soundscapes.md) | [Manual Hub](../MANUAL.md) | Next: [21b — Multi-Part Layers & Splits](21b-metapresets-multi-part-layers.md)

**Learning Goal:** Understand what separates single-track presets from **`.f12` Full-State Meta-Presets / Projects** and **`ULP3` (`.u3p`) Multi-Engine Meta-Presets**, and inspect every subsystem preserved inside the `.f12` TLV container.

Single-track presets capture one engine on one track. When your performance depends on **layered engines, keyboard splits, `SMAT 40` cross-mod, `Komplex` LFOs, triple inserts, `G3:GEN LAB` patterns, or `SCENE MATRIX 4×4` clips**, **`.f12` Meta-Presets** preserve the entire workstation state in one portable, CRC-32 verified file.

---

## 1. Comparing Preset & Project Formats

| Format | Track Scope | Ideal Use Case | What It Captures |
| --- | --- | --- | --- |
| **Built-In / `SAVE > USER` / `.u1p`** | `1` track | Quick single-engine patch recall | Active engine (`0..68`), preset slot, `P_E0..P_E7`, ADSR, FX sends, and `16`-step `USER` pattern. |
| **Pattern (`.fpt`)** | `1` track | Swapping riffs or drum grooves | Full per-track `Skiff` steps, nudges/ratchets, and parameter motion events. |
| **`ULP3` Meta-Preset (`.u3p`)** | `1..8` tracks | Reusable layered/split performance instruments | Multi-part key/velocity zones & transpose, `PARTS` routing, `MODP` (`SMAT 40`, `Komplex`, `Flavour`, `Shaper`, `MSEG`, `NOTE LOCK`), `FXGL`, and `ARPP` (+ optional steps). |
| **`.f12` Meta-Preset (`"F12T"`)** | Full `8`-track workstation | Complete multi-part setups, live sets, & songs | Every `CORE`, `TRKS`, `SEQX`, `MODX`, and `ENGX` TLV chunk with zero data loss. |

---

## 2. Inside the `.f12` (`"F12T"`) TLV Container

Every `.f12` container (`ul_f12_ulp3.h`) opens with a 16-byte header (`magic = "F12T"`, `ver = 1`, `ntrk = 8`, `total_len`, IEEE-802.3 `CRC-32`) followed by self-describing Tag-Length-Value chunks (`FS1_BUF_CAP = 2 MiB`):

```text
[16B Header: "F12T" | ver=1 | ntrk=8 | total_len | CRC-32]
   ├── CORE : BPM · Master FX · PARTS masks · MIDI channels · 8×8 Macros
   ├── TRKS : T1..T8 engines · P_COUNT params · FM6 · 512-step Skiff
   ├── SEQX : Song Chain · Motion · G3:GEN LAB · G2:TESSERA · ARP · Mod Lanes · Spice
   ├── MODX : SMAT 40 · KOMPLEX · FLAVOUR · NOTE LOCK v2 · SHAPER · MSEG · WAYPNTS · TAPE MOT · MPE
   └── ENGX : INS 1..3 · DUAL ENG · HYPER8 v2 · VITALIS · DRAW FLT · XYZ · VOCODER · MI FX · SCENE MATRIX
```

### 1. `CORE` — Mix, Routing & Performance Macros
- Global `BPM`, master Delay/Reverb/Chorus parameters, and `PARTS` routing masks (`off_mask`, `lyr_mask`, `spl_lo`, `spl_hi`).
- Per-track MIDI channels (`T1..T8`), project name, and all **`8 × 8` Performance Macros (`MACROS 1..3`)**.

### 2. `TRKS` — Up to `8` Engine Tracks (`T1..T8`)
- Per-track engine (`eng_req`), preset/user slot, all `P_COUNT` base parameters, packed `FM6` patch, sparse `Skiff` steps (up to `512` steps), and extended step flags (`sk_step`).

### 3. `SEQX` — Sequencer, Arpeggiator & Generative Engines
- Song `CHAIN`, `MOTION` (`1,024` events), **`G3:GEN LAB` (`SGEN`, `18` modes)**, **`G2:TESSERA` (`TESS` + accents)**, **`ARP` (`ARPC`)**, **`MOD LNS` (`MLAN`)**, **`SPICE` (`SPIC`)**, and per-section sound snapshots (`SKSS`).

### 4. `MODX` — Complete Modulation & Morph State
- Full **`40`-slot Super-Matrix (`SMAT 40`)**, **`KOMPLEX` LFO 3/4 + `FLAVOUR`**, **`NOTE LOCK v2` (`16` variations/track)**, **`SHAPER`**, **`MSEG`**, **`WAYPNTS` + `H8 MACRO` templates**, **`TAPE MOT`**, `OPQuencer` chance + `MPE` config, and `LFO 2`.

### 5. `ENGX` — Deep Engine, Filter & FX Subsystems
- Triple inserts (`INS 1..3`), **`DUAL ENG` (`ENG B`)**, **`HYPER8 v2` (`H8CF` 96-wave / Dual Filter / 13 DAHDSR / 3 LFO state)**, **`VITALIS` Dual-Warp**, **`DRAW FLT` 16-band EQ**, **`XYZ PAD`**, **`20`-Band `VOCODER`**, **`MI FX`**, **`SCENE MATRIX 4×4`**, **`PATH 2D` / `LORENZ`**, and `#63 USER DSP` `.wasm` bindings.

---

## 3. When to Save `.u3p` (`ULP3`) vs `.f12`

| Goal | Best Format | Reason |
| --- | --- | --- |
| **Drop a 3-layer synth stack into any song** | **`.u3p` (`ULP3`)** | Captures active tracks, key/velocity zones, `MODP`, `FXGL`, and `ARPP` without overwriting your Song Chain or `SCENE MATRIX`. |
| **Save a full song, live set, or generative rig** | **`.f12`** | Captures all `8` tracks, `Skiff` patterns, `G3:GEN LAB`, `TESSERA`, `TAPE MOT`, `HYPER8 v2`, `SCENE MATRIX 4×4`, and global mix. |
| **Share one single-track voice patch** | **`.u1p`** | Lightweight single-track preset ready for `SAVE > FILES > PRST` auto-sync. |

### `ULP3` (`.u3p`) Chunk Anatomy
Every `ULP3` Meta-Preset (`16`-byte header `"ULP3"`, `ver = 1`, `nparts`, `routing_mode`, `payload_sz`, `CRC-32`) stores:
- **`META`:** Preset name (`32` chars), author (`20` chars), tags (`16` chars), category, 8 macros, and `PARTS` split/layer masks.
- **`PART` (per active track):** `key_lo..key_hi`, `vel_lo..vel_hi`, `transpose`, `LEVEL`, `PAN`, engine/preset, `P_COUNT` parameters, and `INS 2`/`INS 3` configs.
- **`MODP`, `FXGL` & `ARPP`:** Per-part `ENV 1/2`, `LFO 1/2`, `KOMPLEX`, `SHAPER`, `MSEG`, `SMAT 40`, `NOTE LOCK`, global FX + `MI FX`, and Arpeggiator (+ optional up to `64` steps).

> **Try this right now (Bit-Exact `.f12` Round-Trip):** Configure a 2-track split in **`HOME > PARTS`**, add a `KOMPLEX` LFO and a `STEP` groove, and save via **`SAVE > PROJECT`** as `TEST.f12`. Load any factory preset to clear the slate, then reload `TEST.f12`—every macro, `SMAT 40` route, and step returns bit-for-bit.

---

## 4. Integrity, Forward Compatibility & Legacy Migration

- **Strict `CRC-32` Verification:** Every `.f12` and `.u3p` container validates an IEEE-802.3 `CRC-32` checksum across header and payload before modifying live audio state, preventing corrupt loads on stage.
- **Forward-Compatible TLV Skipping:** Unknown future chunk tags are skipped cleanly by byte length without breaking older or newer builds.
- **Automatic Legacy Migration:** Older `.f11` projects and consolidated engine IDs resolve transparently via `ul_engine_resolve_alias()` so existing user libraries load cleanly alongside new `.f12` Meta-Presets.
- **Zero-Allocation Streaming Buffers:** Both `fs1` file operations and chunked SysEx transfers share a deterministic `256 KiB+` static workspace (`FS1_BUF_CAP`), keeping live audio interrupts glitch-free.

---

Prev: [20d — `SEEDS` Cinematic Soundscapes](20d-seeds-cinematic-soundscapes.md) | [Manual Hub](../MANUAL.md) | Next: [21b — Multi-Part Layers & Splits](21b-metapresets-multi-part-layers.md)

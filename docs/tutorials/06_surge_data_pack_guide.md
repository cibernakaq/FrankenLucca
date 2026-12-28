# Tutorial 06 — Loading & Using the Surge XT & SoundFont `CC0 1.0` Data Packs on Android

Prev: [05 — Hybrid Sequencer & Arp](05_hybrid_sequencer_arp_live.md) | [Manual Hub](../MANUAL.md) | Next: [07 — Flagship Sound Design](07_spectral_wavetables_physical_dark_engines.md)

**FrankenLucca Unleashed (`v2.60`) & FrankenLucca Studio (`2.6.0`)** ship a complete, layered Surge XT & SoundFont ecosystem (`data_pack/` and `data_pack_sf2/`):

1. **Bundled Surge XT Base Pack (`felucca_unleashed-surge_data_pack.zip` — `3.27 MiB`, embedded inside the Studio `2.6.0` APK):**
   - **All `641/641` Surge XT Factory presets** across **`17` `.u2p` (`ULB2`) banks** (`SX_BASSES`..`SX_WINDS`), with full mixed-case names (`>12` chars), authors, tags, `21` categories (`Cat2`), modulation matrices, and native `#53 SURGE v2` dual-scene configurations (`SX2P`).
   - **`221` normalized `"vawt"` `.wt` wavetables** streamed through a 64-slot `.pool` LRU cache powering both `#53 SURGE v2` and `#49 DWAVE`.
   - **`factory_catalog.json`** (`2,081` internal presets across `70` engines) + **`surge_catalog.json`** (`641` patches) + `6` Scala microtunings (`SCL > MICRO 61`) + `14` EN/ES lyric scripts.
   - Installs automatically in the background on first launch of **FrankenLucca Studio `2.6.0`**—zero manual ZIP extraction needed!
2. **Optional Surge XT Full Expansion Pack (`felucca_unleashed-surge_full_expansion_pack.zip` — `29.04 MiB`):**
   - Adds **all `3,563` Surge XT Factory + Third-Party patches** (`33` `ULB2` `.u2p` banks), **`1,097` `.wt` wavetables**, and **`200` Scala tunings** (`surge_full_catalog.json`).
   - Install with **1 tap inside the Android Preset Browser** (`Download Full Pack` / `Install .zip`), copy the ZIP to `/sdcard/Download/`, or **mount an original desktop Surge XT `resources/data` folder** via Android SAF!
3. **SoundFont `CC0 1.0` Pack (`felucca_unleashed-soundfont_pack.zip`):**
   - **19 SoundFont 2.04 (`.sf2`) instruments** + **3 flagship `.sfz` + `.wav` banks** (`GrandPiano`, `ChamberStrings`, `Ocarina`) curated from Versilian Studios' **VCSL** and **VSCO-2-CE** under **CC0 1.0 Universal** (`ATTRIBUTION.txt`).
   - Powers **`#12 SAMPLE` (`SAMPLE PRO`)** presets `12..63` (`CNCRT GRND`, `OCARINA`, `CHMBR STGS`, `FRNCH HORN`, `PIPE ORGAN`, `VIBRAPHONE`, etc.) and manual `.sf2`/`.sfz` loading in `#12 SAMPLE` and `#50 GRNSM`.

---

## 1. Where FrankenLucca Studio Maps `/data/` on Android (`fs1` Virtual Cart)

Under **FrankenLucca Studio** (`org.frankenlucca.studio`) `fs1` virtual storage, granting your shared Storage Access Framework (SAF) folder maps `/data/` to **`/sdcard/Documents/FrankenLuccaWorkspace/data/`** (legacy `felucca_unleashed/` read fallback preserved):

```text
<Your_Selected_Android_Folder>/RemoteFM1/data/frankenlucca_unleashed/
  ├── presets/      <-- Data Pack 1: 15 SX_*.u1p banks
  ├── wavetables/   <-- Data Pack 1: 177 .wt files (#49 DWAVE)
  ├── tunings/      <-- Data Pack 1: 4 Scala .scl + 2 .kbm files
  ├── soundfonts/   <-- Data Pack 2: 19 CC0 .sf2 SoundFont 2.04 banks (#12 SAMPLE)
  ├── samples/      <-- Data Pack 2: .sfz + .wav banks + user .wav samples (#12 SAMPLE & #50 GRNSM)
  ├── text/         <-- EN/ES .txt singing phrases for #54 VOX SING
  ├── projects/     <-- Saved .f11 projects
  ├── patterns/     <-- Saved .fpt patterns
  ├── songs/        <-- Saved .fsg song chains
  └── p600/         <-- Prophet-600 .syx patches
```

---

## 2. Step-by-Step Installation on Android

1. **Boot FrankenLucca Unleashed once inside FrankenLucca Studio (`org.frankenlucca.studio`):**
   - Grant FrankenLucca Studio access to your shared workspace folder (`Documents/FrankenLuccaWorkspace` or your chosen SAF root) so the core initializes the `/data/` folders automatically.
2. **Install Data Pack 1 (`felucca_unleashed-surge_data_pack.zip`):**
   - Extract and copy **`presets/*.u1p`** (`15` files) → `/data/presets/`
   - Copy **`wavetables/*.wt`** (`177` files) → `/data/wavetables/`
   - Copy **`tunings/*.scl`** and **`tunings/*.kbm`** (`4` + `2` files) → `/data/tunings/`
3. **Install Data Pack 2 (`felucca_unleashed-soundfont_pack.zip`):**
   - Extract and copy **`soundfonts/*.sf2`** (`19` files) → **`/data/soundfonts/`** (inside `/sdcard/Documents/FrankenLuccaWorkspace/data/soundfonts/`, legacy `felucca_unleashed/soundfonts/` read fallback supported).
   - Optionally copy **`samples/*`** (`GrandPiano.sfz`, `ChamberStrings.sfz`, `Ocarina.sfz` + `.wav` folders) → **`/data/samples/`** for `.sfz` loading in `#12 SAMPLE` and `#50 GRNSM`.

---

## 3. Automatic Sync & Using Both Packs

### Data Pack 1: Automatic Bulk Loading & Strict Deduplication (`fs1_sync`)
- On boot or foreground resume, a non-blocking background scan imports new `.wt` wavetables (verified by filename and content hash into `#49 DWAVE` slots `>= 29`), `.u1p` banks (deduplicated against `#53 SURGE`), and `.scl`/`.kbm` tunings (`SCL > MICRO 61`).
- **Browse Presets:** Open **`SAVE > FILES`**, turn **`K2` (`TYPE`)** to **`PRST`**, select **`* [ALL: N PRST]`** + **`LOAD`** (or trigger **`* [SYNC ALL]`** to rescan).
- **Browse Wavetables:** Select **`#49 DWAVE`** and turn **`K1` (`TBL`)** past `29` to sweep all 177 `.wt` tables.

### Data Pack 2: Auto-Loading SoundFont 2.04 (`.sf2`) in `#12 SAMPLE` (`SAMPLE PRO`)
1. **Instant Preset Auto-Load:** Select **`#12 SAMPLE`** and choose any preset in **`12..63`** (`CNCRT GRND`, `FELT UPRGT`, `WARM RHODS`, `PIPE ORGAN`, `CHMBR STGS`, `FRNCH HORN`, `OCARINA`, `CONCRT FLT`, `CLARINET`, `TENOR SAX`, `CNCRT HARP`, `MARIMBA`, `VIBRAPHONE`, `GLOCKENSPL`, `TUBLR BELL`, `UPRGT ACOU`, etc.). When `SET = SF2/Z`, the core automatically streams the matching `.sf2` from **`/data/soundfonts/`** into the `8 MiB` sample pool.
2. **Manual `.sf2` / `.sfz` Loading:** Open **`SAVE > FILES`**, set **`K2` (`TYPE`)** to **`SAMP`**, highlight any `.sf2` (from `/data/soundfonts/`) or `.sfz` (from `/data/samples/`), and press **`LOAD`** to audition it immediately on `#12 SAMPLE` (`SET = SF2/Z`) or `#50 GRNSM` (`SFZ1`).
3. **Zero-Config Fallback:** If Data Pack 2 is not yet installed on a device, presets `12..63` automatically fall back to matched internal CC0 sample sets (`PIANO`, `FLUTE`, `SAX`, `UP BASS`, `VIBES`, `HORN STAB`, `STRING STB`) with zero silence.

> **19 Included CC0 `.sf2` Instruments (`data_pack_sf2`):** `GrandPiano.sf2`, `UprightPiano.sf2`, `FMPiano.sf2`, `PipeOrgan.sf2`, `ChamberStrings.sf2`, `Pizzicato.sf2`, `CelloSection.sf2`, `FrenchHorn.sf2`, `Trumpet.sf2`, `Ocarina.sf2`, `ConcertFlute.sf2`, `Clarinet.sf2`, `TenorSax.sf2`, `ConcertHarp.sf2`, `Marimba.sf2`, `Vibraphone.sf2`, `Glockenspiel.sf2`, `TubularBells.sf2`, `DoubleBass.sf2`.

---

Prev: [05 — Hybrid Sequencer & Arp](05_hybrid_sequencer_arp_live.md) | [Manual Hub](../MANUAL.md) | Next: [07 — Flagship Sound Design](07_spectral_wavetables_physical_dark_engines.md)

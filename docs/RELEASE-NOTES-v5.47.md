# FrankenLucca Unleashed `v5.47` — Release Notes

Flagship parity & offline AI forge release pairing **FrankenLucca Unleashed `v5.47`** with **[FrankenLucca Studio `5.4.8` (`versionCode = 69`)](https://github.com/cibernakaq/FrankenLucca-Studio/releases/tag/v5.4.8)**.

> **Highlights:** `7` new native `800×600` Core LCD pages (`WAVESCAN`, `DUELL VA`, `FEM 3D`, `TUBE RACK`, `SPATIAL`, `XMORPH`, `FL-AUTO`; `169` pages / `141` `GR_*`), `SMAT 40` expanded to **`117` destinations** (`WSCAN`, `TUBE`, `FEM`, `XMORPH`, `SPATAZ`), `ENV2/LFO2 Pro` & complete `.f12` persistence (`ELPR 200B` + `SMX4`/`TUBR`/`DLVA`/`SPAT`/`FEM3`/sparse `SEQP`), `FDN8` Walsh-Hadamard `8→4` ACN/SN3D Ambisonics projection, **`NPU Studio Forge`** Core atomic WAV auto-load (`ED_CRV op 94 sub 54`), deterministic Linux GCC/Clang `#32 P5` CI parity (`57/57`), and Tier A heritage decoupling across build/QA/release tools.

---

## 1. Core `800×600` LCD Parity & Internal DSP Bridges
- **7 Native `800×600` LCD Pages (`firmware/src/unleashed/ul_v547_ui.c`, `params.c`):** Added full standalone interactive pages with hardware knob cards, custom visualizers, and `touch1` handling (`141` `GR_*` enums, `169` `PAGES[]` entries):
  - **`WAVESCAN`** (`FAM_EDIT`, gated to `#55 HYPER8` & `#61 VITALIS`) — `SLOT`, `WAVE`, `SCAN`, `MOD` + 8-slot bar chart.
  - **`DUELL VA`** (`FAM_EDIT`) — `MODE`, `SLFOSC`, `FOLD`, `BASSG` + live transfer curve.
  - **`FEM 3D`** (`FAM_EDIT`) — `CAVITY`, `SIZE`, `DAMP`, `MIX` + 16-mode eigenfrequency spectrum.
  - **`TUBE RACK`** (`FAM_FX`) — `MODEL`, `DRIVE`, `BIAS`, `MIX` + ADAA1/ADAA2 transfer plot & PSU sag.
  - **`SPATIAL`** (`FAM_FX`) — `MODE` (`STD`/`FOA`/`VBAP`), `AZIM`, `ELEV`, `FOA W` + 360° polar radar & `W/Y/Z/X` bars.
  - **`XMORPH`** (`FAM_SAVE`) — `TRK B`, `MORPH`, `MODE` (`EQPWR`/`SPEC`/`WASSR`/`XVOC`), `TRAJ` (`MAN`/`PING`/`SINE`/`ABA`).
  - **`FL-AUTO`** (`FAM_SEQ`, global) — `ENGINE`, `RULE`, `INTV`, `ACTION` + rule status & fired-event counter.
- **`SMAT 40` Expansion (`117` Destinations, `0..116`):** Added **`SM_DST_WSCAN` (`112`)**, **`SM_DST_TUBE` (`113`)**, **`SM_DST_FEM` (`114`)**, **`SM_DST_XMORPH` (`115`)**, and **`SM_DST_SPAT_AZ` (`116`)** across `ul_smat_state.h`, `ul_smat.c`, `ul_smat_ui.c`, `eng_hyper8.c`, `eng_vitalis.c`, `ul_tube_rack.h`, `ul_fem_cavity3d.h`, `ul_cross_morph.c`, and `fx.c`.
- **DSP Bridges & Spatial Cohesion:**
  - Wired `ENV2/LFO2 Pro` (`ul_env_lfo_pro.h`, `voice.c`, `lfo2_crv.c`, `ul_smat.c`).
  - Added equal-power pre-send weighting in `ul_xmorph`, live `ul_foa_bus` routing with M/S fallback in `fx.c`.
  - Added orthogonal **Walsh-Hadamard `8→4` ACN/SN3D projection** (`1/√8 ≈ 0.35355339`) inside `FDN8` reverb (`firmware/src/unleashed/reverb_alt.c`) so diffuse tails wrap seamlessly around `FOA` sources in both MagLS binaural stereo and `fl_daw_get_foa_block()`.
- **Complete `.f12` Project Persistence (`firmware/src/project.c`):**
  - Expanded `ELPR` to full `200 B` (with automatic `96 B` legacy compatibility).
  - Added TLV chunks **`SMX4`**, **`TUBR`**, **`DLVA`**, **`SPAT`**, **`FEM3`**, and sparse **`SEQP`** (fixing all `22` `#ifdef UL_*` header guards so `SEQ Pro` state always saves, loads, and resets cleanly).

## 2. `NPU Studio Forge` Core Bridge
- Added **`ul_sfz_load_single_wav_mem()`** (`ul_multisample.c`) and **`ul_forge_load_wav_mem()` / `fs1_forge_start_read()`** (`fs1_ul.c`).
- Wired **`ED_CRV op 94 sub 54`** (`ul_v536_sysex.c`) to atomically load offline-rendered `44.1 kHz` PCM16 WAV assets from `/data/samples/` directly into **`#4 SAMPLE PRO`**, **`#50 GRNSM`**, **`#13 SLICE`**, or **`#68 MOSAIC v2`**.

## 3. Deterministic Linux GCC/Clang `#32 P5` CI Parity
- Refined `#32 P5` (`eng_p5_saadet.c`) `P28` seed (`0.08f → 0.05f`) and added a 1-pole poly gain smoother (`0.15f`).
- Added `-ffp-contract=off` to `.github/workflows/ci.yml` and `tools/run_qa.py`, and included `test_p5_noclick_release` inside `--profile dsp`.
- Upgraded `tests/test_p5_noclick_release.c` with a 2nd-difference click detector (`retrig_d2 <= 0.020f`, `retrig_edge_dv <= 0.036f`, `onset_dx <= 0.58f`) distinguishing true discontinuities from smooth high-frequency self-oscillation slopes (`57/57 PASS` under both `-ffp-contract=off` and `-O3 -mfma -ffp-contract=fast`).

## 4. Tier A Heritage Decoupling
- Removed legacy sibling `FM-1 CFW 2 RFM1` coupling from Android native builds.
- Added dual `FrankenLucca` / `Felucca Unleashed` sibling discovery in `tools/audit_static_invariants.py`, `tools/check_versions.py`, `tools/publish_releases.py`, `tools/build_preset_taxonomy.py`, `tools/run_qa.py`, and `tools/build_web_emu.py` (with `OSError` guards).
- Supports both `frankenlucca-*.zip` (primary) and `felucca_unleashed-*.zip` (fallback) Data Pack naming.

## 5. Documentation & New Tutorials
- Added [Tutorial 33a — Native `800×600` LCD Pages & `SMAT 40` Bridges](tutorials/33a_core_800x600_lcd_pages_and_smat_bridges.md), [Tutorial 33b — `NPU Studio Forge` Offline AI Packs](tutorials/33b_npu_studio_forge_offline_ai_packs.md), and [Tutorial 33c — Spatial `FOA`/`VBAP` & FDN8 DAW Bus](tutorials/33c_spatial_foa_vbap_and_daw_bus.md).
- Updated [`docs/MANUAL.md`](MANUAL.md), [`docs/WORKSTATION-MANUAL.md`](WORKSTATION-MANUAL.md), [`docs/ROADMAP.md`](ROADMAP.md), [`docs/NPU_STUDIO_FORGE_GO_NOGO.md`](NPU_STUDIO_FORGE_GO_NOGO.md), [`docs/ENGINE_ACADEMIC_REFERENCES.md`](ENGINE_ACADEMIC_REFERENCES.md), and [`site/index.html`](../site/index.html).

## 6. Verification Matrix (`v5.47`)
| Gate / Platform | Result |
| :--- | :--- |
| `run_qa.py --profile audit` | **8/8 PASS** |
| `run_qa.py --profile quick` | **11/11 PASS** (`fl_simd` SSE2+scalar, NEON, `p5_noclick`) |
| `run_qa.py --profile sbc` | **6/6 PASS** (`platform/` CTest `1/1`) |
| `run_qa.py --profile dsp` | **ALL PASS** (`master_qc --strict` `3,540` presets, `0` errors; `rms_audit` `silent=0 nan=0 clip=0`) |
| `run_qa.py --profile clarity` | **73/73 PASS** (`flagged=0`) |
| `diff_engine_audio_qa.py` vs pre-`v5.47` | **0 / 73 engines flagged** (`dLUFS=+0.00`, `dCENT=+0.0%`, `dPK=+0.000`, `dSAT=+0.000`, `dNYQ=+0.0000`) |
| `test_v547_lcd_bridges_qa` | **52 / 52 PASS** |
| `test_v547_forge_autoload_qa` | **11 / 11 PASS** |
| `test_p5_noclick_release` (off & fast FMA) | **57 / 57 PASS** |
| DAW Release (`VST3`/`CLAP`/`LV2`) | **CTest 4/4 PASS** |
| WebAssembly `/demo/` (`felucca.wasm`) | **PASS** (`7,194,508 B`, `emu: all ok`) |

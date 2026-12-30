# Tutorial 40 — Live Performance Quad, `JUMP`, `PROBE SILICON` & V1 Maintenance LTS Stack

Prev: [39c — Universal `FL-GEN-EDIT`](39c_universal_gen_editor_fl_code_grid_table.md) | [Manual Hub](../MANUAL.md) | Next: [41 — Provenance, `fl_orig/` Kernels & `protocol/` Boundary](41_provenance_fl_orig_kernels_and_protocol_architecture.md)

*Master the unified live performance surface across Android and desktop DAW plugins, jump instantly to any LCD page or engine control, verify on-device GPU/CPU AI acceleration, and run the automated quality gates behind FrankenLucca's Maintenance LTS stack.*

---

## What You Will Learn
- How to ride **`MASTER · BPM · CUTOFF · RESO`** (`ED_CRV op 112 sub 15`) on both **FrankenLucca Studio** and the **Native C++ DAW GUI**.
- How to navigate `187` LCD pages and engine shortcuts in seconds using **`JUMP`** (`ED_CRV op 112 sub 14`).
- How to run **`PROBE SILICON`** in **`DECK › DSP/AI`** to confirm your tablet's LiteRT **Adreno / Mali GPU** and **XNNPACK CPU** delegates.
- How the **V1 Maintenance LTS** engineering stack keeps builds fast, small (`~22 MB` R8 APK), leak-free, and deterministically tested.

---

## 1. Live Performance Quad (`MASTER · BPM · CUTOFF · RESO`)

The `WS` workstation faceplate and the native desktop DAW GUI expose four always-on rotary controls via **`ED_CRV op 112 sub 15`**:

| Control | Range / Behavior | Smart Engine Mapping |
| :--- | :--- | :--- |
| **`MASTER`** | `0..1023` global level | Soft-pickup synced with hardware MIDI pots. |
| **`BPM`** | `40..240 BPM` | Displays live tempo or **`BPM 🔒`** when `PREF_BPM_LOCK` is active. |
| **`CUTOFF`** | `0..127` + cyan mod arc | Drives the active engine's native `CUT`/`LPF`/`FILT` slot (`P_E0..P_E7`), falling back automatically to the real per-track DJ filter (`crv_filt`) on engines without a native cutoff (such as `#12 FM6`). |
| **`RESO`** | `0..127` + cyan mod arc | Targets native `RES`/`RESO`/`Q`/`EMPH` with live modulation-ring feedback. |

**Try this right now:**
1. Load any `#12 FM6` preset and sweep **`CUTOFF`** — you immediately hear the per-track DJ filter carve the FM harmonics cleanly.
2. Switch to `#56 VA PRO` or `#55 HYPER8 v2` — **`CUTOFF`** and **`RESO`** automatically lock onto the engine's own filter slots with zero menu diving.
3. External physical MIDI controllers configured for legacy `SELECT`, `PRESETS`, or `ALGORITHM` CCs remain intact in the background.

---

## 2. Universal Quick-Jump Palette (`JUMP`)

Instead of stepping sequentially across `187` LCD pages, open **`JUMP`** (`ED_CRV op 112 sub 14`):
- Type any substring (engine, FX, sequencer, or modulation target) to filter pages immediately.
- Use the **contextual engine shortcut chips** inside **`DECK`** to bounce directly between the active engine's deep core page, filter, modulation matrix (`SMAT 40`), FX rack, and `FL-GEN-EDIT`.

---

## 3. On-Device AI & `PROBE SILICON` (`DECK › DSP/AI`)

FrankenLucca Studio runs open-source `.tflite` packs (`P4` MOSAIC 16D, `P5` Micro-Rectified-Flow, `P6` EN/ES Singing, and `P7` Symbolic Groove) through a unified **`LiteRtRuntimeManager`** with automatic `onTrimMemory()` model eviction and pre-allocated buffers.

| Delegate | Typical Latency (`SM8850P`) | Status in Standard `GPL-3.0-only` APK |
| :--- | :---: | :--- |
| **GPU (LiteRT ML Drift)** | `1–2 ms` | **Primary** — Adreno (Snapdragon) & Mali/Immortalis (MediaTek). |
| **CPU (XNNPACK NEON)** | `0–1 ms` | **Automatic Fallback** — zero-stutter offline & real-time safety. |
| **Hardware NPU (Hexagon / NeuroPilot)** | — | **Inactive by default** — proprietary vendor SDKs conflict with `GPL-3.0-only` and Android Bionic isolates `/vendor/lib64/`. |

**Verify your tablet's silicon in 5 seconds:**
1. Open **`DECK › DSP/AI` › `STUDIO FORGE`**.
2. Tap **`PROBE SILICON`** (executes both `INT8` and `FP32` probes safely off the audio thread).
3. Tap **`COPY REPORT`** to inspect active delegate status, preloaded LiteRT libraries, compile/infer latency, and native runtime log lines.
4. Use the 1-tap **`DL P4` / `DL P5` / `DL P6` / `DL P7`** buttons to install verified official GitHub packs directly into `Documents/FrankenLuccaWorkspace/data/ai_models/`.

---

## 4. V1 Maintenance LTS Stack & Quality Verification

FrankenLucca Unleashed **`v5.62` LTS** and FrankenLucca Studio **`5.5.17` LTS** (`versionCode = 88`) ship with hardened runtime, shrinking, and continuous-integration guarantees:

- **Shrunk R8 Android Release (`~22.2 MB`, `-57%` vs. unshrunk):** Single `classes.dex` with explicit keep rules for JNI, `@JavascriptInterface`, LiteRT, Room, WorkManager, and Startup; **0 Android Lint errors** enforced (`abortOnError = true`).
- **Single Shared `libfl_wasm3.so` & BLE MIDI Out:** Deduplicated `wasm3` DSO across all native loaders; `BleMidiManager` flushes `CC 120` + `CC 123` on disconnect with explicit `SecurityException` guards.
- **Automated Core & Host Verification Commands:**

```powershell
# Core static invariants, RT/FX/perf gates & ARM64 SBC cross-compile
python tools/run_qa.py --profile audit
python tools/run_qa.py --profile quick
python tools/run_qa.py --profile sbc

# Audio loudness, clarity, acoustic diversity & master sequencer batteries
python tools/run_qa.py --profile dsp
python tools/run_qa.py --profile clarity
python tools/run_qa.py --profile diversity
python tools/run_qa.py --profile seq-full

# Website auto-sync & cross-repo version lock verification
python tools/sync_website_docs.py --check
python tools/check_versions.py --target all
```

- **Continuous Integration (`6/6` Workflows):** GitHub Actions runs Core DSP QC, ARM64 Cortex-A76 SBC cross-compilation, **`ASan + UBSan`** (`5` suites incl. `test_fl_simd_unit`, `test_p0_hardening_unit`, `test_v554_f12_seq_integrity`, `test_f12_ulp3_roundtrip`, and `test_midi_file_smf`), Linux native `CLAP`/`LV2`/`VST3` DAW builds (`CTest`), GitHub Pages deployment, and Android `testDebugUnitTest` + `lintDebug`.

> **Tip:** V1 remains frozen in **Maintenance LTS** (bug fixes, security/CI upkeep, and optional surgical backports). Strategic clean-room V2 architecture work (`fl_core_t*` multi-instance, permissive/dual licensing, and active Hexagon QNN NPU) is tracked separately in [`docs/ARCHITECTURE_QUALITY_AUDIT_AND_CLEANROOM_BLUEPRINT.md`](../ARCHITECTURE_QUALITY_AUDIT_AND_CLEANROOM_BLUEPRINT.md).

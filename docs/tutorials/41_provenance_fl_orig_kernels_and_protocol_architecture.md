# Tutorial 41 — Provenance Manifests, Pure C11 `fl_orig/` Kernels & Studio `protocol/` Boundary

Prev: [40 — Live Performance Quad, `JUMP` & LTS Stack](40_live_performance_quad_quick_jump_silicon_probe_and_lts_guide.md) | [Manual Hub](../MANUAL.md) | Next: [42 — Core Protocol Dispatch Table & Native Provenance](42_core_protocol_dispatch_thin_host_and_native_provenance.md)

*Understand how FrankenLucca cleanly separates permissive third-party dependencies, solo-authored zero-GPL DSP kernels, and inherited GPL-3.0-only shells across both repositories — without changing audio output or breaking workstation workflows.*

---

## What You Will Learn
- How **`PROVENANCE_MANIFEST.json`** and **`audit_provenance.py --strict`** classify 100% of Core and Studio source files into three license buckets.
- How **`firmware/src/fl_orig/`** enforces a strict one-way isolation wall for pure C11 multi-instance synthesis, WDF filter, FX, and sequencer kernels.
- How FrankenLucca Studio splits UI state from binary SysEx framing via **`protocol/`** and **`state/`**.
- How to compile and verify every extracted kernel standalone with **`-std=c11 -O2 -Wall -Wextra -Werror`**.

---

## 1. Three-Bucket License Provenance Model

Every source file in Core (`Felucca Unleashed`) and Host (`RemoteFM1Android`) carries an explicit `SPDX-License-Identifier:` header and maps to one bucket in `PROVENANCE_MANIFEST.json`:

| Bucket | Meaning | Examples |
| :--- | :--- | :--- |
| **Bucket A — Permissive** | Reusable third-party code (`MIT`, `BSD-3`, `0BSD`, `Apache-2.0`, `MPL-2.0`) | Mutable Instruments DSP (`MIT`), Dexed `msfa` (`Apache-2.0`), `libMTSClient` (`0BSD`), `wasm3` (`MIT`), `RTNeural` (`BSD-3`) |
| **Bucket B — Isolated Zero-GPL** | Solo-authored portable code (`MPL-2.0 OR GPL-3.0-only`, zero GPL includes) | `fl_simd.h`, `fl_hal.h`, `firmware/src/fl_orig/**`, Studio `protocol/` & `state/` helpers |
| **Bucket B — Adapter on GPL** | Solo-authored glue still coupled to the GPL-3.0 host shell | Thin `eng_*.c` adapters, `ul_fx_*.h` shims, Android Compose deck cards |
| **Bucket C — Third-Party GPL** | Inherited or community `GPL-3.0-only` code (plus optional LGPL) | Core LCD/engine shell (`felucca.c`, `ui_graph.c`), `RemoteFM1` base host |

---

## 2. One-Way Isolation Architecture

Core DSP math lives inside **`firmware/src/fl_orig/`** with zero mutable globals, zero heap allocation, and zero includes of Felucca internals:

```mermaid
flowchart LR
    subgraph GPL["GPL-3.0-only Core Shell (firmware/src/)"]
        A["eng_*.c Thin Adapters"]
        B["ul_fx_*.h / ul_vapro_wdf.h Shims"]
        C["seq_pro/ul_*.h Adapters"]
    end
    subgraph ORIG["Zero-GPL Pure C11 Library (firmware/src/fl_orig/)"]
        M["fl_orig_dsp.h + fl_orig_math.h + fl_orig_wdf.h"]
        K["kernels/ (39 Engines + add512_neon_kernel.h)"]
        F["fx/ (9 Kernels: DISPR, DYNEQ, EBU R128 TP4x, TUBE RACK, FEM 3D, AMBI/VBAP, MOSAIC EMBED, SPFRZ, HTUNE)"]
        S["seq/ (9 Primitives: Aksak, FL-PAT v2, SymGroove, Canon, ChordCond, Polyrhythm, Gen Acad/Frontier, Gen Editor)"]
    end
    A --> K
    B --> F
    B --> M
    C --> S
    K --> M
    F --> M
```

**Isolation invariants enforced by `audit_provenance.py --strict`:**
- Required headers on every file under `firmware/src/fl_orig/**`:
  - `/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */`
  - `/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */`
- Forbidden includes: `core.h`, `dsp_float.h`, `ul_dsp_compat.h`, `felucca_tables.h`.
- Forbidden global symbols: `trk`, `song`, `ui.`, `ENG_MEM`, `NPART`, `NTRK`.
- All math uses deterministic pure C11 double-precision Maclaurin helpers in `fl_orig_math.h` (including `flm_softclip_adaa2`, `flm_tanh_adaa1`, `flm_hiir_2x_up`/`down`, and `flm_tri_blamp`).

---

## 3. What Lives in `firmware/src/fl_orig/`

| Subdirectory | Count | Extracted Modules |
| :--- | :---: | :--- |
| **Root Foundation** | 3 | `fl_orig_dsp.h` (vtable & voice struct), `fl_orig_math.h`, `fl_orig_wdf.h` (NR2 ladder/diode/K35/SEM + Vicanek biquads + TPT smoother) |
| **`kernels/` (Engines)** | 46 | **44 isolated engines (`45` headers incl. `voxsing_g2p`) + `ADD512` NEON core (`100%` of original solo-authored engines):** `ITER-MOD`, `WASSERSTEIN`, `PHISEM`, `PORT-HAM`, `QUANTUM`, `MORPHO-RD`, `TZFM-LPG`, `WIND-BOW`, `TEXTURA`, `RAVE-AI`, `ADD512`, `ADDITIVE-64`, `PIANO-PM`, `COLLIDE-NL`, `CHEBYSHEV`, `SUBHARM`, `LPC-BEND`, `GENDYN`, `GLISSON`, `BRASS-LIP`, `BYTEBEAT` (pure compiler + dual VM), `GRIMM`, `FRODHES`, `NOISEPRO`, `WAVELET`, `TAPE-TRON`, `PLATE-2D`, `PHASE-VOC`, `PULSAR`, `SCANNED`, `NEURAL`, `SPECTRA-SMS`, `ATTRACTOR`, `BS2`, `SEEDS`, `SWARM-3D`, `WGUIDE`, `VOXPRO`, `MOSAIC`, `VOXSING` + `VOXSING G2P`, plus **`FAUNA`**, **`VA PRO`**, **`VITALIS`**, **`GRNSM`**, and **`HYPER8 v2`** |
| **`fx/` (Effects & Spatial)** | 9 | `DISPR`, `DYNEQ`, `EBU R128 + 4× FIR True-Peak`, `TUBE RACK` (ADAA1/2), `FEM 3D` (6 cavities), `AMBI/VBAP`, `MOSAIC EMBED`, `SPFRZ`, `HTUNE` |
| **`seq/` (Sequencers)** | 9 | `Aksak` + Friberg–Sundström (2002), `FL-PAT v2`, `Symbolic Groove`, `Canon`, `Chord Conductor`, `Polyrhythm`, `SEQ GEN ACAD`, `SEQ GEN FRONTIER`, `GEN EDITOR` |

> **Design Note:** Notice that thin adapters keep Felucca-specific concerns (`preset_t` arrays, `ENG_MEM` lookup, `side` bus writes, and atomic UI pointers such as Bytebeat's `bb_user_vm[2]`) outside the pure kernel.

---

## 4. Android Studio `protocol/` & `state/` Boundary

On the Android host (`RemoteFM1Android`), UI composables never assemble raw `0xF0`/`0x7D` SysEx byte arrays. Instead, `FaceplateState.kt` delegates cleanly to focused packages:

- **`ui/faceplate/protocol/`** — `WorkstationSysEx.kt` (typed encoders, `crvFrame`, `crvAsciiFrame`) and `WorkstationSysExReplies.kt` (reply parser).
- **`ui/faceplate/state/`** — `WorkstationDeckModels.kt` (immutable Compose state models) and `WorkstationEngineCatalog.kt` (engine/wavetable metadata).
- Verified on every build by **`ProtocolBoundaryTest`** and **`audit_static_invariants.py`** (`49/49` Kotlin `P_*` constants matched against `core.h`).

---

## 5. Try This Right Now — Verify Isolation Yourself

Run the provenance gate, static invariants, and strict standalone C11 compilation test from `Felucca Unleashed/`:

```powershell
# 1. Inspect exact Bucket A / B / C LOC counts & check zero leaks
python tools/audit_provenance.py --strict --report

# 2. Run all 13 static invariant gates (incl. provenance + website sync)
python tools/audit_static_invariants.py

# 3. Compile & run the standalone pure C11 test suite (zero Felucca headers, -Werror)
clang -std=c11 -O2 -Wall -Wextra -Werror `
  -Ifirmware/src/fl_orig -Ifirmware/src `
  tests/test_fl_orig_kernels_standalone.c -lm `
  -o build/test_fl_orig_kernels_standalone
./build/test_fl_orig_kernels_standalone
```

Every test instantiates **two concurrent voices** (220 Hz & 440 Hz), checks finite non-silent stereo output, and proves bit-for-bit deterministic repeatability — the same binary test runs on Linux `ASan+UBSan` CI and ARM64 Cortex-A76 NEON cross-compilation.

---

## Next Steps
- Continue to [Tutorial 42 — Core Protocol Dispatch Table, Thin-Host Boundary & Native Provenance](42_core_protocol_dispatch_thin_host_and_native_provenance.md).
- Explore the full refactoring ledger and Clean-Room V2 blueprint in [`docs/ARCHITECTURE_QUALITY_AUDIT_AND_CLEANROOM_BLUEPRINT.md`](../ARCHITECTURE_QUALITY_AUDIT_AND_CLEANROOM_BLUEPRINT.md).

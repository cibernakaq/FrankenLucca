# Tutorial 42 — Core Protocol Dispatch Table, Thin-Host Boundary & Native Provenance

Prev: [41 — Provenance Manifests, Pure C11 `fl_orig/` Kernels & Studio `protocol/` Boundary](41_provenance_fl_orig_kernels_and_protocol_architecture.md) | [Manual Hub](../MANUAL.md) | Next: [43 — Complete Engine Kernel Isolation (`fl_orig/`), Callback Injection & Modular Core Splits](43_tier2c_full_engine_isolation_and_god_file_modularity.md)

*See how FrankenLucca routes `ED_CRV` control commands through a constant-time C dispatch table, enforces a strict `protocol/` boundary on Android, shares pure C11 `fl_orig/` helpers directly with native C++ code, and audits license provenance across every Kotlin, C, and C++ file.*

---

## What You Will Learn
- How `editor_crv.c` dispatches `ED_CRV` opcodes in **O(1)** via **`ed_crv_dispatch_fn()` (`tbl[128]`)** and dedicated handler files.
- How **FrankenLucca Studio** separates Compose UI screens from binary SysEx framing via **`ui/faceplate/protocol/`** (including `V548ParitySysEx.kt`).
- How Android native C++ (`SymbolicGrooveEngine.cpp`) reuses pure C11 zero-GPL primitives directly from **`firmware/src/fl_orig/`**.
- How **`PROVENANCE_MANIFEST.json`** and **`audit_provenance.py --strict`** scan both repos end-to-end, including `native/rfmcore/`.

---

## 1. Constant-Time `ED_CRV` Dispatch in Core (`editor_crv.c`)

All host-to-core workstation commands arrive over SysEx command `99` (`ED_CRV`) and enter `ed_crv_handle()`. Rather than branching through one monolithic `if/else` chain, `editor_crv.c` routes opcodes `0..127` through a static function-pointer table:

```mermaid
flowchart LR
    SYS["SysEx cmd 99 (ED_CRV)"] --> TBL["ed_crv_dispatch_fn() tbl[128]"]
    TBL -->|op 37| FXPERF["ed_crv_fx_perf.c (THROW / PERFORM / Beatmaking)"]
    TBL -->|op 94| OP94["ed_crv_op94_v5.c (WaveScan, Forge v2, Parity Hubs)"]
    TBL -->|op 117| FXPERF2["ed_crv_fx_perf.c (4x4 Punch-In FX Pads)"]
    TBL -->|other ops| CORE["editor_crv.c Handlers (SMAT, RST, Compare, MIDI)"]
```

| File | Primary Opcodes | Responsibility |
| :--- | :--- | :--- |
| `firmware/src/unleashed/caravel/editor_crv.c` | `tbl[128]` + core ops | Central O(1) dispatcher and validation boundary |
| `firmware/src/unleashed/caravel/ed_crv_op94_v5.c` | `op 94` (sub-ops `0..68+`) | `WaveScan`, `Studio Forge v2`, `MOSAIC`, engine parity hubs |
| `firmware/src/unleashed/caravel/ed_crv_fx_perf.c` | `op 37`, `op 117` | `THROW`/`PERFORM`/beatmaking & `4×4` punch-in FX pads |

> **Why this matters:** Adding or auditing an opcode touches a focused handler file instead of a 3,200-line function. Layer-0 invariants (`audit_static_invariants.py`) and QA suites inspect both `editor_crv.c` and `ed_crv_op94_v5.c` together.

---

## 2. Android Studio Thin-Host `protocol/` Boundary

Compose UI cards in **`RemoteFM1Android`** never construct raw `0xF0` / `0x7D` SysEx byte arrays. All framing, packing, and reply decoding live inside **`app/src/main/java/com/quixotic7/remotefm1/ui/faceplate/protocol/`**:

- **`WorkstationSysEx.kt`** — typed encoders (`crvFrame`, `crvAsciiFrame`), track/engine selectors, Live Performance Quad (`op 112 sub 15`), and `P_*` constants matched `49/49` against `core.h`.
- **`WorkstationSysExReplies.kt`** — decoders for telemetry, `SMAT 40`, `Compare A/B`, `JUMP`, and FX/Master readouts.
- **`V548ParitySysEx.kt`** (`MPL-2.0 OR GPL-3.0-only`) — parity data models and encoders for `WaveScan` (`94/46`), `MOSAIC` (`94/52`), `WSEQ`/`SEEDS`/`VECTOR`/`TONEWHEEL`/`SUBHARM` (`94/64..68`), `MORPHO-RD` (`96`), `Guitar Artic` (`98`), and Core page introspection (`112/9..11`).

**Clean import contract:**
- UI cards in `ui/faceplate/deck/` import models and encoders from `com.quixotic7.remotefm1.ui.faceplate.protocol.*`.
- **`ProtocolBoundaryTest`** guards against raw SysEx byte leaks returning to UI files.

---

## 3. Sharing Pure C11 `fl_orig/` Kernels with Android Native C++

Isolated headers under **`firmware/src/fl_orig/`** carry zero Felucca shell dependencies (`core.h`, `trk[]`, `song`), so other targets include them directly with a single header include:

```cpp
// RemoteFM1Android/native/rfmcore/SymbolicGrooveEngine.cpp
// Built with FL_HAS_ORIG_SYMGROOVE=1 and include path ${FL_ROOT}/firmware/src
int snapped = fl_sg_snap_mask(midiNote, scaleMask, root);
```

This keeps scale quantization identical between the Core C sequencers and Android native C++ helpers with zero duplicated logic. The same isolation principle now covers **`59` standalone zero-GPL modules** across `kernels/`, `fx/`, and `seq/`.

---

## 4. Unified Cross-Repo Provenance Scanning

`tools/audit_provenance.py --strict --report` enforces `SPDX-License-Identifier:` headers and license bucket classification across **every** source file in both repositories:

- **Core (`Felucca Unleashed`):** scans `firmware/src/`, `platform/`, and `daw/`, blocking any `fl_orig/` file that references GPL headers or global state. Explicit `BUCKET_C_THIRD_PARTY_GPL` overrides in `PROVENANCE_MANIFEST.json` mark third-party-derived adapters (`ul_vapro_wdf.h`, `eng_surge.c`, `eng_hex.c`).
- **Host (`RemoteFM1Android`):** scans **both** `app/src/main/java/` **and** `native/rfmcore/**/*.{c,cc,cpp,h,hpp}` (`254` files total), ensuring C++ DSP/test glue stays just as transparent as Kotlin code.

---

## 5. Try This Right Now

Run all three boundary checks from **`Felucca Unleashed/`**:

```powershell
# 1. Verify full Core + Studio (incl. native/rfmcore/) SPDX & zero-leak status
python tools/audit_provenance.py --strict --report

# 2. Confirm P_* parity, ED_CRV dispatch reachability & website doc sync
python tools/audit_static_invariants.py

# 3. Compile & run ALL 59 isolated pure C11 modules standalone (-Werror)
clang -std=c11 -O2 -Wall -Wextra -Werror `
  -Ifirmware/src/fl_orig -Ifirmware/src `
  tests/test_fl_orig_kernels_standalone.c -lm `
  -o build/test_fl_orig_kernels_standalone
./build/test_fl_orig_kernels_standalone
```

For the Android protocol boundary test, run from **`RemoteFM1Android/`**:

```powershell
.\gradlew.bat testDebugUnitTest --tests "*.ProtocolBoundaryTest" --no-daemon
```

---

## Next Steps
- Continue to [Tutorial 43 — Complete Engine Kernel Isolation (`fl_orig/`), Callback Injection & Modular Core Splits](43_tier2c_full_engine_isolation_and_god_file_modularity.md) to inspect the final 5 isolated engines (`FAUNA`, `VA PRO`, `VITALIS`, `GRNSM`, `HYPER8 v2`) and modular Core splits.
- Review the full three-bucket LOC breakdown and Clean-Room V2 roadmap in [`docs/ARCHITECTURE_QUALITY_AUDIT_AND_CLEANROOM_BLUEPRINT.md`](../ARCHITECTURE_QUALITY_AUDIT_AND_CLEANROOM_BLUEPRINT.md).
- Return to [Tutorial 41](41_provenance_fl_orig_kernels_and_protocol_architecture.md) for the foundational isolation rules and header list.

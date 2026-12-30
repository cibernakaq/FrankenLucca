# Tutorial 43 — Complete Engine Kernel Isolation (`fl_orig/`), Callback Injection & Modular Core Splits

Prev: [42 — Core Protocol Dispatch Table, Thin-Host Boundary & Native Provenance](42_core_protocol_dispatch_thin_host_and_native_provenance.md) | [Manual](../MANUAL.md)

*See how FrankenLucca isolates 100% of its solo-authored synthesis engines as pure zero-GPL C11 kernels under `firmware/src/fl_orig/kernels/`, keeps third-party GPL caches cleanly decoupled via callbacks and raw pointers, and splits its largest unity-build files with zero audio drift.*

---

## What You Will Learn

- How **`firmware/src/fl_orig/`** holds **`71` isolated zero-GPL Core files (`36,498` LOC, `9.2%`)**, including **`46` pure C11 kernel headers** covering **100% of FrankenLucca's original synthesis engines**.
- How **callback and raw-buffer injection** isolates engines that interact with external GPL tables, wavetable caches, or multisample pools (`#55 HYPER8 v2`, `#61 VITALIS`, `#56 VA PRO`, `#50 GRNSM`, `#62 FAUNA`).
- How the modular Core splits (**`ui_graph_panels_hd.c`**, **`project_f12.c`**, **`fx_buses.c`**) trim **`4,163` LOC** from the three largest unity-build files without changing memory layouts or runtime behavior.
- How **`do_fade` voice-steal gating** prevents double-fade clicks across `#86 COLLIDE-NL`, `#71 TZFM-LPG`, and `#82 PLATE-2D`, and how `diff_engine_audio_qa.py` proves **`+0.00 dLUFS`** preservation.

---

## 1. The Callback & Buffer-Injection Pattern (Zero-GPL Boundary)

Every file inside `firmware/src/fl_orig/` carries `SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only`, zero Felucca globals (`trk[]`, `song`, `ui.`, `ENG_MEM`, `NPART`, `NTRK`), zero heap allocation, and zero includes of GPL headers (`core.h`, `dsp_float.h`, `ul_vapro_wdf.h`, `fmx_mipmap.h`, `ul_wt_cache.h`, `ul_multisample.h`).

When an engine mixes solo-authored DSP math with a GPL-licensed filter, mipmap table, or sample pool, the **thin adapter** owns the GPL resource and passes plain C pointers or function callbacks into the pure kernel:

```mermaid
flowchart LR
    subgraph ADAPT["Thin GPL Adapter (firmware/src/unleashed/)"]
        A1["trk[] / voice_t / vmod_t / Presets"]
        A2["GPL Deps: ul_vapro_wdf.h, fmx_mipmap.h,\nul_wt_cache.h, ul_multisample.h"]
    end
    subgraph PURE["Pure Zero-GPL C11 Kernel (firmware/src/fl_orig/kernels/)"]
        K1["fl_*_note_on() / fl_*_render_f32()\nZero Globals · Zero Heap · SIMD NEON/SSE2"]
    end
    A1 -->|"raw params + float/int16 buffers"| K1
    A2 -->|"function callbacks (e.g. mip_band_fn)"| K1
    K1 -->|"stereo float32 / voice state"| A1
```

| Engine | Pure C11 Kernel (`fl_orig/kernels/`) | Kernel LOC | Adapter LOC (After Split) | GPL Boundary Kept in Adapter |
| :--- | :--- | :---: | :---: | :--- |
| **`#62 FAUNA`** | `fauna_kernel.h` | `2,276` | `eng_fauna.c` (`357`) | `ul_fna2_cfg`, `ENG_FAUNA`, `94` presets |
| **`#56 VA PRO`** | `vapro_kernel.h` | `313` | `eng_vapro.c` (`1,036`) | `ul_vapro_wdf.h` (Surge `sst-filters`), presets |
| **`#61 VITALIS`** | `vitalis_spectral_kernel.h` | `1,070` | `eng_vitalis.c` (`2,064`) | `ul_wt_cache.h`, `vitalis_ext_wt.h`, UI vis helpers |
| **`#50 GRNSM`** | `grnsm_kernel.h` | `834` | `eng_grnsm.c` (`618`) | `ul_multisample.h`, `ul_wave3_bridge.h`, live-in ring |
| **`#55 HYPER8 v2`** | `hyper8_kernel.h` | `1,997` | `eng_hyper8.c` (`2,630`) | `fmx_mipmap.h` via `legacy_wave_fn` / `mip_band_fn` callbacks |

> **Subtle Parity Tip:** When porting DSP math out of `dsp_float.h`, verify exact transfer curves. For example, `fm_tanh_adaa2()` maps to `flm_softclip_adaa2()` in `fl_orig_math.h` (cubic C1 soft clipper), not `flm_tanh_adaa2()` — matching the curve keeps **`+0.00 dLUFS`** and **`+0.0%` centroid** drift.

---

## 2. Modular Core Splits (Preserving Unity-Build Order)

To keep the three largest Core files readable and maintainable without altering unity-build inclusion order, static visibility, or `.f12` memory layouts, cohesive blocks live in dedicated companion files included at the exact same line with balanced `#if/#endif` depth:

| Original Core File | Before → After | Extracted Module | LOC Saved | Purpose |
| :--- | :---: | :--- | :---: | :--- |
| `firmware/src/ui_graph.c` | `8,826 → 6,971` | `firmware/src/ui_graph_panels_hd.c` | `−1,855` | Right-side HD LCD panels (`FX`, `ENV`, `LFO`, `ARP`, `SCENE`) |
| `firmware/src/project.c` | `4,697 → 2,969` | `firmware/src/project_f12.c` | `−1,728` | Extended `.f12` project serializer & loader |
| `firmware/src/fx.c` | `3,524 → 2,944` | `firmware/src/fx_buses.c` | `−580` | Global chorus/delay/reverb bus router & `IT_*` enum |

Tooling that inspects `fx.c` directly for the `IT_N` enum (`tools/audit_static_invariants.py` and `tools/sync_github_about.py`) automatically reads or inlines `fx_buses.c` so static parity checks stay green.

---

## 3. Click-Free Voice Stealing (`do_fade`) & Acoustic Diversity

When a polyphonic engine reuses a voice slot, `voice.c` calls `voice_steal_fade()` **before** `e->note_on()`. It renders 64 fade-out samples into `steal_buf[]` and zeroes `v->env` and `v->env_out`. If the engine kernel unconditionally injects its own internal fade on top of `steal_buf[]`, the two fades collide and create a metallic click.

Passing an explicit `do_fade = (v->env != 0 || v->env_out != 0)` flag from the adapter into the kernel keeps voice stealing seamless across **`#86 COLLIDE-NL`**, **`#71 TZFM-LPG`**, and **`#82 PLATE-2D`**:

- **`#86 COLLIDE-NL` (`MAGNETIC SPRING`, `pi=28`):** diff-note retrigger `maxD2 = 0.0083` (`< 0.0550`).
- **`#71 TZFM-LPG` (`pi=0`):** poly-steal boundary `maxD2 = 0.0531` (`< 0.0650`).
- **`#82 PLATE-2D` (`AMBIENT PLATE PAD`, `pi=15`):** poly-steal boundary `maxD2 = 0.0606` (`< 0.0650`).
- **`#94 QUANTUM` (`24` presets):** differentiating `11 PACKET SCATTER` and `20 TUNNEL BEATS` passes all **5/5** gates in `test_v539_targeted_fixes_qa` (`mean=1.389 >= 1.300`, `min=0.604 >= 0.550`).

---

## 4. Try It Right Now

Run these four deterministic checks from `Felucca Unleashed/` to verify provenance, static invariants, zero acoustic drift, and full Core parity:

```bash
# 1. Verify 0 NO_SPDX headers and 0 fl_orig GPL/global leaks across Core + Studio
python tools/audit_provenance.py --strict --report

# 2. Verify IT_N (62), Kotlin P_* parity, catalog mirror, trim LUT, docs sync & provenance
python tools/audit_static_invariants.py

# 3. Compare a saved master_qc CSV snapshot against the latest render
python tools/diff_engine_audio_qa.py --base before.csv --curr build/qc_master_latest.csv

# 4. Run the Layer 1 audit suite (17/17 checks: FX, parallel RT perf, stress, seq, parity)
python tools/run_qa.py --profile audit
```

---

Prev: [42 — Core Protocol Dispatch Table, Thin-Host Boundary & Native Provenance](42_core_protocol_dispatch_thin_host_and_native_provenance.md) | [User Manual](../MANUAL.md) | Next: [44 — V1 Gold: Portable SIMD Optimization, 65/65 Isolation & Parser Fuzz CI](44_v1_gold_simd_top6_isolation_and_parser_fuzz_ci.md)

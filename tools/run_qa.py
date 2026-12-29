#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Unified cross-platform QA runner for FrankenLucca Unleashed.

Profiles:
  quick  - header-leak check, RT-audio safety scan, local ARM64 Cortex-A76 NEON
           codegen check, test_fl_simd_unit (SIMD + scalar),
           test_multicore_voice_safety, test_p5_noclick_release, platform/ CTest
  dsp    - header/RT checks + test_fl_simd_unit + all mandatory audio audits
           (supports fast single-engine iteration with --engine <id|name>)
  bench  - per-engine DSP CPU benchmark (supports --engine <id|name>)
  sbc    - header-leak check, RT-audio safety scan, local ARM64 Cortex-A76 NEON
           codegen check, platform/ strict C11 build + CTest, version lock check
  all    - sbc + dsp + bench

Examples:
  python tools/run_qa.py --profile quick
  python tools/run_qa.py --profile dsp --engine WAVELET
  python tools/run_qa.py --profile bench --engine HYPER8
  python tools/run_qa.py --profile sbc
"""

from __future__ import annotations

import argparse
from concurrent.futures import ThreadPoolExecutor
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path
from typing import Dict, List, Optional, Tuple

ROOT = Path(__file__).resolve().parents[1]
HOST_DIR = ROOT / "build" / "host"
GEN_DIR = ROOT / "build" / "gen"
PLAT_DIR = ROOT / "build" / "platform"

FORBIDDEN_HDR_RE = re.compile(
    r'^\s*#\s*include\s*[<"](jni\.h|android/|windows\.h|winsock2?\.h)[>"]',
    re.MULTILINE | re.IGNORECASE,
)

COMMENT_RE = re.compile(r"/\*.*?\*/|//[^\n]*", re.DOTALL)
RT_FORBIDDEN_RE = re.compile(
    r"(?<![.\w])(?<!->)\b(?:(malloc|calloc|realloc|printf|fopen|pthread_mutex_lock)\s*\(|(free)\s*\(\s*[^)\s])"
)
# Explicit offline loader / diagnostic files in firmware/src/ that run outside the RT audio callback.
RT_OFFLINE_ALLOWLIST = {
    "ul_voc_decoders.c",
    "ul_midi_linear.c",
    "ul_stress_bench.c",
    "userdsp_wasm.cpp",
}


def _find_windows_tools() -> Tuple[Optional[str], Optional[str], Optional[str], Optional[str]]:
    """Return (vcvars_bat, clang, cmake, ctest) on Windows."""
    vcvars = None
    for c in [
        Path(r"C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"),
        Path(r"C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"),
        Path(r"C:\Program Files\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"),
    ]:
        if c.is_file():
            vcvars = str(c)
            break

    clang = shutil.which("clang")
    if not clang:
        p = Path(r"C:\Program Files\LLVM\bin\clang.exe")
        if p.is_file():
            clang = str(p)

    cmake = shutil.which("cmake")
    ctest = shutil.which("ctest")
    if not cmake:
        for base in [
            Path(r"C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin"),
            Path(r"C:\Program Files\CMake\bin"),
            Path(os.environ.get("LOCALAPPDATA", "")) / "Android" / "Sdk" / "cmake",
        ]:
            if (base / "cmake.exe").is_file():
                cmake = str(base / "cmake.exe")
                ctest = str(base / "ctest.exe") if (base / "ctest.exe").is_file() else ctest
                break
            if base.is_dir() and base.name == "cmake":
                for sub in sorted(base.iterdir(), reverse=True):
                    cbin = sub / "bin" / "cmake.exe"
                    if cbin.is_file():
                        cmake = str(cbin)
                        ct = sub / "bin" / "ctest.exe"
                        if ct.is_file():
                            ctest = str(ct)
                        break
                if cmake:
                    break
    return vcvars, clang, cmake, ctest


def _find_arm64_cc() -> Optional[str]:
    """Locate an ARM64 cross-compiler (aarch64-linux-gnu-gcc or Android NDK aarch64 clang)."""
    for name in ("aarch64-linux-gnu-gcc", "aarch64-linux-gnu-clang"):
        found = shutil.which(name)
        if found:
            return found

    ndk_roots: List[Path] = []
    for env_key in ("ANDROID_NDK_HOME", "ANDROID_NDK_ROOT"):
        val = os.environ.get(env_key)
        if val and Path(val).is_dir():
            ndk_roots.append(Path(val))
    sdk_cands = [
        Path(os.environ.get("ANDROID_SDK_ROOT", "")),
        Path(os.environ.get("ANDROID_HOME", "")),
        Path(os.environ.get("LOCALAPPDATA", "")) / "Android" / "Sdk",
        Path.home() / "Android" / "Sdk",
        Path.home() / "Library" / "Android" / "sdk",
    ]
    for sdk in sdk_cands:
        ndk_dir = sdk / "ndk"
        if ndk_dir.is_dir():
            ndk_roots.extend(sorted(ndk_dir.iterdir(), reverse=True))

    host_tags = ["windows-x86_64", "linux-x86_64", "darwin-x86_64", "darwin-aarch64"]
    suffix = ".cmd" if os.name == "nt" else ""
    for ndk in ndk_roots:
        for tag in host_tags:
            bdir = ndk / "toolchains" / "llvm" / "prebuilt" / tag / "bin"
            if not bdir.is_dir():
                continue
            cands = sorted(bdir.glob(f"aarch64-linux-android*-clang{suffix}"), reverse=True)
            if cands:
                return str(cands[0])
    return None


def _run_cmd(cmd: str | List[str], *, use_vcvars: Optional[str] = None, cwd: Path = ROOT) -> Tuple[int, str, float]:
    t0 = time.monotonic()
    if os.name == "nt" and use_vcvars:
        full_cmd = f'call "{use_vcvars}" >nul && {cmd}'
        proc = subprocess.run(full_cmd, shell=True, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    elif isinstance(cmd, list):
        proc = subprocess.run(cmd, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    else:
        proc = subprocess.run(cmd, shell=True, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    return proc.returncode, proc.stdout or "", time.monotonic() - t0


def check_header_leaks() -> Tuple[bool, str, float]:
    t0 = time.monotonic()
    src_root = ROOT / "firmware" / "src"
    hits: List[str] = []
    for p in src_root.rglob("*"):
        if p.suffix.lower() not in (".c", ".cc", ".cpp", ".h", ".hpp"):
            continue
        txt = p.read_text(encoding="utf-8", errors="ignore")
        for m in FORBIDDEN_HDR_RE.finditer(txt):
            line = txt[: m.start()].count("\n") + 1
            hits.append(f"{p.relative_to(ROOT)}:{line}: {m.group(0).strip()}")
    dt = time.monotonic() - t0
    if hits:
        return False, "Forbidden platform headers in firmware/src/:\n" + "\n".join(hits), dt
    return True, "0 forbidden platform headers in firmware/src/", dt


def check_rt_audio_safety() -> Tuple[bool, str, float]:
    t0 = time.monotonic()
    src_root = ROOT / "firmware" / "src"
    hits: List[str] = []
    scanned = 0
    for p in src_root.rglob("*"):
        if p.suffix.lower() not in (".c", ".cc", ".cpp", ".h", ".hpp"):
            continue
        if p.name in RT_OFFLINE_ALLOWLIST:
            continue
        scanned += 1
        raw = p.read_text(encoding="utf-8", errors="ignore")
        # Replace comments with newline-preserving spaces so line numbers remain exact.
        stripped = COMMENT_RE.sub(lambda m: "\n" * m.group(0).count("\n"), raw)
        for m in RT_FORBIDDEN_RE.finditer(stripped):
            fn = m.group(1) or m.group(2)
            line = stripped[: m.start()].count("\n") + 1
            hits.append(f"{p.relative_to(ROOT)}:{line}: forbidden RT call '{fn}(...)'")
    dt = time.monotonic() - t0
    if hits:
        return False, "RT-audio safety violations:\n" + "\n".join(hits[:25]), dt
    return True, f"0 RT-audio alloc/lock/I/O violations across {scanned} DSP source files", dt


def check_arm64_neon_codegen() -> Tuple[bool, str, float]:
    t0 = time.monotonic()
    cc = _find_arm64_cc()
    if not cc:
        return True, "SKIPPED (no local aarch64 cross-compiler / Android NDK found; covered in CI)", time.monotonic() - t0

    with tempfile.TemporaryDirectory() as td:
        asm_out = Path(td) / "test_fl_simd_arm64.s"
        cmd_simd = [
            cc,
            "-O3",
            "-mcpu=cortex-a76",
            "-Wall",
            "-Wextra",
            "-Werror",
            f"-I{ROOT / 'firmware' / 'src'}",
            "-S",
            str(ROOT / "tests" / "test_fl_simd_unit.c"),
            "-o",
            str(asm_out),
        ]
        rc, out, _ = _run_cmd(cmd_simd)
        if rc != 0:
            return False, f"ARM64 NEON compile failed:\n{out[-1200:]}", time.monotonic() - t0

        asm_txt = asm_out.read_text(encoding="utf-8", errors="ignore")
        vec_hits = len(re.findall(r"\bv\d+\.4s\b", asm_txt))
        has_fpcr = "fpcr" in asm_txt.lower()
        if vec_hits == 0:
            return False, "ARM64 assembly contained 0 NEON .4s vector instructions!", time.monotonic() - t0

        cmd_hal = [
            cc,
            "-O2",
            "-mcpu=cortex-a76",
            "-std=c11",
            "-Wall",
            "-Wextra",
            "-Werror",
            f"-I{ROOT / 'platform'}",
            "-fsyntax-only",
            str(ROOT / "platform" / "sbc_host_stub.c"),
        ]
        rc2, out2, _ = _run_cmd(cmd_hal)
        if rc2 != 0:
            return False, f"ARM64 platform/ (fl_hal.h + sbc_host_stub.c) strict C11 check failed:\n{out2[-1000:]}", time.monotonic() - t0

    cc_name = Path(cc).name
    return (
        True,
        f"{cc_name} (-O3 -mcpu=cortex-a76): {vec_hits} NEON .4s vector ops, fpcr={has_fpcr}, platform/ C11 clean",
        time.monotonic() - t0,
    )


def ensure_generated_tables() -> Tuple[bool, str]:
    tables_h = GEN_DIR / "felucca_tables.h"
    if tables_h.is_file():
        return True, "build/gen/felucca_tables.h present"
    GEN_DIR.mkdir(parents=True, exist_ok=True)
    tools = ROOT / "tools"
    gens = [
        [sys.executable, str(tools / "gen_aa_font.py"), str(GEN_DIR / "ui_fonts.h"), "--preset", "inter-tight"],
        [sys.executable, str(tools / "gen_aa_font.py"), str(GEN_DIR / "ui_fonts_hd.h"), "--preset", "inter-tight-hd"],
        [sys.executable, str(tools / "gen_aa_icons.py"), str(GEN_DIR / "ui_icons.h")],
        [sys.executable, str(tools / "gen_aa_keycaps.py"), str(GEN_DIR / "ui_keycaps.h")],
        [sys.executable, str(tools / "gen_ui_palettes.py"), str(GEN_DIR / "ui_palettes.h")],
        [sys.executable, str(tools / "gen_tables.py"), str(GEN_DIR / "felucca_tables.h")],
        [sys.executable, str(tools / "gen_fm6_patches.py"), str(GEN_DIR / "felucca_fm6.h")],
        [sys.executable, str(tools / "gen_samples.py"), str(GEN_DIR / "felucca_samples.h")],
        [sys.executable, str(tools / "gen_adpcm.py"), str(GEN_DIR / "felucca_adpcm.h")],
    ]
    for g in gens:
        rc, out, _ = _run_cmd(g)
        if rc != 0:
            return False, f"Generator failed ({' '.join(g)}):\n{out[-800:]}"
    return True, "Generated build/gen/* tables"


def mi_lib_path() -> Path:
    return HOST_DIR / "mi_obj" / ("mi_dsp.lib" if os.name == "nt" else "libmi_dsp.a")


MI_SOURCES = [
    "mi_synth.cc",
    "mi_fx.cc",
    "ul_neural_ddsp.cc",
    "stmlib/dsp/atan.cc",
    "stmlib/dsp/units.cc",
    "stmlib/utils/random.cc",
    "plaits/resources.cc",
    "plaits/dsp/chords/chord_bank.cc",
    "plaits/dsp/engine/bass_drum_engine.cc",
    "plaits/dsp/engine/fm_engine.cc",
    "plaits/dsp/engine/grain_engine.cc",
    "plaits/dsp/engine/hi_hat_engine.cc",
    "plaits/dsp/engine/modal_engine.cc",
    "plaits/dsp/engine/noise_engine.cc",
    "plaits/dsp/engine/particle_engine.cc",
    "plaits/dsp/engine/snare_drum_engine.cc",
    "plaits/dsp/engine/speech_engine.cc",
    "plaits/dsp/engine/string_engine.cc",
    "plaits/dsp/engine/virtual_analog_engine.cc",
    "plaits/dsp/engine2/chiptune_engine.cc",
    "plaits/dsp/engine2/phase_distortion_engine.cc",
    "plaits/dsp/engine2/six_op_engine.cc",
    "plaits/dsp/engine2/string_machine_engine.cc",
    "plaits/dsp/engine2/virtual_analog_vcf_engine.cc",
    "plaits/dsp/engine2/wave_terrain_engine.cc",
    "plaits/dsp/fm/algorithms.cc",
    "plaits/dsp/fm/dx_units.cc",
    "plaits/dsp/physical_modelling/modal_voice.cc",
    "plaits/dsp/physical_modelling/resonator.cc",
    "plaits/dsp/physical_modelling/string.cc",
    "plaits/dsp/physical_modelling/string_voice.cc",
    "plaits/dsp/speech/lpc_speech_synth.cc",
    "plaits/dsp/speech/lpc_speech_synth_controller.cc",
    "plaits/dsp/speech/lpc_speech_synth_phonemes.cc",
    "plaits/dsp/speech/lpc_speech_synth_words.cc",
    "plaits/dsp/speech/naive_speech_synth.cc",
    "plaits/dsp/speech/sam_speech_synth.cc",
    "elements/resources.cc",
    "elements/dsp/multistage_envelope.cc",
    "elements/dsp/ominous_voice.cc",
    "rings/resources.cc",
    "rings/dsp/fm_voice.cc",
    "rings/dsp/part.cc",
    "rings/dsp/resonator.cc",
    "rings/dsp/string.cc",
    "braids/analog_oscillator.cc",
    "braids/digital_oscillator.cc",
    "braids/macro_oscillator.cc",
    "braids/resources.cc",
    "beads/resources.cc",
    "beads/dsp/delay_clock.cc",
    "beads/dsp/delay_controller.cc",
    "beads/dsp/mu_law.cc",
    "beads/dsp/processor.cc",
    "beads/dsp/synth.cc",
    "beads/dsp/trigger_generator.cc",
    "clouds/resources.cc",
    "clouds/dsp/correlator.cc",
    "clouds/dsp/granular_processor.cc",
    "clouds/dsp/mu_law.cc",
    "clouds/dsp/pvoc/frame_transformation.cc",
    "clouds/dsp/pvoc/phase_vocoder.cc",
    "clouds/dsp/pvoc/stft.cc",
    "warps/resources.cc",
    "warps/dsp/filter_bank.cc",
    "warps/dsp/modulator.cc",
    "warps/dsp/oscillator.cc",
    "warps/dsp/vocoder.cc",
]


def ensure_mi_lib(rebuild: bool) -> Tuple[bool, str]:
    lib = mi_lib_path()
    if lib.is_file() and not rebuild:
        return True, f"Using cached {lib.relative_to(ROOT)}"
    if os.name == "nt":
        bat = HOST_DIR / "build_mi.bat"
        if bat.is_file():
            rc, out, _ = _run_cmd(f'call "{bat}"')
            return rc == 0, out[-1200:] if rc != 0 else f"Built {lib.relative_to(ROOT)}"
        return False, f"Missing {lib} and {bat}"

    cxx = shutil.which("clang++") or shutil.which("g++")
    ar = shutil.which("llvm-ar") or shutil.which("ar")
    if not cxx or not ar:
        return False, "Missing clang++/g++ or ar for building libmi_dsp.a"

    obj_dir = lib.parent
    obj_dir.mkdir(parents=True, exist_ok=True)
    mi_root = ROOT / "firmware" / "src" / "unleashed" / "mi"
    incs = [
        f"-I{mi_root}",
        f"-I{ROOT / 'firmware' / 'src' / 'unleashed' / 'lote23'}",
        f"-I{ROOT / 'third_party'}",
        f"-I{ROOT / 'third_party' / 'signalsmith-dsp'}",
        f"-I{ROOT / 'third_party' / 'signalsmith-stretch'}",
        f"-I{ROOT / 'third_party' / 'chowdsp_wdf' / 'single_include'}",
        f"-I{ROOT / 'third_party' / 'RTNeural'}",
    ]

    def _compile_mi(rel: str) -> Tuple[int, str, Path]:
        std = "-std=c++17" if rel in ("mi_synth.cc", "ul_neural_ddsp.cc") else "-std=c++14"
        obj = obj_dir / (rel.replace("/", "_").replace(".", "_") + ".o")
        cmd = [cxx, "-c", "-O2", std, "-DTEST=1", "-D_USE_MATH_DEFINES", "-DRTNEURAL_STL=1", "-w"] + incs + [str(mi_root / rel), "-o", str(obj)]
        rc, out, _ = _run_cmd(cmd)
        return rc, out, obj

    with ThreadPoolExecutor(max_workers=max(2, os.cpu_count() or 4)) as pool:
        objs_res = list(pool.map(_compile_mi, MI_SOURCES))
    for rc, out, _ in objs_res:
        if rc != 0:
            return False, f"MI C++ compile failed:\n{out[-1200:]}"

    if lib.is_file():
        lib.unlink()
    rc, out, _ = _run_cmd([ar, "rcs", str(lib)] + [str(o) for _, _, o in objs_res])
    if rc != 0:
        return False, f"ar failed:\n{out[-800:]}"
    return True, f"Built {lib.relative_to(ROOT)} ({len(objs_res)} objects)"


def _latest_core_mtime() -> float:
    latest = 0.0
    for folder in (ROOT / "firmware" / "src", ROOT / "platform", GEN_DIR):
        if not folder.is_dir():
            continue
        for p in folder.rglob("*"):
            if p.suffix.lower() in (".c", ".cc", ".cpp", ".h", ".hpp"):
                try:
                    mt = p.stat().st_mtime
                    if mt > latest:
                        latest = mt
                except OSError:
                    pass
    return latest


def compile_c_target(
    name: str,
    sources: List[str],
    *,
    extra_flags: List[str] | None = None,
    link_mi: bool = True,
    force_compile: bool = False,
    core_mtime: float = 0.0,
    vcvars: Optional[str] = None,
    clang: Optional[str] = None,
) -> Tuple[bool, Path, str, float]:
    HOST_DIR.mkdir(parents=True, exist_ok=True)
    ext = ".exe" if os.name == "nt" else ""
    exe = HOST_DIR / f"{name}{ext}"

    if not force_compile and exe.is_file():
        exe_mt = exe.stat().st_mtime
        dep_mt = core_mtime
        for s in sources:
            sp = ROOT / s
            if sp.is_file():
                dep_mt = max(dep_mt, sp.stat().st_mtime)
        if link_mi and mi_lib_path().is_file():
            dep_mt = max(dep_mt, mi_lib_path().stat().st_mtime)
        if exe_mt >= dep_mt:
            return True, exe, "cached", 0.0

    cc = clang or shutil.which("clang") or shutil.which("gcc")
    if not cc:
        return False, exe, "No C compiler (clang/gcc) found", 0.0

    flags = [
        "-O2",
        "-ffp-contract=off",
        "-Ibuild/gen",
        "-Ifirmware/src",
        "-Ifirmware/hal",
        "-Ifirmware/bsp/chip",
        "-Ifirmware/bsp/boards/fm1",
        "-Iplatform",
        "-I.",
        "-Wno-unused-function",
        "-Wno-comment",
    ]
    if os.name == "nt":
        flags.extend(["-D_CRT_SECURE_NO_WARNINGS", "-Wno-undefined-internal"])
    if extra_flags:
        flags.extend(extra_flags)

    libs = [str(mi_lib_path())] if link_mi else []
    if os.name != "nt":
        if link_mi:
            libs.append("-lstdc++")
        libs.extend(["-lm", "-lpthread"])

    if os.name == "nt" and vcvars:
        parts = [f'"{cc}"'] + flags + [f'"{s}"' for s in sources] + [f'"{l}"' for l in libs] + ["-o", f'"{exe}"']
        rc, out, dt_c = _run_cmd(" ".join(parts), use_vcvars=vcvars)
    else:
        rc, out, dt_c = _run_cmd([cc] + flags + sources + libs + ["-o", str(exe)])
    if rc != 0:
        return False, exe, f"COMPILE FAILED ({name}):\n{out[-1600:]}", dt_c
    return True, exe, "compiled", dt_c


def run_compiled_target(exe: Path, run_args: List[str] | None = None) -> Tuple[bool, str, float]:
    rc, out, dt_r = _run_cmd([str(exe)] + (run_args or []))
    tail = "\n".join(out.strip().splitlines()[-12:])
    return rc == 0, tail, dt_r


def run_platform_ctest(vcvars: Optional[str], cmake: Optional[str], ctest: Optional[str]) -> Tuple[bool, str, float]:
    t0 = time.monotonic()
    cmake_bin = cmake or shutil.which("cmake")
    ctest_bin = ctest or shutil.which("ctest")
    if not cmake_bin:
        return False, "cmake not found on system", 0.0
    PLAT_DIR.mkdir(parents=True, exist_ok=True)
    if not (PLAT_DIR / "CMakeCache.txt").is_file():
        rc, out, _ = _run_cmd(f'"{cmake_bin}" -S platform -B build/platform', use_vcvars=vcvars if os.name == "nt" else None)
        if rc != 0:
            return False, f"platform cmake configure failed:\n{out[-1000:]}", time.monotonic() - t0
    rc, out, _ = _run_cmd(f'"{cmake_bin}" --build build/platform --config Release', use_vcvars=vcvars if os.name == "nt" else None)
    if rc != 0:
        return False, f"platform cmake build failed:\n{out[-1000:]}", time.monotonic() - t0
    if ctest_bin:
        rc, out, _ = _run_cmd(
            f'"{ctest_bin}" --test-dir build/platform -C Release --output-on-failure',
            use_vcvars=vcvars if os.name == "nt" else None,
        )
        return rc == 0, "\n".join(out.strip().splitlines()[-8:]), time.monotonic() - t0
    return True, "Built build/platform (ctest not found)", time.monotonic() - t0


def main() -> int:
    ap = argparse.ArgumentParser(description="Unified FrankenLucca Unleashed QA runner.")
    ap.add_argument("--profile", choices=("quick", "dsp", "speech", "vocal", "diversity", "clarity", "bench", "sbc", "audit", "seq-full", "all", "realism", "tablet-smoke", "tablet-full"), default="quick")
    ap.add_argument("--engine", default=None, help="Fast filter by engine ID or name (e.g. 83, WAVELET, HYPER8)")
    ap.add_argument("--rebuild-mi", action="store_true", help="Force rebuild of mi_dsp static library")
    ap.add_argument("--force-compile", action="store_true", help="Force recompilation of C test binaries")
    ap.add_argument("--json", type=Path, default=None, help="Optional path to write JSON summary")
    args = ap.parse_args()

    vcvars, clang, cmake, ctest = (
        _find_windows_tools()
        if os.name == "nt"
        else (None, shutil.which("clang"), shutil.which("cmake"), shutil.which("ctest"))
    )
    results: List[Dict[str, object]] = []

    def record(name: str, ok: bool, detail: str, sec: float = 0.0) -> None:
        status = "PASS" if ok else "FAIL"
        print(f"[{status}] {name} ({sec:.2f}s)", flush=True)
        if detail:
            for line in detail.splitlines():
                print(f"       {line}", flush=True)
        results.append({"check": name, "ok": ok, "seconds": round(sec, 3), "detail": detail})

    want_sbc = args.profile in ("quick", "sbc", "all")
    want_dsp = args.profile in ("dsp", "all")
    want_speech = args.profile in ("speech", "all")
    want_vocal = args.profile in ("vocal", "all")
    want_diversity = args.profile in ("diversity", "all")
    want_clarity = args.profile in ("clarity", "all")
    want_quick_dsp = args.profile == "quick"
    want_bench = args.profile in ("bench", "all")
    want_audit = args.profile in ("audit", "all")
    want_seq_full = args.profile in ("seq-full", "all")
    want_realism = args.profile == "realism"
    want_tablet = args.profile in ("tablet-smoke", "tablet-full")

    if want_tablet:
        tier = "smoke" if args.profile == "tablet-smoke" else "full"
        ps1 = ROOT / ".agents" / "plugins" / "frankenlucca-devkit" / "skills" / "tablet-release-deploy" / "scripts" / "run_tablet_qa.ps1"
        t0_t = time.monotonic()
        rc_t, out_t, _ = _run_cmd(["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", str(ps1), "-Tier", tier])
        record(f"tablet_qa_{tier}", rc_t == 0, "\n".join(out_t.strip().splitlines()[-15:]), time.monotonic() - t0_t)
        return 0 if rc_t == 0 else 1

    if want_quick_dsp or want_sbc:
        t0_c = time.monotonic()
        cat_p = ROOT / "data_pack" / "factory_catalog.json"
        if cat_p.is_file():
            cat_d = json.loads(cat_p.read_text(encoding="utf-8"))
            bad = [p["name"] for p in cat_d.get("presets", []) if any(ch.islower() for ch in p.get("name", ""))]
            record("preset_names_caps", len(bad) == 0, f"{len(bad)} lowercase preset names across {cat_d.get('preset_count', 0)} presets" + (f": {bad[:5]}" if bad else ""), time.monotonic() - t0_c)
        else:
            record("preset_names_caps", False, "data_pack/factory_catalog.json missing", time.monotonic() - t0_c)

    # Always run instant static safety gates on quick, sbc, dsp, all
    if want_sbc or want_dsp:
        ok, msg, dt = check_header_leaks()
        record("header_leaks", ok, msg, dt)
        ok, msg, dt = check_rt_audio_safety()
        record("rt_audio_safety", ok, msg, dt)

    if want_sbc:
        ok, msg, dt = check_arm64_neon_codegen()
        record("arm64_cortex_a76_neon", ok, msg, dt)
        ok, msg, dt = run_platform_ctest(vcvars, cmake, ctest)
        record("platform_ctest", ok, msg, dt)
        if args.profile in ("sbc", "all"):
            rc, out, dt = _run_cmd([sys.executable, str(ROOT / "tools" / "check_versions.py"), "--target", "felucca"])
            record("check_versions", rc == 0, out.strip(), dt)

    if want_quick_dsp or want_dsp or want_speech or want_vocal or want_bench or want_realism or want_seq_full:
        ok, msg = ensure_generated_tables()
        record("gen_tables", ok, msg)
        if ok:
            ok, msg = ensure_mi_lib(args.rebuild_mi)
            record("mi_dsp_lib", ok, msg)

    # Assemble C test targets & compile them in parallel
    c_jobs: List[Tuple[str, str, List[str], Optional[List[str]], List[str], bool]] = []
    # tuple: (display_name, bin_name, sources, extra_cflags, run_args, link_mi)

    if want_audit:
        t0_a = time.monotonic()
        rc_a, out_a, _ = _run_cmd([sys.executable, str(ROOT / "tools" / "audit_static_invariants.py")])
        record("audit_static_invariants", rc_a == 0, out_a.strip(), time.monotonic() - t0_a)
        c_jobs.extend([
            ("test_all_fx_qa", "test_all_fx_qa", ["tests/test_all_fx_qa.c", "platform/fl_mc_posix.c"], None, [], True),
            ("test_parallel_perf_qa", "test_parallel_perf_qa", ["tests/test_parallel_perf_qa.c", "platform/fl_mc_posix.c"], None, [], True),
            ("test_stress_bench_unit", "test_stress_bench_unit", ["tests/test_stress_bench_unit.c", "platform/fl_mc_posix.c"], None, [], True),
            ("test_sequencer_exhaustive_qa", "test_sequencer_exhaustive_qa", ["tests/test_sequencer_exhaustive_qa.c", "platform/fl_mc_posix.c"], None, [], True),
            ("test_fx_env_lfo_arp_exhaustive_qa", "test_fx_env_lfo_arp_exhaustive_qa", ["tests/test_fx_env_lfo_arp_exhaustive_qa.c", "platform/fl_mc_posix.c"], None, [], True),
            ("test_v547_lcd_bridges_qa", "test_v547_lcd_bridges_qa", ["tests/test_v547_lcd_bridges_qa.c"], None, [], True),
            ("test_v547_forge_autoload_qa", "test_v547_forge_autoload_qa", ["tests/test_v547_forge_autoload_qa.c"], None, [], True),
            ("test_ola5_spatial_fem_qa", "test_ola5_spatial_fem_qa", ["tests/test_ola5_spatial_fem_qa.c"], None, [], False),
            ("test_add512_qa", "test_add512_qa", ["tests/test_add512_qa.c"], None, [], False),
            ("test_v548_parity_qa", "test_v548_parity_qa", ["tests/test_v548_parity_qa.c"], None, [], False),
            ("test_v549_flagship_qa", "test_v549_flagship_qa", ["tests/test_v549_flagship_qa.c"], None, [], False),
            ("test_v554_fx_smat_sss_stability", "test_v554_fx_smat_sss_stability", ["tests/test_v554_fx_smat_sss_stability.c"], None, [], False),
            ("test_v554_f12_seq_integrity", "test_v554_f12_seq_integrity", ["tests/test_v554_f12_seq_integrity.c"], None, [], False),
            ("test_seq_academic_and_bugs_qa", "test_seq_academic_and_bugs_qa", ["tests/test_seq_academic_and_bugs_qa.c"], None, [], False),
            ("test_unified_gen_architect_qa", "test_unified_gen_architect_qa", ["tests/test_unified_gen_architect_qa.c"], None, [], False),
            ("test_seq_master_battery_qa", "test_seq_master_battery_qa", ["tests/test_seq_master_battery_qa.c", "platform/fl_mc_posix.c"], None, [], True),
        ])

    if want_seq_full:
        if not want_audit:
            t0_a = time.monotonic()
            rc_a, out_a, _ = _run_cmd([sys.executable, str(ROOT / "tools" / "audit_static_invariants.py")])
            record("audit_static_invariants", rc_a == 0, out_a.strip(), time.monotonic() - t0_a)
        t0_p7 = time.monotonic()
        rc_p7, out_p7, _ = _run_cmd([sys.executable, str(ROOT / "tests" / "test_p7_symbolic_groove_pack.py")])
        record("test_p7_symbolic_groove_pack", rc_p7 == 0, "\n".join(out_p7.strip().splitlines()[-10:]), time.monotonic() - t0_p7)
        if not want_audit:
            c_jobs.extend([
                ("test_seq_master_battery_qa", "test_seq_master_battery_qa", ["tests/test_seq_master_battery_qa.c", "platform/fl_mc_posix.c"], None, [], True),
                ("test_unified_gen_architect_qa", "test_unified_gen_architect_qa", ["tests/test_unified_gen_architect_qa.c"], None, [], False),
                ("test_seq_academic_and_bugs_qa", "test_seq_academic_and_bugs_qa", ["tests/test_seq_academic_and_bugs_qa.c"], None, [], False),
                ("test_sequencer_exhaustive_qa", "test_sequencer_exhaustive_qa", ["tests/test_sequencer_exhaustive_qa.c", "platform/fl_mc_posix.c"], None, [], True),
                ("test_v554_f12_seq_integrity", "test_v554_f12_seq_integrity", ["tests/test_v554_f12_seq_integrity.c"], None, [], False),
            ])

    if want_quick_dsp or want_dsp:
        c_jobs.append(("test_fl_simd_unit (native)", "test_fl_simd_unit_native", ["tests/test_fl_simd_unit.c"], None, [], False))
        c_jobs.append(("test_fl_simd_unit (scalar)", "test_fl_simd_unit_scalar", ["tests/test_fl_simd_unit.c"], ["-DFL_SIMD_FORCE_SCALAR=1"], [], False))

    if want_quick_dsp:
        c_jobs.append(("test_multicore_voice_safety", "test_multicore_voice_safety", ["tests/test_multicore_voice_safety.c", "platform/fl_mc_posix.c"], None, [], True))
        c_jobs.append(("test_seq_academic_and_bugs_qa", "test_seq_academic_and_bugs_qa", ["tests/test_seq_academic_and_bugs_qa.c"], None, [], False))
        c_jobs.append(("test_unified_gen_architect_qa", "test_unified_gen_architect_qa", ["tests/test_unified_gen_architect_qa.c"], None, [], False))
        c_jobs.append(("test_seq_master_battery_qa", "test_seq_master_battery_qa", ["tests/test_seq_master_battery_qa.c", "platform/fl_mc_posix.c"], None, [], True))
    if want_quick_dsp or want_dsp:
        c_jobs.append(("test_p5_noclick_release", "test_p5_noclick_release", ["tests/test_p5_noclick_release.c"], None, [], True))

    eng_args = ["--engine", args.engine] if args.engine else []
    if want_dsp:
        qc_csv = "build/qc_engine_latest.csv" if args.engine else "build/qc_master_latest.csv"
        c_jobs.extend([
            ("test_audio_quality_master_qc", "test_audio_quality_master_qc", ["tests/test_audio_quality_master_qc.c"], None, ["--dump-csv", qc_csv, "--strict"] + eng_args, True),
            ("test_all64_rms_audit", "test_all64_rms_audit", ["tests/test_all64_rms_audit.c"], None, list(eng_args), True),
            ("test_all_engines_melody_poly_audit", "test_all_engines_melody_poly_audit", ["tests/test_all_engines_melody_poly_audit.c"], None, list(eng_args), True),
            ("test_all69_preset_distinctness", "test_all69_preset_distinctness", ["tests/test_all69_preset_distinctness.c"], None, list(eng_args), True),
            ("test_all69_noclick_poly_seq", "test_all69_noclick_poly_seq", ["tests/test_all69_noclick_poly_seq.c"], None, list(eng_args), True),
        ])
        if not args.engine:
            c_jobs.append(("test_multicore_voice_safety", "test_multicore_voice_safety", ["tests/test_multicore_voice_safety.c", "platform/fl_mc_posix.c"], None, [], True))
            c_jobs.append(("test_v525_anti_whine_poly_qa", "test_v525_anti_whine_poly_qa", ["tests/test_v525_anti_whine_poly_qa.c", "platform/fl_mc_posix.c"], None, [], True))
            c_jobs.append(("test_v530_moog_modular_qa", "test_v530_moog_modular_qa", ["tests/test_v530_moog_modular_qa.c", "platform/fl_mc_posix.c"], None, [], True))
            c_jobs.append(("test_speech_engine_qa", "test_speech_engine_qa", ["tests/test_speech_engine_qa.c", "platform/fl_mc_posix.c"], None, [], True))
            c_jobs.append(("test_pitch_monotonicity_qa", "test_pitch_monotonicity_qa", ["tests/test_pitch_monotonicity_qa.c", "platform/fl_mc_posix.c"], None, [], True))
            c_jobs.append(("test_geno_evolve_qa", "test_geno_evolve_qa", ["tests/test_geno_evolve_qa.c", "platform/fl_mc_posix.c"], None, [], True))
            c_jobs.append(("test_dsl_qa", "test_dsl_qa", ["tests/test_dsl_qa.c", "platform/fl_mc_posix.c"], None, [], True))
            c_jobs.append(("test_cross_morph_qa", "test_cross_morph_qa", ["tests/test_cross_morph_qa.c", "platform/fl_mc_posix.c"], None, [], True))
            c_jobs.append(("test_string_artic_qa", "test_string_artic_qa", ["tests/test_string_artic_qa.c", "platform/fl_mc_posix.c"], None, [], True))
            c_jobs.append(("test_microtonal_sethares_spfrz_qa", "test_microtonal_sethares_spfrz_qa", ["tests/test_microtonal_sethares_spfrz_qa.c", "platform/fl_mc_posix.c"], None, [], True))
            c_jobs.append(("test_midi_lib_qa", "test_midi_lib_qa", ["tests/test_midi_lib_qa.c", "platform/fl_mc_posix.c"], None, [], True))
            c_jobs.append(("test_hiphop_beatmaking_qa", "test_hiphop_beatmaking_qa", ["tests/test_hiphop_beatmaking_qa.c", "platform/fl_mc_posix.c"], None, [], True))
            c_jobs.append(("test_electro_charango_genres_qa", "test_electro_charango_genres_qa", ["tests/test_electro_charango_genres_qa.c", "platform/fl_mc_posix.c"], None, [], True))
            c_jobs.append(("test_sequencer_exhaustive_qa", "test_sequencer_exhaustive_qa", ["tests/test_sequencer_exhaustive_qa.c", "platform/fl_mc_posix.c"], None, [], True))
            c_jobs.append(("test_fx_env_lfo_arp_exhaustive_qa", "test_fx_env_lfo_arp_exhaustive_qa", ["tests/test_fx_env_lfo_arp_exhaustive_qa.c", "platform/fl_mc_posix.c"], None, [], True))

    if want_dsp and not args.engine:
        # Gate 1 (v5.25): 44.1 -> 48 kHz resampler.h imaging rejection check when sibling Studio repo is present
        studio_dir = next((p for p in (ROOT.parent / "FrankenLucca-Studio", ROOT.parent / "RemoteFM1Android") if p.is_dir()), ROOT.parent / "RemoteFM1Android")
        resamp_h = studio_dir / "native" / "rfmcore" / "resampler.h"
        if not resamp_h.is_file():
            resamp_h = studio_dir / "vendor" / "FM1VST" / "engine" / "resampler.h"
        if resamp_h.is_file() and clang:
            t0_r = time.monotonic()
            test_cpp = ROOT / "build" / "test_resampler_v525.cpp"
            test_exe = ROOT / "build" / ("test_resampler_v525.exe" if os.name == "nt" else "test_resampler_v525")
            test_cpp.parent.mkdir(parents=True, exist_ok=True)
            test_cpp.write_text(
                f'#include <cmath>\n#include <cstdio>\n#include <vector>\n'
                f'#include "{resamp_h.as_posix()}"\n'
                f'static double goertzel(const std::vector<double>& x, int start, int n, double fs, double f) {{\n'
                f'  double w = 2.0 * 3.14159265358979323846 * f / fs;\n'
                f'  double c = 2.0 * std::cos(w), s1 = 0, s2 = 0;\n'
                f'  for (int i = 0; i < n; ++i) {{\n'
                f'    double win = 0.5 - 0.5 * std::cos(2.0 * 3.14159265358979323846 * i / (n - 1));\n'
                f'    double s0 = x[start + i] * win + c * s1 - s2; s2 = s1; s1 = s0;\n'
                f'  }}\n'
                f'  return std::sqrt(s1 * s1 + s2 * s2 - c * s1 * s2) * 4.0 / n;\n'
                f'}}\n'
                f'int main() {{\n'
                f'  const double fsi = 44100.0, fso = 48000.0;\n'
                f'  const double freqs[] = {{8000.0, 10000.0, 12000.0, 15000.0, 18000.0}};\n'
                f'  int fails = 0;\n'
                f'  for (double f : freqs) {{\n'
                f'    Lagrange4 rs; rs.reset(fsi, fso);\n'
                f'    std::vector<double> out;\n'
                f'    double ph = 0.0, inc = 2.0 * 3.14159265358979323846 * f / fsi;\n'
                f'    int nout = 16384;\n'
                f'    for (int i = 0; i < nout; ++i) {{\n'
                f'      while (rs.need() > 0) {{\n'
                f'        float s = (float)std::sin(ph); rs.push(s, s); ph += inc;\n'
                f'      }}\n'
                f'      float l = 0, r = 0; rs.take(l, r);\n'
                f'      out.push_back((double)l);\n'
                f'    }}\n'
                f'    double af = goertzel(out, 2048, 8192, fso, f);\n'
                f'    double f_img = f + 3900.0;\n'
                f'    double ai = goertzel(out, 2048, 8192, fso, f_img);\n'
                f'    double rej = 20.0 * std::log10(std::max(ai, 1e-12) / std::max(af, 1e-12));\n'
                f'    bool ok = rej <= -78.0;\n'
                f'    if (!ok) fails++;\n'
                f'    std::printf("  [%s] %.0fHz -> img %.0fHz: %.1f dBc\\n", ok ? "PASS" : "FAIL", f, f_img, rej);\n'
                f'  }}\n'
                f'  return fails ? 1 : 0;\n'
                f'}}\n',
                encoding="utf-8",
            )
            clang_cxx = str(Path(clang).with_name("clang++.exe" if os.name == "nt" else "clang++"))
            cmd_cxx: str | List[str] = (
                f'"{clang_cxx}" -O2 -std=c++17 "{test_cpp}" -o "{test_exe}"'
                if os.name == "nt"
                else [clang_cxx, "-O2", "-std=c++17", str(test_cpp), "-o", str(test_exe)]
            )
            rc_c, out_c, _ = _run_cmd(cmd_cxx, use_vcvars=vcvars if os.name == "nt" else None)
            if rc_c != 0:
                record("resampler_44k_48k_rejection", False, out_c[-800:], time.monotonic() - t0_r)
            else:
                rc_r, out_r, _ = _run_cmd([str(test_exe)])
                record("resampler_44k_48k_rejection", rc_r == 0, out_r.strip(), time.monotonic() - t0_r)

    if want_speech:
        t0_sp = time.monotonic()
        ok_sp, exe_sp, msg_sp, dt_sp = compile_c_target(
            "test_speech_engine_qa",
            ["tests/test_speech_engine_qa.c", "platform/fl_mc_posix.c"],
            link_mi=True,
            force_compile=args.force_compile,
            core_mtime=_latest_core_mtime(),
            vcvars=vcvars,
            clang=clang,
        )
        if not ok_sp:
            record("speech_engine_s1_s10", False, msg_sp, dt_sp)
        else:
            rc_sp, out_sp, _ = _run_cmd([sys.executable, str(ROOT / "tools" / "audit_speech_intelligibility.py"), "--bin", str(exe_sp)])
            record("speech_engine_s1_s10", rc_sp == 0, out_sp.strip(), time.monotonic() - t0_sp)

    if want_vocal:
        c_jobs.append(("test_vocal_academic_qa", "test_vocal_academic_qa", ["tests/test_vocal_academic_qa.c", "platform/fl_mc_posix.c"], None, [], True))

    if want_diversity:
        c_jobs.append(("test_preset_diversity_matrix", "test_preset_diversity_matrix", ["tests/test_preset_diversity_matrix.c"], None, ["--dump-csv", "build/preset_diversity_latest.csv"], True))

    if want_clarity:
        t0_cl = time.monotonic()
        ok_cl, exe_cl, msg_cl, dt_cl = compile_c_target(
            "test_engine_clarity_distortion_qa",
            ["tests/test_engine_clarity_distortion_qa.c"],
            force_compile=args.force_compile,
            core_mtime=_latest_core_mtime(),
            vcvars=vcvars,
            clang=clang,
        )
        if not ok_cl:
            record("clarity_engine_and_presets", False, msg_cl, dt_cl)
        else:
            cl_csv = ROOT / "build" / "clarity_engine_latest.csv"
            rc_c1, out_c1, _ = _run_cmd([str(exe_cl), "--dump-csv", str(cl_csv)] + eng_args)
            rc_c2, out_c2, _ = _run_cmd([sys.executable, str(ROOT / "tools" / "audit_audio_clarity.py"), "--eng-csv", str(cl_csv)])
            tail_c1 = "\n".join(out_c1.strip().splitlines()[-3:])
            record("clarity_engine_and_presets", rc_c1 == 0 and rc_c2 == 0, (tail_c1 + "\n" + out_c2.strip()).strip(), time.monotonic() - t0_cl)

    if want_bench:
        bench_csv = "build/dsp_cpu_bench_engine.csv" if args.engine else "build/dsp_cpu_bench_latest.csv"
        c_jobs.append(("test_dsp_cpu_bench", "test_dsp_cpu_bench", ["tests/test_dsp_cpu_bench.c"], None, ["--csv", bench_csv] + eng_args, True))

    if want_realism:
        t0_rl = time.monotonic()
        ok_rl, exe_rl, msg_rl, dt_rl = compile_c_target(
            "test_real_instrument_realism_qa",
            ["tests/test_real_instrument_realism_qa.c"],
            force_compile=args.force_compile,
            core_mtime=_latest_core_mtime(),
            vcvars=vcvars,
            clang=clang,
        )
        if not ok_rl:
            record("realism_db_report", False, msg_rl, dt_rl)
        else:
            rc_r1, out_r1, _ = _run_cmd([str(exe_rl)])
            csv_p = ROOT / "build" / "realism_metrics.csv"
            csv_p.parent.mkdir(parents=True, exist_ok=True)
            csv_p.write_text(out_r1, encoding="utf-8")
            rc_r2, out_r2, _ = _run_cmd([sys.executable, str(ROOT / "tools" / "eval_instrument_realism.py"), str(csv_p)])
            record("realism_db_report", rc_r1 == 0 and rc_r2 == 0, out_r2.strip(), time.monotonic() - t0_rl)

    if c_jobs:
        core_mt = _latest_core_mtime()

        def _build_one(job: Tuple[str, str, List[str], Optional[List[str]], List[str], bool]):
            dname, bname, srcs, eflags, rargs, lmi = job
            ok_c, exe_p, c_msg, dt_c = compile_c_target(
                bname,
                srcs,
                extra_flags=eflags,
                link_mi=lmi,
                force_compile=args.force_compile,
                core_mtime=core_mt,
                vcvars=vcvars,
                clang=clang,
            )
            return dname, ok_c, exe_p, c_msg, dt_c, rargs

        max_w = min(len(c_jobs), max(2, (os.cpu_count() or 4) // 2))
        with ThreadPoolExecutor(max_workers=max_w) as pool:
            built_jobs = list(pool.map(_build_one, c_jobs))

        for dname, ok_c, exe_p, c_msg, dt_c, rargs in built_jobs:
            label = f"{dname} [engine={args.engine}]" if (args.engine and "--engine" in rargs) else dname
            if not ok_c:
                record(label, False, c_msg, dt_c)
                continue
            ok_r, r_msg, dt_r = run_compiled_target(exe_p, rargs)
            record(label, ok_r, r_msg, dt_c + dt_r)

    passed = sum(1 for r in results if r["ok"])
    failed = len(results) - passed
    summary = {
        "profile": args.profile,
        "engine": args.engine,
        "passed": passed,
        "failed": failed,
        "checks": results,
    }
    if args.json:
        args.json.parent.mkdir(parents=True, exist_ok=True)
        args.json.write_text(json.dumps(summary, indent=2), encoding="utf-8")

    tag = f"{args.profile}, engine={args.engine}" if args.engine else args.profile
    print(f"\n=== QA summary ({tag}): {passed} passed, {failed} failed ===", flush=True)
    return 0 if failed == 0 else 1


if __name__ == "__main__":
    raise SystemExit(main())

#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Cross-platform builder & test runner for the Felucca Unleashed WebAssembly demo.

Builds build/emu/{felucca.wasm, index.html, worklet.js, fonts/} using Emscripten
(auto-detecting emcc/em++ / emsdk on Windows, macOS, and Linux) and runs
`node web/emu/emu_test.mjs build/emu/felucca.wasm`.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
from html.parser import HTMLParser
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path
from typing import Dict, List, Optional, Tuple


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


def repo_root() -> Path:
    return Path(__file__).resolve().parent.parent


def candidate_emsdk_dirs(root: Path) -> List[Path]:
    cands: List[Path] = []
    env_emsdk = os.environ.get("EMSDK")
    if env_emsdk:
        cands.append(Path(env_emsdk))
    cands.extend([
        root / ".tools" / "emsdk",
        root.parent / "FM-1 CFW 2 RFM1" / ".tools" / "emsdk",
        Path("C:/emsdk"),
        Path("D:/emsdk"),
        Path.home() / "emsdk",
        Path.home() / ".emsdk",
        Path("/opt/emsdk"),
        Path("/usr/local/emsdk"),
    ])
    seen = set()
    out: List[Path] = []
    for p in cands:
        try:
            exists = p.exists()
            is_d = p.is_dir() if exists else False
            rp = p.resolve() if exists else p
        except OSError:
            continue
        if str(rp) not in seen and is_d:
            seen.add(str(rp))
            out.append(p)
    return out


def find_first_glob(base: Path, pattern: str) -> Optional[Path]:
    matches = sorted(base.glob(pattern))
    return matches[0] if matches else None


def resolve_toolchain(root: Path) -> Tuple[str, str, Optional[str], Dict[str, str]]:
    env = os.environ.copy()
    is_win = sys.platform == "win32"
    emcc_names = ("emcc.exe", "emcc.bat", "emcc") if is_win else ("emcc",)
    emxx_names = ("em++.exe", "em++.bat", "em++") if is_win else ("em++",)
    node_name = "node.exe" if is_win else "node"

    emcc = shutil.which("emcc")
    emxx = shutil.which("em++")
    node = shutil.which("node")
    extra_path: List[str] = []

    if not emcc or not emxx or not node:
        for sdk in candidate_emsdk_dirs(root):
            upstream_em = sdk / "upstream" / "emscripten"
            cand_emcc = next((upstream_em / nm for nm in emcc_names if (upstream_em / nm).is_file()), None)
            cand_emxx = next((upstream_em / nm for nm in emxx_names if (upstream_em / nm).is_file()), None)
            if not emcc and cand_emcc:
                emcc = str(cand_emcc)
            if not emxx and cand_emxx:
                emxx = str(cand_emxx)
            if cand_emcc or cand_emxx:
                env.setdefault("EMSDK", str(sdk))
                em_cfg = sdk / ".emscripten"
                if em_cfg.is_file():
                    env.setdefault("EM_CONFIG", str(em_cfg))
                extra_path.extend([str(sdk), str(upstream_em)])
                llvm_bin = sdk / "upstream" / "bin"
                if llvm_bin.is_dir():
                    extra_path.append(str(llvm_bin))
                py_exe = find_first_glob(sdk, f"python/*/python{'.exe' if is_win else ''}")
                if py_exe:
                    env.setdefault("EMSDK_PYTHON", str(py_exe))
                    extra_path.append(str(py_exe.parent))

            cand_node = (
                find_first_glob(sdk, f"node/*/bin/{node_name}")
                or find_first_glob(sdk, f"node/*/{node_name}")
            )
            if not node and cand_node and cand_node.is_file():
                node = str(cand_node)
                env.setdefault("EMSDK_NODE", node)
                extra_path.append(str(cand_node.parent))

            if emcc and emxx and node:
                break

    if extra_path:
        env["PATH"] = os.pathsep.join(extra_path + [env.get("PATH", "")])

    if not emcc or not emxx:
        raise SystemExit(
            "build_web_emu: could not find emcc/em++ (Emscripten). "
            "Install emsdk or set EMSDK / add emcc to PATH."
        )
    return emcc, emxx, node, env


def read_firmware_version(root: Path) -> str:
    felucca_c = root / "firmware" / "src" / "felucca.c"
    text = felucca_c.read_text(encoding="utf-8", errors="replace")
    m = re.search(r'^#define\s+FELUCCA_VERSION\s+"([^"]+)"', text, re.MULTILINE)
    if not m:
        raise SystemExit(f"build_web_emu: FELUCCA_VERSION not found in {felucca_c}")
    return m.group(1)


class _ScriptExtractor(HTMLParser):
    """Collect inline <script> blocks and whether each is an ES module."""

    def __init__(self) -> None:
        super().__init__(convert_charrefs=False)
        self.scripts: List[Tuple[bool, str]] = []
        self._in_script = False
        self._is_module = False
        self._skip_src = False
        self._buf: List[str] = []

    def handle_starttag(self, tag: str, attrs: List[Tuple[str, Optional[str]]]) -> None:
        if tag.lower() == "script":
            attr_map = {k.lower(): (v or "") for k, v in attrs}
            self._in_script = True
            self._is_module = attr_map.get("type", "").strip().lower() == "module"
            self._skip_src = "src" in attr_map
            self._buf = []

    def handle_data(self, data: str) -> None:
        if self._in_script and not self._skip_src:
            self._buf.append(data)

    def handle_endtag(self, tag: str) -> None:
        if tag.lower() == "script" and self._in_script:
            body = "".join(self._buf)
            if not self._skip_src and body.strip():
                self.scripts.append((self._is_module, body))
            self._in_script = False
            self._buf = []


def check_js_syntax(node: Optional[str], env: Dict[str, str], out_dir: Path) -> None:
    if not node:
        raise SystemExit("build_web_emu: node not found (required for JS syntax check)")
    index_html = out_dir / "index.html"
    worklet_js = out_dir / "worklet.js"

    parser = _ScriptExtractor()
    parser.feed(index_html.read_text(encoding="utf-8"))
    parser.close()
    if not parser.scripts:
        raise SystemExit(f"build_web_emu: no inline <script> blocks found in {index_html}")

    with tempfile.TemporaryDirectory() as tmp:
        tmp_dir = Path(tmp)
        for idx, (is_module, body) in enumerate(parser.scripts):
            ext = ".mjs" if is_module else ".js"
            script_path = tmp_dir / f"index_script_{idx}{ext}"
            script_path.write_text(body, encoding="utf-8")
            res = subprocess.run(
                [node, "--check", str(script_path)],
                env=env,
                capture_output=True,
                text=True,
            )
            if res.returncode != 0:
                raise SystemExit(
                    f"build_web_emu: JS syntax error in {index_html} <script> #{idx} ({'module' if is_module else 'classic'}):\n"
                    f"{res.stderr or res.stdout}"
                )

    res = subprocess.run(
        [node, "--check", str(worklet_js)],
        env=env,
        capture_output=True,
        text=True,
    )
    if res.returncode != 0:
        raise SystemExit(
            f"build_web_emu: JS syntax error in {worklet_js}:\n{res.stderr or res.stdout}"
        )
    print(f"emu: JS syntax ok ({len(parser.scripts)} <script> blocks in index.html + worklet.js)")


def compile_mi_sources(
    emxx: str,
    env: Dict[str, str],
    mi_dir: Path,
    obj_dir: Path,
    opt: str,
    extra_cflags: List[str],
) -> List[Path]:
    root = repo_root()
    obj_dir.mkdir(parents=True, exist_ok=True)
    flags_stamp = obj_dir / ".flags"
    flags_sig = f"{opt}|{' '.join(extra_cflags)}"
    force_rebuild = not flags_stamp.is_file() or flags_stamp.read_text(encoding="utf-8") != flags_sig
    jobs: List[Tuple[Path, Path]] = []
    objs: List[Path] = []
    for rel in MI_SOURCES:
        src = mi_dir / rel
        obj = obj_dir / (rel.replace("/", "_") + ".o")
        objs.append(obj)
        if force_rebuild or not obj.is_file() or obj.stat().st_mtime < src.stat().st_mtime:
            jobs.append((src, obj))

    if jobs:
        print(f"emu: compiling {len(jobs)} Mutable Instruments C++ units...")

        def _build_one(item: Tuple[Path, Path]) -> None:
            src, obj = item
            cmd = [
                emxx,
                opt,
                "-ffp-contract=off",
                "-std=c++17",
                "-w",
                *extra_cflags,
                "-DTEST=1",
                "-D_USE_MATH_DEFINES",
                "-DRTNEURAL_STL=1",
                f"-I{mi_dir}",
                f"-I{mi_dir.parent / 'lote23'}",
                f"-I{root / 'third_party'}",
                f"-I{root / 'third_party' / 'signalsmith-linear'}",
                f"-I{root / 'third_party' / 'signalsmith-dsp'}",
                f"-I{root / 'third_party' / 'signalsmith-stretch'}",
                f"-I{root / 'third_party' / 'chowdsp_wdf' / 'single_include'}",
                f"-I{root / 'third_party' / 'RTNeural'}",
                "-c",
                str(src),
                "-o",
                str(obj),
            ]
            subprocess.run(cmd, env=env, check=True)

        workers = min(len(jobs), max(2, os.cpu_count() or 4))
        with ThreadPoolExecutor(max_workers=workers) as pool:
            list(pool.map(_build_one, jobs))

    if force_rebuild:
        flags_stamp.write_text(flags_sig, encoding="utf-8")

    return objs


def generate_headers(root: Path) -> None:
    gen_dir = root / "build" / "gen"
    gen_dir.mkdir(parents=True, exist_ok=True)
    tools = root / "tools"
    cmds = [
        [tools / "gen_aa_font.py", gen_dir / "ui_fonts.h", "--preset", "inter-tight"],
        [tools / "gen_aa_font.py", gen_dir / "ui_fonts_hd.h", "--preset", "inter-tight-hd"],
        [tools / "gen_aa_icons.py", gen_dir / "ui_icons.h"],
        [tools / "gen_aa_keycaps.py", gen_dir / "ui_keycaps.h"],
        [tools / "gen_ui_palettes.py", gen_dir / "ui_palettes.h"],
        [tools / "gen_tables.py", gen_dir / "felucca_tables.h"],
        [tools / "gen_fm6_patches.py", gen_dir / "felucca_fm6.h"],
        [tools / "gen_samples.py", gen_dir / "felucca_samples.h"],
        [tools / "gen_adpcm.py", gen_dir / "felucca_adpcm.h"],
    ]
    print("emu: generating build/gen headers...")
    with ThreadPoolExecutor(max_workers=min(len(cmds), max(2, os.cpu_count() or 4))) as pool:
        list(pool.map(lambda c: subprocess.run([sys.executable, *map(str, c)], check=True), cmds))


def main() -> int:
    ap = argparse.ArgumentParser(description="Build & test Felucca Unleashed Wasm browser emulator")
    ap.add_argument("--opt", default=os.environ.get("EMU_OPT", "-O3"), help="Optimization flag (default: -O3)")
    ap.add_argument("--no-simd", action="store_true", help="Disable -msimd128")
    ap.add_argument("--preview", default=os.environ.get("EMU_PREVIEW", "1"), choices=["0", "1"],
                    help="Show (preview) badge in index.html (default: 1)")
    ap.add_argument("--no-test", action="store_true", help="Skip running node web/emu/emu_test.mjs")
    ap.add_argument("--gen", action="store_true", help="Force regenerate build/gen headers before compiling")
    ap.add_argument("--out-dir", default="build/emu", help="Output directory (default: build/emu)")
    args = ap.parse_args()

    root = repo_root()
    os.chdir(root)

    tables_h = root / "build" / "gen" / "felucca_tables.h"
    if args.gen or not tables_h.is_file():
        generate_headers(root)

    emcc, emxx, node, env = resolve_toolchain(root)
    version = read_firmware_version(root)

    out_dir = Path(args.out_dir)
    fonts_dir = out_dir / "fonts"
    fonts_dir.mkdir(parents=True, exist_ok=True)
    obj_dir = out_dir / "mi_obj"
    wasm_out = out_dir / "felucca.wasm"
    web_obj = out_dir / "felucca_web.o"

    extra_cflags = [f for f in os.environ.get("EMU_CFLAGS", "").split() if f]
    if not args.no_simd and "-msimd128" not in extra_cflags:
        extra_cflags.append("-msimd128")
    if "-fno-math-errno" not in extra_cflags:
        extra_cflags.append("-fno-math-errno")

    mi_objs = compile_mi_sources(
        emxx, env, root / "firmware" / "src" / "unleashed" / "mi", obj_dir, args.opt, extra_cflags
    )

    c_cmd = [
        emcc,
        args.opt,
        "-ffp-contract=off",
        "-std=gnu99",
        "-w",
        *extra_cflags,
        f'-DFELUCCA_VERSION="{version}"',
        "-DFELUCCA_UNLEASHED=1",
        "-Ibuild/gen",
        "-Ithird_party",
        "-Ithird_party/audio_decoders",
        "-Ifirmware/src",
        "-Ifirmware/hal",
        "-Ifirmware/bsp/chip",
        "-Ifirmware/bsp/boards/fm1",
        "-c",
        "web/emu/felucca_web.c",
        "-o",
        str(web_obj),
    ]
    print("emu: compiling web/emu/felucca_web.c", f"(FELUCCA_UNLEASHED=1, {version})")
    subprocess.run(c_cmd, env=env, check=True)

    link_cmd = [
        emxx,
        args.opt,
        *extra_cflags,
        "--no-entry",
        "-sSTANDALONE_WASM",
        "-sSTACK_SIZE=1048576",
        "-sINITIAL_MEMORY=134217728",
        "-sFILESYSTEM=0",
        str(web_obj),
        *(str(o) for o in mi_objs),
        "-o",
        str(wasm_out),
    ]
    print("emu: linking", wasm_out)
    subprocess.run(link_cmd, env=env, check=True)

    preview_tag = "" if args.preview == "0" else " (preview)"
    html_src = (root / "web" / "emu" / "index.html").read_text(encoding="utf-8")
    html_out = html_src.replace("@VERSION@", version).replace("@PREVIEW@", preview_tag)
    (out_dir / "index.html").write_text(html_out, encoding="utf-8")

    shutil.copy2(root / "web" / "emu" / "worklet.js", out_dir / "worklet.js")
    shutil.copy2(root / "web" / "emu" / "fonts" / "DotGothic16-subset.woff", fonts_dir / "DotGothic16-subset.woff")
    shutil.copy2(root / "web" / "emu" / "fonts" / "OFL.txt", fonts_dir / "OFL.txt")

    check_js_syntax(node, env, out_dir)

    wasm_size = wasm_out.stat().st_size
    print(f"emu: built {out_dir} ({wasm_size} B wasm, {version})")

    if not args.no_test:
        if not node:
            raise SystemExit("build_web_emu: node not found (required to run emu_test.mjs)")
        test_cmd = [node, "web/emu/emu_test.mjs", str(wasm_out)]
        print("emu: running", " ".join(test_cmd))
        subprocess.run(test_cmd, env=env, check=True)

    return 0


if __name__ == "__main__":
    raise SystemExit(main())

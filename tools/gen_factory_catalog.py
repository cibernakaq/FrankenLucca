#!/usr/bin/env python3
"""Compile and run tools/export_factory_catalog.c to regenerate data_pack/factory_catalog.json."""
import json
import os
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
C_SRC = ROOT / "tools" / "export_factory_catalog.c"
OUT_EXE = ROOT / "build" / "host" / "export_factory_catalog.exe"
OUT_JSON = ROOT / "data_pack" / "factory_catalog.json"

def find_clang() -> str:
    candidates = [
        r"C:\Program Files\LLVM\bin\clang.exe",
        shutil.which("clang"),
        shutil.which("gcc"),
    ]
    for c in candidates:
        if c and Path(c).exists():
            return str(c)
    raise RuntimeError("No C compiler found (clang/gcc)")

def main() -> int:
    OUT_EXE.parent.mkdir(parents=True, exist_ok=True)
    cc = find_clang()
    cmd = [
        cc,
        "-O2",
        "-Ibuild/gen",
        "-Ifirmware/src",
        "-D_CRT_SECURE_NO_WARNINGS",
        "-Wno-unused-function",
        "-Wno-comment",
        "-Wno-undefined-internal",
        str(C_SRC),
        "-o",
        str(OUT_EXE),
    ]
    if os.name == "nt" and "clang" in cc.lower():
        vcvars = r"C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
        if Path(vcvars).exists():
            bat = ROOT / "build" / "host" / "_run_export_cc.bat"
            bat.write_text(
                f'@echo off\r\ncall "{vcvars}" >nul\r\n'
                + " ".join(f'"{a}"' if " " in a else a for a in cmd)
                + "\r\n",
                encoding="utf-8",
            )
            subprocess.run(["cmd", "/c", str(bat)], cwd=str(ROOT), check=True)
        else:
            subprocess.run(cmd, cwd=str(ROOT), check=True)
    else:
        if os.name != "nt":
            cmd.append("-lm")
        subprocess.run(cmd, cwd=str(ROOT), check=True)

    res = subprocess.run([str(OUT_EXE)], cwd=str(ROOT), capture_output=True, text=True, check=True)
    data = json.loads(res.stdout)

    # Validate ASCII printable & max length <= 28
    bad = []
    for p in data["presets"]:
        nm = p["name"]
        if len(nm) > 28 or any(ord(ch) < 0x20 or ord(ch) > 0x7E for ch in nm):
            bad.append((p["engine_name"], p["index"], nm))
    if bad:
        print(f"WARNING: {len(bad)} presets exceed 28 chars or non-ASCII:", bad[:10], file=sys.stderr)

    OUT_JSON.write_text(json.dumps(data, separators=(",", ":")) + "\n", encoding="utf-8")
    print(f"Wrote {OUT_JSON}: {data['engine_count']} engines, {data['preset_count']} presets")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())

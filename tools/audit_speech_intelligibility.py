#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Gate S10: Dump & summarize acoustic intelligibility metrics for #54 LYRIC-VOX (HNM-6F)."""
from __future__ import annotations

import math
import struct
import subprocess
import sys
import wave
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT_DIR = ROOT / "build" / "speech_qa"


def wav_stats(path: Path) -> tuple[float, float, float, float]:
    with wave.open(str(path), "rb") as w:
        sr = w.getframerate()
        raw = w.readframes(w.getnframes())
    n = len(raw) // 2
    if n == 0:
        return 0.0, 0.0, 0.0, 0.0
    xs = [s / 32768.0 for (s,) in struct.iter_unpack("<h", raw)]
    rms = math.sqrt(sum(x * x for x in xs) / n)
    pk = max(abs(x) for x in xs)
    max_dy = max((abs(xs[i] - xs[i - 1]) for i in range(1, n)), default=0.0)
    tail_n = min(n, sr // 4)
    tail_rms = math.sqrt(sum(x * x for x in xs[-tail_n:]) / tail_n)
    return rms, pk, max_dy, tail_rms


def main() -> int:
    import argparse
    ap = argparse.ArgumentParser(description="Gate S10: dump & summarize #54 LYRIC-VOX speech QA WAVs.")
    ap.add_argument("--bin", type=Path, default=None, help="Pre-compiled test_speech_engine_qa executable")
    args = ap.parse_args()

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    if args.bin and args.bin.is_file():
        exe = args.bin
    else:
        sys.path.insert(0, str(ROOT / "tools"))
        import run_qa
        if sys.platform == "win32":
            vcvars, clang, _, _ = run_qa._find_windows_tools()
        else:
            vcvars, clang = None, None
        ok, exe, msg, _ = run_qa.compile_c_target(
            "test_speech_engine_qa",
            ["tests/test_speech_engine_qa.c", "platform/fl_mc_posix.c"],
            link_mi=True,
            vcvars=vcvars,
            clang=clang,
        )
        if not ok:
            print(msg, file=sys.stderr)
            return 1

    r = subprocess.run([str(exe), "--dump-wavs", str(OUT_DIR)], capture_output=True, text=True)
    print(r.stdout.strip())
    if r.stderr:
        print(r.stderr.strip(), file=sys.stderr)

    wavs = sorted(OUT_DIR.glob("*.wav"))
    print(f"\n[S10] Exported {len(wavs)} WAVs -> {OUT_DIR}")
    for wp in wavs:
        rms, pk, dy, tr = wav_stats(wp)
        print(f"  {wp.name:20s} rms={rms:.4f} pk={pk:.4f} max_dy={dy:.4f} tail={tr:.5f}")
    return r.returncode


if __name__ == "__main__":
    raise SystemExit(main())

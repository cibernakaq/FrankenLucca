#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 FrankenLucca Unleashed Contributors
"""Builds a tiny static pure-INT8 identity TFLite model for Android NPU silicon probing.

Graph:
  output[1,16] (INT8, s=1/64, zp=0) = FULLY_CONNECTED(
      input[1,16]   (INT8,  s=1/64,   zp=0),
      weights[16,16](INT8,  s=1/64,   zp=0, diagonal=64),
      bias[16]      (INT32, s=1/4096, zp=0, zeros),
  )

All shapes are static, all quantization parameters are symmetric per-tensor INT8/INT32
with exact power-of-two scales so bias_scale == input_scale * weight_scale without
floating-point rounding drift. Used by FrankenLucca Studio's PROBE SILICON diagnostic
to separate FP32 rejection from QNN/HTP compiler/skel runtime issues.
"""
from __future__ import annotations

from pathlib import Path

from tflite_fb_builder import TFLiteModelBuilder

DIM = 16
IO_SCALE = 1.0 / 64.0
BIAS_SCALE = IO_SCALE * IO_SCALE  # 1/4096 exact in IEEE-754 float32


def build_probe_int8() -> bytes:
    mb = TFLiteModelBuilder(description="FrankenLucca Studio pure-INT8 NPU identity probe v1")
    t_in = mb.add_int8_tensor("input", [1, DIM], scale=IO_SCALE, zero_point=0)
    weights = [64 if r == c else 0 for r in range(DIM) for c in range(DIM)]
    t_w = mb.add_int8_tensor("weights", [DIM, DIM], scale=IO_SCALE, zero_point=0, int8_data=weights)
    t_b = mb.add_int32_tensor("bias", [DIM], scale=BIAS_SCALE, zero_point=0, int32_data=[0] * DIM)
    t_out = mb.add_int8_tensor("output", [1, DIM], scale=IO_SCALE, zero_point=0)
    mb.add_fc(t_in, t_w, t_b, t_out)
    mb.inputs = [t_in]
    mb.outputs = [t_out]
    return mb.build()


def main() -> None:
    repo_root = Path(__file__).resolve().parents[2]
    out_path = repo_root.parent / "RemoteFM1Android" / "app" / "src" / "main" / "assets" / "forge" / "probe_int8.tflite"
    out_path.parent.mkdir(parents=True, exist_ok=True)
    blob = build_probe_int8()
    assert blob[4:8] == b"TFL3", f"Bad TFL3 magic: {blob[4:8]!r}"
    assert len(blob) < 4096, f"Unexpectedly large probe model: {len(blob)} bytes"
    out_path.write_bytes(blob)
    print(f"Wrote {out_path} ({len(blob)} bytes, magic={blob[4:8].decode('ascii')})")


if __name__ == "__main__":
    main()

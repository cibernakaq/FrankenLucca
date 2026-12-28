#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Build official open-source P5 Micro-Rectified-Flow One-Shot pack (.tflite + ZIP)."""
from __future__ import annotations

import hashlib
import json
import math
import pathlib
import zipfile

from tflite_fb_builder import ACT_NONE, ACT_TANH, TFLiteModelBuilder

ROOT = pathlib.Path(__file__).resolve().parents[2]
OUT_ZIP = ROOT / "build" / "frankenlucca-ai_pack-p5_oneshot_flow.zip"


def build_model_bytes() -> bytes:
    """Emit multi-tensor Rectified-Flow velocity net:
      in[0]: latent [1, 1024]
      in[1]: timestep [1]
      in[2]: conditioning [1, 64]
      out[0]: v_pred [1, 1024]
    """
    latent_n = 1024
    cond_n = 64
    hid = 32

    # Conditioning -> hidden harmonic bank
    w_c = []
    for h in range(hid):
        for c in range(cond_n):
            w_c.append(math.sin((h + 1) * (c + 1) * 0.37) * 0.35)
    b_c = [math.cos(h * 0.61) * 0.15 for h in range(hid)]

    # Hidden -> velocity waveform [1024]
    w_o = []
    for n in range(latent_n):
        t = n / float(latent_n)
        env = math.exp(-t * 3.8)
        for h in range(hid):
            # Musical harmonic partials spanning bass -> metallic overtones
            freq = 2.0 + h * 3.25
            w_o.append(math.sin(2.0 * math.pi * freq * t) * env * 0.28)
    b_o = [0.0] * latent_n

    # Timestep scale factor scalar bias so ODE trajectory sharpens naturally across t in [0..1]
    w_lat = [[-0.55]]
    mb = TFLiteModelBuilder("FrankenLucca P5 Micro-Rectified-Flow One-Shot (MIT)")
    t_lat = mb.add_tensor("latent", [1, latent_n])
    t_time = mb.add_tensor("timestep", [1])
    t_cond = mb.add_tensor("conditioning", [1, cond_n])

    t_wc = mb.add_tensor("w_cond", [hid, cond_n], w_c)
    t_bc = mb.add_tensor("b_cond", [hid], b_c)
    t_hid = mb.add_tensor("hid", [1, hid])

    t_wo = mb.add_tensor("w_out", [latent_n, hid], w_o)
    t_bo = mb.add_tensor("b_out", [latent_n], b_o)
    t_synth = mb.add_tensor("synth_target", [1, latent_n])

    t_neg_k = mb.add_tensor("neg_k", [1], [-0.72])
    t_lat_d = mb.add_tensor("lat_damp", [1, latent_n])
    t_time_g = mb.add_tensor("time_bias", [1], [0.55])
    t_tg = mb.add_tensor("time_gain", [1])
    t_scaled = mb.add_tensor("synth_t", [1, latent_n])
    t_out = mb.add_tensor("v_pred", [1, latent_n])

    mb.add_fc(t_cond, t_wc, t_bc, t_hid, activation=ACT_TANH)
    mb.add_fc(t_hid, t_wo, t_bo, t_synth, activation=ACT_TANH)
    mb.add_add(t_time, t_time_g, t_tg, activation=ACT_NONE)
    mb.add_mul(t_synth, t_tg, t_scaled, activation=ACT_NONE)
    mb.add_mul(t_lat, t_neg_k, t_lat_d, activation=ACT_NONE)
    mb.add_add(t_scaled, t_lat_d, t_out, activation=ACT_NONE)

    mb.inputs = [t_lat, t_time, t_cond]
    mb.outputs = [t_out]
    return mb.build()


def main() -> int:
    OUT_ZIP.parent.mkdir(parents=True, exist_ok=True)
    model_bytes = build_model_bytes()
    model_sha = hashlib.sha256(model_bytes).hexdigest()
    manifest = {
        "schemaVersion": 2,
        "packId": "forge-oneshot-microflow-v1",
        "displayName": "Micro-Rectified-Flow One-Shot (MIT)",
        "kind": "P5_ONESHOT",
        "licenseSpdx": "MIT",
        "licenseNotice": "Open-source MIT Micro-Rectified-Flow velocity network for FrankenLucca NPU Studio Forge v2.",
        "estimatedPeakRamMb": 96,
        "defaultSteps": 4,
        "sampleRate": 44100,
        "inputContract": {
            "latentIndex": 0,
            "timestepIndex": 1,
            "conditioningIndex": 2,
            "latentSize": 1024,
            "conditioningDim": 64,
            "odeSolver": "rectified_flow_euler",
        },
        "files": [
            {"role": "denoiser", "path": "models/microflow_oneshot_v2.tflite", "sha256": model_sha}
        ],
    }
    with zipfile.ZipFile(OUT_ZIP, "w", compression=zipfile.ZIP_DEFLATED) as zf:
        zf.writestr("manifest.json", json.dumps(manifest, indent=2) + "\n")
        zf.writestr("models/microflow_oneshot_v2.tflite", model_bytes)
    print(f"Wrote {OUT_ZIP} ({OUT_ZIP.stat().st_size:,} bytes, model={len(model_bytes):,} bytes, sha256={model_sha[:12]}...)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

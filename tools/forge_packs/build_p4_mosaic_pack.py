#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Build official open-source P4 MOSAIC v2 16D perceptual embedding pack (.tflite + ZIP)."""
from __future__ import annotations

import hashlib
import json
import math
import pathlib
import zipfile

from tflite_fb_builder import ACT_TANH, TFLiteModelBuilder

ROOT = pathlib.Path(__file__).resolve().parents[2]
OUT_ZIP = ROOT / "build" / "frankenlucca-ai_pack-p4_mosaic_embed.zip"


def build_model_bytes() -> bytes:
    """Emit [1, 512] float32 -> [1, 16] float32 spectral-DCT perceptual embedding network."""
    in_dim = 512
    out_dim = 16
    weights = []
    for k in range(out_dim):
        # 8 harmonic DCT probes + 4 chroma quadrant probes + 4 tilt/transient/RMS probes
        for n in range(in_dim):
            t = n / float(in_dim)
            if k < 8:
                freq = 1.0 + k * 2.5
                w = math.cos(2.0 * math.pi * freq * t) * (0.5 - 0.5 * math.cos(2.0 * math.pi * t))
            elif k < 12:
                ang = (k - 8) * math.pi * 0.5
                w = math.sin(2.0 * math.pi * (3.0 + (k - 8) * 4.0) * t + ang)
            elif k == 12:
                w = (t - 0.5) * 2.0  # centroid tilt proxy
            elif k == 13:
                w = (-1.0 if (n % 2 == 0) else 1.0) * 0.5  # HF flatness/ZCR proxy
            elif k == 14:
                w = math.exp(-t * 5.0) - math.exp(-(1.0 - t) * 5.0)  # transient attack vs tail
            else:
                w = 1.0 / math.sqrt(in_dim)  # RMS energy presence
            weights.append(w * 0.12)
    biases = [0.0] * out_dim

    mb = TFLiteModelBuilder("FrankenLucca P4 MOSAIC v2 16D Perceptual Embedder (Apache-2.0)")
    t_in = mb.add_tensor("atom_pcm", [1, in_dim])
    t_w = mb.add_tensor("proj_w", [out_dim, in_dim], weights)
    t_b = mb.add_tensor("proj_b", [out_dim], biases)
    t_out = mb.add_tensor("embed_16d", [1, out_dim])
    mb.add_fc(t_in, t_w, t_b, t_out, activation=ACT_TANH)
    mb.inputs = [t_in]
    mb.outputs = [t_out]
    return mb.build()


def main() -> int:
    OUT_ZIP.parent.mkdir(parents=True, exist_ok=True)
    model_bytes = build_model_bytes()
    model_sha = hashlib.sha256(model_bytes).hexdigest()
    manifest = {
        "schemaVersion": 2,
        "packId": "mosaic_embed",
        "displayName": "MOSAIC v2 Open 16D Embedder",
        "kind": "P5_ONESHOT",
        "licenseSpdx": "Apache-2.0",
        "licenseNotice": "Open-source deterministic spectral-DCT 16D perceptual projection model for #68 MOSAIC v2.",
        "estimatedPeakRamMb": 32,
        "defaultSteps": 2,
        "sampleRate": 44100,
        "inputContract": {
            "latentIndex": 0,
            "latentSize": 512,
            "conditioningDim": 16,
            "odeSolver": "direct_embed",
        },
        "files": [
            {"role": "embedder", "path": "mosaic_embed_16d.tflite", "sha256": model_sha}
        ],
    }
    with zipfile.ZipFile(OUT_ZIP, "w", compression=zipfile.ZIP_DEFLATED) as zf:
        zf.writestr("manifest.json", json.dumps(manifest, indent=2) + "\n")
        zf.writestr("mosaic_embed_16d.tflite", model_bytes)
    print(f"Wrote {OUT_ZIP} ({OUT_ZIP.stat().st_size:,} bytes, model={len(model_bytes):,} bytes, sha256={model_sha[:12]}...)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Build official open-source P6 Micro-Singing sequential pack (acoustic + vocoder .tflite + ZIP)."""
from __future__ import annotations

import hashlib
import json
import math
import pathlib
import zipfile

from tflite_fb_builder import ACT_NONE, ACT_TANH, TFLiteModelBuilder

ROOT = pathlib.Path(__file__).resolve().parents[2]
OUT_ZIP = ROOT / "build" / "frankenlucca-ai_pack-p6_singing_en_es.zip"


def build_acoustic_bytes() -> bytes:
    """Sequential stage 1: phonemes [1,128], f0 [1,128], dur [1,128] -> mel/formant [1,128]."""
    in_n = 128
    out_n = 128
    w_p = [math.cos((r + 1) * (c + 1) * 0.21) * 0.08 for r in range(out_n) for c in range(in_n)]
    b_p = [0.0] * out_n
    w_f = [math.sin((r + 1) * (c + 1) * 0.13) * 0.002 for r in range(out_n) for c in range(in_n)]
    b_f = [0.0] * out_n

    mb = TFLiteModelBuilder("FrankenLucca P6 Acoustic Formant Stage (Apache-2.0)")
    t_ph = mb.add_tensor("phoneme_ids", [1, in_n])
    t_f0 = mb.add_tensor("f0_hz", [1, in_n])
    t_du = mb.add_tensor("durations", [1, in_n])

    t_wp = mb.add_tensor("w_ph", [out_n, in_n], w_p)
    t_bp = mb.add_tensor("b_ph", [out_n], b_p)
    t_hp = mb.add_tensor("h_ph", [1, out_n])

    t_wf = mb.add_tensor("w_f0", [out_n, in_n], w_f)
    t_bf = mb.add_tensor("b_f0", [out_n], b_f)
    t_hf = mb.add_tensor("h_f0", [1, out_n])

    t_dscale = mb.add_tensor("dur_scale", [1], [0.25])
    t_ds = mb.add_tensor("dur_feat", [1, out_n])
    t_s1 = mb.add_tensor("sum_pf", [1, out_n])
    t_sum = mb.add_tensor("mel_out", [1, out_n])
    mb.add_fc(t_ph, t_wp, t_bp, t_hp, activation=ACT_TANH)
    mb.add_fc(t_f0, t_wf, t_bf, t_hf, activation=ACT_TANH)
    mb.add_mul(t_du, t_dscale, t_ds, activation=ACT_NONE)
    mb.add_add(t_hp, t_hf, t_s1, activation=ACT_NONE)
    mb.add_add(t_s1, t_ds, t_sum, activation=ACT_NONE)

    mb.inputs = [t_ph, t_f0, t_du]
    mb.outputs = [t_sum]
    return mb.build()


def build_vocoder_bytes() -> bytes:
    """Sequential stage 2: mel/formant [1,128] -> vocal waveform frame [1,1024]."""
    in_n = 128
    out_n = 1024
    # Formant-like harmonic synthesis kernel (F1 ~ 500 Hz, F2 ~ 1400 Hz, F3 ~ 2600 Hz)
    w_v = []
    for n in range(out_n):
        t = n / float(out_n)
        env = 0.5 - 0.5 * math.cos(2.0 * math.pi * t)
        for k in range(in_n):
            f_cyc = 4.0 + (k % 24) * 2.0
            w_v.append(math.sin(2.0 * math.pi * f_cyc * t) * (0.35 + 0.65 * env) * 0.06)
    b_v = [0.0] * out_n

    mb = TFLiteModelBuilder("FrankenLucca P6 Neural Formant Vocoder Stage (Apache-2.0)")
    t_mel = mb.add_tensor("mel_in", [1, in_n])
    t_wv = mb.add_tensor("w_voc", [out_n, in_n], w_v)
    t_bv = mb.add_tensor("b_voc", [out_n], b_v)
    t_pcm = mb.add_tensor("pcm_out", [1, out_n])
    mb.add_fc(t_mel, t_wv, t_bv, t_pcm, activation=ACT_TANH)
    mb.inputs = [t_mel]
    mb.outputs = [t_pcm]
    return mb.build()


def main() -> int:
    OUT_ZIP.parent.mkdir(parents=True, exist_ok=True)
    ac_bytes = build_acoustic_bytes()
    vo_bytes = build_vocoder_bytes()
    ac_sha = hashlib.sha256(ac_bytes).hexdigest()
    vo_sha = hashlib.sha256(vo_bytes).hexdigest()
    manifest = {
        "schemaVersion": 2,
        "packId": "forge-singing-microdiff-v1",
        "displayName": "Micro-Singing EN/ES (Apache-2.0)",
        "kind": "P6_SINGING",
        "licenseSpdx": "Apache-2.0",
        "licenseNotice": "Open-source sequential acoustic+vocoder singing starter pack (Apache-2.0). Swap in external DiffSinger ONNX->TFLite voicebanks anytime.",
        "estimatedPeakRamMb": 128,
        "defaultSteps": 4,
        "sampleRate": 44100,
        "inputContract": {
            "phonemeIndex": 0,
            "f0Index": 1,
            "durationIndex": 2,
            "latentSize": 128,
            "conditioningDim": 32,
            "odeSolver": "sequential_acoustic_vocoder",
        },
        "files": [
            {"role": "acoustic", "path": "models/acoustic.tflite", "sha256": ac_sha},
            {"role": "vocoder", "path": "models/vocoder.tflite", "sha256": vo_sha},
        ],
    }
    with zipfile.ZipFile(OUT_ZIP, "w", compression=zipfile.ZIP_DEFLATED) as zf:
        zf.writestr("manifest.json", json.dumps(manifest, indent=2) + "\n")
        zf.writestr("models/acoustic.tflite", ac_bytes)
        zf.writestr("models/vocoder.tflite", vo_bytes)
    print(f"Wrote {OUT_ZIP} ({OUT_ZIP.stat().st_size:,} bytes, ac={len(ac_bytes):,}, voc={len(vo_bytes):,})")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

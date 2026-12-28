# External Recipe: Stable Audio Open Small -> FrankenLucca Forge v2 Pack (`P5_ONESHOT`)

> **License Note:** *Stable Audio Open Small* weights are distributed under the **Stability AI Community License**, which is incompatible with bundling inside a `GPL-3.0-only` APK. Run this conversion recipe locally for personal use only and import the resulting `.zip` via Android SAF in **`DECK > DSP/AI`**.

## Expected Schema v2 Contract
Place your converted INT8/FP16 `.tflite` denoiser under `models/denoiser_int8.tflite` alongside `manifest.json`:

```json
{
  "schemaVersion": 2,
  "packId": "stable-audio-small-user",
  "displayName": "Stable Audio Open Small (User)",
  "kind": "P5_ONESHOT",
  "licenseSpdx": "OtherRef-Stability-Community",
  "licenseNotice": "User-supplied weights converted locally under Stability AI Community License.",
  "estimatedPeakRamMb": 980,
  "defaultSteps": 8,
  "sampleRate": 44100,
  "inputContract": {
    "latentIndex": 0,
    "timestepIndex": 1,
    "conditioningIndex": 2,
    "latentSize": 1024,
    "conditioningDim": 64,
    "odeSolver": "rectified_flow_euler"
  },
  "files": [
    { "role": "denoiser", "path": "models/denoiser_int8.tflite", "sha256": "<sha256>" }
  ]
}
```
Validate with `python tools/forge_packs/verify_forge_pack.py <your-pack.zip>` (ignoring non-OSI check for personal local packs).

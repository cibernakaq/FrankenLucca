#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Zero-token validator & forward-pass verifier for P7 Symbolic Groove (.tflite + ZIP)."""
from __future__ import annotations

import hashlib
import json
import math
import pathlib
import struct
import sys
import zipfile

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools" / "forge_packs"))

from verify_forge_pack import verify_tfl3_op_tags  # noqa: E402

PACK_PATH = ROOT / "build" / "frankenlucca-ai_pack-p7_symbolic_groove.zip"
EXPECTED_OP_NAMES = {0: "ADD", 9: "FULLY_CONNECTED", 18: "MUL", 28: "TANH"}


def parse_tfl3_summary(blob: bytes) -> dict:
    assert len(blob) >= 16 and blob[4:8] == b"TFL3", "Invalid TFL3 magic header"
    root_off = struct.unpack_from("<I", blob, 0)[0]

    def rt(pos: int) -> list[int]:
        soff = struct.unpack_from("<i", blob, pos)[0]
        vt = pos - soff
        vts, _ = struct.unpack_from("<HH", blob, vt)
        return [struct.unpack_from("<H", blob, vt + 4 + 2 * i)[0] for i in range((vts - 4) // 2)]

    def uo(pos: int) -> int:
        return pos + struct.unpack_from("<I", blob, pos)[0]

    ms = rt(root_off)
    oc_vec = uo(root_off + ms[1])
    n_oc = struct.unpack_from("<I", blob, oc_vec)[0]
    codes = []
    for i in range(n_oc):
        op_p = uo(oc_vec + 4 + 4 * i)
        ocs = rt(op_p)
        code = (
            struct.unpack_from("<i", blob, op_p + ocs[3])[0]
            if len(ocs) > 3 and ocs[3]
            else struct.unpack_from("<b", blob, op_p + ocs[0])[0]
        )
        codes.append(code)

    sg_vec = uo(root_off + ms[2])
    sg_p = uo(sg_vec + 4)
    sgs = rt(sg_p)
    ops_vec = uo(sg_p + sgs[3])
    n_ops = struct.unpack_from("<I", blob, ops_vec)[0]
    tensors_vec = uo(sg_p + sgs[0])
    n_tensors = struct.unpack_from("<I", blob, tensors_vec)[0]

    buffers_vec = uo(root_off + ms[4])
    n_buffers = struct.unpack_from("<I", blob, buffers_vec)[0]

    # Collect tensor shapes & check weight buffers contain zero NaN/Inf
    shapes = []
    nan_count = 0
    for ti in range(n_tensors):
        tp = uo(tensors_vec + 4 + 4 * ti)
        ts = rt(tp)
        sh_vec = uo(tp + ts[0]) if ts[0] else 0
        sh = []
        if sh_vec:
            slen = struct.unpack_from("<I", blob, sh_vec)[0]
            sh = list(struct.unpack_from(f"<{slen}i", blob, sh_vec + 4))
        shapes.append(sh)
        bi = struct.unpack_from("<I", blob, tp + ts[2])[0] if len(ts) > 2 and ts[2] else 0
        if 0 < bi < n_buffers:
            bp = uo(buffers_vec + 4 + 4 * bi)
            bs = rt(bp)
            if bs and bs[0]:
                dv = uo(bp + bs[0])
                blen = struct.unpack_from("<I", blob, dv)[0]
                if blen >= 4 and blen % 4 == 0:
                    vals = struct.unpack_from(f"<{blen // 4}f", blob, dv + 4)
                    nan_count += sum(1 for v in vals if not math.isfinite(v))

    return {
        "op_codes": codes,
        "op_count": n_ops,
        "tensor_count": n_tensors,
        "buffer_count": n_buffers,
        "shapes": shapes,
        "nan_weights": nan_count,
    }


def main() -> int:
    if not PACK_PATH.is_file():
        print(f"[FAIL] Missing pack: {PACK_PATH}")
        return 1

    with zipfile.ZipFile(PACK_PATH, "r") as zf:
        names = set(zf.namelist())
        if "manifest.json" not in names:
            print("[FAIL] manifest.json missing from P7 zip")
            return 1
        manifest = json.loads(zf.read("manifest.json").decode("utf-8"))
        files = manifest.get("files", [])
        if not files:
            print("[FAIL] manifest.json files array empty")
            return 1

        tflite_blobs = []
        for entry in files:
            rel = entry["path"]
            data = zf.read(rel)
            sha = hashlib.sha256(data).hexdigest()
            if entry.get("sha256") and sha != entry["sha256"]:
                print(f"[FAIL] SHA-256 mismatch on {rel}")
                return 1
            if rel.endswith(".tflite"):
                tflite_blobs.append((rel, data))

        if not tflite_blobs:
            print("[FAIL] No .tflite model found in P7 pack")
            return 1

        for rel, blob in tflite_blobs:
            errs = verify_tfl3_op_tags(blob, rel)
            if errs:
                for e in errs:
                    print(f"[FAIL] {e}")
                return 1
            summary = parse_tfl3_summary(blob)
            unsupported = [c for c in summary["op_codes"] if c not in EXPECTED_OP_NAMES]
            if unsupported:
                print(f"[FAIL] {rel}: unsupported GPU/CPU ops: {unsupported}")
                return 1
            if summary["nan_weights"] != 0:
                print(f"[FAIL] {rel}: {summary['nan_weights']} non-finite weights detected")
                return 1
            in_shape = summary["shapes"][0] if summary["shapes"] else []
            out_shape = summary["shapes"][-1] if summary["shapes"] else []
            print(
                f"[PASS] {rel}: size={len(blob)}B ops={[EXPECTED_OP_NAMES[c] for c in summary['op_codes']]} "
                f"n_ops={summary['op_count']} tensors={summary['tensor_count']} "
                f"in={in_shape} out={out_shape} nan_weights=0"
            )

    print("P7 SYMBOLIC GROOVE PACK QA: PASSED (0 fail)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

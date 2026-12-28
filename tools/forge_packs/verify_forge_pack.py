#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Zero-token offline validator for FrankenLucca NPU Studio Forge v2 companion ZIP packs."""
from __future__ import annotations

import argparse
import hashlib
import json
import pathlib
import struct
import sys
import zipfile

ROOT = pathlib.Path(__file__).resolve().parents[2]
OSI_ALLOW = {"GPL-3.0-only", "GPL-3.0-or-later", "MIT", "Apache-2.0", "BSD-3-Clause", "BSD-2-Clause", "CC0-1.0"}
EXPECTED_OPT_TYPE = {0: 11, 9: 8, 18: 21, 28: 0}  # ADD, FULLY_CONNECTED, MUL, TANH


def verify_tfl3_op_tags(blob: bytes, label: str) -> list[str]:
    errs: list[str] = []
    if len(blob) < 16 or blob[4:8] != b"TFL3":
        return [f"{label}: invalid TFL3 header"]
    root_off = struct.unpack_from("<I", blob, 0)[0]

    def rt(pos: int) -> list[int]:
        soff = struct.unpack_from("<i", blob, pos)[0]
        vt = pos - soff
        vts, _objs = struct.unpack_from("<HH", blob, vt)
        return [struct.unpack_from("<H", blob, vt + 4 + 2 * i)[0] for i in range((vts - 4) // 2)]

    def uo(pos: int) -> int:
        return pos + struct.unpack_from("<I", blob, pos)[0]

    ms = rt(root_off)
    oc_vec = uo(root_off + ms[1])
    n_oc = struct.unpack_from("<I", blob, oc_vec)[0]
    codes: list[int] = []
    for i in range(n_oc):
        op_p = uo(oc_vec + 4 + 4 * i)
        ocs = rt(op_p)
        code = struct.unpack_from("<i", blob, op_p + ocs[3])[0] if len(ocs) > 3 and ocs[3] else struct.unpack_from("<b", blob, op_p + ocs[0])[0]
        codes.append(code)

    sg_vec = uo(root_off + ms[2])
    sg_p = uo(sg_vec + 4)
    sgs = rt(sg_p)
    ops_vec = uo(sg_p + sgs[3])
    n_ops = struct.unpack_from("<I", blob, ops_vec)[0]
    for i in range(n_ops):
        op_p = uo(ops_vec + 4 + 4 * i)
        os_ = rt(op_p)
        oc_idx = struct.unpack_from("<I", blob, op_p + os_[0])[0] if os_[0] else 0
        opt_t = struct.unpack_from("<B", blob, op_p + os_[3])[0] if len(os_) > 3 and os_[3] else 0
        code = codes[oc_idx]
        if code in EXPECTED_OPT_TYPE and opt_t != EXPECTED_OPT_TYPE[code]:
            errs.append(f"{label}: op[{i}] code={code} has builtin_options_type={opt_t}, expected {EXPECTED_OPT_TYPE[code]}")
    return errs
DEFAULT_PACKS = [
    ROOT / "build" / "frankenlucca-ai_pack-p4_mosaic_embed.zip",
    ROOT / "build" / "frankenlucca-ai_pack-p5_oneshot_flow.zip",
    ROOT / "build" / "frankenlucca-ai_pack-p6_singing_en_es.zip",
]


def verify_zip(path: pathlib.Path) -> list[str]:
    errs: list[str] = []
    if not path.is_file():
        return [f"MISSING: {path}"]
    with zipfile.ZipFile(path, "r") as zf:
        names = set(zf.namelist())
        if "manifest.json" not in names:
            return [f"{path.name}: missing manifest.json"]
        manifest = json.loads(zf.read("manifest.json").decode("utf-8"))
        if manifest.get("schemaVersion") not in (1, 2):
            errs.append(f"{path.name}: bad schemaVersion={manifest.get('schemaVersion')}")
        spdx = manifest.get("licenseSpdx", "")
        if spdx not in OSI_ALLOW:
            errs.append(f"{path.name}: non-OSI licenseSpdx={spdx!r}")
        steps = manifest.get("defaultSteps", 0)
        if not (2 <= steps <= 8):
            errs.append(f"{path.name}: defaultSteps={steps} outside 2..8")
        files = manifest.get("files", [])
        if not files:
            errs.append(f"{path.name}: empty files array")
        for f in files:
            rel = f.get("path", "")
            if rel.startswith("/") or ".." in rel or "\\" in rel or ":" in rel:
                errs.append(f"{path.name}: unsafe path {rel!r}")
                continue
            if rel not in names:
                errs.append(f"{path.name}: missing file {rel}")
                continue
            blob = zf.read(rel)
            if len(blob) < 8 or blob[4:8] != b"TFL3":
                errs.append(f"{path.name}: {rel} invalid TFL3 magic")
            else:
                errs.extend(verify_tfl3_op_tags(blob, f"{path.name}:{rel}"))
            expected = f.get("sha256", "")
            actual = hashlib.sha256(blob).hexdigest()
            if expected and actual != expected:
                errs.append(f"{path.name}: {rel} SHA-256 mismatch")
    return errs


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--all", action="store_true")
    ap.add_argument("packs", nargs="*")
    args = ap.parse_args()
    targets = DEFAULT_PACKS if args.all or not args.packs else [pathlib.Path(p) for p in args.packs]
    failed = 0
    for p in targets:
        errs = verify_zip(p)
        if errs:
            failed += 1
            for e in errs:
                print(f"FAIL: {e}", file=sys.stderr)
        else:
            print(f"OK:   {p.name} ({p.stat().st_size:,} bytes, TFL3 + SHA-256 + SPDX verified)")
    return 1 if failed else 0


if __name__ == "__main__":
    raise SystemExit(main())

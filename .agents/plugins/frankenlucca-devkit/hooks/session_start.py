#!/usr/bin/env python3
"""SessionStart hook: inject concise FrankenLucca version & QA context."""
from __future__ import annotations

import json
import sys
from pathlib import Path


def main() -> int:
    try:
        payload = json.loads(sys.stdin.read() or "{}")
    except Exception:
        payload = {}

    fw_ver = "unknown"
    host_ver = "unknown"
    host_code = "?"

    for wp in payload.get("workspacePaths") or []:
        lock = Path(wp) / "versions.lock.json"
        if lock.is_file():
            try:
                data = json.loads(lock.read_text(encoding="utf-8"))
                fu = data.get("felucca_unleashed", {})
                rfm = data.get("remote_fm1_android", {})
                fw_ver = str(fu.get("current", fw_ver))
                host_ver = str(rfm.get("current_name", host_ver))
                host_code = str(rfm.get("current_code", host_code))
                break
            except Exception:
                pass

    msg = (
        f"[FrankenLucca DevKit] Core v{fw_ver} (C/C++ + fl_simd.h) | "
        f"Studio {host_ver} (code {host_code}, Kotlin/Compose) | "
        "QA runner: python tools/run_qa.py --profile <quick|dsp|bench|sbc|all>"
    )
    print(json.dumps({"injectSteps": [{"systemMessage": {"systemMessage": msg}}]}))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

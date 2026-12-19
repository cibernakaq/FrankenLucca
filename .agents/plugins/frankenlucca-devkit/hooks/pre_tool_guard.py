#!/usr/bin/env python3
"""PreToolUse hook: hard-block platform header leaks in firmware/src and destructive ADB rm on user state."""
from __future__ import annotations

import json
import re
import sys


FORBIDDEN_HEADER_RE = re.compile(
    r'^\s*#\s*include\s*[<"](jni\.h|android/|windows\.h|winsock2?\.h)[>"]',
    re.MULTILINE | re.IGNORECASE,
)

DESTRUCTIVE_ADB_RE = re.compile(
    r"\badb\b.*\bshell\b.*\brm\b.*(/sdcard/Documents/felucca_unleashed/States|/sdcard/Documents/felucca_unleashed/RemoteFM1|\bStates/|\bRemoteFM1/)",
    re.IGNORECASE,
)


def _norm_path(path: str) -> str:
    return path.replace("\\", "/").lower()


def main() -> int:
    try:
        payload = json.loads(sys.stdin.read() or "{}")
    except Exception:
        print(json.dumps({"decision": "allow"}))
        return 0

    tc = payload.get("toolCall") or {}
    name = str(tc.get("name", "")).lower()
    args = tc.get("args") or {}

    if name in ("edit_file", "write_file"):
        path = _norm_path(str(args.get("Path", "")))
        if "/firmware/src/" in path or path.startswith("firmware/src/"):
            texts: list[str] = []
            for key in ("Content", "Replacement"):
                val = args.get(key)
                if isinstance(val, str):
                    texts.append(val)
            edits = args.get("Edits")
            if isinstance(edits, list):
                for item in edits:
                    if isinstance(item, dict) and isinstance(item.get("Replacement"), str):
                        texts.append(item["Replacement"])
            for txt in texts:
                m = FORBIDDEN_HEADER_RE.search(txt)
                if m:
                    print(
                        json.dumps(
                            {
                                "decision": "deny",
                                "reason": (
                                    f"Portability rule violation: forbidden platform header "
                                    f"'{m.group(0).strip()}' inside firmware/src/. "
                                    "Route platform calls through platform/fl_hal.h instead."
                                ),
                            }
                        )
                    )
                    return 0

    elif name == "run_command":
        cmd = str(args.get("CommandLine", ""))
        if DESTRUCTIVE_ADB_RE.search(cmd):
            print(
                json.dumps(
                    {
                        "decision": "deny",
                        "reason": (
                            "Tablet safety rule violation: refusing destructive ADB rm "
                            "targeting user state folders (States/ or RemoteFM1/)."
                        ),
                    }
                )
            )
            return 0

    print(json.dumps({"decision": "allow"}))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

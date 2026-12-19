#!/usr/bin/env python3
"""PostToolUse hook: track edited domains and executed QA checks per conversation."""
from __future__ import annotations

import json
import sys
from pathlib import Path


def _norm(p: str) -> str:
    return p.replace("\\", "/").lower()


def _state_file(payload: dict) -> Path | None:
    art = str(payload.get("artifactDirectoryPath", "")).strip()
    if not art:
        return None
    p = Path(art) / "scratch" / ".fl_hook_state.json"
    p.parent.mkdir(parents=True, exist_ok=True)
    return p


def _load(sf: Path) -> dict:
    if not sf.is_file():
        return {}
    try:
        return json.loads(sf.read_text(encoding="utf-8"))
    except Exception:
        return {}


def main() -> int:
    try:
        payload = json.loads(sys.stdin.read() or "{}")
    except Exception:
        print("{}")
        return 0

    sf = _state_file(payload)
    if sf is None:
        print("{}")
        return 0

    conv_id = str(payload.get("conversationId", "default"))
    tc = payload.get("toolCall") or {}
    name = str(tc.get("name", "")).lower()
    args = tc.get("args") or {}
    err = str(payload.get("error", "") or "")

    state = _load(sf)
    entry = state.setdefault(
        conv_id,
        {
            "dsp_dirty": False,
            "sbc_dirty": False,
            "android_test_dirty": False,
            "reminded_dsp": False,
            "reminded_tablet": False,
        },
    )

    changed = False
    if name in ("edit_file", "write_file") and not err:
        path = _norm(str(args.get("Path", "")))
        if "/firmware/src/" in path and path.endswith((".c", ".cc", ".cpp", ".h", ".hpp")):
            entry["dsp_dirty"] = True
            entry["reminded_dsp"] = False
            changed = True
        if "/platform/" in path and path.endswith((".c", ".h", ".txt")):
            entry["sbc_dirty"] = True
            changed = True

    elif name == "run_command" and not err:
        cmd = str(args.get("CommandLine", "")).lower()
        full_run = "--engine" not in cmd
        if full_run and "run_qa.py" in cmd and ("--profile dsp" in cmd or "--profile all" in cmd):
            entry["dsp_dirty"] = False
            entry["reminded_dsp"] = False
            changed = True
        if full_run and "test_audio_quality_master_qc" in cmd:
            entry["dsp_dirty"] = False
            entry["reminded_dsp"] = False
            changed = True
        if "run_qa.py" in cmd and ("--profile sbc" in cmd or "--profile all" in cmd):
            entry["sbc_dirty"] = False
            changed = True
        if "connecteddebugandroidtest" in cmd:
            entry["android_test_dirty"] = True
            entry["reminded_tablet"] = False
            changed = True
        if "deploy_tablet_release.ps1" in cmd or ("adb" in cmd and "install" in cmd and "frankenluccastudio-" in cmd):
            entry["android_test_dirty"] = False
            entry["reminded_tablet"] = False
            changed = True

    if changed:
        try:
            sf.write_text(json.dumps(state, indent=2), encoding="utf-8")
        except Exception:
            pass

    print("{}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

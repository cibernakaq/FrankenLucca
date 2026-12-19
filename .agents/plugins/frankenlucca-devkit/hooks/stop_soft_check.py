#!/usr/bin/env python3
"""Stop hook: emit at most ONE soft reminder if DSP edits or tablet debug tests lack final verification."""
from __future__ import annotations

import json
import sys
from pathlib import Path


def main() -> int:
    try:
        payload = json.loads(sys.stdin.read() or "{}")
    except Exception:
        print(json.dumps({"decision": "allow"}))
        return 0

    if payload.get("continuationActive"):
        print(json.dumps({"decision": "allow"}))
        return 0
    if not payload.get("fullyIdle", True):
        print(json.dumps({"decision": "allow"}))
        return 0
    if payload.get("terminationReason") != "NO_TOOL_CALL":
        print(json.dumps({"decision": "allow"}))
        return 0

    art = str(payload.get("artifactDirectoryPath", "")).strip()
    if not art:
        print(json.dumps({"decision": "allow"}))
        return 0

    sf = Path(art) / "scratch" / ".fl_hook_state.json"
    if not sf.is_file():
        print(json.dumps({"decision": "allow"}))
        return 0

    try:
        state = json.loads(sf.read_text(encoding="utf-8"))
    except Exception:
        print(json.dumps({"decision": "allow"}))
        return 0

    conv_id = str(payload.get("conversationId", "default"))
    entry = state.get(conv_id)
    if not isinstance(entry, dict):
        print(json.dumps({"decision": "allow"}))
        return 0

    reminders: list[str] = []
    if entry.get("dsp_dirty") and not entry.get("reminded_dsp"):
        reminders.append(
            "DSP files under firmware/src/ were modified — consider running "
            "`python tools/run_qa.py --profile dsp` (or note why it was deferred)."
        )
        entry["reminded_dsp"] = True

    if entry.get("android_test_dirty") and not entry.get("reminded_tablet"):
        reminders.append(
            "connectedDebugAndroidTest ran — remember to run the Release-only tablet deploy "
            "(`deploy_tablet_release.ps1`) so no DEBUGGABLE APK remains on OPD2514."
        )
        entry["reminded_tablet"] = True

    if reminders:
        try:
            sf.write_text(json.dumps(state, indent=2), encoding="utf-8")
        except Exception:
            pass
        print(
            json.dumps(
                {
                    "decision": "continue",
                    "reason": "[FrankenLucca DevKit soft reminder] " + " ".join(reminders),
                }
            )
        )
        return 0

    print(json.dumps({"decision": "allow"}))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

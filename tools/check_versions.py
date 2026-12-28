#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Felucca Unleashed Contributors
"""Monotonic version registry checker (>= expected, never < expected).

Validates Felucca Unleashed (firmware/src/felucca.c, README.md) and
RemoteFM1Android (app/build.gradle.kts, versions.lock.json) against the
synchronized versions.lock.json floor and current expectations.

Usage:
  python tools/check_versions.py [--target all|felucca|android] [--allow-floor]
  python tools/check_versions.py --self-test
"""

from __future__ import annotations

import argparse
import json
import re
import sys
import tempfile
from pathlib import Path


class VersionCheckError(Exception):
    """Raised when a version check or lock invariant fails."""


def parse_version(raw: str, expected_parts: int | None = None) -> tuple[int, ...]:
    """Parse 'v0.41' or '0.4.1' into a strictly numeric integer tuple."""
    if not isinstance(raw, str):
        raise VersionCheckError(f"version must be a string, got {type(raw).__name__}")
    cleaned = raw.strip()
    if cleaned.startswith(("v", "V")):
        cleaned = cleaned[1:]
    if not cleaned or not re.fullmatch(r"\d+(?:\.\d+)+", cleaned):
        raise VersionCheckError(f"invalid numeric version '{raw}'")
    parts = tuple(int(part) for part in cleaned.split("."))
    if expected_parts is not None and len(parts) != expected_parts:
        raise VersionCheckError(
            f"version '{raw}' must have {expected_parts} numeric components, got {len(parts)}"
        )
    return parts


def fmt_version(parts: tuple[int, ...]) -> str:
    return ".".join(str(p) for p in parts)


def load_lock(lock_path: Path) -> dict:
    if not lock_path.is_file():
        raise VersionCheckError(f"missing lock file: {lock_path}")
    try:
        data = json.loads(lock_path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        raise VersionCheckError(f"failed to parse {lock_path}: {exc}") from exc

    for key in ("felucca_unleashed", "remote_fm1_android"):
        if not isinstance(data.get(key), dict):
            raise VersionCheckError(f"{lock_path}: missing '{key}' object")

    fu = data["felucca_unleashed"]
    rfm = data["remote_fm1_android"]

    fu_min = parse_version(fu.get("min_expected", ""), expected_parts=2)
    fu_cur = parse_version(fu.get("current", ""), expected_parts=2)
    if fu_cur < fu_min:
        raise VersionCheckError(
            f"{lock_path}: felucca_unleashed.current ({fmt_version(fu_cur)}) "
            f"< min_expected ({fmt_version(fu_min)})"
        )

    rfm_min_name = parse_version(rfm.get("min_expected_name", ""), expected_parts=3)
    rfm_cur_name = parse_version(rfm.get("current_name", ""), expected_parts=3)
    if rfm_cur_name < rfm_min_name:
        raise VersionCheckError(
            f"{lock_path}: remote_fm1_android.current_name ({fmt_version(rfm_cur_name)}) "
            f"< min_expected_name ({fmt_version(rfm_min_name)})"
        )

    rfm_min_code = rfm.get("min_expected_code")
    rfm_cur_code = rfm.get("current_code")
    if not isinstance(rfm_min_code, int) or isinstance(rfm_min_code, bool):
        raise VersionCheckError(f"{lock_path}: invalid remote_fm1_android.min_expected_code")
    if not isinstance(rfm_cur_code, int) or isinstance(rfm_cur_code, bool):
        raise VersionCheckError(f"{lock_path}: invalid remote_fm1_android.current_code")
    if rfm_cur_code < rfm_min_code:
        raise VersionCheckError(
            f"{lock_path}: remote_fm1_android.current_code ({rfm_cur_code}) "
            f"< min_expected_code ({rfm_min_code})"
        )

    return data


def _require_ge(label: str, actual: tuple[int, ...], expected: tuple[int, ...], kind: str) -> None:
    if actual < expected:
        raise VersionCheckError(
            f"{label}: {fmt_version(actual)} < {kind} ({fmt_version(expected)})"
        )


def _require_code_ge(label: str, actual: int, expected: int, kind: str) -> None:
    if actual < expected:
        raise VersionCheckError(f"{label}: {actual} < {kind} ({expected})")


def check_felucca(felucca_root: Path, lock: dict, allow_floor: bool) -> list[str]:
    notes: list[str] = []
    fu = lock["felucca_unleashed"]
    rfm = lock["remote_fm1_android"]
    min_ver = parse_version(fu["min_expected"], expected_parts=2)
    cur_ver = parse_version(fu["current"], expected_parts=2)
    min_android = parse_version(rfm["min_expected_name"], expected_parts=3)

    felucca_c = felucca_root / "firmware" / "src" / "felucca.c"
    if not felucca_c.is_file():
        raise VersionCheckError(f"missing {felucca_c}")
    c_text = felucca_c.read_text(encoding="utf-8")
    m_c = re.search(r'#define\s+FELUCCA_VERSION\s+"([^"]+)"', c_text)
    if not m_c:
        raise VersionCheckError(f"{felucca_c}: FELUCCA_VERSION macro not found")
    c_ver = parse_version(m_c.group(1), expected_parts=2)
    _require_ge("firmware/src/felucca.c FELUCCA_VERSION", c_ver, min_ver, "min_expected")
    if not allow_floor:
        _require_ge("firmware/src/felucca.c FELUCCA_VERSION", c_ver, cur_ver, "current")
    notes.append(f"felucca.c FELUCCA_VERSION = v{fmt_version(c_ver)} (>= {fmt_version(min_ver)})")

    readme = felucca_root / "README.md"
    if not readme.is_file():
        raise VersionCheckError(f"missing {readme}")
    head_lines = "\n".join(readme.read_text(encoding="utf-8").splitlines()[:20])

    m_badge = re.search(r"\[!\[Version:\s*(v?\d+\.\d+)\]", head_lines)
    if not m_badge:
        raise VersionCheckError(f"{readme}: top Version badge not found")
    badge_ver = parse_version(m_badge.group(1), expected_parts=2)
    _require_ge("README.md Version badge", badge_ver, min_ver, "min_expected")
    if not allow_floor:
        _require_ge("README.md Version badge", badge_ver, cur_ver, "current")

    m_lead = re.search(r"\*\*(?:Felucca|FrankenLucca) Unleashed\*\*\s*\(`?(v?\d+\.\d+)`?\)", head_lines)
    if not m_lead:
        raise VersionCheckError(f"{readme}: top Felucca/FrankenLucca Unleashed version line not found")
    lead_ver = parse_version(m_lead.group(1), expected_parts=2)
    _require_ge("README.md lead version", lead_ver, min_ver, "min_expected")
    if not allow_floor:
        _require_ge("README.md lead version", lead_ver, cur_ver, "current")

    m_target = re.search(r"\[!\[Target:\s*(?:Remote FM-1|FrankenLucca Studio)\s+(v?\d+\.\d+\.\d+)\+?", head_lines)
    if not m_target:
        raise VersionCheckError(f"{readme}: top Target Remote FM-1 badge not found")
    target_ver = parse_version(m_target.group(1), expected_parts=3)
    _require_ge("README.md Target Remote FM-1 badge", target_ver, min_android, "min_expected_name")

    notes.append(
        f"README.md version = v{fmt_version(badge_ver)}, target Remote FM-1 = v{fmt_version(target_ver)}+"
    )
    return notes


def check_android(android_root: Path, lock: dict, allow_floor: bool) -> list[str]:
    notes: list[str] = []
    rfm = lock["remote_fm1_android"]
    min_name = parse_version(rfm["min_expected_name"], expected_parts=3)
    cur_name = parse_version(rfm["current_name"], expected_parts=3)
    min_code = int(rfm["min_expected_code"])
    cur_code = int(rfm["current_code"])

    android_lock_path = android_root / "versions.lock.json"
    android_lock = load_lock(android_lock_path)
    if android_lock != lock:
        raise VersionCheckError(
            f"{android_lock_path} is out of sync with Felucca Unleashed versions.lock.json"
        )
    notes.append("RemoteFM1Android/versions.lock.json synchronized")

    gradle_kts = android_root / "app" / "build.gradle.kts"
    if not gradle_kts.is_file():
        raise VersionCheckError(f"missing {gradle_kts}")
    g_text = gradle_kts.read_text(encoding="utf-8")

    m_code = re.search(r"\bversionCode\s*=\s*(\d+)", g_text)
    if not m_code:
        raise VersionCheckError(f"{gradle_kts}: versionCode not found")
    actual_code = int(m_code.group(1))
    _require_code_ge("app/build.gradle.kts versionCode", actual_code, min_code, "min_expected_code")
    if not allow_floor:
        _require_code_ge("app/build.gradle.kts versionCode", actual_code, cur_code, "current_code")

    m_name = re.search(r'\bversionName\s*=\s*"([^"]+)"', g_text)
    if not m_name:
        raise VersionCheckError(f"{gradle_kts}: versionName not found")
    actual_name = parse_version(m_name.group(1), expected_parts=3)
    _require_ge("app/build.gradle.kts versionName", actual_name, min_name, "min_expected_name")
    if not allow_floor:
        _require_ge("app/build.gradle.kts versionName", actual_name, cur_name, "current_name")

    notes.append(
        f"app/build.gradle.kts versionName = {fmt_version(actual_name)}, versionCode = {actual_code}"
    )
    return notes


def run_checks(
    target: str,
    felucca_root: Path,
    android_root: Path,
    lock_path: Path,
    allow_floor: bool,
) -> list[str]:
    lock = load_lock(lock_path)
    notes: list[str] = []
    if target in ("all", "felucca"):
        notes.extend(check_felucca(felucca_root, lock, allow_floor))
    if target in ("all", "android"):
        notes.extend(check_android(android_root, lock, allow_floor))
    return notes


def _write_fixture(
    base: Path,
    *,
    lock_data: dict,
    felucca_c_ver: str = "v0.41",
    readme_badge_ver: str = "v0.41",
    readme_lead_ver: str = "v0.41",
    readme_target_ver: str = "v0.4.1+",
    readme_brand: str = "Felucca Unleashed",
    android_lock_data: dict | None = None,
    gradle_code: int = 10,
    gradle_name: str = "0.4.1",
) -> tuple[Path, Path, Path]:
    fu_root = base / "Felucca Unleashed"
    and_root = base / "RemoteFM1Android"
    (fu_root / "firmware" / "src").mkdir(parents=True, exist_ok=True)
    (and_root / "app").mkdir(parents=True, exist_ok=True)

    lock_path = fu_root / "versions.lock.json"
    lock_path.write_text(json.dumps(lock_data, indent=2), encoding="utf-8")
    (and_root / "versions.lock.json").write_text(
        json.dumps(lock_data if android_lock_data is None else android_lock_data, indent=2),
        encoding="utf-8",
    )
    (fu_root / "firmware" / "src" / "felucca.c").write_text(
        f'#define FELUCCA_VERSION "{felucca_c_ver}"\n',
        encoding="utf-8",
    )
    (fu_root / "README.md").write_text(
        "\n".join([
            f"# {readme_brand}",
            "",
            f"[![Version: {readme_badge_ver}](https://img.shields.io/badge/version-{readme_badge_ver}-brightgreen.svg)](#development-status)",
            f"[![Target: Remote FM-1 {readme_target_ver} (Android)](https://img.shields.io/badge/target-x-brightgreen.svg)](#target)",
            "",
            f"**{readme_brand}** (`{readme_lead_ver}`) is an Open Source custom firmware.",
        ]),
        encoding="utf-8",
    )
    (and_root / "app" / "build.gradle.kts").write_text(
        f'android {{\n    defaultConfig {{\n        versionCode = {gradle_code}\n        versionName = "{gradle_name}"\n    }}\n}}\n',
        encoding="utf-8",
    )
    return fu_root, and_root, lock_path


def self_test() -> int:
    passed = 0

    def expect_ok(label: str, fn) -> None:
        nonlocal passed
        fn()
        passed += 1
        print(f"  PASS  {label}")

    def expect_fail(label: str, fn, needle: str = "") -> None:
        nonlocal passed
        try:
            fn()
        except VersionCheckError as exc:
            if needle and needle not in str(exc):
                raise AssertionError(f"{label}: expected '{needle}' in '{exc}'") from exc
            passed += 1
            print(f"  PASS  {label} (rejected: {exc})")
            return
        raise AssertionError(f"{label}: expected VersionCheckError, but succeeded")

    # 1. Version tuple parsing & ordering
    assert parse_version("0.40", 2) == (0, 40)
    assert parse_version("v0.41", 2) == (0, 41)
    assert parse_version("0.50", 2) > parse_version("0.40", 2)
    assert parse_version("0.4.1", 3) > parse_version("0.4.0", 3)
    assert parse_version("0.5.0", 3) > parse_version("0.4.0", 3)
    assert parse_version("0.10.0", 3) > parse_version("0.4.0", 3)
    assert parse_version("0.3.9", 3) < parse_version("0.4.0", 3)
    passed += 1
    print("  PASS  parse_version numeric tuple ordering")

    expect_fail("reject 3-part felucca version", lambda: parse_version("0.4.1", 2), "2 numeric")
    expect_fail("reject 2-part android version", lambda: parse_version("0.41", 3), "3 numeric")
    expect_fail("reject non-numeric version", lambda: parse_version("v0.41-rc1", 2), "invalid numeric")

    base_lock = {
        "felucca_unleashed": {"min_expected": "0.40", "current": "0.41"},
        "remote_fm1_android": {
            "min_expected_name": "0.4.0",
            "min_expected_code": 9,
            "current_name": "0.4.1",
            "current_code": 10,
        },
    }

    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)

        # 2. Exact current acceptance
        fu, and_r, lp = _write_fixture(root / "ok_cur", lock_data=base_lock)
        expect_ok("accept exact current versions (0.41 / 0.4.1 / 10)",
                  lambda: run_checks("all", fu, and_r, lp, allow_floor=False))

        # 3. Monotonic future bumps (>= current), including FrankenLucca Unleashed brand
        fu, and_r, lp = _write_fixture(
            root / "ok_future",
            lock_data=base_lock,
            felucca_c_ver="v0.60",
            readme_badge_ver="v0.60",
            readme_lead_ver="v0.60",
            readme_target_ver="v0.6.0+",
            readme_brand="FrankenLucca Unleashed",
            gradle_code=15,
            gradle_name="0.6.0",
        )
        expect_ok("accept monotonic > current + FrankenLucca Unleashed (0.60 / 0.6.0 / 15)",
                  lambda: run_checks("all", fu, and_r, lp, allow_floor=False))

        # 4. Floor acceptance with --allow-floor
        fu, and_r, lp = _write_fixture(
            root / "ok_floor",
            lock_data=base_lock,
            felucca_c_ver="v0.40",
            readme_badge_ver="v0.40",
            readme_lead_ver="v0.40",
            readme_target_ver="v0.4.0+",
            gradle_code=9,
            gradle_name="0.4.0",
        )
        expect_ok("accept floor with --allow-floor (0.40 / 0.4.0 / 9)",
                  lambda: run_checks("all", fu, and_r, lp, allow_floor=True))

        # 5. Reject floor without --allow-floor
        expect_fail("reject felucca below current without --allow-floor",
                    lambda: run_checks("felucca", fu, and_r, lp, allow_floor=False), "< current")
        expect_fail("reject android below current without --allow-floor",
                    lambda: run_checks("android", fu, and_r, lp, allow_floor=False), "< current")

        # 6. Hard failures below min_expected
        fu, and_r, lp = _write_fixture(root / "fail_c", lock_data=base_lock, felucca_c_ver="v0.39")
        expect_fail("reject felucca.c < min_expected",
                    lambda: run_checks("felucca", fu, and_r, lp, allow_floor=True), "< min_expected")

        fu, and_r, lp = _write_fixture(root / "fail_readme", lock_data=base_lock, readme_badge_ver="v0.39")
        expect_fail("reject README badge < min_expected",
                    lambda: run_checks("felucca", fu, and_r, lp, allow_floor=True), "< min_expected")

        fu, and_r, lp = _write_fixture(root / "fail_target", lock_data=base_lock, readme_target_ver="v0.3.9+")
        expect_fail("reject README target < min_expected_name",
                    lambda: run_checks("felucca", fu, and_r, lp, allow_floor=True), "< min_expected_name")

        fu, and_r, lp = _write_fixture(root / "fail_code", lock_data=base_lock, gradle_code=8)
        expect_fail("reject Android versionCode < min_expected_code",
                    lambda: run_checks("android", fu, and_r, lp, allow_floor=True), "< min_expected_code")

        fu, and_r, lp = _write_fixture(root / "fail_name", lock_data=base_lock, gradle_name="0.3.9")
        expect_fail("reject Android versionName < min_expected_name",
                    lambda: run_checks("android", fu, and_r, lp, allow_floor=True), "< min_expected_name")

        bad_and_lock = {
            **base_lock,
            "felucca_unleashed": {"min_expected": "0.40", "current": "0.40"},
        }
        fu, and_r, lp = _write_fixture(root / "fail_sync", lock_data=base_lock, android_lock_data=bad_and_lock)
        expect_fail("reject desynchronized versions.lock.json",
                    lambda: run_checks("android", fu, and_r, lp, allow_floor=False), "out of sync")

        inverted_lock = {
            "felucca_unleashed": {"min_expected": "0.41", "current": "0.40"},
            "remote_fm1_android": base_lock["remote_fm1_android"],
        }
        fu, and_r, lp = _write_fixture(root / "fail_inv", lock_data=inverted_lock)
        expect_fail("reject inverted lock (current < min_expected)",
                    lambda: run_checks("felucca", fu, and_r, lp, allow_floor=True), "< min_expected")

    print(f"self-test: {passed} checks passed, 0 failed")
    return 0


def main() -> int:
    felucca_default = Path(__file__).resolve().parents[1]
    android_default = next(
        (p for p in (felucca_default.parent / "FrankenLucca-Studio", felucca_default.parent / "RemoteFM1Android") if p.is_dir()),
        felucca_default.parent / "RemoteFM1Android",
    )

    ap = argparse.ArgumentParser(description="Verify monotonic versions across Felucca Unleashed and RemoteFM1Android.")
    ap.add_argument("--target", choices=("all", "felucca", "android"), default="all",
                    help="Which repo(s) to validate (default: all)")
    ap.add_argument("--allow-floor", action="store_true",
                    help="Allow versions >= min_expected even if < current")
    ap.add_argument("--lock", type=Path, default=felucca_default / "versions.lock.json",
                    help="Path to versions.lock.json")
    ap.add_argument("--felucca-root", type=Path, default=felucca_default,
                    help="Path to Felucca Unleashed repository root")
    ap.add_argument("--android-root", type=Path, default=android_default,
                    help="Path to RemoteFM1Android repository root")
    ap.add_argument("--self-test", action="store_true",
                    help="Run internal monotonic version guard self-tests")
    args = ap.parse_args()

    if args.self_test:
        return self_test()

    try:
        notes = run_checks(
            target=args.target,
            felucca_root=args.felucca_root,
            android_root=args.android_root,
            lock_path=args.lock,
            allow_floor=args.allow_floor,
        )
    except VersionCheckError as exc:
        sys.stderr.write(f"VERSION CHECK FAILED: {exc}\n")
        return 1

    for note in notes:
        print(f"  ok    {note}")
    return 0


if __name__ == "__main__":
    sys.exit(main())

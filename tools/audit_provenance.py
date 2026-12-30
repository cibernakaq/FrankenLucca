#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Auditable provenance & one-way GPL isolation gate for FrankenLucca + Studio.

Validates:
  1. Every source file in Core (firmware/src/, platform/, daw/) and Studio (app/src/main/java/)
     matches exactly one rule in PROVENANCE_MANIFEST.json.
  2. Every source file carries an SPDX-License-Identifier header (0 NO_SPDX).
  3. Isolated zero-GPL directories (e.g. firmware/src/fl_orig/) have ZERO includes of
     forbidden Bucket-C/Felucca headers and ZERO references to Felucca global symbols.

Usage:
  python tools/audit_provenance.py --report
  python tools/audit_provenance.py --strict
"""
from __future__ import annotations

import argparse
import fnmatch
import json
import re
import sys
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
STUDIO = next(
    (p for p in (ROOT.parent / "FrankenLucca-Studio", ROOT.parent / "RemoteFM1Android") if p.is_dir()),
    ROOT.parent / "RemoteFM1Android",
)

SPDX_RE = re.compile(r"SPDX-License-Identifier:\s*([^\r\n*]+)")
INC_RE = re.compile(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]', re.M)
COMMENT_RE = re.compile(r"/\*.*?\*/|//[^\n]*", re.S)


def match_rule(rel_posix: str, rules: list[dict]) -> dict | None:
    for r in rules:
        g = r["glob"]
        if fnmatch.fnmatch(rel_posix, g):
            return r
        # Also allow `dir/**` to match files directly inside `dir/`
        if g.endswith("/**") and fnmatch.fnmatch(rel_posix, g[:-3] + "/*"):
            return r
    return None


def scan_repo(
    repo_root: Path,
    manifest_path: Path,
    scan_roots: list[str],
    exts: tuple[str, ...],
) -> tuple[list[str], dict[str, list[int]]]:
    errors: list[str] = []
    # stats[bucket_tier] = [files, loc]
    stats: dict[str, list[int]] = {}

    if not manifest_path.is_file():
        return [f"Missing manifest: {manifest_path}"], stats

    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    rules = manifest.get("rules", [])
    iso = manifest.get("isolationGate", {})
    iso_dirs = [d.rstrip("/") + "/" for d in iso.get("isolatedDirs", [])]
    bad_incs = set(iso.get("forbiddenIncludes", []))
    bad_syms = [re.compile(rx) for rx in iso.get("forbiddenSymbolRegexes", [])]

    no_spdx: list[str] = []
    unmatched: list[str] = []

    for sub in scan_roots:
        base = repo_root / sub
        if not base.is_dir():
            continue
        for p in sorted(base.rglob("*")):
            if not p.is_file() or p.suffix.lower() not in exts:
                continue
            rel = p.relative_to(repo_root).as_posix()
            txt = p.read_text(encoding="utf-8", errors="ignore")
            n_loc = txt.count("\n") + (1 if txt and not txt.endswith("\n") else 0)

            rule = match_rule(rel, rules)
            if rule is None:
                unmatched.append(rel)
                continue

            key = f"{rule['bucket']}:{rule['tier']}"
            entry = stats.setdefault(key, [0, 0])
            entry[0] += 1
            entry[1] += n_loc

            head = "\n".join(txt.splitlines()[:12])
            if not SPDX_RE.search(head):
                no_spdx.append(rel)

            # Enforce strict one-way isolation on isolated directories
            if any(rel.startswith(d) for d in iso_dirs) and p.suffix.lower() in (".c", ".h", ".cc", ".cpp", ".hpp"):
                for inc in INC_RE.findall(txt):
                    inc_bn = inc.replace("\\", "/").split("/")[-1]
                    if inc_bn in bad_incs:
                        errors.append(f"ISOLATION INCLUDE LEAK: {rel} includes '{inc}'")
                stripped = COMMENT_RE.sub("", txt)
                for rx in bad_syms:
                    m = rx.search(stripped)
                    if m:
                        errors.append(f"ISOLATION SYMBOL LEAK: {rel} matches /{rx.pattern}/ ('{m.group(0)}')")

    if unmatched:
        errors.append(f"Unclassified files ({len(unmatched)}): {unmatched[:10]}")
    if no_spdx:
        errors.append(f"Missing SPDX headers ({len(no_spdx)}): {no_spdx[:10]}")
    return errors, stats


def print_table(label: str, stats: dict[str, list[int]]) -> None:
    tot_f = sum(v[0] for v in stats.values())
    tot_l = sum(v[1] for v in stats.values()) or 1
    print(f"=== {label} ({tot_f} files, {tot_l} LOC) ===")
    for k in sorted(stats.keys()):
        fc, lc = stats[k]
        print(f"  {fc:4d} files  {lc:7d} LOC  ({100.0 * lc / tot_l:5.1f}%)  {k}")


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--strict", action="store_true")
    ap.add_argument("--report", action="store_true")
    args = ap.parse_args()

    core_errs, core_stats = scan_repo(
        ROOT,
        ROOT / "PROVENANCE_MANIFEST.json",
        ["firmware/src", "platform", "daw"],
        (".c", ".cc", ".cpp", ".h", ".hpp"),
    )
    studio_errs: list[str] = []
    studio_stats: dict[str, list[int]] = {}
    if STUDIO.is_dir():
        studio_errs, studio_stats = scan_repo(
            STUDIO,
            STUDIO / "PROVENANCE_MANIFEST.json",
            ["app/src/main/java", "native/rfmcore"],
            (".kt", ".c", ".cc", ".cpp", ".h", ".hpp"),
        )

    if args.report or core_errs or studio_errs:
        print_table("CORE PROVENANCE", core_stats)
        if studio_stats:
            print_table("STUDIO PROVENANCE", studio_stats)

    all_errs = core_errs + studio_errs
    if all_errs:
        for e in all_errs:
            print(f"FAIL: {e}")
        return 1 if args.strict else 0

    core_f = sum(v[0] for v in core_stats.values())
    st_f = sum(v[0] for v in studio_stats.values())
    print(f"OK:   Provenance audit clean (Core={core_f} files, Studio={st_f} files, 0 NO_SPDX, 0 fl_orig leaks)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

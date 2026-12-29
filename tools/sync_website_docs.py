#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 FrankenLucca Contributors
"""Automatically discover and register Core + Studio docs on site/index.html.

Scans:
  - Core docs: README.md, docs/*.md, docs/tutorials/*.md, docs/tutorials/cookbook/*.md
  - Studio docs: sibling FrankenLucca-Studio / RemoteFM1Android checkout (README.md, docs/*.md),
    falling back deterministically to site/studio_docs_cache.json in single-repo CI / Pages builds.

Updates 4 AUTO-SYNC marker blocks in site/index.html:
  - DOCS_SUB
  - DOCS_TABS
  - DOCS_GRID
  - FOOTER_VER

Recency is anchored deterministically to the newest doc commit timestamp across Core + Studio
(never wall-clock time), so --check stays green until documentation actually changes.

Usage:
  python tools/sync_website_docs.py
  python tools/sync_website_docs.py --check
  python tools/sync_website_docs.py --dry-run
  python tools/sync_website_docs.py --output site_dist/index.html
"""

from __future__ import annotations

import argparse
import html
import json
import re
import subprocess
import sys
from pathlib import Path
from typing import Any

ROOT = Path(__file__).resolve().parent.parent
SITE_DIR = ROOT / "site"
DEFAULT_HTML = SITE_DIR / "index.html"
CONFIG_PATH = SITE_DIR / "docs_config.json"
STUDIO_CACHE_PATH = SITE_DIR / "studio_docs_cache.json"

CORE_REPO_URL = "https://github.com/cibernakaq/FrankenLucca/blob/main/"
STUDIO_REPO_URL = "https://github.com/cibernakaq/FrankenLucca-Studio/blob/main/"

ANDROID_DAW_RE = re.compile(
    r"\b(android|studio|apk|daw|vst3|clap|lv2|wasm|midi|ble|surge|soundfont|sf2|"
    r"npu|litert|hexagon|bluetooth|oled|pads|controllers?|rail|saf|workstation|"
    r"touch|mseg|xyz|ribbon|mutate|plugdata|faust|hvcc|mts[- ]esp|hoa2?|foa|vbap|"
    r"vocoder|installation|setup|benchmark|deck|faceplate|ai[-_ ]seq|gen[-_ ]edit)\b",
    re.I,
)

RELEASE_NOTE_RE = re.compile(r"^RELEASE-NOTES-v?(\d+)\.(\d+)(?:\.(\d+))?\.md$")
NUM_TUT_RE = re.compile(r"^(\d+)([a-z]*)[_-](.+)\.md$", re.I)
SEQ_TUT_RE = re.compile(r"^seq_(\d+)[_-](.+)\.md$", re.I)
COOKBOOK_RE = re.compile(r"^(\d+)([a-z]*)[_-](.+)\.md$", re.I)


def detect_studio_dir(host_dir: str | None) -> Path | None:
    if host_dir is not None:
        p = Path(host_dir)
        return p if p.is_dir() else None
    for name in ("FrankenLucca-Studio", "RemoteFM1Android"):
        cand = ROOT.parent / name
        if cand.is_dir() and (cand / "docs").is_dir():
            return cand
    return None


def load_caps() -> dict[str, Any]:
    lock_path = ROOT / "versions.lock.json"
    lock = json.loads(lock_path.read_text(encoding="utf-8")) if lock_path.is_file() else {}
    fw_ver = lock.get("felucca_unleashed", {}).get("current", "0.00")
    core_ver = fw_ver if fw_ver.startswith("v") else f"v{fw_ver}"
    studio_ver = lock.get("remote_fm1_android", {}).get("current_name", "0.0.0")
    studio_code = int(lock.get("remote_fm1_android", {}).get("current_code", 0))

    n_engines = 73
    n_presets = 3473
    cat_path = ROOT / "data_pack" / "factory_catalog.json"
    if cat_path.is_file():
        try:
            cat = json.loads(cat_path.read_text(encoding="utf-8"))
            if isinstance(cat, dict):
                n_engines = len(cat.get("engines", [])) or n_engines
                n_presets = len(cat.get("presets", [])) or n_presets
        except Exception:
            pass

    n_fx_active = 61
    params_path = ROOT / "firmware" / "src" / "params.c"
    if params_path.is_file():
        txt = params_path.read_text(encoding="utf-8", errors="ignore")
        m_ni = re.search(r"N_ITYPE\[\]\s*=\s*\{(.*?)\};", txt, re.S)
        if m_ni:
            cleaned = re.sub(r"/\*.*?\*/", "", m_ni.group(1), flags=re.S)
            tokens = [t.strip() for t in cleaned.split(",") if t.strip()]
            if len(tokens) > 1:
                n_fx_active = len(tokens) - 1

    return {
        "core_ver": core_ver,
        "studio_ver": studio_ver,
        "studio_code": studio_code,
        "n_engines": n_engines,
        "n_presets": n_presets,
        "n_fx_active": n_fx_active,
    }


def load_config() -> dict[str, Any]:
    if not CONFIG_PATH.is_file():
        return {"exclude": [], "release_notes_limit": 3, "recent_window_days": 3, "overrides": {}}
    return json.loads(CONFIG_PATH.read_text(encoding="utf-8"))


def git_doc_dates(repo_dir: Path, paths: list[str]) -> dict[str, tuple[int, str]]:
    """Return {posix_rel_path: (unix_ts, YYYY-MM-DD)} from one batched git log call.

    Dirty (untracked/modified/added) doc files are assigned max_ts + 1 so pre-commit
    sync_website_docs.py matches post-commit CI byte-for-byte on the Recently Updated set.
    """
    out: dict[str, tuple[int, str]] = {}
    if not (repo_dir / ".git").exists():
        return out
    cmd = ["git", "-C", str(repo_dir), "log", "--name-only", "--format=COMMIT:%ct:%cs", "-n", "120", "--", *paths]
    try:
        res = subprocess.run(cmd, capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=15)
        if res.returncode != 0:
            return out
    except Exception:
        return out
    cur_ts = 0
    cur_date = ""
    for line in res.stdout.splitlines():
        line = line.strip()
        if not line:
            continue
        if line.startswith("COMMIT:"):
            parts = line.split(":", 2)
            if len(parts) == 3 and parts[1].isdigit():
                cur_ts = int(parts[1])
                cur_date = parts[2]
        elif cur_ts and line not in out:
            out[line.replace("\\", "/")] = (cur_ts, cur_date)
    # Promote uncommitted/new markdown docs deterministically ahead of prior HEAD docs
    max_ts = max((ts for ts, _ in out.values()), default=0)
    try:
        st = subprocess.run(
            ["git", "-C", str(repo_dir), "status", "--porcelain", "--", *paths],
            capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=10,
        )
        if st.returncode == 0:
            for sline in st.stdout.splitlines():
                if len(sline) < 4:
                    continue
                code = sline[:2].strip()
                if code and "D" not in code:
                    rel = sline[3:].strip().strip('"').replace("\\", "/")
                    if " -> " in rel:
                        rel = rel.split(" -> ", 1)[1].strip('"')
                    if rel.endswith(".md"):
                        out[rel] = (max(max_ts, 1) + 1, out.get(rel, (0, ""))[1] or "working")
    except Exception:
        pass
    return out


def inline_md_to_html(text: str) -> str:
    """Convert a subset of inline Markdown (`code`, **bold**, *italic*, [lbl](url)) to safe HTML."""
    # Unwrap links [label](url) -> label
    text = re.sub(r"\[([^\]]+)\]\([^)]+\)", r"\1", text)
    # Strip images
    text = re.sub(r"!\[[^\]]*\]\([^)]+\)", "", text)
    # Unwrap single-asterisk italics (without touching **bold**)
    text = re.sub(r"(?<!\*)\*([^*\n]+)\*(?!\*)", r"\1", text)
    # Drop stray leading asterisk if truncated italic
    text = re.sub(r"^\*(?!\*)", "", text.strip())
    text = re.sub(r"\s+", " ", text).strip()

    # Tokenize inline code first so HTML escaping doesn't double-escape tags we emit
    tokens: list[tuple[str, str]] = []
    pos = 0
    pattern = re.compile(r"(`[^`]+`|\*\*[^*]+\*\*)")
    for m in pattern.finditer(text):
        if m.start() > pos:
            tokens.append(("txt", text[pos:m.start()]))
        tok = m.group(0)
        if tok.startswith("`"):
            tokens.append(("code", tok[1:-1]))
        else:
            tokens.append(("bold", tok[2:-2]))
        pos = m.end()
    if pos < len(text):
        tokens.append(("txt", text[pos:]))

    parts: list[str] = []
    for kind, val in tokens:
        esc = html.escape(val, quote=False)
        if kind == "code":
            parts.append(f"<code>{esc}</code>")
        elif kind == "bold":
            # allow inline code inside bold
            inner = re.sub(r"`([^`]+)`", lambda cm: f"<code>{cm.group(1)}</code>", esc)
            parts.append(f"<strong>{inner}</strong>")
        else:
            parts.append(esc)
    return "".join(parts)


def strip_md_plain(text: str) -> str:
    text = re.sub(r"!\[[^\]]*\]\([^)]+\)", "", text)
    text = re.sub(r"\[([^\]]+)\]\([^)]+\)", r"\1", text)
    text = text.replace("`", "").replace("**", "").replace("*", "")
    text = re.sub(r"\s+", " ", text).strip()
    return text


def truncate_md_plain(raw: str, max_chars: int = 185) -> str:
    raw = re.sub(r"\s+", " ", raw).strip()
    # Keep raw length bounded before converting so we don't slice HTML tags
    if len(strip_md_plain(raw)) > max_chars:
        # Cut at word boundary without splitting backtick spans or **bold**
        out_words: list[str] = []
        plain_len = 0
        for w in raw.split(" "):
            w_len = len(strip_md_plain(w)) + (1 if out_words else 0)
            if plain_len + w_len > max_chars and out_words:
                break
            out_words.append(w)
            plain_len += w_len
        clipped = " ".join(out_words).rstrip(",;:—–-")
        # Balance dangling backticks or **
        if clipped.count("`") % 2 == 1:
            clipped += "`"
        if clipped.count("**") % 2 == 1:
            clipped += "**"
        raw = clipped + "…"
    return inline_md_to_html(raw)


def _is_nav_or_skip_line(line: str) -> bool:
    s = line.strip()
    if not s:
        return True
    if s.startswith(("#", "![", "|", "```", "---", "***", "<div", "<img", "</div>")):
        return True
    low = s.lower()
    if low.startswith(("**prev", "prev:", "*prev", "**next", "next:", "**hub:", "hub:", "> **prev", "> **hub")):
        return True
    if low.startswith("<!--"):
        return True
    return False


def extract_title_and_summary(md_path: Path, fallback_title: str) -> tuple[str, str]:
    text = md_path.read_text(encoding="utf-8", errors="replace")
    lines = text.splitlines()

    raw_title = ""
    for line in lines:
        m = re.match(r"^#\s+(.+)$", line.strip())
        if m:
            raw_title = m.group(1).strip()
            break
    if not raw_title:
        raw_title = fallback_title

    # Clean common redundant H1 prefixes
    raw_title = re.sub(
        r"^(?:Tutorial\s+\d+[a-z]*|TUTORIAL\s+\d+[a-z]*|Sound Design Cookbook|Zero-to-Expert Sequencer Guide|Part\s+\d+)\s*(?:[—–:\-]|&mdash;|&ndash;)+\s*",
        "",
        raw_title,
        flags=re.I,
    )
    raw_title = re.sub(
        r"^(?:Volume|Vol\.?)\s+\d+[a-z]*\s*(?:[—–:\-])+\s*",
        "",
        raw_title,
        flags=re.I,
    )
    raw_title = re.sub(r"^(?:Part\s+\d+)\s*:\s*", "", raw_title, flags=re.I)
    title_html = inline_md_to_html(raw_title)

    # Extract first substantive paragraph (prefer non-blockquote prose, then blockquote, then bullets)
    in_code = False
    para_lines: list[str] = []
    blockquote_lines: list[str] = []
    bullet_lines: list[str] = []

    for line in lines:
        st = line.strip()
        if st.startswith("```"):
            in_code = not in_code
            continue
        if in_code:
            continue
        if st.startswith("#"):
            if para_lines:
                break
            continue
        if _is_nav_or_skip_line(st):
            if para_lines:
                break
            continue
        if st.startswith(">"):
            clean_bq = st.lstrip(">").strip()
            if clean_bq and not _is_nav_or_skip_line(clean_bq) and len(strip_md_plain(clean_bq)) > 25:
                if not blockquote_lines:
                    blockquote_lines.append(clean_bq)
            continue
        if re.match(r"^[-*+]\s+", st) or re.match(r"^\d+\.\s+", st):
            if para_lines:
                break
            clean_b = re.sub(r"^(?:[-*+]|\d+\.)\s+", "", st).strip()
            if len(clean_b) > 12 and len(bullet_lines) < 3:
                bullet_lines.append(clean_b)
            continue
        # Regular prose line
        para_lines.append(st)

    if para_lines:
        raw_summary = " ".join(para_lines)
    elif bullet_lines:
        raw_summary = " · ".join(bullet_lines)
    elif blockquote_lines:
        raw_summary = blockquote_lines[0]
    else:
        raw_summary = fallback_title

    summary_html = truncate_md_plain(raw_summary, max_chars=185)
    return title_html, summary_html


def semver_tuple(filename: str) -> tuple[int, int, int] | None:
    m = RELEASE_NOTE_RE.match(filename)
    if not m:
        return None
    return (int(m.group(1)), int(m.group(2)), int(m.group(3) or 0))


def ver_label(filename: str, is_studio: bool) -> str:
    t = semver_tuple(filename)
    if not t:
        return filename
    if is_studio:
        return f"{t[0]}.{t[1]}.{t[2]}"
    return f"v{t[0]}.{t[1]:02d}" if t[2] == 0 else f"v{t[0]}.{t[1]}.{t[2]}"


def auto_categories(base_cats: list[str], rel_path: str, title_html: str, summary_html: str) -> list[str]:
    cats = list(base_cats)
    hay = f"{rel_path} {re.sub('<[^>]+>', '', title_html)} {re.sub('<[^>]+>', '', summary_html)}"
    if "android-daw" not in cats and ANDROID_DAW_RE.search(hay):
        cats.append("android-daw")
    return cats


def format_override(text: str, caps: dict[str, Any]) -> str:
    return text.format(**caps)


def build_studio_entries(studio_dir: Path | None, cfg: dict[str, Any], caps: dict[str, Any]) -> dict[str, Any]:
    """Read live Studio repo if available and persist cache; else load cache."""
    if studio_dir is None:
        if STUDIO_CACHE_PATH.is_file():
            return json.loads(STUDIO_CACHE_PATH.read_text(encoding="utf-8"))
        return {"max_doc_ts": 0, "docs": [], "release_notes": []}

    excludes = set(cfg.get("exclude", []))
    overrides = cfg.get("overrides", {})
    rn_limit = int(cfg.get("release_notes_limit", 3))

    git_dates = git_doc_dates(studio_dir, ["docs", "README.md"])
    max_doc_ts = max((ts for ts, _ in git_dates.values()), default=0)

    docs_out: list[dict[str, Any]] = []
    candidates: list[Path] = []
    readme = studio_dir / "README.md"
    if readme.is_file():
        candidates.append(readme)
    for p in sorted((studio_dir / "docs").glob("*.md")):
        if not RELEASE_NOTE_RE.match(p.name):
            candidates.append(p)

    # Sort Studio anchor docs cleanly
    def studio_sort_key(p: Path) -> tuple[int, str]:
        rel = p.relative_to(studio_dir).as_posix()
        if rel == "docs/WORKSTATION-MANUAL.md":
            return (0, rel)
        if rel == "README.md":
            return (1, rel)
        return (2, rel.lower())

    for p in sorted(candidates, key=studio_sort_key):
        rel = p.relative_to(studio_dir).as_posix()
        if rel in excludes or f"Studio:{rel}" in excludes:
            continue
        ov = overrides.get(f"Studio:{rel}")
        ts, date_str = git_dates.get(rel, (0, ""))
        if ov:
            title_h = format_override(ov["title"], caps)
            sum_h = format_override(ov["summary"], caps)
            badge = format_override(ov["badge"], caps)
            badge_cls = ov["badge_class"]
            meta = format_override(ov["meta"], caps)
            cats = list(ov["cats"])
        else:
            title_h, sum_h = extract_title_and_summary(p, p.stem.replace("_", " ").replace("-", " ").title())
            badge = "Studio Doc"
            badge_cls = "doc-badge--android"
            meta = "Android Host"
            cats = ["manuals", "android-daw"]
        docs_out.append({
            "rel": rel,
            "href": STUDIO_REPO_URL + rel,
            "hint": f"FrankenLucca-Studio/{rel}",
            "badge": badge,
            "badge_class": badge_cls,
            "meta": meta,
            "title": title_h,
            "summary": sum_h,
            "cats": cats,
            "commit_ts": ts,
            "date": date_str,
            "is_latest_rn": False,
        })

    # Top N release notes
    rns = [p for p in (studio_dir / "docs").glob("*.md") if semver_tuple(p.name) is not None]
    rns.sort(key=lambda p: semver_tuple(p.name) or (0, 0, 0), reverse=True)
    rn_out: list[dict[str, Any]] = []
    for idx, p in enumerate(rns[:rn_limit]):
        rel = p.relative_to(studio_dir).as_posix()
        ts, date_str = git_dates.get(rel, (0, ""))
        vl = ver_label(p.name, is_studio=True)
        _, sum_h = extract_title_and_summary(p, f"Android Host Release Notes ({vl})")
        rn_out.append({
            "rel": rel,
            "href": STUDIO_REPO_URL + rel,
            "hint": f"FrankenLucca-Studio/{rel}",
            "badge": "Release Notes",
            "badge_class": "doc-badge--android",
            "meta": vl,
            "title": f"Android Host Release Notes ({html.escape(vl)})",
            "summary": sum_h,
            "cats": ["manuals", "android-daw"],
            "commit_ts": ts,
            "date": date_str,
            "is_latest_rn": (idx == 0),
        })

    return {"max_doc_ts": max_doc_ts, "docs": docs_out, "release_notes": rn_out}


def collect_all_cards(host_dir: str | None) -> tuple[list[dict[str, Any]], dict[str, Any], dict[str, Any], bool]:
    caps = load_caps()
    cfg = load_config()
    excludes = set(cfg.get("exclude", []))
    overrides = cfg.get("overrides", {})
    rn_limit = int(cfg.get("release_notes_limit", 3))
    recent_days = int(cfg.get("recent_window_days", 3))
    recent_max = int(cfg.get("recent_max_cards", 16))

    studio_dir = detect_studio_dir(host_dir)
    studio_live = studio_dir is not None
    studio_data = build_studio_entries(studio_dir, cfg, caps)

    core_git_dates = git_doc_dates(ROOT, ["docs", "README.md"])
    core_max_ts = max((ts for ts, _ in core_git_dates.values()), default=0)
    anchor_ts = max(core_max_ts, int(studio_data.get("max_doc_ts", 0)))
    recent_cutoff = anchor_ts - (recent_days * 86400) if anchor_ts > 0 else 0

    def core_entry(
        p: Path,
        badge: str,
        badge_cls: str,
        meta: str,
        base_cats: list[str],
        override_key: str | None = None,
        hint_override: str | None = None,
        is_latest_rn: bool = False,
        title_override: str | None = None,
    ) -> dict[str, Any]:
        rel = p.relative_to(ROOT).as_posix()
        ov = overrides.get(override_key or rel)
        ts, date_str = core_git_dates.get(rel, (0, ""))
        if ov:
            title_h = format_override(ov["title"], caps)
            sum_h = format_override(ov["summary"], caps)
            badge = format_override(ov["badge"], caps)
            badge_cls = ov["badge_class"]
            meta = format_override(ov["meta"], caps)
            cats = list(ov["cats"])
        else:
            title_h, sum_h = extract_title_and_summary(p, p.stem.replace("_", " ").replace("-", " ").title())
            if title_override:
                title_h = title_override
            cats = auto_categories(base_cats, rel, title_h, sum_h)
        return {
            "rel": rel,
            "href": CORE_REPO_URL + rel,
            "hint": hint_override or rel,
            "badge": badge,
            "badge_class": badge_cls,
            "meta": meta,
            "title": title_h,
            "summary": sum_h,
            "cats": cats,
            "commit_ts": ts,
            "date": date_str,
            "is_latest_rn": is_latest_rn,
        }

    # 1. Anchor Manuals & References
    anchor_order = [
        "docs/MANUAL.md",
        "docs/WORKSTATION-MANUAL.md",
        "Studio:docs/WORKSTATION-MANUAL.md",
        "README.md",
        "Studio:README.md",
    ]
    studio_docs_by_rel = {d["rel"]: d for d in studio_data.get("docs", [])}
    cards: list[dict[str, Any]] = []
    seen_core: set[str] = set()
    seen_studio: set[str] = set()

    for key in anchor_order:
        if key.startswith("Studio:"):
            srel = key.split(":", 1)[1]
            if srel in studio_docs_by_rel:
                cards.append(studio_docs_by_rel[srel])
                seen_studio.add(srel)
        else:
            p = ROOT / key
            if p.is_file() and key not in excludes:
                cards.append(core_entry(p, "Core Manual", "doc-badge--manual", "Core", ["manuals"]))
                seen_core.add(key)

    # 2. Interleaved Release Notes (top N Core + top N Studio)
    core_rns = [p for p in (ROOT / "docs").glob("*.md") if semver_tuple(p.name) is not None]
    core_rns.sort(key=lambda p: semver_tuple(p.name) or (0, 0, 0), reverse=True)
    studio_rns = list(studio_data.get("release_notes", []))
    for i in range(max(min(len(core_rns), rn_limit), len(studio_rns))):
        if i < min(len(core_rns), rn_limit):
            p = core_rns[i]
            vl = ver_label(p.name, is_studio=False)
            cards.append(
                core_entry(
                    p,
                    "Release Notes",
                    "doc-badge--manual",
                    vl,
                    ["manuals"],
                    is_latest_rn=(i == 0),
                    title_override=f"Core Bundle Release Notes ({html.escape(vl)})",
                )
            )
            seen_core.add(p.relative_to(ROOT).as_posix())
        if i < len(studio_rns):
            cards.append(studio_rns[i])

    # 3. Academic Refs, Specs, Roadmap & any future Core docs/*.md
    ref_priority = [
        "docs/ENGINE_ACADEMIC_REFERENCES.md",
        "docs/ENV_LFO_FX_ACADEMIC_AUDIT.md",
        "docs/SEQUENCER_ACADEMIC_REFERENCES.md",
        "docs/ENGINE-SPEC-GUIDE.md",
        "docs/ROADMAP.md",
        "docs/DESIGN_GUIDELINES.md",
        "docs/signed-audio-arithmetic.md",
    ]
    for rel in ref_priority:
        p = ROOT / rel
        if p.is_file() and rel not in excludes and rel not in seen_core:
            cards.append(core_entry(p, "Reference", "doc-badge--manual", "Core", ["manuals"]))
            seen_core.add(rel)

    for p in sorted((ROOT / "docs").glob("*.md"), key=lambda x: x.name.lower()):
        rel = p.relative_to(ROOT).as_posix()
        if rel in seen_core or rel in excludes or RELEASE_NOTE_RE.match(p.name):
            continue
        meta = "Roadmap" if "ROADMAP" in p.name.upper() else ("Portability" if "PORT" in p.name.upper() else "Core Doc")
        badge = "Roadmap" if "ROADMAP" in p.name.upper() else "Core Doc"
        cards.append(core_entry(p, badge, "doc-badge--manual", meta, ["manuals"]))
        seen_core.add(rel)

    for d in studio_data.get("docs", []):
        if d["rel"] not in seen_studio:
            cards.append(d)

    # 4. Tutorials (ALL docs/tutorials/*.md — numbered, seq_NN, and any future series)
    tut_files = [p for p in (ROOT / "docs" / "tutorials").glob("*.md") if p.relative_to(ROOT).as_posix() not in excludes]
    num_tuts: list[tuple[tuple[int, str, str], Path]] = []
    seq_tuts: list[tuple[tuple[int, str], Path]] = []
    other_tuts: list[Path] = []
    for p in tut_files:
        mn = NUM_TUT_RE.match(p.name)
        ms = SEQ_TUT_RE.match(p.name)
        if mn:
            num_tuts.append(((int(mn.group(1)), mn.group(2).lower(), p.name.lower()), p))
        elif ms:
            seq_tuts.append(((int(ms.group(1)), p.name.lower()), p))
        else:
            other_tuts.append(p)

    num_tuts.sort(key=lambda x: x[0])
    seq_tuts.sort(key=lambda x: x[0])
    other_tuts.sort(key=lambda x: x.name.lower())

    tut_range_min = ""
    tut_range_max = ""
    if num_tuts:
        mn0 = NUM_TUT_RE.match(num_tuts[0][1].name)
        mn1 = NUM_TUT_RE.match(num_tuts[-1][1].name)
        if mn0 and mn1:
            tut_range_min = f"{int(mn0.group(1)):02d}{mn0.group(2).lower()}"
            tut_range_max = f"{int(mn1.group(1)):02d}{mn1.group(2).lower()}"

    for _, p in num_tuts:
        mn = NUM_TUT_RE.match(p.name)
        assert mn is not None
        label = f"Tutorial {int(mn.group(1)):02d}{mn.group(2).lower()}"
        cards.append(core_entry(p, label, "doc-badge--tutorial", "Guide", ["tutorials"], hint_override=p.name))

    for _, p in seq_tuts:
        ms = SEQ_TUT_RE.match(p.name)
        assert ms is not None
        label = f"Seq Guide {int(ms.group(1)):02d}"
        cards.append(core_entry(p, label, "doc-badge--tutorial", "Sequencer", ["tutorials"], hint_override=p.name))

    for p in other_tuts:
        cards.append(core_entry(p, "Tutorial", "doc-badge--tutorial", "Guide", ["tutorials"], hint_override=p.name))

    # 5. Cookbook (ALL docs/tutorials/cookbook/*.md)
    cb_files = [
        p for p in (ROOT / "docs" / "tutorials" / "cookbook").glob("*.md")
        if p.relative_to(ROOT).as_posix() not in excludes
    ]
    cb_sorted: list[tuple[tuple[int, str, str], Path]] = []
    for p in cb_files:
        mc = COOKBOOK_RE.match(p.name)
        if mc:
            cb_sorted.append(((int(mc.group(1)), mc.group(2).lower(), p.name.lower()), p))
        else:
            cb_sorted.append(((999, "", p.name.lower()), p))
    cb_sorted.sort(key=lambda x: x[0])

    for _, p in cb_sorted:
        mc = COOKBOOK_RE.match(p.name)
        if mc and int(mc.group(1)) == 0 and not mc.group(2):
            badge = "Cookbook Hub"
            meta = f"{caps['n_engines']} Engines"
        elif mc:
            badge = f"Vol {int(mc.group(1))}{mc.group(2).upper()}"
            meta = "Recipes"
        else:
            badge = "Cookbook"
            meta = "Recipes"
        cards.append(
            core_entry(p, badge, "doc-badge--cookbook", meta, ["cookbook"], hint_override=f"cookbook/{p.name}")
        )

    # Mark deterministic recency (capped at recent_max newest cards so the tab stays crisp)
    eligible = [
        (idx, c) for idx, c in enumerate(cards)
        if c.get("is_latest_rn") or (anchor_ts > 0 and c.get("commit_ts", 0) >= recent_cutoff)
    ]
    eligible.sort(key=lambda pair: (0 if pair[1].get("is_latest_rn") else 1, -int(pair[1].get("commit_ts", 0)), pair[0]))
    recent_ids = {idx for idx, _ in eligible[:recent_max]}
    recent_count = 0
    for idx, c in enumerate(cards):
        is_rec = idx in recent_ids
        c["is_recent"] = is_rec
        if is_rec:
            if "recent" not in c["cats"]:
                c["cats"].append("recent")
            recent_count += 1

    stats = {
        "total_cards": len(cards),
        "recent_count": recent_count,
        "tutorials_count": len(tut_files),
        "cookbook_count": len(cb_files),
        "tut_range_min": tut_range_min or "00a",
        "tut_range_max": tut_range_max or "39c",
        "anchor_ts": anchor_ts,
        "studio_live": studio_live,
    }
    return cards, caps, stats, studio_live


def render_card(c: dict[str, Any]) -> str:
    cats = " ".join(c["cats"])
    rec_tag = ""
    if c.get("is_latest_rn"):
        rec_tag = '<span class="doc-recent-tag">Latest</span>'
    elif c.get("is_recent"):
        rec_tag = '<span class="doc-recent-tag">Updated</span>'
    meta_html = html.escape(c["meta"])
    hint_html = html.escape(c["hint"])
    badge_html = html.escape(c["badge"])
    return (
        f'          <a class="doc-card" data-docs-cat="{cats}" href="{c["href"]}" target="_blank" rel="noopener">\n'
        f'            <div class="doc-card-top">\n'
        f'              <span class="doc-badge {c["badge_class"]}">{badge_html}</span>\n'
        f'              <span class="doc-card-meta-wrap">{rec_tag}<span class="doc-meta">{meta_html}</span></span>\n'
        f'            </div>\n'
        f'            <h3>{c["title"]}</h3>\n'
        f'            <p>{c["summary"]}</p>\n'
        f'            <span class="doc-link-hint">{hint_html} &nearr;</span>\n'
        f'          </a>'
    )


def replace_block(doc: str, marker: str, body: str) -> str:
    start = f"<!-- AUTO-SYNC:{marker}:START -->"
    end = f"<!-- AUTO-SYNC:{marker}:END -->"
    pat = re.compile(re.escape(start) + r".*?" + re.escape(end), re.S)
    if not pat.search(doc):
        raise RuntimeError(f"Missing AUTO-SYNC markers for {marker} in site/index.html")
    return pat.sub(f"{start}\n{body}\n{end}", doc, count=1)


def render_index_html(template_html: str, host_dir: str | None = None) -> tuple[str, dict[str, Any], dict[str, Any], bool]:
    cards, caps, stats, studio_live = collect_all_cards(host_dir)

    docs_sub = (
        f'              Auto-synced firmware &amp; Android workstation manuals, <strong>{stats["tutorials_count"]}</strong> progressive tutorials '
        f'({stats["tut_range_min"]}&ndash;{stats["tut_range_max"]} + Seq Guides), peer-reviewed academic references, and '
        f'<strong>{stats["cookbook_count"]}</strong> Cookbook volumes ({caps["n_engines"]} engines).'
    )
    docs_tabs = (
        '            <button type="button" class="docs-filter-btn is-active" data-docs-filter="all" aria-pressed="true">All ('
        + str(stats["total_cards"])
        + ')</button>\n'
        '            <button type="button" class="docs-filter-btn" data-docs-filter="recent" aria-pressed="false">Recently Updated ('
        + str(stats["recent_count"])
        + ')</button>\n'
        '            <button type="button" class="docs-filter-btn" data-docs-filter="manuals" aria-pressed="false">Core Manuals &amp; Refs</button>\n'
        f'            <button type="button" class="docs-filter-btn" data-docs-filter="tutorials" aria-pressed="false">Tutorials {stats["tut_range_min"]}&ndash;{stats["tut_range_max"]}</button>\n'
        f'            <button type="button" class="docs-filter-btn" data-docs-filter="cookbook" aria-pressed="false">Cookbook ({caps["n_engines"]} Engines)</button>\n'
        '            <button type="button" class="docs-filter-btn" data-docs-filter="android-daw" aria-pressed="false">Android &amp; DAW</button>'
    )
    docs_grid = "\n".join(render_card(c) for c in cards)
    footer_ver = f'        <span>FrankenLucca Unleashed {caps["core_ver"]} &bull; Studio {caps["studio_ver"]} &bull; Free Software under <code>GPL-3.0-only</code></span>'

    # Preserve original CRLF/LF line ending style of site/index.html
    out = replace_block(template_html, "DOCS_SUB", docs_sub)
    out = replace_block(out, "DOCS_TABS", docs_tabs)
    out = replace_block(out, "DOCS_GRID", docs_grid)
    out = replace_block(out, "FOOTER_VER", footer_ver)

    return out, stats, {"max_doc_ts": stats["anchor_ts"], "cards": cards}, studio_live


def check_sync(host_dir: str | None = None) -> tuple[bool, str]:
    """Callable gate for audit_static_invariants.py."""
    if not DEFAULT_HTML.is_file():
        return False, f"Missing {DEFAULT_HTML}"
    current = DEFAULT_HTML.read_text(encoding="utf-8")
    try:
        expected, stats, _, _ = render_index_html(current, host_dir=host_dir)
    except Exception as exc:
        return False, str(exc)
    if current != expected:
        # Identify which cards differ for helpful message
        cur_hrefs = set(re.findall(r'href="(https://github\.com/cibernakaq/[^"]+)"', current))
        exp_hrefs = set(re.findall(r'href="(https://github\.com/cibernakaq/[^"]+)"', expected))
        added = sorted(exp_hrefs - cur_hrefs)
        removed = sorted(cur_hrefs - exp_hrefs)
        msg = "site/index.html out of sync with docs (run: python tools/sync_website_docs.py)"
        if added:
            msg += f"; +{len(added)} new: {[Path(u).name for u in added[:5]]}"
        if removed:
            msg += f"; -{len(removed)} removed: {[Path(u).name for u in removed[:5]]}"
        return False, msg
    return True, (
        f"Website docs synced ({stats['total_cards']} cards: "
        f"{stats['tutorials_count']} tutorials [{stats['tut_range_min']}–{stats['tut_range_max']}], "
        f"{stats['cookbook_count']} cookbook, {stats['recent_count']} recent)"
    )


def main() -> int:
    ap = argparse.ArgumentParser(description="Auto-discover and register Core + Studio docs on site/index.html")
    ap.add_argument("--check", action="store_true", help="Exit 1 if site/index.html is out of sync")
    ap.add_argument("--dry-run", action="store_true", help="Print planned changes without writing files")
    ap.add_argument("--output", type=str, default=None, help="Write rendered HTML to an alternate path (e.g. site_dist/index.html)")
    ap.add_argument("--host-dir", type=str, default=None, help="Path to sibling FrankenLucca-Studio / RemoteFM1Android repo")
    args = ap.parse_args()

    if args.check:
        ok, msg = check_sync(host_dir=args.host_dir)
        print(("OK:   " if ok else "FAIL: ") + msg)
        return 0 if ok else 1

    current = DEFAULT_HTML.read_text(encoding="utf-8")
    rendered, stats, _, studio_live = render_index_html(current, host_dir=args.host_dir)

    if args.dry_run:
        changed = (rendered != current)
        print(
            f"DRY-RUN: would_change={changed} | cards={stats['total_cards']} | "
            f"tutorials={stats['tutorials_count']} ({stats['tut_range_min']}–{stats['tut_range_max']}) | "
            f"cookbook={stats['cookbook_count']} | recent={stats['recent_count']} | studio_live={studio_live}"
        )
        return 0

    if args.output:
        out_path = Path(args.output)
        out_path.parent.mkdir(parents=True, exist_ok=True)
        out_path.write_text(rendered, encoding="utf-8", newline="\n")
        print(f"WROTE {out_path} ({stats['total_cards']} cards, studio_live={studio_live})")
        return 0

    # Persist Studio cache whenever live Studio repo is present so CI matches byte-for-byte
    if studio_live:
        caps = load_caps()
        cfg = load_config()
        s_dir = detect_studio_dir(args.host_dir)
        if s_dir is not None:
            cache_obj = build_studio_entries(s_dir, cfg, caps)
            STUDIO_CACHE_PATH.write_text(json.dumps(cache_obj, indent=2, ensure_ascii=False) + "\n", encoding="utf-8", newline="\n")
            print(f"CACHE updated: {STUDIO_CACHE_PATH.relative_to(ROOT)} ({len(cache_obj['docs'])} docs, {len(cache_obj['release_notes'])} release notes)")

    # Re-render after cache write is identical; write site/index.html cleanly
    DEFAULT_HTML.write_text(rendered, encoding="utf-8", newline="\n")
    print(
        f"SYNCED site/index.html: {stats['total_cards']} cards | "
        f"{stats['tutorials_count']} tutorials ({stats['tut_range_min']}–{stats['tut_range_max']}) | "
        f"{stats['cookbook_count']} cookbook | {stats['recent_count']} recent | studio_live={studio_live}"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())

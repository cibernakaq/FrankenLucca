#!/usr/bin/env python3
"""Publish paired GitHub Releases for FrankenLucca (native bundle) and FrankenLucca-Studio (Android host).

Generates release checksums (`build/SHA256SUMS.txt` and `FrankenLuccaStudio-<ver>.apk.sha256`),
verifies version locks and clean git working trees, syncs GitHub About metadata, creates and pushes
annotated tags, and creates GitHub Releases with all release assets on both repositories.

Usage:
  python tools/publish_releases.py --target all --dry-run
  python tools/publish_releases.py --target all
  python tools/publish_releases.py --target firmware --skip-pages
"""

from __future__ import annotations

import argparse
import hashlib
import json
import pathlib
import subprocess
import sys


FIRMWARE_REPO = "cibernakaq/FrankenLucca"
HOST_REPO = "cibernakaq/FrankenLucca-Studio"


def sha256_file(path: pathlib.Path) -> str:
    """Compute lowercase SHA-256 hex digest of a file."""
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(65536), b""):
            digest.update(chunk)
    return digest.hexdigest()


def run_cmd(
    cmd: list[str],
    cwd: pathlib.Path,
    dry_run: bool = False,
    mutate: bool = False,
) -> subprocess.CompletedProcess[str]:
    """Run a subprocess command cleanly, printing the command first when dry-running mutations."""
    if mutate and dry_run:
        print(f"  [dry-run] ({cwd.name}) $ {' '.join(cmd)}")
        return subprocess.CompletedProcess(cmd, 0, "", "")
    result = subprocess.run(cmd, cwd=str(cwd), text=True, capture_output=True)
    if result.returncode != 0:
        if result.stdout:
            print(result.stdout, file=sys.stderr)
        if result.stderr:
            print(result.stderr, file=sys.stderr)
        raise RuntimeError(f"Command failed ({result.returncode}): {' '.join(cmd)}")
    return result


def ensure_clean_pushed(repo_dir: pathlib.Path, label: str, allow_dirty: bool) -> None:
    """Verify git worktree is clean and local HEAD matches origin/main."""
    status = subprocess.run(
        ["git", "status", "--short", "--ignore-submodules"],
        cwd=str(repo_dir),
        text=True,
        capture_output=True,
        check=True,
    ).stdout.strip()
    if status and not allow_dirty:
        raise RuntimeError(
            f"[{label}] Uncommitted changes detected:\n{status}\nCommit and push to origin/main first."
        )

    local_head = subprocess.run(
        ["git", "rev-parse", "HEAD"],
        cwd=str(repo_dir),
        text=True,
        capture_output=True,
        check=True,
    ).stdout.strip()
    remote_line = subprocess.run(
        ["git", "ls-remote", "origin", "refs/heads/main"],
        cwd=str(repo_dir),
        text=True,
        capture_output=True,
        check=True,
    ).stdout.strip()
    remote_head = remote_line.split()[0] if remote_line else ""
    if not allow_dirty and local_head != remote_head:
        raise RuntimeError(
            f"[{label}] Local HEAD ({local_head[:7]}) != origin/main ({remote_head[:7]}). Push to origin/main first."
        )


def ensure_tag_and_release(
    repo_dir: pathlib.Path,
    gh_repo: str,
    tag: str,
    title: str,
    notes_path: pathlib.Path,
    assets: list[pathlib.Path],
    dry_run: bool,
) -> None:
    """Create/push tag and create GitHub Release with attached assets if missing."""
    existing = subprocess.run(
        ["gh", "release", "view", tag, "--repo", gh_repo],
        cwd=str(repo_dir),
        text=True,
        capture_output=True,
    )
    if existing.returncode == 0:
        print(f"  [{gh_repo}] Release {tag} already exists; skipping create.")
        return

    tag_check = subprocess.run(
        ["git", "rev-parse", "--verify", f"refs/tags/{tag}"],
        cwd=str(repo_dir),
        text=True,
        capture_output=True,
    )
    if tag_check.returncode != 0:
        run_cmd(
            ["git", "tag", "-a", tag, "-m", title],
            cwd=repo_dir,
            dry_run=dry_run,
            mutate=True,
        )
    run_cmd(
        ["git", "push", "origin", f"refs/tags/{tag}"],
        cwd=repo_dir,
        dry_run=dry_run,
        mutate=True,
    )

    cmd = [
        "gh",
        "release",
        "create",
        tag,
        "--repo",
        gh_repo,
        "--title",
        title,
        "--notes-file",
        str(notes_path),
        *[str(asset) for asset in assets],
    ]
    run_cmd(cmd, cwd=repo_dir, dry_run=dry_run, mutate=True)
    print(f"  [{gh_repo}] Published release {tag}: https://github.com/{gh_repo}/releases/tag/{tag}")


def verify_pages(repo_dir: pathlib.Path, dry_run: bool) -> None:
    """Ensure GitHub Pages is configured for workflow builds."""
    probe = subprocess.run(
        ["gh", "api", f"repos/{FIRMWARE_REPO}/pages"],
        cwd=str(repo_dir),
        text=True,
        capture_output=True,
    )
    if probe.returncode != 0:
        run_cmd(
            ["gh", "api", "-X", "POST", f"repos/{FIRMWARE_REPO}/pages", "-f", "build_type=workflow"],
            cwd=repo_dir,
            dry_run=dry_run,
            mutate=True,
        )
    else:
        info = json.loads(probe.stdout)
        print(f"  [pages] Configured: {info.get('html_url')} (build_type={info.get('build_type')})")


def write_checksums(
    fw_dir: pathlib.Path,
    host_dir: pathlib.Path,
    fw_ver: str,
    host_ver: str,
    target: str,
    dry_run: bool,
) -> tuple[list[pathlib.Path], pathlib.Path, list[pathlib.Path], pathlib.Path]:
    """Validate artifact presence and write fresh SHA256SUMS.txt and .apk.sha256 files."""
    fw_notes = fw_dir / "docs" / f"RELEASE-NOTES-v{fw_ver}.md"
    host_notes = host_dir / "docs" / f"RELEASE-NOTES-v{host_ver}.md"

    fw_assets: list[pathlib.Path] = []
    if target in ("firmware", "all"):
        bundle = fw_dir / "build" / f"FrankenLucca-Unleashed-v{fw_ver}-native-daw-bundle.zip"
        pack = fw_dir / "build" / "felucca_unleashed-surge_data_pack.zip"
        exp_pack = fw_dir / "build" / "felucca_unleashed-surge_full_expansion_pack.zip"
        sf_pack = fw_dir / "build" / "felucca_unleashed-soundfont_pack.zip"
        ai_p4 = fw_dir / "build" / "frankenlucca-ai_pack-p4_mosaic_embed.zip"
        ai_p5 = fw_dir / "build" / "frankenlucca-ai_pack-p5_oneshot_flow.zip"
        ai_p6 = fw_dir / "build" / "frankenlucca-ai_pack-p6_singing_en_es.zip"
        ai_p7 = fw_dir / "build" / "frankenlucca-ai_pack-p7_symbolic_groove.zip"
        wasm = fw_dir / "build" / "demo_sine.wasm"
        sums = fw_dir / "build" / "SHA256SUMS.txt"
        req_list = [bundle, pack, exp_pack, sf_pack, ai_p4, ai_p5, ai_p6, ai_p7, wasm, fw_notes]
        pkg_list = [bundle, pack, exp_pack, sf_pack, ai_p4, ai_p5, ai_p6, ai_p7, wasm]
        for req in req_list:
            if not req.is_file():
                raise FileNotFoundError(f"Missing firmware release artifact: {req}")
        lines = [f"{sha256_file(p)}  {p.name}\n" for p in pkg_list]
        if not dry_run:
            sums.write_text("".join(lines), encoding="utf-8")
        else:
            print(f"  [dry-run] Would write {sums}")
        fw_assets = [*pkg_list, sums]

    host_assets: list[pathlib.Path] = []
    if target in ("host", "all"):
        apk = host_dir / "build" / "release" / f"FrankenLuccaStudio-{host_ver}.apk"
        apk_sha = host_dir / "build" / "release" / f"FrankenLuccaStudio-{host_ver}.apk.sha256"
        for req in (apk, host_notes):
            if not req.is_file():
                raise FileNotFoundError(f"Missing host release artifact: {req}")
        sha_line = f"{sha256_file(apk)}  {apk.name}\n"
        if not dry_run:
            apk_sha.write_text(sha_line, encoding="utf-8")
        else:
            print(f"  [dry-run] Would write {apk_sha}")
        host_assets = [apk, apk_sha]

    return fw_assets, fw_notes, host_assets, host_notes


def parse_args() -> argparse.Namespace:
    """Parse CLI arguments."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--target",
        choices=("firmware", "host", "all"),
        default="all",
        help="Which repository release(s) to publish (default: all)",
    )
    parser.add_argument(
        "--android-dir",
        type=pathlib.Path,
        default=None,
        help="Path to sibling RemoteFM1Android repo (defaults to ../RemoteFM1Android)",
    )
    parser.add_argument("--dry-run", action="store_true", help="Validate without tagging or publishing")
    parser.add_argument("--skip-pages", action="store_true", help="Skip GitHub Pages verification")
    parser.add_argument("--skip-about", action="store_true", help="Skip sync_github_about.py")
    parser.add_argument(
        "--allow-dirty",
        action="store_true",
        help="Allow running while worktrees have unpushed edits (use only with --dry-run)",
    )
    return parser.parse_args()


def main() -> int:
    """Run paired release validation, tagging, and publishing."""
    args = parse_args()
    fw_dir = pathlib.Path(__file__).resolve().parent.parent
    default_host = next((p for p in (fw_dir.parent / "FrankenLucca-Studio", fw_dir.parent / "RemoteFM1Android") if p.is_dir()), fw_dir.parent / "RemoteFM1Android")
    host_dir = (args.android_dir or default_host).resolve()

    lock = json.loads((fw_dir / "versions.lock.json").read_text(encoding="utf-8"))
    fw_ver = lock["felucca_unleashed"]["current"]
    host_ver = lock["remote_fm1_android"]["current_name"]

    print(f"Target versions: Firmware v{fw_ver} | Host v{host_ver}")

    run_cmd([sys.executable, "tools/check_versions.py", "--target", "all" if host_dir.is_dir() else "felucca"], cwd=fw_dir)
    if not args.skip_about:
        about_cmd = [sys.executable, "tools/sync_github_about.py", "--target", args.target, "--sync-in-app"]
        if args.dry_run:
            about_cmd.append("--local-only")
        run_cmd(about_cmd, cwd=fw_dir)

    if args.target in ("firmware", "all"):
        ensure_clean_pushed(fw_dir, FIRMWARE_REPO, args.allow_dirty)
    if args.target in ("host", "all"):
        ensure_clean_pushed(host_dir, HOST_REPO, args.allow_dirty)

    fw_assets, fw_notes, host_assets, host_notes = write_checksums(
        fw_dir, host_dir, fw_ver, host_ver, args.target, args.dry_run
    )

    if not args.skip_pages and args.target in ("firmware", "all"):
        verify_pages(fw_dir, args.dry_run)

    if args.target in ("firmware", "all"):
        ensure_tag_and_release(
            fw_dir,
            FIRMWARE_REPO,
            f"v{fw_ver}",
            f"FrankenLucca Unleashed v{fw_ver}",
            fw_notes,
            fw_assets,
            args.dry_run,
        )

    if args.target in ("host", "all"):
        ensure_tag_and_release(
            host_dir,
            HOST_REPO,
            f"v{host_ver}",
            f"FrankenLucca Studio {host_ver}",
            host_notes,
            host_assets,
            args.dry_run,
        )

    return 0


if __name__ == "__main__":
    raise SystemExit(main())

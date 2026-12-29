#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Felucca Unleashed Contributors
"""Automated visual documentation generator for FrankenLucca Unleashed & Studio.

Inspired by GRiMMBIENT/grimm's automated screenshot pipeline, this tool:
  1. Drives `rfm1_run(.exe)` with `--screen`, `--settle`, `--press`, `--turn`,
     `--sysex`, and `--midi` to capture firmware screens as `.ppm` and convert
     them into compressed PNGs under `docs/images/`.
  2. Converts any existing `.ppm` (`P6` binary or `P3` ASCII) files to PNG with
     zero required third-party packages (uses Pillow when available, or a built-in
     pure-Python `zlib`/`struct` PNG encoder).
  3. Captures or organizes Android tablet screenshots via `android(.exe) screen
     capture -o ...` into `docs/images/`.
  4. Provides `--self-test` to generate and verify a `480x360` PNG round-trip
     cleanly on disk.

Usage:
  python tools/render_manual_screens.py --self-test
  python tools/render_manual_screens.py --rfm1 build/frankenlucca_unleashed-0.90.rfm1
  python tools/render_manual_screens.py --convert-ppm build/screens --out-dir docs/images
  python tools/render_manual_screens.py --tablet-capture workstation_home
"""

from __future__ import annotations

import argparse
from dataclasses import dataclass, field
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import zlib

try:
    from PIL import Image  # type: ignore
except ImportError:  # pragma: no cover - optional acceleration
    Image = None

PNG_SIGNATURE = b"\x89PNG\r\n\x1a\n"
REPO_ROOT = Path(__file__).resolve().parents[1]
DEFAULT_OUT_DIR = REPO_ROOT / "docs" / "images"


class RenderScreenError(RuntimeError):
    """Raised when PPM parsing, PNG encoding/verification, or capture fails."""


@dataclass(frozen=True)
class ScreenShotSpec:
    """Declarative specification for one firmware manual screenshot."""

    slug: str
    title: str
    presses: tuple[str, ...] = ()
    turns: tuple[str, ...] = ()
    midi: tuple[str, ...] = ()
    sysex_hex: tuple[str, ...] = ()
    settle_ms: int = 2200
    seconds: float = 0.25
    expect_ui: str = ""
    extra_args: tuple[str, ...] = field(default_factory=tuple)


DEFAULT_SHOTS: tuple[ScreenShotSpec, ...] = (
    ScreenShotSpec(
        slug="fw_home",
        title="Home Overview",
        expect_ui="HOME",
    ),
    ScreenShotSpec(
        slug="fw_mixer",
        title="4-Track Mixer",
        presses=("HOME@500+40",),
        expect_ui="MIXER",
    ),
    ScreenShotSpec(
        slug="fw_parts",
        title="4-Timbral PARTS Performance",
        turns=("SELECT@550:1", "SELECT@620:1", "SELECT@690:1"),
        expect_ui="PARTS",
    ),
    ScreenShotSpec(
        slug="fw_edit_filter",
        title="EDIT > FILTER Live Bode Graph",
        presses=("EDIT@500+40",),
        turns=("SELECT@600:1", "SELECT@650:1", "SELECT@700:1", "SELECT@750:1", "SELECT@800:1"),
        expect_ui="FILTER",
    ),
    ScreenShotSpec(
        slug="fw_env",
        title="ENV Shaded Envelope",
        presses=("ENV@500+40",),
        expect_ui="ENV",
    ),
    ScreenShotSpec(
        slug="fw_lfo",
        title="LFO Waveform & Routing",
        presses=("LFO@500+40",),
        expect_ui="LFO",
    ),
    ScreenShotSpec(
        slug="fw_fx",
        title="FX Signal-Flow Overview",
        presses=("FX@500+40",),
        expect_ui="FX",
    ),
    ScreenShotSpec(
        slug="fw_seq_step",
        title="SEQ > STEP Piano Roll",
        presses=("SEQ@500+40",),
        expect_ui="STEP",
    ),
    ScreenShotSpec(
        slug="fw_save_presets",
        title="SAVE > PRESETS Browser",
        presses=("SAVE@500+40",),
        turns=("SELECT@600:1",),
        expect_ui="PRESETS",
    ),
    ScreenShotSpec(
        slug="fw_save_waypoints",
        title="SAVE > WAYPNTS 4-Corner Morph",
        presses=("SAVE@500+40",),
        turns=("SELECT@600:-2",),
        expect_ui="WAYPNTS",
    ),
    ScreenShotSpec(
        slug="fw_frodhes",
        title="Engine #58 FRODHES Physical Electric Piano (EDIT 1)",
        sysex_hex=("f07d464c6370023af7", "f07d464c083a00f7"),
        presses=("EDIT@2050+45",),
        midi=("903c6e@2150", "904064@2150", "904364@2150"),
        settle_ms=2300,
        seconds=0.35,
        expect_ui="EDIT 1",
    ),
    ScreenShotSpec(
        slug="fw_bsmono",
        title="Engine #59 BS-MONO Bass & Acid (EDIT 1)",
        sysex_hex=("f07d464c6370023bf7", "f07d464c083b00f7"),
        presses=("EDIT@2050+45",),
        midi=("90306e@2150",),
        settle_ms=2300,
        seconds=0.35,
        expect_ui="EDIT 1",
    ),
    ScreenShotSpec(
        slug="fw_grimm",
        title="Engine #60 GRIMM Dark Ambient (EDIT 1)",
        sysex_hex=("f07d464c6370023cf7", "f07d464c083c00f7"),
        presses=("EDIT@2050+45",),
        midi=("903c6e@2150", "904364@2150"),
        settle_ms=2300,
        seconds=0.35,
        expect_ui="EDIT 1",
    ),
    ScreenShotSpec(
        slug="fw_fauna",
        title="Engine #62 FAUNA Bioacoustic Synthesis (EDIT 1)",
        sysex_hex=("f07d464c6370023ef7", "f07d464c083e00f7"),
        presses=("EDIT@2050+45",),
        midi=("903c6e@2150", "904064@2150", "904364@2150"),
        settle_ms=2300,
        seconds=0.35,
        expect_ui="EDIT 1",
    ),
    ScreenShotSpec(
        slug="fw_noisepro",
        title="Engine #64 NOISE PRO Procedural Noise Synthesis (EDIT 1)",
        sysex_hex=("f07d464c63700240f7", "f07d464c084000f7"),
        presses=("EDIT@2050+45",),
        midi=("903c6e@2150", "904064@2150", "904364@2150"),
        settle_ms=2300,
        seconds=0.35,
        expect_ui="EDIT 1",
    ),
    ScreenShotSpec(
        slug="fw_vitalis",
        title="Engine #61 VITALIS 480x360 Wave Lines & Harmonic Editor",
        sysex_hex=("f07d464c6370023df7", "f07d464c083d00f7"),
        presses=("EDIT@2050+45",),
        turns=("SELECT@2180:1", "SELECT@2240:1"),
        midi=("903c6e@2280", "904064@2280"),
        settle_ms=2400,
        seconds=0.35,
        expect_ui="VITALIS",
    ),
    ScreenShotSpec(
        slug="fw_vapro",
        title="Engine #56 VA PRO TRI CHORD (EDIT 1)",
        sysex_hex=("f07d464c63700238f7", "f07d464c083819f7"),
        presses=("EDIT@2050+45",),
        midi=("903c6e@2150", "904064@2150", "904364@2150"),
        settle_ms=2300,
        seconds=0.35,
        expect_ui="EDIT 1",
    ),
    ScreenShotSpec(
        slug="vapro_pro_480",
        title="Engine #56 VA PRO+ (GR_VAPRO_PRO Tri-VCO + WDF Dual Pane)",
        sysex_hex=("f07d464c63700238f7", "f07d464c083819f7"),
        presses=("EDIT@2050+45",),
        turns=("SELECT@2180:1", "SELECT@2220:1", "SELECT@2260:1", "SELECT@2300:1", "SELECT@2340:1", "SELECT@2380:1"),
        midi=("903c6e@2400", "904064@2400", "904364@2400"),
        settle_ms=2450,
        seconds=0.35,
        expect_ui="VA PRO+",
    ),
)


# ---------------------------------------------------------------------------
# SysEx helpers for Felucca / FrankenLucca Unleashed
# ---------------------------------------------------------------------------

def sysex_frame(cmd: int, payload: bytes = b"") -> bytes:
    """Build a standard Felucca editor SysEx frame (F0 7D 46 4C <cmd> ... F7)."""
    return bytes([0xF0, 0x7D, 0x46, 0x4C, cmd & 0x7F]) + payload + b"\xF7"


def sysex_ed_track(track_idx: int) -> bytes:
    """Select active track 0..3 via ED_TRACK (0x1B)."""
    return sysex_frame(0x1B, bytes([track_idx & 0x7F]))


def sysex_ed_preset(eng_idx: int, preset_idx: int) -> bytes:
    """Select engine & preset via ED_PRESET (0x08)."""
    return sysex_frame(0x08, bytes([eng_idx & 0x7F, preset_idx & 0x7F]))


def sysex_ed_crv(*args: int) -> bytes:
    """Build an ED_CRV (99 / 0x63) SysEx frame."""
    return sysex_frame(99, bytes(a & 0x7F for a in args))


# ---------------------------------------------------------------------------
# Pure-Python PPM parser & PNG encoder / verifier (zero pip dependencies)
# ---------------------------------------------------------------------------

def _tokenize_ppm_header(data: bytes) -> tuple[str, int, int, int, int]:
    """Parse PPM magic, width, height, maxval, and byte offset of pixel payload."""
    tokens: list[bytes] = []
    i = 0
    n = len(data)
    while i < n and len(tokens) < 4:
        b = data[i : i + 1]
        if b in (b" ", b"\t", b"\r", b"\n"):
            i += 1
            continue
        if b == b"#":
            nl = data.find(b"\n", i)
            if nl < 0:
                i = n
                break
            i = nl + 1
            continue
        start = i
        while i < n and data[i : i + 1] not in (b" ", b"\t", b"\r", b"\n", b"#"):
            i += 1
        tokens.append(data[start:i])
    if len(tokens) < 4:
        raise RenderScreenError("Invalid or truncated PPM header")
    magic = tokens[0].decode("ascii", errors="replace")
    if magic not in ("P3", "P6"):
        raise RenderScreenError(f"Unsupported PPM magic '{magic}' (expected P3 or P6)")
    try:
        width = int(tokens[1])
        height = int(tokens[2])
        maxval = int(tokens[3])
    except ValueError as exc:
        raise RenderScreenError(f"Malformed PPM dimensions/maxval: {tokens!r}") from exc
    if width <= 0 or height <= 0 or maxval <= 0 or maxval > 65535:
        raise RenderScreenError(f"Out-of-range PPM geometry {width}x{height} maxval={maxval}")
    # Exactly one whitespace byte separates maxval from P6 binary raster data.
    if magic == "P6" and i < n and data[i : i + 1] in (b" ", b"\t", b"\r", b"\n"):
        i += 1
    return magic, width, height, maxval, i


def parse_ppm(data: bytes) -> tuple[int, int, bytes]:
    """Decode a P6 (binary) or P3 (ASCII) PPM byte buffer into (width, height, rgb24)."""
    magic, width, height, maxval, offset = _tokenize_ppm_header(data)
    expected_samples = width * height * 3
    if magic == "P6":
        if maxval <= 255:
            payload = data[offset:]
            if len(payload) < expected_samples:
                raise RenderScreenError(
                    f"Truncated P6 PPM payload: got {len(payload)} bytes, expected {expected_samples}"
                )
            raw = payload[:expected_samples]
            if maxval == 255:
                return width, height, raw
            return width, height, bytes((v * 255) // maxval for v in raw)
        expected_bytes = expected_samples * 2
        payload = data[offset:]
        if len(payload) < expected_bytes:
            raise RenderScreenError(
                f"Truncated 16-bit P6 PPM payload: got {len(payload)} bytes, expected {expected_bytes}"
            )
        vals = struct.unpack(f">{expected_samples}H", payload[:expected_bytes])
        return width, height, bytes((v * 255) // maxval for v in vals)

    # P3 ASCII PPM
    body = data[offset:].decode("ascii", errors="replace")
    clean_lines = [line.split("#", 1)[0] for line in body.splitlines()]
    parts = " ".join(clean_lines).split()
    if len(parts) < expected_samples:
        raise RenderScreenError(
            f"Truncated P3 PPM payload: got {len(parts)} samples, expected {expected_samples}"
        )
    if maxval == 255:
        rgb = bytes(max(0, min(255, int(parts[k]))) for k in range(expected_samples))
    else:
        rgb = bytes(max(0, min(255, (int(parts[k]) * 255) // maxval)) for k in range(expected_samples))
    return width, height, rgb


def _png_chunk(chunk_type: bytes, data: bytes) -> bytes:
    crc = zlib.crc32(chunk_type + data) & 0xFFFFFFFF
    return struct.pack(">I", len(data)) + chunk_type + data + struct.pack(">I", crc)


def encode_png_pure(width: int, height: int, rgb: bytes) -> bytes:
    """Encode packed RGB24 bytes into a compressed PNG using only stdlib zlib/struct."""
    if width <= 0 or height <= 0:
        raise RenderScreenError(f"Invalid PNG dimensions {width}x{height}")
    stride = width * 3
    if len(rgb) != height * stride:
        raise RenderScreenError(
            f"RGB buffer size mismatch: got {len(rgb)}, expected {height * stride}"
        )
    # Use PNG filter type 1 (Sub) per scanline for crisp lossless compression on UI graphics.
    filtered = bytearray((stride + 1) * height)
    dst = 0
    for y in range(height):
        row_off = y * stride
        filtered[dst] = 1  # Sub filter
        dst += 1
        row = rgb[row_off : row_off + stride]
        for x in range(stride):
            left = row[x - 3] if x >= 3 else 0
            filtered[dst + x] = (row[x] - left) & 0xFF
        dst += stride

    ihdr = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    idat = zlib.compress(bytes(filtered), level=9)
    return (
        PNG_SIGNATURE
        + _png_chunk(b"IHDR", ihdr)
        + _png_chunk(b"IDAT", idat)
        + _png_chunk(b"IEND", b"")
    )


def _paeth(a: int, b: int, c: int) -> int:
    p = a + b - c
    pa = abs(p - a)
    pb = abs(p - b)
    pc = abs(p - c)
    if pa <= pb and pa <= pc:
        return a
    if pb <= pc:
        return b
    return c


def verify_png(png_path: Path, expected_size: tuple[int, int] | None = None) -> tuple[int, int, int, bytes | None]:
    """Validate PNG signature, chunk CRCs, IHDR geometry, and decompress RGB24 pixels when color_type==2."""
    raw = png_path.read_bytes()
    if not raw.startswith(PNG_SIGNATURE):
        raise RenderScreenError(f"{png_path}: invalid PNG signature")
    pos = len(PNG_SIGNATURE)
    ihdr_data: bytes | None = None
    idat_chunks: list[bytes] = []
    saw_iend = False

    while pos < len(raw):
        if pos + 12 > len(raw):
            raise RenderScreenError(f"{png_path}: truncated PNG chunk header at offset {pos}")
        length = struct.unpack(">I", raw[pos : pos + 4])[0]
        ctype = raw[pos + 4 : pos + 8]
        cdata = raw[pos + 8 : pos + 8 + length]
        if pos + 12 + length > len(raw):
            raise RenderScreenError(f"{png_path}: truncated chunk {ctype!r}")
        stored_crc = struct.unpack(">I", raw[pos + 8 + length : pos + 12 + length])[0]
        calc_crc = zlib.crc32(ctype + cdata) & 0xFFFFFFFF
        if stored_crc != calc_crc:
            raise RenderScreenError(f"{png_path}: CRC mismatch in {ctype!r}")
        if ctype == b"IHDR":
            ihdr_data = cdata
        elif ctype == b"IDAT":
            idat_chunks.append(cdata)
        elif ctype == b"IEND":
            saw_iend = True
            break
        pos += 12 + length

    if ihdr_data is None or len(ihdr_data) != 13:
        raise RenderScreenError(f"{png_path}: missing or malformed IHDR")
    if not saw_iend:
        raise RenderScreenError(f"{png_path}: missing IEND chunk")
    width, height, bit_depth, color_type, comp, filt, interlace = struct.unpack(">IIBBBBB", ihdr_data)
    if expected_size is not None and (width, height) != expected_size:
        raise RenderScreenError(
            f"{png_path}: expected {expected_size[0]}x{expected_size[1]}, got {width}x{height}"
        )
    if comp != 0 or filt != 0 or interlace != 0:
        raise RenderScreenError(f"{png_path}: unsupported PNG flags ({comp}, {filt}, {interlace})")

    decoded_rgb: bytes | None = None
    if bit_depth == 8 and color_type == 2:
        decompressed = zlib.decompress(b"".join(idat_chunks))
        stride = width * 3
        if len(decompressed) != height * (stride + 1):
            raise RenderScreenError(f"{png_path}: unexpected IDAT byte length {len(decompressed)}")
        out = bytearray(height * stride)
        bpp = 3
        for y in range(height):
            ft = decompressed[y * (stride + 1)]
            src_row = decompressed[y * (stride + 1) + 1 : (y + 1) * (stride + 1)]
            dst_off = y * stride
            prev_off = (y - 1) * stride
            for x in range(stride):
                a = out[dst_off + x - bpp] if x >= bpp else 0
                b = out[prev_off + x] if y > 0 else 0
                c = out[prev_off + x - bpp] if (y > 0 and x >= bpp) else 0
                val = src_row[x]
                if ft == 0:
                    rec = val
                elif ft == 1:
                    rec = (val + a) & 0xFF
                elif ft == 2:
                    rec = (val + b) & 0xFF
                elif ft == 3:
                    rec = (val + ((a + b) >> 1)) & 0xFF
                elif ft == 4:
                    rec = (val + _paeth(a, b, c)) & 0xFF
                else:
                    raise RenderScreenError(f"{png_path}: unsupported PNG filter type {ft}")
                out[dst_off + x] = rec
        decoded_rgb = bytes(out)

    return width, height, color_type, decoded_rgb


def convert_ppm_to_png(ppm_path: Path, png_path: Path, use_pillow: bool = True) -> tuple[int, int]:
    """Convert a `.ppm` file to a compressed `.png` file and return `(width, height)`."""
    png_path.parent.mkdir(parents=True, exist_ok=True)
    if use_pillow and Image is not None:
        with Image.open(ppm_path) as im:
            rgb_im = im.convert("RGB")
            width, height = rgb_im.size
            rgb_im.save(png_path, format="PNG", optimize=True)
        return width, height

    width, height, rgb = parse_ppm(ppm_path.read_bytes())
    png_bytes = encode_png_pure(width, height, rgb)
    png_path.write_bytes(png_bytes)
    return width, height


# ---------------------------------------------------------------------------
# Tool discovery & live capture drivers
# ---------------------------------------------------------------------------

def find_rfm1_run(explicit: Path | None = None) -> Path:
    """Locate `rfm1_run.exe` or `rfm1_run` across workspace and sibling toolchains."""
    candidates: list[Path] = []
    if explicit is not None:
        candidates.append(explicit)
    env_bin = os.environ.get("RFM1_RUN")
    if env_bin:
        candidates.append(Path(env_bin))
    exe = "rfm1_run.exe" if sys.platform == "win32" else "rfm1_run"
    candidates.extend([
        REPO_ROOT / ".tools" / "bin" / exe,
        REPO_ROOT / "build" / exe,
        REPO_ROOT.parent / "FM-1 CFW 2 RFM1" / ".tools" / "bin" / exe,
    ])
    for cand in candidates:
        if cand.is_file():
            return cand
    found = shutil.which(exe) or shutil.which("rfm1_run")
    if found:
        return Path(found)
    raise RenderScreenError(
        "Could not locate rfm1_run(.exe). Pass --rfm1-run PATH or set RFM1_RUN."
    )


def find_android_cli(explicit: Path | None = None) -> Path:
    """Locate `android.exe` or `android` CLI for tablet screen captures."""
    if explicit is not None and explicit.is_file():
        return explicit
    for name in ("android.exe", "android"):
        found = shutil.which(name)
        if found:
            return Path(found)
    local_app = os.environ.get("LOCALAPPDATA")
    if local_app:
        for rel in ("Android/cli/android.exe", "Google/Android/cli/android.exe"):
            cand = Path(local_app) / rel
            if cand.is_file():
                return cand
    raise RenderScreenError(
        "Could not locate android(.exe) CLI in PATH. Pass --android-cli PATH."
    )


def render_shot(
    rfm1_run: Path,
    rfm1_core: Path,
    spec: ScreenShotSpec,
    out_dir: Path,
    fs1_folder: Path | None = None,
    use_pillow: bool = True,
) -> dict[str, object]:
    """Run `rfm1_run` for one `ScreenShotSpec` and write `out_dir/<slug>.png`."""
    out_png = out_dir / f"{spec.slug}.png"
    with tempfile.TemporaryDirectory() as td:
        tmp = Path(td)
        ppm_path = tmp / f"{spec.slug}.ppm"
        wav_path = tmp / f"{spec.slug}.wav"
        cmd = [
            str(rfm1_run),
            "--settle",
            str(spec.settle_ms),
            "--seconds",
            f"{spec.seconds:.2f}",
            "--keys",
            "none",
            "--min-rms",
            "0",
            "--wav",
            str(wav_path),
            "--screen",
            str(ppm_path),
        ]
        if fs1_folder is not None:
            cmd += ["--folder", str(fs1_folder)]
        if spec.sysex_hex:
            syx_path = tmp / f"{spec.slug}.syx"
            syx_bytes = b"".join(bytes.fromhex(h.replace(" ", "")) for h in spec.sysex_hex)
            syx_path.write_bytes(syx_bytes)
            cmd += ["--sysex", str(syx_path)]
        for pr in spec.presses:
            cmd += ["--press", pr]
        for tn in spec.turns:
            cmd += ["--turn", tn]
        for ev in spec.midi:
            cmd += ["--midi", ev]
        if spec.expect_ui:
            cmd += ["--expect-ui", spec.expect_ui]
        cmd.extend(spec.extra_args)
        cmd.append(str(rfm1_core))

        res = subprocess.run(cmd, capture_output=True, text=True)
        if res.returncode != 0:
            raise RenderScreenError(
                f"rfm1_run failed for {spec.slug} ({res.returncode}): {res.stderr or res.stdout}"
            )
        if not ppm_path.is_file():
            raise RenderScreenError(f"rfm1_run did not emit PPM for {spec.slug}")
        width, height = convert_ppm_to_png(ppm_path, out_png, use_pillow=use_pillow)
        verify_png(out_png, expected_size=(width, height))

    return {
        "slug": spec.slug,
        "title": spec.title,
        "path": str(out_png),
        "width": width,
        "height": height,
        "bytes": out_png.stat().st_size,
    }


def capture_tablet_screen(
    android_cli: Path,
    slug: str,
    out_dir: Path,
    annotate: bool = False,
) -> Path:
    """Capture a live Android tablet screenshot via `android(.exe) screen capture` into `docs/images/`."""
    out_dir.mkdir(parents=True, exist_ok=True)
    safe_slug = "".join(c if (c.isalnum() or c in ("-", "_")) else "_" for c in slug).strip("_")
    if not safe_slug:
        raise RenderScreenError("Tablet capture slug must not be empty")
    if not safe_slug.startswith("tablet_"):
        safe_slug = f"tablet_{safe_slug}"
    out_png = out_dir / f"{safe_slug}.png"
    cmd = [str(android_cli), "screen", "capture"]
    if annotate:
        cmd.append("--annotate")
    cmd += ["-o", str(out_png)]
    res = subprocess.run(cmd, capture_output=True, text=True)
    if res.returncode != 0:
        raise RenderScreenError(
            f"android screen capture failed ({res.returncode}): {res.stderr or res.stdout}"
        )
    if not out_png.is_file():
        raise RenderScreenError(f"Expected screenshot not created: {out_png}")
    verify_png(out_png)
    return out_png


def import_tablet_captures(src_dir: Path, out_dir: Path) -> list[Path]:
    """Validate and copy existing tablet PNG captures into `docs/images/tablet_*.png`."""
    if not src_dir.is_dir():
        raise RenderScreenError(f"Missing tablet capture directory: {src_dir}")
    out_dir.mkdir(parents=True, exist_ok=True)
    imported: list[Path] = []
    for png in sorted(src_dir.glob("*.png")):
        verify_png(png)
        name = png.name if png.name.startswith("tablet_") else f"tablet_{png.name}"
        dest = out_dir / name
        shutil.copy2(png, dest)
        verify_png(dest)
        imported.append(dest)
    return imported


def load_shots_manifest(path: Path) -> list[ScreenShotSpec]:
    """Load custom `ScreenShotSpec` entries from a JSON file."""
    data = json.loads(path.read_text(encoding="utf-8-sig"))
    if not isinstance(data, list):
        raise RenderScreenError(f"{path}: shot manifest must be a JSON array")
    specs: list[ScreenShotSpec] = []
    for item in data:
        specs.append(
            ScreenShotSpec(
                slug=str(item["slug"]),
                title=str(item.get("title", item["slug"])),
                presses=tuple(item.get("presses", ())),
                turns=tuple(item.get("turns", ())),
                midi=tuple(item.get("midi", ())),
                sysex_hex=tuple(item.get("sysex_hex", ())),
                settle_ms=int(item.get("settle_ms", 2200)),
                seconds=float(item.get("seconds", 0.25)),
                expect_ui=str(item.get("expect_ui", "")),
                extra_args=tuple(item.get("extra_args", ())),
            )
        )
    return specs


# ---------------------------------------------------------------------------
# Self-test: synthetic 480x360 PPM -> PNG disk write & pixel round-trip
# ---------------------------------------------------------------------------

def _make_synthetic_480x360_rgb() -> bytes:
    """Generate a deterministic 480x360 widescreen test pattern matching UI zones."""
    w, h = 480, 360
    buf = bytearray(w * h * 3)
    for y in range(h):
        for x in range(w):
            # Dark background (#0C101C)
            r, g, b = 12, 16, 28
            if y < 24:
                # Header bar
                r, g, b = 26, 36, 62
            elif y >= 322:
                # Family-color footer + 16 step LEDs
                r, g, b = (22, 28, 44) if y < 354 else (0, 210, 180)
                if 332 <= y <= 346 and 16 <= x < 464 and ((x - 16) % 28) < 20:
                    step = (x - 16) // 28
                    r, g, b = (255, 190, 40) if step % 4 == 0 else (70, 130, 210)
            elif 28 <= y < 72:
                # Top parameter cards (Row 1 left, Row 2 right)
                if (x % 60) not in (0, 59):
                    r, g, b = (32, 48, 82) if x < 239 else (44, 38, 86)
            elif x == 239:
                # Center pane divider
                r, g, b = 90, 110, 150
            elif 78 <= y < 318 and x < 239:
                # Left visualizer Bode/envelope curve
                curve_y = int(198 - 80 * ((x / 239.0) ** 0.7))
                if abs(y - curve_y) <= 2:
                    r, g, b = 60, 240, 200
            elif 78 <= y < 318 and x >= 243:
                # Right T1..T4 mixer bars
                lane = (y - 84) // 56
                bar_w = (lane + 1) * 42
                if 84 <= y < 308 and ((y - 84) % 56) < 40 and (x - 248) < bar_w and x >= 248:
                    r, g, b = 80 + lane * 40, 180, 255 - lane * 35
            off = (y * w + x) * 3
            buf[off] = r
            buf[off + 1] = g
            buf[off + 2] = b
    return bytes(buf)


def run_self_test(save_path: Path | None = None) -> int:
    """Verify pure-Python 480x360 P6/P3 PPM -> PNG generation and lossless round-trip on disk."""
    w, h = 480, 360
    rgb = _make_synthetic_480x360_rgb()
    p6_bytes = f"P6\n# FrankenLucca 480x360 test\n{w} {h}\n255\n".encode("ascii") + rgb

    with tempfile.TemporaryDirectory() as td:
        tmp = Path(td)
        ppm_p6 = tmp / "test_480x360.ppm"
        png_out = save_path if save_path is not None else (tmp / "test_480x360.png")
        ppm_p6.write_bytes(p6_bytes)

        # Force pure-Python path first to guarantee zero-dependency correctness.
        cw, ch = convert_ppm_to_png(ppm_p6, png_out, use_pillow=False)
        if (cw, ch) != (w, h):
            raise RenderScreenError(f"Expected 480x360, converted {cw}x{ch}")
        vw, vh, ctype, decoded = verify_png(png_out, expected_size=(w, h))
        if decoded != rgb:
            raise RenderScreenError("Decoded PNG RGB payload did not match source 480x360 raster!")

        # Also test P3 ASCII parser on a small 4x2 fixture.
        p3_bytes = b"P3\n# comment\n4 2\n255\n255 0 0  0 255 0  0 0 255  255 255 255\n1 2 3  4 5 6  7 8 9  10 11 12\n"
        pw, ph, prgb = parse_ppm(p3_bytes)
        if (pw, ph) != (4, 2) or len(prgb) != 24 or prgb[:3] != b"\xff\x00\x00":
            raise RenderScreenError("P3 ASCII PPM parser check failed")

        # Verify SysEx helper framing.
        if sysex_ed_track(2) != b"\xF0\x7D\x46\x4C\x1B\x02\xF7":
            raise RenderScreenError("sysex_ed_track framing check failed")
        if sysex_ed_preset(57, 0) != b"\xF0\x7D\x46\x4C\x08\x39\x00\xF7":
            raise RenderScreenError("sysex_ed_preset framing check failed")

        png_size = png_out.stat().st_size
        raw_size = len(rgb)
        ratio = png_size / raw_size
        print(
            f"[PASS] self-test: verified {vw}x{vh} RGB (color_type={ctype}) PNG on disk "
            f"({png_size:,} B vs {raw_size:,} B raw, ratio={ratio:.3f}, path={png_out})"
        )
    return 0


def build_arg_parser() -> argparse.ArgumentParser:
    ap = argparse.ArgumentParser(
        description="Render FrankenLucca Unleashed firmware & Studio tablet screenshots to docs/images/."
    )
    ap.add_argument("--self-test", action="store_true", help="Generate & verify a 480x360 PNG cleanly on disk.")
    ap.add_argument("--out", type=Path, help="Optional output file path for --self-test.")
    ap.add_argument("--rfm1", type=Path, help="Path to .rfm1 core to render manual screens from.")
    ap.add_argument("--rfm1-run", type=Path, help="Explicit path to rfm1_run(.exe).")
    ap.add_argument("--folder", type=Path, help="Optional fs1 /data/ folder passed via --folder to rfm1_run.")
    ap.add_argument("--shots", type=Path, help="Optional JSON manifest of ScreenShotSpec entries.")
    ap.add_argument("--convert-ppm", type=Path, help="Directory of existing .ppm files to convert into PNGs.")
    ap.add_argument("--fb800", action="store_true", help="Invoke build/host/render_fb800 to capture 800x600 HD screens (with optional --shots manifest).")
    ap.add_argument("--build-fb800", action="store_true", help="Compile tools/render_fb800.c into build/host/render_fb800(.exe) before running --fb800.")
    ap.add_argument("--fb800-bin", type=Path, help="Explicit path to render_fb800(.exe).")
    ap.add_argument("--tablet-capture", help="Capture live Android screen via `android screen capture` with slug.")
    ap.add_argument("--tablet-annotate", action="store_true", help="Pass --annotate to `android screen capture`.")
    ap.add_argument("--import-tablet", type=Path, help="Import & validate existing tablet PNGs from directory.")
    ap.add_argument("--android-cli", type=Path, help="Explicit path to android(.exe) CLI.")
    ap.add_argument("--out-dir", type=Path, default=DEFAULT_OUT_DIR, help="Output PNG directory (default: docs/images).")
    ap.add_argument("--pure-python", action="store_true", help="Force pure-Python PNG encoder even if Pillow is installed.")
    return ap


def main(argv: list[str] | None = None) -> int:
    ap = build_arg_parser()
    args = ap.parse_args(argv)
    use_pillow = not args.pure_python

    try:
        if args.self_test:
            return run_self_test(args.out)

        did_work = False

        if args.build_fb800:
            sys.path.insert(0, str(REPO_ROOT / "tools"))
            import run_qa  # type: ignore
            if os.name == "nt":
                vc, cl, _cm, _ct = run_qa._find_windows_tools()
            else:
                vc, cl = None, shutil.which("clang")
            ok_mi, msg_mi = run_qa.ensure_mi_lib(False)
            if not ok_mi:
                raise RenderScreenError(f"mi_dsp_lib failed: {msg_mi}")
            ok_b, built_exe, msg_b, _dt = run_qa.compile_c_target(
                "render_fb800",
                ["tools/render_fb800.c", "daw/third_party/mts_esp/libMTSClient.cpp"],
                extra_flags=["-Idaw/include", "-Idaw/third_party/mts_esp"],
                link_mi=True,
                force_compile=False,
                core_mtime=max(run_qa._latest_core_mtime(), (REPO_ROOT / "tools" / "render_fb800.c").stat().st_mtime),
                vcvars=vc,
                clang=cl,
            )
            if not ok_b:
                raise RenderScreenError(f"render_fb800 compile failed: {msg_b}")
            args.fb800_bin = built_exe
            args.fb800 = True
            print(f"[BUILD] render_fb800 -> {built_exe}")

        if args.fb800:
            exe = args.fb800_bin
            if exe is None:
                for cand in (
                    REPO_ROOT / "build" / "host" / "render_fb800.exe",
                    REPO_ROOT / "build" / "host" / "render_fb800",
                    REPO_ROOT / "build" / "render_fb800.exe",
                    REPO_ROOT / "build" / "render_fb800",
                ):
                    if cand.is_file():
                        exe = cand
                        break
            if exe is None or not exe.is_file():
                raise RenderScreenError("render_fb800 binary not found (build tools/render_fb800.c or pass --fb800-bin)")
            with tempfile.TemporaryDirectory(prefix="fl_fb800_") as td:
                cmd = [str(exe), "--out-dir", td]
                if args.shots is not None:
                    cmd.extend(["--manifest", str(args.shots)])
                rc = subprocess.run(cmd, check=False).returncode
                if rc != 0:
                    raise RenderScreenError(f"render_fb800 failed with exit code {rc}")
                args.out_dir.mkdir(parents=True, exist_ok=True)
                for ppm in sorted(Path(td).glob("*.ppm")):
                    dst = args.out_dir / f"{ppm.stem}.png"
                    w, h = convert_ppm_to_png(ppm, dst, use_pillow=use_pillow)
                    verify_png(dst, expected_size=(w, h))
                    print(f"[FB800] {ppm.name} -> {dst} ({w}x{h})")
            did_work = True

        if args.convert_ppm is not None:
            if not args.convert_ppm.is_dir():
                raise RenderScreenError(f"Missing PPM directory: {args.convert_ppm}")
            args.out_dir.mkdir(parents=True, exist_ok=True)
            ppms = sorted(args.convert_ppm.glob("*.ppm"))
            if not ppms:
                raise RenderScreenError(f"No .ppm files found in {args.convert_ppm}")
            for ppm in ppms:
                dst = args.out_dir / f"{ppm.stem}.png"
                w, h = convert_ppm_to_png(ppm, dst, use_pillow=use_pillow)
                verify_png(dst, expected_size=(w, h))
                print(f"[PNG] {ppm.name} -> {dst} ({w}x{h})")
            did_work = True

        if args.rfm1 is not None:
            if not args.rfm1.is_file():
                raise RenderScreenError(f"Missing .rfm1 file: {args.rfm1}")
            rfm1_run = find_rfm1_run(args.rfm1_run)
            specs = load_shots_manifest(args.shots) if args.shots else list(DEFAULT_SHOTS)
            args.out_dir.mkdir(parents=True, exist_ok=True)
            results = []
            for spec in specs:
                info = render_shot(
                    rfm1_run=rfm1_run,
                    rfm1_core=args.rfm1,
                    spec=spec,
                    out_dir=args.out_dir,
                    fs1_folder=args.folder,
                    use_pillow=use_pillow,
                )
                results.append(info)
                print(
                    f"[SHOT] {info['slug']} ({info['width']}x{info['height']}, "
                    f"{info['bytes']:,} B) -> {info['path']}"
                )
            did_work = True

        if args.tablet_capture:
            cli = find_android_cli(args.android_cli)
            out_png = capture_tablet_screen(cli, args.tablet_capture, args.out_dir, annotate=args.tablet_annotate)
            print(f"[TABLET] captured {out_png}")
            did_work = True

        if args.import_tablet is not None:
            imported = import_tablet_captures(args.import_tablet, args.out_dir)
            for p in imported:
                print(f"[TABLET] imported {p}")
            did_work = True

        if not did_work:
            ap.print_help()
            return 2
    except RenderScreenError as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Felucca Unleashed contributors
"""
dsp2felucca.py — Inspect, validate, and compile Faust (.dsp), Plugdata/Pd (.pd via hvcc),
or C (.c) audio DSP modules into standalone WebAssembly (.wasm) binaries implementing the
Felucca User DSP ABI:

  void fl_dsp_init(int sr);
  void fl_dsp_set_param(int idx, float v01);
  void fl_dsp_process(float *inL, float *inR, float *outL, float *outR, int nframes);
  void fl_dsp_midi(int status, int d1, int d2);   // optional MIDI/MPE receiver

Built-in self-test / demo generator:
  python tools/dsp2felucca.py --demo-sine --verify
  python tools/dsp2felucca.py --demo-sine -o build/demo_sine.wasm --verify
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
from dataclasses import dataclass, field
from pathlib import Path
from typing import Any, Dict, List, Optional, Sequence, Tuple, Union

WASM_MAGIC = b"\x00asm"
WASM_VERSION = 1

VAL_I32 = 0x7F
VAL_I64 = 0x7E
VAL_F32 = 0x7D
VAL_F64 = 0x7C

VAL_NAMES = {
    VAL_I32: "i32",
    VAL_I64: "i64",
    VAL_F32: "f32",
    VAL_F64: "f64",
}

FELUCCA_META_SECTION = ".felucca_meta"

REQUIRED_EXPORTS: Dict[str, Tuple[Tuple[int, ...], Tuple[int, ...]]] = {
    "fl_dsp_init": ((VAL_I32,), ()),
    "fl_dsp_set_param": ((VAL_I32, VAL_F32), ()),
    "fl_dsp_process": ((VAL_I32, VAL_I32, VAL_I32, VAL_I32, VAL_I32), ()),
}

OPTIONAL_MIDI_EXPORT: Tuple[str, Tuple[Tuple[int, ...], Tuple[int, ...]]] = (
    "fl_dsp_midi",
    ((VAL_I32, VAL_I32, VAL_I32), ()),
)

OPTIONAL_TRANSPORT_EXPORT: Tuple[str, Tuple[Tuple[int, ...], Tuple[int, ...]]] = (
    "fl_dsp_transport",
    ((VAL_F32, VAL_I32, VAL_F32), ()),
)


def _u32_leb(n: int) -> bytes:
    if n < 0:
        raise ValueError(f"Negative u32 LEB128: {n}")
    out = bytearray()
    while True:
        b = n & 0x7F
        n >>= 7
        if n:
            out.append(b | 0x80)
        else:
            out.append(b)
            break
    return bytes(out)


def _s32_leb(n: int) -> bytes:
    out = bytearray()
    more = True
    while more:
        b = n & 0x7F
        n >>= 7
        if (n == 0 and (b & 0x40) == 0) or (n == -1 and (b & 0x40) != 0):
            more = False
        else:
            b |= 0x80
        out.append(b)
    return bytes(out)


def _f32_le(v: float) -> bytes:
    return struct.pack("<f", v)


def _section(sec_id: int, payload: bytes) -> bytes:
    return bytes([sec_id]) + _u32_leb(len(payload)) + payload


def _str_bytes(s: str) -> bytes:
    b = s.encode("utf-8")
    return _u32_leb(len(b)) + b


class _WasmReader:
    def __init__(self, data: bytes) -> None:
        self.data = data
        self.pos = 0

    def remaining(self) -> int:
        return len(self.data) - self.pos

    def read_bytes(self, n: int) -> bytes:
        if self.pos + n > len(self.data):
            raise ValueError(f"WASM underrun at {self.pos} (need {n}, have {self.remaining()})")
        out = self.data[self.pos : self.pos + n]
        self.pos += n
        return out

    def u8(self) -> int:
        return self.read_bytes(1)[0]

    def u32(self) -> int:
        val = 0
        shift = 0
        for _ in range(5):
            b = self.u8()
            val |= (b & 0x7F) << shift
            if not (b & 0x80):
                return val
            shift += 7
        raise ValueError("LEB128 u32 overflow")

    def s32(self) -> int:
        val = 0
        shift = 0
        for _ in range(5):
            b = self.u8()
            val |= (b & 0x7F) << shift
            shift += 7
            if not (b & 0x80):
                if shift < 32 and (b & 0x40):
                    val |= -(1 << shift)
                return val
        raise ValueError("LEB128 s32 overflow")

    def name(self) -> str:
        n = self.u32()
        return self.read_bytes(n).decode("utf-8")


def append_custom_section(
    wasm_bytes: bytes,
    section_name: str = FELUCCA_META_SECTION,
    payload: Union[bytes, bytearray, str, Dict[str, Any]] = b"",
) -> bytes:
    """Append (or replace) a WASM custom section (id=0) with `section_name` and `payload`."""
    if len(wasm_bytes) < 8 or wasm_bytes[:4] != WASM_MAGIC:
        raise ValueError("Cannot append custom section to invalid WASM binary")
    ver = struct.unpack("<I", wasm_bytes[4:8])[0]
    if ver != WASM_VERSION:
        raise ValueError(f"Unsupported WASM version {ver}")

    if isinstance(payload, dict):
        raw_payload = json.dumps(payload, separators=(",", ":"), ensure_ascii=False).encode("utf-8")
    elif isinstance(payload, str):
        raw_payload = payload.encode("utf-8")
    else:
        raw_payload = bytes(payload)

    rebuilt = bytearray(wasm_bytes[:8])
    r = _WasmReader(wasm_bytes[8:])
    while r.remaining() > 0:
        sec_id = r.u8()
        sec_len = r.u32()
        sec_bytes = r.read_bytes(sec_len)
        if sec_id == 0:
            try:
                sr = _WasmReader(sec_bytes)
                existing_name = sr.name()
                if existing_name == section_name:
                    continue
            except Exception:
                pass
        rebuilt.extend(_section(sec_id, sec_bytes))

    custom_payload = _str_bytes(section_name) + raw_payload
    rebuilt.extend(_section(0, custom_payload))
    return bytes(rebuilt)


def extract_custom_section_raw(
    wasm_bytes: bytes, section_name: str = FELUCCA_META_SECTION
) -> Optional[bytes]:
    """Return raw payload bytes for custom section `section_name`, or None if absent."""
    if len(wasm_bytes) < 8 or wasm_bytes[:4] != WASM_MAGIC:
        return None
    ver = struct.unpack("<I", wasm_bytes[4:8])[0]
    if ver != WASM_VERSION:
        return None
    r = _WasmReader(wasm_bytes[8:])
    try:
        while r.remaining() > 0:
            sec_id = r.u8()
            sec_len = r.u32()
            sec_bytes = r.read_bytes(sec_len)
            if sec_id == 0:
                sr = _WasmReader(sec_bytes)
                if sr.name() == section_name:
                    return sr.read_bytes(sr.remaining())
    except Exception:
        return None
    return None


def extract_custom_section(
    wasm_bytes: bytes, section_name: str = FELUCCA_META_SECTION
) -> Optional[Dict[str, Any]]:
    """Read custom section `section_name` and return decoded JSON metadata dict, or None."""
    raw = extract_custom_section_raw(wasm_bytes, section_name)
    if raw is None:
        return None
    try:
        decoded = json.loads(raw.decode("utf-8"))
        return decoded if isinstance(decoded, dict) else None
    except Exception:
        return None


@dataclass
class WasmInspectReport:
    ok: bool
    size_bytes: int
    sha256: str
    abi: str = "UNKNOWN"
    has_midi: bool = False
    has_transport: bool = False
    meta: Optional[Dict[str, Any]] = None
    memory_pages_min: int = 0
    memory_pages_max: Optional[int] = None
    memory_exported: bool = False
    imports: List[str] = field(default_factory=list)
    exports: Dict[str, str] = field(default_factory=dict)
    errors: List[str] = field(default_factory=list)

    def to_dict(self) -> dict:
        return {
            "ok": self.ok,
            "abi": self.abi,
            "has_midi": self.has_midi,
            "has_transport": self.has_transport,
            "meta": self.meta,
            "size_bytes": self.size_bytes,
            "sha256": self.sha256,
            "memory_pages_min": self.memory_pages_min,
            "memory_pages_max": self.memory_pages_max,
            "memory_exported": self.memory_exported,
            "imports": self.imports,
            "exports": self.exports,
            "errors": self.errors,
        }


AbiReport = WasmInspectReport


def inspect_wasm(data: bytes) -> WasmInspectReport:
    """Parse a .wasm binary and validate Felucca, Heavy (hvcc), or Faust WASM ABI."""
    sha = hashlib.sha256(data).hexdigest()
    rep = WasmInspectReport(ok=False, size_bytes=len(data), sha256=sha)
    if len(data) < 8 or data[:4] != WASM_MAGIC:
        rep.errors.append("Missing WASM magic header (\\0asm)")
        return rep
    ver = struct.unpack("<I", data[4:8])[0]
    if ver != WASM_VERSION:
        rep.errors.append(f"Unsupported WASM version {ver} (expected {WASM_VERSION})")
        return rep

    types: List[Tuple[Tuple[int, ...], Tuple[int, ...]]] = []
    import_func_types: List[int] = []
    import_memories: List[Tuple[int, Optional[int]]] = []
    func_types: List[int] = []
    memories: List[Tuple[int, Optional[int]]] = []
    exports_raw: List[Tuple[str, int, int]] = []

    r = _WasmReader(data[8:])
    try:
        while r.remaining() > 0:
            sec_id = r.u8()
            sec_len = r.u32()
            sec_bytes = r.read_bytes(sec_len)
            sr = _WasmReader(sec_bytes)

            if sec_id == 0:  # Custom
                try:
                    cname = sr.name()
                    if cname == FELUCCA_META_SECTION:
                        raw_meta = sr.read_bytes(sr.remaining())
                        parsed_meta = json.loads(raw_meta.decode("utf-8"))
                        if isinstance(parsed_meta, dict):
                            rep.meta = parsed_meta
                except Exception:
                    pass
            elif sec_id == 1:  # Type
                cnt = sr.u32()
                for _ in range(cnt):
                    form = sr.u8()
                    if form != 0x60:
                        raise ValueError(f"Invalid func type form 0x{form:02x}")
                    np = sr.u32()
                    params = tuple(sr.u8() for _ in range(np))
                    nr = sr.u32()
                    results = tuple(sr.u8() for _ in range(nr))
                    types.append((params, results))
            elif sec_id == 2:  # Import
                cnt = sr.u32()
                for _ in range(cnt):
                    mod = sr.name()
                    nm = sr.name()
                    kind = sr.u8()
                    rep.imports.append(f"{mod}.{nm}")
                    if kind == 0:
                        import_func_types.append(sr.u32())
                    elif kind == 1:
                        sr.u8()
                        flags = sr.u8()
                        sr.u32()
                        if flags & 1:
                            sr.u32()
                    elif kind == 2:
                        flags = sr.u8()
                        init_p = sr.u32()
                        max_p = sr.u32() if (flags & 1) else None
                        import_memories.append((init_p, max_p))
                    elif kind == 3:
                        sr.u8()
                        sr.u8()
                    else:
                        raise ValueError(f"Unknown import kind {kind}")
            elif sec_id == 3:  # Function
                cnt = sr.u32()
                for _ in range(cnt):
                    func_types.append(sr.u32())
            elif sec_id == 5:  # Memory
                cnt = sr.u32()
                for _ in range(cnt):
                    flags = sr.u8()
                    init_p = sr.u32()
                    max_p = sr.u32() if (flags & 1) else None
                    memories.append((init_p, max_p))
            elif sec_id == 7:  # Export
                cnt = sr.u32()
                for _ in range(cnt):
                    nm = sr.name()
                    kind = sr.u8()
                    idx = sr.u32()
                    exports_raw.append((nm, kind, idx))
    except Exception as exc:
        rep.errors.append(f"Malformed WASM binary: {exc}")
        return rep

    all_func_types = import_func_types + func_types

    def fmt_sig(sig: Tuple[Tuple[int, ...], Tuple[int, ...]]) -> str:
        p = ", ".join(VAL_NAMES.get(x, f"0x{x:02x}") for x in sig[0])
        res = ", ".join(VAL_NAMES.get(x, f"0x{x:02x}") for x in sig[1])
        return f"({p}) -> ({res})"

    for nm, kind, idx in exports_raw:
        if kind == 2:
            rep.exports[nm] = "memory"
            if nm == "memory" and idx == 0:
                rep.memory_exported = True
        elif kind == 0:
            if idx < len(all_func_types) and all_func_types[idx] < len(types):
                sig = types[all_func_types[idx]]
                rep.exports[nm] = fmt_sig(sig)
            else:
                rep.exports[nm] = "func(invalid_type)"
        elif kind == 1:
            rep.exports[nm] = "table"
        elif kind == 3:
            rep.exports[nm] = "global"

    export_map = {nm: (kind, idx) for nm, kind, idx in exports_raw}
    fn_names = {nm for nm, kind, _ in exports_raw if kind == 0}

    is_felucca = any(k in fn_names for k in REQUIRED_EXPORTS)
    is_hvcc = (
        any(k in fn_names for k in ("hv_process", "hv_processInline", "hv_processInlineInterleaved"))
        and ("hv_new" in fn_names or any(re.fullmatch(r"hv_[A-Za-z0-9_]+_new", k) for k in fn_names))
    )
    is_faust = (
        ("init" in fn_names or "instanceInit" in fn_names)
        and "compute" in fn_names
        and "setParamValue" in fn_names
        and "getNumInputs" in fn_names
        and "getNumOutputs" in fn_names
    )

    if memories:
        rep.memory_pages_min, rep.memory_pages_max = memories[0]
    elif import_memories:
        rep.memory_pages_min, rep.memory_pages_max = import_memories[0]

    if is_felucca or (not is_hvcc and not is_faust):
        rep.abi = "FELUCCA_ABI" if is_felucca else "UNKNOWN"
        if not memories:
            rep.errors.append("Module declares no linear memory")
        if not rep.memory_exported:
            rep.errors.append("Linear memory is not exported as 'memory'")

        for fn_name, expected_sig in REQUIRED_EXPORTS.items():
            if fn_name not in export_map:
                rep.errors.append(f"Missing required export '{fn_name}'")
                continue
            kind, idx = export_map[fn_name]
            if kind != 0:
                rep.errors.append(f"Export '{fn_name}' is not a function")
                continue
            if idx >= len(all_func_types) or all_func_types[idx] >= len(types):
                rep.errors.append(f"Export '{fn_name}' has out-of-range type index")
                continue
            actual_sig = types[all_func_types[idx]]
            if actual_sig != expected_sig:
                rep.errors.append(
                    f"Export '{fn_name}' signature {fmt_sig(actual_sig)} != expected {fmt_sig(expected_sig)}"
                )

        midi_name, midi_sig = OPTIONAL_MIDI_EXPORT
        if midi_name in export_map:
            kind, idx = export_map[midi_name]
            if kind != 0:
                rep.errors.append(f"Export '{midi_name}' is not a function")
            elif idx >= len(all_func_types) or all_func_types[idx] >= len(types):
                rep.errors.append(f"Export '{midi_name}' has out-of-range type index")
            else:
                actual_sig = types[all_func_types[idx]]
                if actual_sig != midi_sig:
                    rep.errors.append(
                        f"Export '{midi_name}' signature {fmt_sig(actual_sig)} != expected {fmt_sig(midi_sig)}"
                    )
                else:
                    rep.has_midi = True

        tr_name, tr_sig = OPTIONAL_TRANSPORT_EXPORT
        if tr_name in export_map:
            kind, idx = export_map[tr_name]
            if kind != 0:
                rep.errors.append(f"Export '{tr_name}' is not a function")
            elif idx >= len(all_func_types) or all_func_types[idx] >= len(types):
                rep.errors.append(f"Export '{tr_name}' has out-of-range type index")
            else:
                actual_sig = types[all_func_types[idx]]
                if actual_sig != tr_sig:
                    rep.errors.append(
                        f"Export '{tr_name}' signature {fmt_sig(actual_sig)} != expected {fmt_sig(tr_sig)}"
                    )
                else:
                    rep.has_transport = True

        if rep.imports:
            rep.errors.append(
                f"Standalone User DSP must have zero host imports (found: {', '.join(rep.imports)})"
            )
    elif is_hvcc:
        rep.abi = "HVCC_HEAVY"
        if not memories and not import_memories:
            rep.errors.append("Heavy WASM module declares or imports no linear memory")
        if memories and not rep.memory_exported:
            rep.errors.append("Heavy WASM linear memory is not exported as 'memory'")
        rep.has_midi = bool(
            any(
                k in fn_names
                for k in (
                    "hv_sendMessageToReceiverFF",
                    "hv_sendMessageToReceiverV",
                    "hv_sendFloatToReceiver",
                    "hv_stringToHash",
                )
            )
            or (rep.meta and rep.meta.get("midi"))
        )
    else:  # is_faust
        rep.abi = "FAUST_WASM"
        if not memories and not import_memories:
            rep.errors.append("Faust WASM module declares or imports no linear memory")
        rep.has_midi = bool((rep.meta and rep.meta.get("midi")) or ("fl_dsp_midi" in fn_names))

    rep.ok = len(rep.errors) == 0
    return rep


def build_demo_sine_wasm() -> bytes:
    """
    Emit a standalone, zero-import WebAssembly MVP binary implementing the Felucca User DSP ABI.

    Memory layout (fixed 2 pages = 128 KiB, leaving upper bytes free for host audio scratch buffers):
      offset 0   : f32 sample_rate (default 48000.0)
      offset 4   : f32 phase in [-1.0, 1.0)
      offset 16  : f32 params[0] (freq norm 0..1 -> 110..880 Hz, default 0.5)
      offset 20  : f32 params[1] (osc level 0..1, default 0.35)
      offset 24  : f32 params[2] (dry throughput 0..1, default 1.0)
      offset 28..44 : f32 params[3..7]
    """
    type_sec = _section(
        1,
        _u32_leb(3)
        + bytes([0x60, 1, VAL_I32, 0])
        + bytes([0x60, 2, VAL_I32, VAL_F32, 0])
        + bytes([0x60, 5, VAL_I32, VAL_I32, VAL_I32, VAL_I32, VAL_I32, 0]),
    )
    func_sec = _section(3, _u32_leb(3) + bytes([0, 1, 2]))
    mem_sec = _section(5, _u32_leb(1) + bytes([0x01]) + _u32_leb(2) + _u32_leb(2))

    exports = [
        ("memory", 0x02, 0),
        ("fl_dsp_init", 0x00, 0),
        ("fl_dsp_set_param", 0x00, 1),
        ("fl_dsp_process", 0x00, 2),
    ]
    exp_payload = bytearray(_u32_leb(len(exports)))
    for nm, kind, idx in exports:
        exp_payload.extend(_str_bytes(nm))
        exp_payload.append(kind)
        exp_payload.extend(_u32_leb(idx))
    exp_sec = _section(7, bytes(exp_payload))

    def i32_const(v: int) -> bytes:
        return bytes([0x41]) + _s32_leb(v)

    def f32_const(v: float) -> bytes:
        return bytes([0x43]) + _f32_le(v)

    def f32_store(offset: int = 0) -> bytes:
        return bytes([0x38, 0x02]) + _u32_leb(offset)

    def f32_load(offset: int = 0) -> bytes:
        return bytes([0x2A, 0x02]) + _u32_leb(offset)

    def local_get(idx: int) -> bytes:
        return bytes([0x20]) + _u32_leb(idx)

    def local_set(idx: int) -> bytes:
        return bytes([0x21]) + _u32_leb(idx)

    def local_tee(idx: int) -> bytes:
        return bytes([0x22]) + _u32_leb(idx)

    b0 = bytearray()
    b0.append(0x00)
    b0.extend(local_get(0) + i32_const(0) + bytes([0x4C]))
    b0.extend(bytes([0x04, 0x40]))
    b0.extend(i32_const(48000) + local_set(0))
    b0.append(0x0B)
    b0.extend(i32_const(0) + local_get(0) + bytes([0xB2]) + f32_store(0))
    b0.extend(i32_const(0) + f32_const(0.0) + f32_store(4))
    b0.extend(i32_const(0) + f32_const(0.5) + f32_store(16))
    b0.extend(i32_const(0) + f32_const(0.35) + f32_store(20))
    b0.extend(i32_const(0) + f32_const(1.0) + f32_store(24))
    b0.append(0x0B)

    b1 = bytearray()
    b1.append(0x00)
    b1.extend(local_get(0) + i32_const(8) + bytes([0x49]))
    b1.extend(bytes([0x04, 0x40]))
    b1.extend(i32_const(16) + local_get(0) + i32_const(2) + bytes([0x74, 0x6A]))
    b1.extend(local_get(1) + f32_const(1.0) + bytes([0x96]))
    b1.extend(f32_const(0.0) + bytes([0x97]))
    b1.extend(f32_store(0))
    b1.append(0x0B)
    b1.append(0x0B)

    b2 = bytearray()
    b2.extend(_u32_leb(2))
    b2.extend(_u32_leb(2) + bytes([VAL_I32]))
    b2.extend(_u32_leb(6) + bytes([VAL_F32]))
    b2.extend(local_get(4) + i32_const(0) + bytes([0x4C]))
    b2.extend(bytes([0x04, 0x40, 0x0F, 0x0B]))

    b2.extend(f32_const(2.0))
    b2.extend(f32_const(110.0) + i32_const(0) + f32_load(16) + f32_const(770.0) + bytes([0x94, 0x92]))
    b2.extend(bytes([0x94]))
    b2.extend(i32_const(0) + f32_load(0) + f32_const(1.0) + bytes([0x97]))
    b2.extend(bytes([0x95]))
    b2.extend(local_set(8))

    b2.extend(i32_const(0) + f32_load(4) + local_set(7))
    b2.extend(i32_const(0) + f32_load(20) + f32_const(0.5) + bytes([0x94]) + local_set(9))
    b2.extend(i32_const(0) + f32_load(24) + local_set(10))
    b2.extend(i32_const(0) + local_set(5))

    b2.extend(bytes([0x03, 0x40]))
    b2.extend(local_get(5) + i32_const(2) + bytes([0x74]) + local_set(6))

    b2.extend(local_get(7))
    b2.extend(f32_const(1.0) + local_get(7) + bytes([0x8B, 0x93]))
    b2.extend(bytes([0x94]) + f32_const(4.0) + bytes([0x94]) + local_tee(11))
    b2.extend(f32_const(0.775) + f32_const(0.225) + local_get(11) + bytes([0x8B, 0x94, 0x92, 0x94]))
    b2.extend(local_get(9) + bytes([0x94]) + local_set(12))

    b2.extend(local_get(2) + local_get(6) + bytes([0x6A]))
    b2.extend(local_get(0) + bytes([0x45]))
    b2.extend(bytes([0x04, VAL_F32]))
    b2.extend(f32_const(0.0))
    b2.append(0x05)
    b2.extend(local_get(0) + local_get(6) + bytes([0x6A]) + f32_load(0) + local_get(10) + bytes([0x94]))
    b2.append(0x0B)
    b2.extend(local_get(12) + bytes([0x92]) + f32_store(0))

    b2.extend(local_get(3) + local_get(6) + bytes([0x6A]))
    b2.extend(local_get(1) + bytes([0x45]))
    b2.extend(bytes([0x04, VAL_F32]))
    b2.extend(f32_const(0.0))
    b2.append(0x05)
    b2.extend(local_get(1) + local_get(6) + bytes([0x6A]) + f32_load(0) + local_get(10) + bytes([0x94]))
    b2.append(0x0B)
    b2.extend(local_get(12) + bytes([0x92]) + f32_store(0))

    b2.extend(local_get(7) + local_get(8) + bytes([0x92]) + local_tee(7))
    b2.extend(f32_const(1.0) + bytes([0x60]))
    b2.extend(bytes([0x04, 0x40]))
    b2.extend(local_get(7) + f32_const(2.0) + bytes([0x93]) + local_set(7))
    b2.append(0x0B)

    b2.extend(local_get(5) + i32_const(1) + bytes([0x6A]) + local_tee(5))
    b2.extend(local_get(4) + bytes([0x48]))
    b2.extend(bytes([0x0D, 0x00]))
    b2.append(0x0B)

    b2.extend(i32_const(0) + local_get(7) + f32_store(4))
    b2.append(0x0B)

    bodies = [bytes(b0), bytes(b1), bytes(b2)]
    code_payload = bytearray(_u32_leb(len(bodies)))
    for body in bodies:
        code_payload.extend(_u32_leb(len(body)))
        code_payload.extend(body)
    code_sec = _section(10, bytes(code_payload))

    raw = WASM_MAGIC + struct.pack("<I", WASM_VERSION) + type_sec + func_sec + mem_sec + exp_sec + code_sec
    demo_meta = {
        "name": "Demo Sine",
        "source": "builtin",
        "midi": False,
        "params": [
            {"idx": 0, "name": "Osc Freq", "min": 110.0, "max": 880.0, "def": 0.5, "cc": None},
            {"idx": 1, "name": "Osc Level", "min": 0.0, "max": 1.0, "def": 0.35, "cc": None},
            {"idx": 2, "name": "Dry Thru", "min": 0.0, "max": 1.0, "def": 1.0, "cc": None},
        ],
    }
    return append_custom_section(raw, FELUCCA_META_SECTION, demo_meta)


C_SCAFFOLD_TEMPLATE = """\
/* Felucca Unleashed User DSP ABI C Template (compile via dsp2felucca.py) */
/* @felucca_meta {"name":"Soft Drive","source":"c","midi":true,"params":[{"idx":0,"name":"Drive","min":0.0,"max":1.0,"def":0.5,"cc":74},{"idx":1,"name":"Mix","min":0.0,"max":1.0,"def":0.5,"cc":1}]} */
#include <stdint.h>

static float s_sr = 48000.0f;
static float s_params[8] = {0.5f, 0.5f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
static float s_mod = 0.0f;
static float s_bpm = 120.0f;
static int s_playing = 0;
static float s_beat_pos = 0.0f;

__attribute__((visibility("default")))
void fl_dsp_init(int sr) {
    s_sr = (sr > 0) ? (float)sr : 48000.0f;
}

__attribute__((visibility("default")))
void fl_dsp_set_param(int idx, float v01) {
    if (idx >= 0 && idx < 8) {
        if (v01 < 0.0f) v01 = 0.0f;
        if (v01 > 1.0f) v01 = 1.0f;
        s_params[idx] = v01;
    }
}

__attribute__((visibility("default")))
void fl_dsp_midi(int status, int d1, int d2) {
    int msg = status & 0xF0;
    if (msg == 0xB0 && (d1 & 0x7F) == 1) {
        s_mod = (float)(d2 & 0x7F) * (1.0f / 127.0f);
    }
}

__attribute__((visibility("default")))
void fl_dsp_transport(float bpm, int playing, float beat_pos) {
    s_bpm = (bpm >= 20.0f && bpm <= 300.0f) ? bpm : 120.0f;
    s_playing = playing ? 1 : 0;
    s_beat_pos = (beat_pos >= 0.0f) ? beat_pos : 0.0f;
}

__attribute__((visibility("default")))
void fl_dsp_process(float *inL, float *inR, float *outL, float *outR, int nframes) {
    const float drive = 1.0f + (s_params[0] + s_mod * 0.5f) * 4.0f;
    const float mix = s_params[1];
    for (int i = 0; i < nframes; i++) {
        const float l = inL ? inL[i] : 0.0f;
        const float r = inR ? inR[i] : 0.0f;
        const float wl = (l * drive) / (1.0f + (l * drive < 0 ? -l * drive : l * drive));
        const float wr = (r * drive) / (1.0f + (r * drive < 0 ? -r * drive : r * drive));
        outL[i] = l * (1.0f - mix) + wl * mix;
        outR[i] = r * (1.0f - mix) + wr * mix;
    }
}
"""


def _find_clang() -> Optional[str]:
    for cand in ("clang", "clang-23", "clang-22", "clang-21", "clang-20", "clang-19", "clang-18", "clang-17", "clang-16"):
        p = shutil.which(cand)
        if p:
            return p
    if sys.platform == "win32" or os.name == "nt":
        win_candidates = []
        llvm_home = os.environ.get("LLVM_HOME")
        if llvm_home:
            win_candidates.append(Path(llvm_home) / "bin" / "clang.exe")
        win_candidates.extend(
            [
                Path(r"C:\Program Files\LLVM\bin\clang.exe"),
                Path(r"C:\Program Files (x86)\LLVM\bin\clang.exe"),
                Path(os.path.expandvars(r"%LOCALAPPDATA%\Programs\LLVM\bin\clang.exe")),
            ]
        )
        for wp in win_candidates:
            if wp.is_file():
                return str(wp)
    return None


def _find_wasm_ld(clang_path: Optional[str] = None) -> Optional[str]:
    if clang_path:
        clang_dir = Path(clang_path).resolve().parent
        for nm in ("wasm-ld.exe", "wasm-ld"):
            cand = clang_dir / nm
            if cand.is_file():
                return str(cand)
    p = shutil.which("wasm-ld")
    if p:
        return p
    if sys.platform == "win32" or os.name == "nt":
        for wp in (
            Path(r"C:\Program Files\LLVM\bin\wasm-ld.exe"),
            Path(r"C:\Program Files (x86)\LLVM\bin\wasm-ld.exe"),
        ):
            if wp.is_file():
                return str(wp)
    return None


def _extract_c_source_meta(c_path: Path) -> Optional[Dict[str, Any]]:
    try:
        text = c_path.read_text(encoding="utf-8", errors="ignore")
    except OSError:
        return None
    m = re.search(r"@felucca_meta\s+(\{.*?\})\s*(?:\*/|$)", text, flags=re.DOTALL)
    if not m:
        return None
    try:
        parsed = json.loads(m.group(1))
        return parsed if isinstance(parsed, dict) else None
    except Exception:
        return None


def _compile_c_to_wasm(
    c_files: Sequence[Path],
    include_dirs: Sequence[Path],
    out_wasm: Path,
    meta: Optional[Dict[str, Any]] = None,
) -> None:
    clang = _find_clang()
    if not clang:
        raise RuntimeError(
            "clang with wasm32 target not found in PATH or C:\\Program Files\\LLVM\\bin. "
            "Install LLVM/Clang (with wasm32-unknown-unknown & wasm-ld) "
            "or use --demo-sine for built-in standalone WASM generation."
        )
    wasm_ld = _find_wasm_ld(clang)
    env = os.environ.copy()
    extra_dirs = [str(Path(clang).resolve().parent)]
    if wasm_ld:
        extra_dirs.append(str(Path(wasm_ld).resolve().parent))
    env["PATH"] = os.pathsep.join(extra_dirs + ([env["PATH"]] if env.get("PATH") else []))

    cmd = [
        clang,
        "--target=wasm32",
        "-O3",
        "-flto",
        "-ffast-math",
        "-fno-math-errno",
        "-nostdlib",
        "-Wl,--no-entry",
        "-Wl,--export=fl_dsp_init",
        "-Wl,--export=fl_dsp_set_param",
        "-Wl,--export=fl_dsp_process",
        "-Wl,--export-if-defined=fl_dsp_midi",
        "-Wl,--export-if-defined=fl_dsp_transport",
        "-Wl,--export-if-defined=fl_dsp_alloc",
        "-Wl,--export-memory",
        "-Wl,--allow-undefined",
        "-Wl,--strip-all",
    ]
    for inc in include_dirs:
        cmd.extend(["-I", str(inc)])
    cmd.extend(str(p) for p in c_files)
    cmd.extend(["-o", str(out_wasm)])
    proc = subprocess.run(cmd, capture_output=True, text=True, env=env)
    if proc.returncode != 0:
        raise RuntimeError(f"clang wasm32 failed:\n{proc.stderr or proc.stdout}")

    if meta is None and c_files:
        meta = _extract_c_source_meta(c_files[0])
    if meta is not None:
        wasm_bytes = append_custom_section(out_wasm.read_bytes(), FELUCCA_META_SECTION, meta)
        out_wasm.write_bytes(wasm_bytes)


def _parse_faust_c_ui(c_text: str, module_name: str = "FaustDSP") -> Dict[str, Any]:
    """Inspect Faust `-lang c` generated buildUserInterface calls and return MIDI/param info."""
    cc_by_field: Dict[str, int] = {}
    for m in re.finditer(
        r'ui_interface->declare\s*\([^,]+,\s*&dsp->([A-Za-z0-9_]+)\s*,\s*"midi"\s*,\s*"ctrl\s+(\d+)"\s*\)',
        c_text,
    ):
        cc_by_field[m.group(1)] = int(m.group(2))

    # Collect UI widget additions in source order
    widgets: List[Dict[str, Any]] = []
    slider_pat = re.compile(
        r'ui_interface->(addHorizontalSlider|addVerticalSlider|addNumEntry)\s*\('
        r'\s*[^,]+,\s*"([^"]+)"\s*,\s*&dsp->([A-Za-z0-9_]+)\s*,'
        r'\s*([-+0-9.eEfF]+)\s*,\s*([-+0-9.eEfF]+)\s*,\s*([-+0-9.eEfF]+)\s*,\s*([-+0-9.eEfF]+)\s*\)'
    )
    btn_pat = re.compile(
        r'ui_interface->(addButton|addCheckButton)\s*\(\s*[^,]+,\s*"([^"]+)"\s*,\s*&dsp->([A-Za-z0-9_]+)\s*\)'
    )

    def _f(s: str) -> float:
        return float(s.rstrip("fF"))

    events: List[Tuple[int, Dict[str, Any]]] = []
    for m in slider_pat.finditer(c_text):
        field_nm = m.group(3)
        events.append(
            (
                m.start(),
                {
                    "kind": m.group(1),
                    "name": m.group(2),
                    "field": field_nm,
                    "def": _f(m.group(4)),
                    "min": _f(m.group(5)),
                    "max": _f(m.group(6)),
                    "cc": cc_by_field.get(field_nm),
                },
            )
        )
    for m in btn_pat.finditer(c_text):
        field_nm = m.group(3)
        events.append(
            (
                m.start(),
                {
                    "kind": m.group(1),
                    "name": m.group(2),
                    "field": field_nm,
                    "def": 0.0,
                    "min": 0.0,
                    "max": 1.0,
                    "cc": cc_by_field.get(field_nm),
                },
            )
        )
    events.sort(key=lambda x: x[0])
    widgets = [ev[1] for ev in events]

    midi_special = {"freq", "gain", "gate", "bend", "clock", "transport", "transport_play", "playing", "chanpress", "aftertouch"}
    has_other_midi_decl = bool(
        re.search(
            r'ui_interface->declare\s*\([^,]+,\s*&dsp->[A-Za-z0-9_]+\s*,\s*"midi"\s*,\s*"(?:clock|start|stop|transport|chanpress|keypress|polypress)[^"]*"\s*\)',
            c_text,
            flags=re.IGNORECASE,
        )
    )
    has_midi_bindings = bool(cc_by_field) or has_other_midi_decl or any(w["name"].lower() in midi_special for w in widgets)

    params: List[Dict[str, Any]] = []
    for w in widgets:
        if w["name"].lower() in {"freq", "gain", "gate"}:
            continue
        if len(params) >= 8:
            break
        lo, hi = w["min"], w["max"]
        span = hi - lo
        def_norm = ((w["def"] - lo) / span) if abs(span) > 1e-9 else 0.0
        def_norm = max(0.0, min(1.0, def_norm))
        params.append(
            {
                "idx": len(params),
                "name": w["name"],
                "min": lo,
                "max": hi,
                "def": round(def_norm, 6),
                "cc": w["cc"],
                "raw_def": w["def"],
            }
        )

    return {
        "name": module_name,
        "source": "faust",
        "midi": has_midi_bindings,
        "params": [{k: v for k, v in p.items() if k != "raw_def"} for p in params],
        "widgets": widgets,
    }


def _generate_faust_wrapper_c() -> str:
    """Generate C wrapper binding Faust UIGlue (P1..P8 + freq/gain/gate + [midi:ctrl N]) to Felucca ABI."""
    return """\
/* Auto-generated by dsp2felucca.py: Faust C -> Felucca User DSP ABI + MIDI wrapper */
static inline float _fl_fabsf(float x) { return x < 0.0f ? -x : x; }
static inline float _fl_fminf(float a, float b) { return a < b ? a : b; }
static inline float _fl_fmaxf(float a, float b) { return a > b ? a : b; }
static inline float _fl_floorf(float x) { int i = (int)x; return (float)(x < (float)i ? i - 1 : i); }
static inline float _fl_ceilf(float x) { int i = (int)x; return (float)(x > (float)i ? i + 1 : i); }
static inline float _fl_roundf(float x) { return x >= 0.0f ? _fl_floorf(x + 0.5f) : _fl_ceilf(x - 0.5f); }
static inline float _fl_fmodf(float x, float y) { return y == 0.0f ? 0.0f : x - _fl_floorf(x / y) * y; }
static inline float _fl_sqrtf(float x) {
    if (x <= 0.0f) return 0.0f;
    float r = x > 1.0f ? x * 0.5f : 1.0f;
    for (int i = 0; i < 6; i++) r = 0.5f * (r + x / r);
    return r;
}
static inline float _fl_sinf(float x) {
    const float inv2pi = 0.159154943f;
    const float pi = 3.14159265f;
    x -= _fl_roundf(x * inv2pi) * (2.0f * pi);
    float u = x * (1.0f / pi);
    float s = u * (1.0f - _fl_fabsf(u)) * 4.0f;
    return s * (0.775f + 0.225f * _fl_fabsf(s));
}
static inline float _fl_cosf(float x) { return _fl_sinf(x + 1.57079633f); }
static inline float _fl_tanf(float x) { float c = _fl_cosf(x); return _fl_fabsf(c) < 1e-5f ? 0.0f : _fl_sinf(x) / c; }
static inline float _fl_exp2f(float x) {
    if (x < -24.0f) return 0.0f;
    if (x > 24.0f) x = 24.0f;
    int k = (int)_fl_floorf(x);
    float f = x - (float)k;
    float p = 1.0f + f * (0.6931472f + f * (0.2402265f + f * (0.0555041f + f * 0.0096181f)));
    union { float f; unsigned u; } u;
    u.u = (unsigned)((k + 127) << 23);
    return u.f * p;
}
static inline float _fl_expf(float x) { return _fl_exp2f(x * 1.44269504f); }
static inline float _fl_log2f(float x) {
    if (x <= 1e-20f) return -66.0f;
    union { float f; unsigned u; } u;
    u.f = x;
    int e = (int)((u.u >> 23) & 0xFF) - 127;
    u.u = (u.u & 0x007FFFFFu) | (127u << 23);
    float m = u.f - 1.0f;
    return (float)e + m * (1.442695f - m * (0.721347f - m * 0.480898f));
}
static inline float _fl_logf(float x) { return _fl_log2f(x) * 0.69314718f; }
static inline float _fl_log10f(float x) { return _fl_log2f(x) * 0.30102999f; }
static inline float _fl_powf(float b, float e) {
    if (b <= 0.0f) return 0.0f;
    return _fl_exp2f(e * _fl_log2f(b));
}
static inline float _fl_tanhf(float x) {
    if (x > 3.0f) return 1.0f;
    if (x < -3.0f) return -1.0f;
    float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

#define fabsf _fl_fabsf
#define fminf _fl_fminf
#define fmaxf _fl_fmaxf
#define floorf _fl_floorf
#define ceilf _fl_ceilf
#define roundf _fl_roundf
#define fmodf _fl_fmodf
#define sqrtf _fl_sqrtf
#define sinf _fl_sinf
#define cosf _fl_cosf
#define tanf _fl_tanf
#define exp2f _fl_exp2f
#define expf _fl_expf
#define log2f _fl_log2f
#define logf _fl_logf
#define log10f _fl_log10f
#define powf _fl_powf
#define tanhf _fl_tanhf

#include "faust_dsp.c"

#ifndef FAUSTFLOAT
#define FAUSTFLOAT float
#endif

typedef struct {
    float *zone;
    float min_v;
    float max_v;
} FlFaustParam;

static mydsp g_dsp;
static float *g_in_ptrs[2];
static float *g_out_ptrs[2];
static FlFaustParam g_params[8];
static int g_num_params = 0;

static float *g_freq_zone = 0;
static float *g_gain_zone = 0;
static float *g_gate_zone = 0;
static float *g_bpm_zone = 0;
static float g_bpm_min = 20.0f;
static float g_bpm_max = 300.0f;
static float *g_transport_zone = 0;
static float g_transport_min = 0.0f;
static float g_transport_max = 1.0f;
static float *g_clock_zone = 0;
static float g_clock_min = 0.0f;
static float g_clock_max = 1.0f;
static int g_clock_pulsed = 0;
static float *g_chanpress_zone = 0;
static float g_chanpress_min = 0.0f;
static float g_chanpress_max = 1.0f;
static float *g_pending_decl_zone = 0;
static int g_pending_decl_cc = -1;
static int g_pending_decl_kind = 0; /* 1=clock, 2=transport, 3=chanpress */

typedef struct {
    float *zone;
    float min_v;
    float max_v;
    int cc;
} FlFaustCcBind;
static FlFaustCcBind g_cc_binds[32];
static int g_num_cc_binds = 0;

static int g_last_note = 60;
static float g_bend_semi = 0.0f;

static int _fl_streq_ci(const char *a, const char *b) {
    if (!a || !b) return 0;
    while (*a && *b) {
        char ca = (*a >= 'A' && *a <= 'Z') ? (*a + 32) : *a;
        char cb = (*b >= 'A' && *b <= 'Z') ? (*b + 32) : *b;
        if (ca != cb) return 0;
        a++; b++;
    }
    return *a == 0 && *b == 0;
}

static int _fl_parse_ctrl_cc(const char *val) {
    if (!val) return -1;
    if (val[0]=='c' && val[1]=='t' && val[2]=='r' && val[3]=='l' && val[4]==' ') {
        int cc = 0;
        const char *p = val + 5;
        while (*p >= '0' && *p <= '9') { cc = cc * 10 + (*p - '0'); p++; }
        return (cc >= 0 && cc <= 127) ? cc : -1;
    }
    return -1;
}

static void _fl_register_widget(const char *label, FAUSTFLOAT *zone, float lo, float hi) {
    if (_fl_streq_ci(label, "freq")) { g_freq_zone = zone; }
    else if (_fl_streq_ci(label, "gain")) { g_gain_zone = zone; }
    else if (_fl_streq_ci(label, "gate")) { g_gate_zone = zone; }
    else {
        if (_fl_streq_ci(label, "bpm") || _fl_streq_ci(label, "tempo") || _fl_streq_ci(label, "clock_bpm")) {
            g_bpm_zone = zone; g_bpm_min = lo; g_bpm_max = (hi > lo) ? hi : 300.0f;
        }
        if (_fl_streq_ci(label, "transport") || _fl_streq_ci(label, "transport_play") || _fl_streq_ci(label, "playing")) {
            g_transport_zone = zone; g_transport_min = lo; g_transport_max = (hi > lo) ? hi : 1.0f;
        }
        if (_fl_streq_ci(label, "clock")) {
            g_clock_zone = zone; g_clock_min = lo; g_clock_max = (hi > lo) ? hi : 1.0f;
        }
        if (_fl_streq_ci(label, "chanpress") || _fl_streq_ci(label, "aftertouch") || _fl_streq_ci(label, "pressure")) {
            g_chanpress_zone = zone; g_chanpress_min = lo; g_chanpress_max = (hi > lo) ? hi : 1.0f;
        }
        if (g_num_params < 8) {
            g_params[g_num_params].zone = zone;
            g_params[g_num_params].min_v = lo;
            g_params[g_num_params].max_v = hi;
            g_num_params++;
        }
    }
    if (g_pending_decl_zone == zone) {
        if (g_pending_decl_cc >= 0 && g_num_cc_binds < 32) {
            g_cc_binds[g_num_cc_binds].zone = zone;
            g_cc_binds[g_num_cc_binds].min_v = lo;
            g_cc_binds[g_num_cc_binds].max_v = hi;
            g_cc_binds[g_num_cc_binds].cc = g_pending_decl_cc;
            g_num_cc_binds++;
        }
        if (g_pending_decl_kind == 1) { g_clock_zone = zone; g_clock_min = lo; g_clock_max = (hi > lo) ? hi : 1.0f; }
        if (g_pending_decl_kind == 2) { g_transport_zone = zone; g_transport_min = lo; g_transport_max = (hi > lo) ? hi : 1.0f; }
        if (g_pending_decl_kind == 3) { g_chanpress_zone = zone; g_chanpress_min = lo; g_chanpress_max = (hi > lo) ? hi : 1.0f; }
    }
    g_pending_decl_zone = 0;
    g_pending_decl_cc = -1;
    g_pending_decl_kind = 0;
}

static void _ui_open_box(void *ui, const char *l) { (void)ui; (void)l; }
static void _ui_close_box(void *ui) { (void)ui; }
static void _ui_add_btn(void *ui, const char *l, FAUSTFLOAT *z) { (void)ui; _fl_register_widget(l, z, 0.0f, 1.0f); }
static void _ui_add_slider(void *ui, const char *l, FAUSTFLOAT *z, FAUSTFLOAT init, FAUSTFLOAT lo, FAUSTFLOAT hi, FAUSTFLOAT st) {
    (void)ui; (void)init; (void)st;
    _fl_register_widget(l, z, (float)lo, (float)hi);
}
static void _ui_add_bargraph(void *ui, const char *l, FAUSTFLOAT *z, FAUSTFLOAT lo, FAUSTFLOAT hi) { (void)ui; (void)l; (void)z; (void)lo; (void)hi; }
static void _ui_declare(void *ui, FAUSTFLOAT *z, const char *key, const char *val) {
    (void)ui;
    if (_fl_streq_ci(key, "midi") && val) {
        int cc = _fl_parse_ctrl_cc(val);
        if (cc >= 0) {
            g_pending_decl_zone = z;
            g_pending_decl_cc = cc;
        }
        if (_fl_streq_ci(val, "clock")) {
            g_pending_decl_zone = z;
            g_pending_decl_kind = 1;
        } else if (_fl_streq_ci(val, "start") || _fl_streq_ci(val, "stop") || _fl_streq_ci(val, "transport")) {
            g_pending_decl_zone = z;
            g_pending_decl_kind = 2;
        } else if (_fl_streq_ci(val, "chanpress") || _fl_streq_ci(val, "keypress")) {
            g_pending_decl_zone = z;
            g_pending_decl_kind = 3;
        }
    }
}

static void _fl_update_freq(void) {
    if (g_freq_zone) {
        *g_freq_zone = 440.0f * _fl_exp2f(((float)g_last_note + g_bend_semi - 69.0f) * (1.0f / 12.0f));
    }
}

__attribute__((visibility("default")))
void fl_dsp_init(int sr) {
    g_num_params = 0;
    g_num_cc_binds = 0;
    g_freq_zone = 0;
    g_gain_zone = 0;
    g_gate_zone = 0;
    g_bpm_zone = 0;
    g_transport_zone = 0;
    g_clock_zone = 0;
    g_clock_pulsed = 0;
    g_chanpress_zone = 0;
    g_pending_decl_zone = 0;
    g_pending_decl_cc = -1;
    g_pending_decl_kind = 0;
    initmydsp(&g_dsp, sr > 0 ? sr : 48000);
    UIGlue ui = {0};
    ui.openTabBox = _ui_open_box;
    ui.openHorizontalBox = _ui_open_box;
    ui.openVerticalBox = _ui_open_box;
    ui.closeBox = _ui_close_box;
    ui.addButton = _ui_add_btn;
    ui.addCheckButton = _ui_add_btn;
    ui.addVerticalSlider = _ui_add_slider;
    ui.addHorizontalSlider = _ui_add_slider;
    ui.addNumEntry = _ui_add_slider;
    ui.addHorizontalBargraph = _ui_add_bargraph;
    ui.addVerticalBargraph = _ui_add_bargraph;
    ui.declare = _ui_declare;
    buildUserInterfacemydsp(&g_dsp, &ui);
}

__attribute__((visibility("default")))
void fl_dsp_set_param(int idx, float v01) {
    if (idx < 0 || idx >= g_num_params || !g_params[idx].zone) return;
    if (v01 < 0.0f) v01 = 0.0f;
    if (v01 > 1.0f) v01 = 1.0f;
    *g_params[idx].zone = g_params[idx].min_v + v01 * (g_params[idx].max_v - g_params[idx].min_v);
}

__attribute__((visibility("default")))
void fl_dsp_midi(int status, int d1, int d2) {
    status &= 0xFF;
    if (status == 0xF8) {
        if (g_clock_zone) {
            *g_clock_zone = g_clock_max;
            g_clock_pulsed = 1;
        }
        return;
    }
    if (status == 0xFA || status == 0xFB || status == 0xFC) {
        if (g_transport_zone) {
            *g_transport_zone = (status == 0xFC) ? g_transport_min : g_transport_max;
        }
        return;
    }
    int msg = status & 0xF0;
    d1 &= 0x7F;
    d2 &= 0x7F;
    if (msg == 0x90 && d2 > 0) {
        g_last_note = d1;
        _fl_update_freq();
        if (g_gain_zone) *g_gain_zone = (float)d2 * (1.0f / 127.0f);
        if (g_gate_zone) *g_gate_zone = 1.0f;
    } else if (msg == 0x80 || (msg == 0x90 && d2 == 0)) {
        if (d1 == g_last_note && g_gate_zone) *g_gate_zone = 0.0f;
    } else if (msg == 0xE0) {
        int raw = (d2 << 7) | d1;
        g_bend_semi = ((float)(raw - 8192) / 8192.0f) * 2.0f;
        _fl_update_freq();
    } else if (msg == 0xD0) {
        if (g_chanpress_zone) {
            *g_chanpress_zone = g_chanpress_min + ((float)d1 * (1.0f / 127.0f)) * (g_chanpress_max - g_chanpress_min);
        }
    } else if (msg == 0xB0) {
        if (d1 == 120 || d1 == 123) {
            if (g_gate_zone) *g_gate_zone = 0.0f;
        }
        float v01 = (float)d2 * (1.0f / 127.0f);
        for (int i = 0; i < g_num_cc_binds; i++) {
            if (g_cc_binds[i].cc == d1 && g_cc_binds[i].zone) {
                *g_cc_binds[i].zone = g_cc_binds[i].min_v + v01 * (g_cc_binds[i].max_v - g_cc_binds[i].min_v);
            }
        }
    }
}

__attribute__((visibility("default")))
void fl_dsp_transport(float bpm, int playing, float beat_pos) {
    (void)beat_pos;
    if (g_bpm_zone) {
        float clamped = (bpm < g_bpm_min) ? g_bpm_min : ((bpm > g_bpm_max) ? g_bpm_max : bpm);
        *g_bpm_zone = clamped;
    }
    if (g_transport_zone) {
        *g_transport_zone = playing ? g_transport_max : g_transport_min;
    }
}

__attribute__((visibility("default")))
void fl_dsp_process(float *inL, float *inR, float *outL, float *outR, int nframes) {
    g_in_ptrs[0] = inL;
    g_in_ptrs[1] = inR;
    g_out_ptrs[0] = outL;
    g_out_ptrs[1] = outR;
    computemydsp(&g_dsp, nframes, g_in_ptrs, g_out_ptrs);
    if (g_clock_pulsed && g_clock_zone) {
        *g_clock_zone = g_clock_min;
        g_clock_pulsed = 0;
    }
}
"""


def _compile_faust(dsp_path: Path, out_wasm: Path) -> None:
    faust = shutil.which("faust")
    if not faust:
        raise RuntimeError("faust compiler not found in PATH. Install Faust or compile a .c DSP / use --demo-sine.")
    with tempfile.TemporaryDirectory(prefix="fl_faust_") as td:
        td_path = Path(td)
        gen_c = td_path / "faust_dsp.c"
        proc = subprocess.run(
            [faust, "-lang", "c", "-cn", "mydsp", str(dsp_path), "-o", str(gen_c)],
            capture_output=True,
            text=True,
        )
        if proc.returncode != 0:
            raise RuntimeError(f"faust failed:\n{proc.stderr or proc.stdout}")
        c_text = gen_c.read_text(encoding="utf-8", errors="ignore")
        ui_info = _parse_faust_c_ui(c_text, module_name=dsp_path.stem)
        meta = {
            "name": ui_info["name"],
            "source": ui_info["source"],
            "midi": ui_info["midi"],
            "params": ui_info["params"],
        }
        wrapper = td_path / "fl_faust_wrapper.c"
        wrapper.write_text(_generate_faust_wrapper_c(), encoding="utf-8")
        _compile_c_to_wasm([wrapper], [td_path], out_wasm, meta=meta)


def _parse_hvcc_metadata(gen_dir: Path, module_name: str = "HeavyDSP") -> Dict[str, Any]:
    """Extract @hv_param receivers and hashes from Heavy IR JSON and Heavy_felucca.h."""
    params: List[Dict[str, Any]] = []
    seen_hashes: set = set()

    for json_path in sorted(gen_dir.rglob("*.heavy.json")):
        try:
            ir = json.loads(json_path.read_text(encoding="utf-8"))
            receivers = ir.get("control", {}).get("receivers", {})
            for rname, rinfo in receivers.items():
                if not isinstance(rinfo, dict):
                    continue
                if rinfo.get("extern") != "param":
                    continue
                raw_hash = rinfo.get("hash", "0")
                h_int = int(raw_hash, 16) if isinstance(raw_hash, str) else int(raw_hash)
                attrs = rinfo.get("attributes") or {}
                lo = float(attrs.get("min", 0.0))
                hi = float(attrs.get("max", 1.0))
                dv = float(attrs.get("default", lo))
                span = hi - lo
                def_norm = max(0.0, min(1.0, ((dv - lo) / span) if abs(span) > 1e-9 else 0.0))
                if h_int not in seen_hashes and len(params) < 8:
                    seen_hashes.add(h_int)
                    params.append(
                        {
                            "idx": len(params),
                            "name": str(rname),
                            "hash": h_int,
                            "min": lo,
                            "max": hi,
                            "def": round(def_norm, 6),
                            "cc": None,
                        }
                    )
        except Exception:
            pass

    header_path = gen_dir / "c" / "Heavy_felucca.h"
    if not params and header_path.is_file():
        htext = header_path.read_text(encoding="utf-8", errors="ignore")
        for m in re.finditer(r"HV_FELUCCA_PARAM_IN_([A-Za-z0-9_]+)\s*=\s*(0x[0-9A-Fa-f]+|\d+)", htext):
            nm = m.group(1)
            h_int = int(m.group(2), 0)
            if h_int not in seen_hashes and len(params) < 8:
                seen_hashes.add(h_int)
                params.append(
                    {
                        "idx": len(params),
                        "name": nm,
                        "hash": h_int,
                        "min": 0.0,
                        "max": 1.0,
                        "def": 0.5,
                        "cc": None,
                    }
                )

    return {
        "name": module_name,
        "source": "hvcc",
        "midi": True,
        "params": params,
    }


def _generate_hvcc_wrapper_c(hv_meta: Dict[str, Any]) -> str:
    """Emit C wrapper binding Heavy @hv_param receivers and MIDI receivers to Felucca ABI."""
    params = hv_meta.get("params", [])[:8]
    count = len(params)
    if count > 0:
        hashes_init = ", ".join(f"0x{int(p['hash']):08X}u" for p in params)
        mins_init = ", ".join(f"{float(p['min']):.6f}f" for p in params)
        maxs_init = ", ".join(f"{float(p['max']):.6f}f" for p in params)
    else:
        hashes_init = "0u"
        mins_init = "0.0f"
        maxs_init = "1.0f"

    return f"""\
/* Auto-generated by dsp2felucca.py: Heavy (hvcc) -> Felucca User DSP ABI + MIDI wrapper */
#include "Heavy_felucca.h"

static HeavyContextInterface *g_ctx = 0;
static hv_uint32_t g_h_notein = 0;
static hv_uint32_t g_h_ctlin = 0;
static hv_uint32_t g_h_bendin = 0;
static hv_uint32_t g_h_touchin = 0;
static hv_uint32_t g_h_polytouchin = 0;
static hv_uint32_t g_h_pgmin = 0;
static hv_uint32_t g_h_midiin = 0;
static hv_uint32_t g_h_clock = 0;
static hv_uint32_t g_h_start = 0;
static hv_uint32_t g_h_stop = 0;
static hv_uint32_t g_h_continue = 0;
static hv_uint32_t g_h_clock_bpm = 0;
static hv_uint32_t g_h_transport_play = 0;

static const int g_num_params = {count};
static const hv_uint32_t g_param_hashes[] = {{ {hashes_init} }};
static const float g_param_mins[] = {{ {mins_init} }};
static const float g_param_maxs[] = {{ {maxs_init} }};

__attribute__((visibility("default")))
void fl_dsp_init(int sr) {{
    if (!g_ctx) g_ctx = hv_felucca_new((double)(sr > 0 ? sr : 48000));
    g_h_notein = hv_stringToHash("__hv_notein");
    g_h_ctlin = hv_stringToHash("__hv_ctlin");
    g_h_bendin = hv_stringToHash("__hv_bendin");
    g_h_touchin = hv_stringToHash("__hv_touchin");
    g_h_polytouchin = hv_stringToHash("__hv_polytouchin");
    g_h_pgmin = hv_stringToHash("__hv_pgmin");
    g_h_midiin = hv_stringToHash("__hv_midiin");
    g_h_clock = hv_stringToHash("__hv_clock");
    g_h_start = hv_stringToHash("__hv_start");
    g_h_stop = hv_stringToHash("__hv_stop");
    g_h_continue = hv_stringToHash("__hv_continue");
    g_h_clock_bpm = hv_stringToHash("clock_bpm");
    g_h_transport_play = hv_stringToHash("transport_play");
}}

__attribute__((visibility("default")))
void fl_dsp_set_param(int idx, float v01) {{
    if (!g_ctx || idx < 0 || idx >= g_num_params) return;
    if (v01 < 0.0f) v01 = 0.0f;
    if (v01 > 1.0f) v01 = 1.0f;
    float scaled = g_param_mins[idx] + v01 * (g_param_maxs[idx] - g_param_mins[idx]);
    hv_sendFloatToReceiver(g_ctx, g_param_hashes[idx], scaled);
}}

__attribute__((visibility("default")))
void fl_dsp_midi(int status, int d1, int d2) {{
    if (!g_ctx) return;
    status &= 0xFF;
    int msg = status & 0xF0;
    int ch = (status & 0x0F) + 1;
    d1 &= 0x7F;
    d2 &= 0x7F;
    if (status == 0xF8) {{
        hv_sendBangToReceiver(g_ctx, g_h_clock);
        hv_sendMessageToReceiverV(g_ctx, g_h_midiin, 0.0, "ff", (double)status, 1.0);
        return;
    }}
    if (status == 0xFA) {{
        hv_sendBangToReceiver(g_ctx, g_h_start);
        hv_sendFloatToReceiver(g_ctx, g_h_transport_play, 1.0f);
        hv_sendMessageToReceiverV(g_ctx, g_h_midiin, 0.0, "ff", (double)status, 1.0);
        return;
    }}
    if (status == 0xFB) {{
        hv_sendBangToReceiver(g_ctx, g_h_continue);
        hv_sendFloatToReceiver(g_ctx, g_h_transport_play, 1.0f);
        hv_sendMessageToReceiverV(g_ctx, g_h_midiin, 0.0, "ff", (double)status, 1.0);
        return;
    }}
    if (status == 0xFC) {{
        hv_sendBangToReceiver(g_ctx, g_h_stop);
        hv_sendFloatToReceiver(g_ctx, g_h_transport_play, 0.0f);
        hv_sendMessageToReceiverV(g_ctx, g_h_midiin, 0.0, "ff", (double)status, 1.0);
        return;
    }}
    if (msg == 0x90) {{
        hv_sendMessageToReceiverV(g_ctx, g_h_notein, 0.0, "fff", (double)d1, (double)d2, (double)ch);
    }} else if (msg == 0x80) {{
        hv_sendMessageToReceiverV(g_ctx, g_h_notein, 0.0, "fff", (double)d1, 0.0, (double)ch);
    }} else if (msg == 0xB0) {{
        hv_sendMessageToReceiverV(g_ctx, g_h_ctlin, 0.0, "fff", (double)d2, (double)d1, (double)ch);
    }} else if (msg == 0xE0) {{
        int bend = (d2 << 7) | d1;
        hv_sendMessageToReceiverV(g_ctx, g_h_bendin, 0.0, "ff", (double)bend, (double)ch);
    }} else if (msg == 0xD0) {{
        hv_sendMessageToReceiverV(g_ctx, g_h_touchin, 0.0, "ff", (double)d1, (double)ch);
    }} else if (msg == 0xA0) {{
        hv_sendMessageToReceiverV(g_ctx, g_h_polytouchin, 0.0, "fff", (double)d2, (double)d1, (double)ch);
    }} else if (msg == 0xC0) {{
        hv_sendMessageToReceiverV(g_ctx, g_h_pgmin, 0.0, "ff", (double)(d1 + 1), (double)ch);
    }}
}}

__attribute__((visibility("default")))
void fl_dsp_transport(float bpm, int playing, float beat_pos) {{
    (void)beat_pos;
    if (!g_ctx) return;
    hv_sendFloatToReceiver(g_ctx, g_h_clock_bpm, bpm);
    hv_sendFloatToReceiver(g_ctx, g_h_transport_play, playing ? 1.0f : 0.0f);
}}

__attribute__((visibility("default")))
void fl_dsp_process(float *inL, float *inR, float *outL, float *outR, int nframes) {{
    if (!g_ctx) return;
    float *ins[2] = {{inL, inR}};
    float *outs[2] = {{outL, outR}};
    hv_process(g_ctx, ins, outs, nframes);
}}
"""


def _compile_hvcc(pd_path: Path, out_wasm: Path) -> None:
    hvcc = shutil.which("hvcc")
    if not hvcc:
        raise RuntimeError("hvcc (Heavy Compiler Collection for Pure Data / Plugdata) not found in PATH.")
    with tempfile.TemporaryDirectory(prefix="fl_hvcc_") as td:
        td_path = Path(td)
        gen_dir = td_path / "hv_out"
        proc = subprocess.run([hvcc, str(pd_path), "-o", str(gen_dir), "-n", "felucca"], capture_output=True, text=True)
        if proc.returncode != 0:
            raise RuntimeError(f"hvcc failed:\n{proc.stderr or proc.stdout}")
        c_dir = gen_dir / "c"
        c_files = sorted(c_dir.glob("*.c"))
        if not c_files:
            raise RuntimeError("hvcc produced no C source files")
        hv_meta = _parse_hvcc_metadata(gen_dir, module_name=pd_path.stem)
        clean_meta = {
            "name": hv_meta["name"],
            "source": hv_meta["source"],
            "midi": hv_meta["midi"],
            "params": [
                {k: v for k, v in p.items() if k != "hash"} for p in hv_meta.get("params", [])
            ],
        }
        wrapper = td_path / "fl_hvcc_wrapper.c"
        wrapper.write_text(_generate_hvcc_wrapper_c(hv_meta), encoding="utf-8")
        _compile_c_to_wasm([wrapper, *c_files], [c_dir], out_wasm, meta=clean_meta)


def run_self_test(out_path: Optional[Path]) -> int:
    wasm_bytes = build_demo_sine_wasm()
    rep = inspect_wasm(wasm_bytes)
    if out_path is not None:
        out_path.parent.mkdir(parents=True, exist_ok=True)
        out_path.write_bytes(wasm_bytes)
    payload = rep.to_dict()
    if out_path is not None:
        payload["output"] = str(out_path)
    print(json.dumps(payload, indent=2))
    return 0 if rep.ok else 1


def main(argv: Optional[Sequence[str]] = None) -> int:
    parser = argparse.ArgumentParser(
        description="Compile or validate Faust (.dsp), Plugdata/Pd (.pd), or C (.c/.wasm) User DSP modules for Felucca Unleashed."
    )
    parser.add_argument("input", nargs="?", type=Path, help="Input .dsp, .pd, .c, or .wasm file")
    parser.add_argument("-o", "--output", type=Path, help="Output .wasm file path")
    parser.add_argument("--demo-sine", action="store_true", help="Generate a standalone demo sine/insert .wasm without external tools")
    parser.add_argument("--verify", action="store_true", help="Validate Felucca/Heavy/Faust User DSP ABI exports and WASM binary structure")
    parser.add_argument("--scaffold-c", action="store_true", help="Print a starter C template for Felucca User DSP ABI")
    args = parser.parse_args(argv)

    if args.scaffold_c:
        print(C_SCAFFOLD_TEMPLATE)
        return 0

    if args.demo_sine or (args.verify and args.input is None):
        return run_self_test(args.output)

    if args.input is None:
        parser.print_help()
        return 2

    in_path: Path = args.input
    if not in_path.is_file():
        print(f"Error: input file not found: {in_path}", file=sys.stderr)
        return 1

    ext = in_path.suffix.lower()
    if ext == ".wasm":
        rep = inspect_wasm(in_path.read_bytes())
        print(json.dumps(rep.to_dict(), indent=2))
        return 0 if rep.ok else 1

    out_path = args.output or in_path.with_suffix(".wasm")
    out_path.parent.mkdir(parents=True, exist_ok=True)
    try:
        if ext == ".dsp":
            _compile_faust(in_path, out_path)
        elif ext == ".pd":
            _compile_hvcc(in_path, out_path)
        elif ext == ".c":
            _compile_c_to_wasm([in_path], [in_path.parent], out_path)
        else:
            raise RuntimeError(f"Unsupported input extension '{ext}' (expected .dsp, .pd, .c, or .wasm)")
    except Exception as exc:
        print(f"Error: {exc}", file=sys.stderr)
        return 1

    if args.verify:
        rep = inspect_wasm(out_path.read_bytes())
        payload = rep.to_dict()
        payload["output"] = str(out_path)
        print(json.dumps(payload, indent=2))
        return 0 if rep.ok else 1

    print(f"Built {out_path} ({out_path.stat().st_size} bytes)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

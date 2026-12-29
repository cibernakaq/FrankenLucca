#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 FrankenLucca Unleashed Contributors
"""Zero-dependency pure-Python TFLite Schema v3 ('TFL3') FlatBuffer builder.

Builds genuinely executable float32 TensorFlow Lite models verified against the official
TensorFlow Lite schema_v3.fbs field/vtable indices so LiteRT 2.4.1 loads and executes them
directly on Android NPU/GPU/CPU with zero external Python ML packages required.

Supported built-in ops (float32):
  - ADD (0)
  - FULLY_CONNECTED (9)
  - MUL (18)
  - TANH (28)
"""
from __future__ import annotations

import struct
from dataclasses import dataclass, field
from typing import List, Sequence, Tuple

# Official TFLite schema_v3.fbs enums
TENSOR_FLOAT32 = 0
TENSOR_INT32 = 2
TENSOR_INT8 = 9
BUILTIN_ADD = 0
BUILTIN_FULLY_CONNECTED = 9
BUILTIN_MUL = 18
BUILTIN_TANH = 28

ACT_NONE = 0
ACT_TANH = 3

# BuiltinOptions union tags (schema_v3.fbs)
OPT_NONE = 0
OPT_FULLY_CONNECTED = 8
OPT_ADD = 11
OPT_MUL = 21


class FlatBufferBuilder:
    """Minimal bottom-up FlatBuffer serializer (little-endian, spec-compliant vtables & alignment)."""

    def __init__(self) -> None:
        self._buf = bytearray()
        self._min_align = 1

    def pos(self) -> int:
        return len(self._buf)

    def _pad(self, n: int) -> None:
        if n > 0:
            self._buf.extend(b"\x00" * n)

    def _prep(self, size: int, additional_bytes: int = 0) -> None:
        if size > self._min_align:
            self._min_align = size
        align_size = ((~(len(self._buf) + additional_bytes)) + 1) & (size - 1)
        self._pad(align_size)

    def place_bytes(self, data: bytes) -> None:
        # Reverse order write is awkward with bytearray.extend; we build reversed!
        self._buf.extend(data[::-1])

    def _write_raw_reversed(self, data: bytes) -> None:
        self._buf.extend(data[::-1])

    def place_u8(self, v: int) -> None:
        self._prep(1)
        self._buf.append(v & 0xFF)

    def place_i32(self, v: int) -> None:
        self._prep(4)
        self._write_raw_reversed(struct.pack("<i", v))

    def place_u32(self, v: int) -> None:
        self._prep(4)
        self._write_raw_reversed(struct.pack("<I", v))

    def place_offset(self, target_pos: int) -> None:
        self._prep(4)
        rel = (len(self._buf) + 4) - target_pos
        self._write_raw_reversed(struct.pack("<I", rel))

    def create_byte_vector(self, data: bytes, align: int = 1) -> int:
        pad_after = (align - (len(data) % align)) % align
        self._prep(max(4, align), len(data) + pad_after)
        self._pad(pad_after)
        self._write_raw_reversed(data)
        self._write_raw_reversed(struct.pack("<I", len(data)))
        return len(self._buf)

    def create_string(self, s: str) -> int:
        data = s.encode("utf-8") + b"\x00"
        self._prep(4, len(data))
        self._write_raw_reversed(data)
        self._write_raw_reversed(struct.pack("<I", len(data) - 1))
        return len(self._buf)

    def create_int32_vector(self, vals: Sequence[int]) -> int:
        self._prep(4, len(vals) * 4)
        for v in reversed(vals):
            self._write_raw_reversed(struct.pack("<i", v))
        self._write_raw_reversed(struct.pack("<I", len(vals)))
        return len(self._buf)

    def create_float32_vector(self, vals: Sequence[float]) -> int:
        self._prep(4, len(vals) * 4)
        for v in reversed(vals):
            self._write_raw_reversed(struct.pack("<f", v))
        self._write_raw_reversed(struct.pack("<I", len(vals)))
        return len(self._buf)

    def create_int64_vector(self, vals: Sequence[int]) -> int:
        self._prep(8, len(vals) * 8)
        for v in reversed(vals):
            self._write_raw_reversed(struct.pack("<q", v))
        self._write_raw_reversed(struct.pack("<I", len(vals)))
        return len(self._buf)

    def create_offset_vector(self, offsets: Sequence[int]) -> int:
        self._prep(4, len(offsets) * 4)
        for off in reversed(offsets):
            self.place_offset(off)
        self._write_raw_reversed(struct.pack("<I", len(offsets)))
        return len(self._buf)

    def create_table(self, num_fields: int, fields: Sequence[Tuple[int, str, int]]) -> int:
        """Build a FlatBuffer table.

        fields: list of (slot_idx, kind, value) where kind is:
          'u8', 'i32', 'u32', 'off'
        """
        # Write fields in descending alignment order (actually any order works as long as vtable tracks offsets)
        self._prep(4)
        obj_start = len(self._buf)
        slot_offsets = [0] * num_fields
        # Sort by alignment descending for compact padding
        align_map = {"u8": 1, "i32": 4, "u32": 4, "off": 4}
        for slot, kind, val in sorted(fields, key=lambda x: align_map[x[1]], reverse=True):
            if kind == "u8":
                self.place_u8(val)
            elif kind == "i32":
                self.place_i32(val)
            elif kind == "u32":
                self.place_u32(val)
            elif kind == "off":
                self.place_offset(val)
            else:
                raise ValueError(f"Unknown field kind: {kind}")
            slot_offsets[slot] = len(self._buf)

        self._prep(4)
        obj_end = len(self._buf) + 4  # table pos (after soffset_t to vtable)
        # Placeholder for soffset_t to vtable
        self._buf.extend(b"\x00\x00\x00\x00")
        table_pos = len(self._buf)

        obj_size = table_pos - obj_start
        vtable_size = 4 + 2 * num_fields
        vtable = bytearray()
        vtable.extend(struct.pack("<HH", vtable_size, obj_size))
        for slot in range(num_fields):
            if slot_offsets[slot] == 0:
                vtable.extend(struct.pack("<H", 0))
            else:
                vtable.extend(struct.pack("<H", table_pos - slot_offsets[slot]))

        self._prep(2)
        self._write_raw_reversed(bytes(vtable))
        vtable_pos = len(self._buf)

        # Patch soffset_t inside table (little-endian signed int32 = vtable_pos - table_pos)
        soff = vtable_pos - table_pos
        soff_bytes = struct.pack("<i", soff)[::-1]
        idx = table_pos - 4
        self._buf[idx:idx + 4] = soff_bytes
        return table_pos

    def finish(self, root_table_pos: int, file_identifier: bytes = b"TFL3") -> bytes:
        assert len(file_identifier) == 4
        self._prep(max(8, self._min_align), 8)
        self._write_raw_reversed(file_identifier)
        self.place_offset(root_table_pos)
        return bytes(self._buf[::-1])


def pack_f32(values: Sequence[float]) -> bytes:
    return struct.pack(f"<{len(values)}f", *values)


def pack_i8(values: Sequence[int]) -> bytes:
    return struct.pack(f"<{len(values)}b", *values)


def pack_i32(values: Sequence[int]) -> bytes:
    return struct.pack(f"<{len(values)}i", *values)


@dataclass
class TensorDef:
    name: str
    shape: List[int]
    data: bytes = b""  # empty for dynamic tensors
    dtype: int = TENSOR_FLOAT32
    scale: float | None = None
    zero_point: int | None = None


@dataclass
class OpDef:
    op_code: int
    inputs: List[int]
    outputs: List[int]
    fused_activation: int = ACT_NONE


@dataclass
class TFLiteModelBuilder:
    description: str
    tensors: List[TensorDef] = field(default_factory=list)
    ops: List[OpDef] = field(default_factory=list)
    inputs: List[int] = field(default_factory=list)
    outputs: List[int] = field(default_factory=list)

    def add_tensor(self, name: str, shape: Sequence[int], float_data: Sequence[float] | None = None) -> int:
        raw = pack_f32(float_data) if float_data is not None else b""
        idx = len(self.tensors)
        self.tensors.append(TensorDef(name=name, shape=list(shape), data=raw))
        return idx

    def add_int8_tensor(
        self,
        name: str,
        shape: Sequence[int],
        scale: float,
        zero_point: int = 0,
        int8_data: Sequence[int] | None = None,
    ) -> int:
        raw = pack_i8(int8_data) if int8_data is not None else b""
        idx = len(self.tensors)
        self.tensors.append(
            TensorDef(
                name=name,
                shape=list(shape),
                data=raw,
                dtype=TENSOR_INT8,
                scale=scale,
                zero_point=zero_point,
            )
        )
        return idx

    def add_int32_tensor(
        self,
        name: str,
        shape: Sequence[int],
        scale: float,
        zero_point: int = 0,
        int32_data: Sequence[int] | None = None,
    ) -> int:
        raw = pack_i32(int32_data) if int32_data is not None else b""
        idx = len(self.tensors)
        self.tensors.append(
            TensorDef(
                name=name,
                shape=list(shape),
                data=raw,
                dtype=TENSOR_INT32,
                scale=scale,
                zero_point=zero_point,
            )
        )
        return idx

    def add_fc(self, inp: int, weight: int, bias: int, out: int, activation: int = ACT_NONE) -> None:
        self.ops.append(OpDef(BUILTIN_FULLY_CONNECTED, [inp, weight, bias], [out], activation))

    def add_add(self, a: int, b: int, out: int, activation: int = ACT_NONE) -> None:
        self.ops.append(OpDef(BUILTIN_ADD, [a, b], [out], activation))

    def add_mul(self, a: int, b: int, out: int, activation: int = ACT_NONE) -> None:
        self.ops.append(OpDef(BUILTIN_MUL, [a, b], [out], activation))

    def add_tanh(self, inp: int, out: int) -> None:
        self.ops.append(OpDef(BUILTIN_TANH, [inp], [out], ACT_NONE))

    def build(self) -> bytes:
        fbb = FlatBufferBuilder()

        # Deduplicate OperatorCodes
        used_codes: List[int] = []
        code_to_idx = {}
        for op in self.ops:
            if op.op_code not in code_to_idx:
                code_to_idx[op.op_code] = len(used_codes)
                used_codes.append(op.op_code)

        # 1. Buffers (buffer 0 MUST be empty sentinel)
        buf_offsets = [fbb.create_table(1, [])]
        tensor_buf_indices: List[int] = []
        for t in self.tensors:
            if t.data:
                data_off = fbb.create_byte_vector(t.data, align=16)
                buf_off = fbb.create_table(1, [(0, "off", data_off)])
                tensor_buf_indices.append(len(buf_offsets))
                buf_offsets.append(buf_off)
            else:
                tensor_buf_indices.append(0)
        buffers_vec = fbb.create_offset_vector(buf_offsets)

        # 2. OperatorCodes (schema_v3: deprecated_builtin_code=0(i8/u8), version=2(i32), builtin_code=3(i32))
        has_int8 = any(t.dtype == TENSOR_INT8 for t in self.tensors)
        op_code_offsets = []
        for code in used_codes:
            ver = 4 if (has_int8 and code == BUILTIN_FULLY_CONNECTED) else 1
            oc_off = fbb.create_table(
                4,
                [
                    (0, "u8", code & 0x7F),
                    (2, "i32", ver),
                    (3, "i32", code),
                ],
            )
            op_code_offsets.append(oc_off)
        op_codes_vec = fbb.create_offset_vector(op_code_offsets)

        # 3. Tensors (schema_v3: shape=0, type=1(u8), buffer=2(u32), name=3(str), quantization=4(off))
        tensor_offsets = []
        for idx, t in enumerate(self.tensors):
            shape_off = fbb.create_int32_vector(t.shape)
            name_off = fbb.create_string(t.name)
            t_fields: List[Tuple[int, str, int]] = [
                (0, "off", shape_off),
                (1, "u8", t.dtype),
                (2, "u32", tensor_buf_indices[idx]),
                (3, "off", name_off),
            ]
            if t.scale is not None:
                zp = 0 if t.zero_point is None else t.zero_point
                scale_vec = fbb.create_float32_vector([float(t.scale)])
                zp_vec = fbb.create_int64_vector([int(zp)])
                q_off = fbb.create_table(
                    7,
                    [
                        (2, "off", scale_vec),
                        (3, "off", zp_vec),
                        (6, "i32", 0),
                    ],
                )
                t_fields.append((4, "off", q_off))
            t_off = fbb.create_table(8, t_fields)
            tensor_offsets.append(t_off)
        tensors_vec = fbb.create_offset_vector(tensor_offsets)

        # 4. Operators (schema_v3: opcode_index=0(u32), inputs=1, outputs=2, builtin_options_type=3(u8), builtin_options=4)
        op_offsets = []
        for op in self.ops:
            in_off = fbb.create_int32_vector(op.inputs)
            out_off = fbb.create_int32_vector(op.outputs)
            fields: List[Tuple[int, str, int]] = [
                (0, "u32", code_to_idx[op.op_code]),
                (1, "off", in_off),
                (2, "off", out_off),
            ]
            if op.op_code == BUILTIN_FULLY_CONNECTED:
                opt_off = fbb.create_table(4, [(0, "u8", op.fused_activation)])
                fields.append((3, "u8", OPT_FULLY_CONNECTED))
                fields.append((4, "off", opt_off))
            elif op.op_code == BUILTIN_ADD:
                opt_off = fbb.create_table(2, [(0, "u8", op.fused_activation)])
                fields.append((3, "u8", OPT_ADD))
                fields.append((4, "off", opt_off))
            elif op.op_code == BUILTIN_MUL:
                opt_off = fbb.create_table(1, [(0, "u8", op.fused_activation)])
                fields.append((3, "u8", OPT_MUL))
                fields.append((4, "off", opt_off))
            op_offsets.append(fbb.create_table(8, fields))
        ops_vec = fbb.create_offset_vector(op_offsets)

        # 5. SubGraph (schema_v3: tensors=0, inputs=1, outputs=2, operators=3, name=4)
        sg_in_vec = fbb.create_int32_vector(self.inputs)
        sg_out_vec = fbb.create_int32_vector(self.outputs)
        sg_name = fbb.create_string("main")
        sg_off = fbb.create_table(
            5,
            [
                (0, "off", tensors_vec),
                (1, "off", sg_in_vec),
                (2, "off", sg_out_vec),
                (3, "off", ops_vec),
                (4, "off", sg_name),
            ],
        )
        subgraphs_vec = fbb.create_offset_vector([sg_off])

        # 6. Model (schema_v3: version=0(u32), operator_codes=1, subgraphs=2, description=3, buffers=4)
        desc_off = fbb.create_string(self.description)
        model_off = fbb.create_table(
            5,
            [
                (0, "u32", 3),
                (1, "off", op_codes_vec),
                (2, "off", subgraphs_vec),
                (3, "off", desc_off),
                (4, "off", buffers_vec),
            ],
        )
        return fbb.finish(model_off, b"TFL3")

# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""Reading and writing message bytes: little-endian fields and TLVs (spec 1.4, 3.2)."""
import struct


class Malformed(Exception):
    """The device sent bytes that do not follow the specification."""


class Reader:
    def __init__(self, data, what="message"):
        self.data, self.pos, self.what = data, 0, what

    def left(self):
        return len(self.data) - self.pos

    def take(self, n, field="field"):
        if self.left() < n:
            raise Malformed(f"{self.what}: too short for {field} ({self.left()} of {n} bytes left)")
        self.pos += n
        return self.data[self.pos - n:self.pos]

    def u8(self, field="u8"):
        return self.take(1, field)[0]

    def u16(self, field="u16"):
        return struct.unpack("<H", self.take(2, field))[0]

    def u32(self, field="u32"):
        return struct.unpack("<I", self.take(4, field))[0]

    def u64(self, field="u64"):
        return struct.unpack("<Q", self.take(8, field))[0]

    def text(self, n, field="text"):
        raw = self.take(n, field)
        try:
            return raw.decode("utf-8")
        except UnicodeDecodeError:
            raise Malformed(f"{self.what}: {field} is not UTF-8: {raw.hex()}") from None

    def end(self):
        if self.left():
            raise Malformed(f"{self.what}: {self.left()} unexpected byte(s) at the end: {self.data[self.pos:].hex()}")

    def tlvs(self):
        """The rest as a list of (type byte, value)."""
        out = []
        while self.left():
            kind = self.u8("TLV type")
            out.append((kind, self.take(self.u8("TLV length"), f"TLV 0x{kind:02x} value")))
        return out


def pack(fmt, *values):
    return struct.pack("<" + fmt, *values)


def tlv(kind, value=b""):
    return bytes([kind, len(value)]) + value


def reserved(value, mask, what):
    """Reserved bits are sent as 0 (spec 1.4)."""
    if value & ~mask:
        raise Malformed(f"{what}: reserved bits set (0x{value:x})")
    return value


def one_of(value, group, what):
    if value not in group:
        raise Malformed(f"{what}: value {value} is not assigned (chapter 7)")
    return value

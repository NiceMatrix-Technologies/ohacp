# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""AES-128 (encryption only), CMAC (RFC 4493) and the OHACP computations of spec 6.4-6.6."""
import struct


def _tables():
    sbox, p, q = [0] * 256, 1, 1
    while True:
        p = p ^ (p << 1 & 0xFF) ^ (0x1B if p & 0x80 else 0)
        q ^= q << 1
        q ^= q << 2
        q ^= q << 4
        q &= 0xFF
        if q & 0x80:
            q ^= 0x09
        x = q ^ (q << 1 | q >> 7) ^ (q << 2 | q >> 6) ^ (q << 3 | q >> 5) ^ (q << 4 | q >> 4)
        sbox[p] = (x ^ 0x63) & 0xFF
        if p == 1:
            break
    sbox[0] = 0x63
    te = []
    for s in sbox:
        s2 = (s << 1 ^ (0x1B if s & 0x80 else 0)) & 0xFF
        te.append(s2 << 24 | s << 16 | s << 8 | (s2 ^ s))
    return sbox, te


_SBOX, _TE0 = _tables()
_TE1 = [(t >> 8 | t << 24) & 0xFFFFFFFF for t in _TE0]
_TE2 = [(t >> 16 | t << 16) & 0xFFFFFFFF for t in _TE0]
_TE3 = [(t >> 24 | t << 8) & 0xFFFFFFFF for t in _TE0]


class AES128:
    def __init__(self, key):
        assert len(key) == 16
        w = list(struct.unpack(">4I", key))
        rcon = 1
        for i in range(4, 44):
            t = w[i - 1]
            if i % 4 == 0:
                t = (t << 8 | t >> 24) & 0xFFFFFFFF
                t = (_SBOX[t >> 24] << 24 | _SBOX[t >> 16 & 255] << 16 | _SBOX[t >> 8 & 255] << 8 | _SBOX[t & 255])
                t ^= rcon << 24
                rcon = (rcon << 1 ^ (0x11B if rcon & 0x80 else 0)) & 0xFF
            w.append(w[i - 4] ^ t)
        self._w = w

    def encrypt(self, block):
        w = self._w
        a, b, c, d = (x ^ k for x, k in zip(struct.unpack(">4I", block), w))
        for r in range(4, 40, 4):
            a, b, c, d = (
                _TE0[a >> 24] ^ _TE1[b >> 16 & 255] ^ _TE2[c >> 8 & 255] ^ _TE3[d & 255] ^ w[r],
                _TE0[b >> 24] ^ _TE1[c >> 16 & 255] ^ _TE2[d >> 8 & 255] ^ _TE3[a & 255] ^ w[r + 1],
                _TE0[c >> 24] ^ _TE1[d >> 16 & 255] ^ _TE2[a >> 8 & 255] ^ _TE3[b & 255] ^ w[r + 2],
                _TE0[d >> 24] ^ _TE1[a >> 16 & 255] ^ _TE2[b >> 8 & 255] ^ _TE3[c & 255] ^ w[r + 3])
        s = _SBOX
        return struct.pack(
            ">4I",
            (s[a >> 24] << 24 | s[b >> 16 & 255] << 16 | s[c >> 8 & 255] << 8 | s[d & 255]) ^ w[40],
            (s[b >> 24] << 24 | s[c >> 16 & 255] << 16 | s[d >> 8 & 255] << 8 | s[a & 255]) ^ w[41],
            (s[c >> 24] << 24 | s[d >> 16 & 255] << 16 | s[a >> 8 & 255] << 8 | s[b & 255]) ^ w[42],
            (s[d >> 24] << 24 | s[a >> 16 & 255] << 16 | s[b >> 8 & 255] << 8 | s[c & 255]) ^ w[43])


def _xor(a, b):
    return bytes(x ^ y for x, y in zip(a, b))


def _double(block):
    n = int.from_bytes(block, "big") << 1
    if n >> 128:
        n = n & ((1 << 128) - 1) ^ 0x87
    return n.to_bytes(16, "big")


def cmac(key, msg):
    aes = AES128(key)
    k1 = _double(aes.encrypt(bytes(16)))
    full = len(msg) > 0 and len(msg) % 16 == 0
    last = len(msg) - 16 if full else len(msg) - len(msg) % 16
    tail = _xor(msg[last:], k1) if full else _xor((msg[last:] + b"\x80").ljust(16, b"\0"), _double(k1))
    x = bytes(16)
    for i in range(0, last, 16):
        x = aes.encrypt(_xor(x, msg[i:i + 16]))
    return aes.encrypt(_xor(x, tail))


def auth_values(key, binding_id, nonce_c, nonce_d, device_id):
    """(mac_d, mac_c, session key), spec 6.4."""
    ctx = bytes([binding_id]) + nonce_c + nonce_d + device_id
    return cmac(key, b"OHACP-D" + ctx)[:8], cmac(key, b"OHACP-C" + ctx)[:8], cmac(key, b"OHACP-S" + ctx)


def request_tag(sk, counter, body):
    """Spec 6.5; body = every byte of the request before the tag."""
    return cmac(sk, b"OHACP-R" + struct.pack("<I", counter) + body)[:4]


class FrameCipher:
    """AES-128-CTR of audio frames, spec 6.6 (encryption and decryption are the same)."""

    def __init__(self, sk):
        self._aes = AES128(sk)

    def crypt(self, recording_id, track, seq, data):
        return self._ctr(struct.pack("<IBBI4x", recording_id, track, 1, seq), data)

    def number(self, recording_id, data):
        """Number of the other party (spec 5.12)."""
        return self._ctr(struct.pack("<IBB8x", recording_id, 0, 2), data)

    def _ctr(self, head, data):
        stream = b"".join(self._aes.encrypt(head + struct.pack("<H", i)) for i in range((len(data) + 15) // 16))
        return _xor(data, stream)

# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""Levels and spectra of recordings, in dB relative to full scale."""
import array
import math
import sys
import wave

BANDS = [50 * 2 ** (i / 6) for i in range(47)]       # centres, a sixth of an octave apart: 50 Hz to 10 kHz


def save_wav(path, rate, left, right):
    both = array.array("h", [v for pair in zip(left, right) for v in pair])
    if sys.byteorder == "big":
        both.byteswap()
    with wave.open(str(path), "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes(both.tobytes())


def level_db(samples):
    return 10 * math.log10(max(sum(v * v for v in samples) / max(len(samples), 1), 1e-9)) - 20 * math.log10(32768)


class Spectrum:
    """Power per bin, averaged over stretches of about a third of a second."""

    def __init__(self, samples, rate):
        n = 1
        while n * 4 < rate:
            n *= 2
        self.width = rate / n
        window = [0.5 - 0.5 * math.cos(2 * math.pi * i / n) for i in range(n)]
        self.power, count = [0.0] * (n // 2), max(1, len(samples) // n)
        scale = 1 / (count * 0.375 * n * n / 2 * 32768 ** 2)
        for start in range(0, count * n, n):
            for k, v in enumerate(fft([samples[start + i] * window[i] for i in range(n)])[:n // 2]):
                self.power[k] += (v.real * v.real + v.imag * v.imag) * scale

    def band_db(self, lo, hi):
        """Power from lo to below hi; bins at the edges count in part."""
        a, b, total = lo / self.width, hi / self.width, 0.0
        for k in range(int(a), min(len(self.power), math.ceil(b))):
            total += self.power[k] * (min(b, k + 1) - max(a, k))
        return 10 * math.log10(max(total, 1e-15))

    def a_weighted_db(self):
        total = sum(p * a_weight(k * self.width) for k, p in enumerate(self.power) if k * self.width >= 20)
        return 10 * math.log10(max(total, 1e-15))


def a_weight(f):
    """Power gain of the A weighting (IEC 61672-1), 1 at 1 kHz."""
    def r(f):
        return 12194 ** 2 * f ** 4 / ((f * f + 20.6 ** 2) * math.sqrt((f * f + 107.7 ** 2) * (f * f + 737.9 ** 2)) * (f * f + 12194 ** 2))
    return (r(f) / r(1000)) ** 2


def fft(x):
    """Length a power of two; iterative, because the recordings are long."""
    n, levels = len(x), len(x).bit_length() - 1
    out = [complex(x[int(format(i, f"0{levels}b")[::-1], 2)]) for i in range(n)] if n > 1 else [complex(v) for v in x]
    size = 2
    while size <= n:
        half = size // 2
        turn = [complex(math.cos(2 * math.pi * k / size), -math.sin(2 * math.pi * k / size)) for k in range(half)]
        for start in range(0, n, size):
            for k in range(half):
                a, b = out[start + k], turn[k] * out[start + k + half]
                out[start + k], out[start + k + half] = a + b, a - b
        size *= 2
    return out

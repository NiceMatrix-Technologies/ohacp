# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""Plausibility of decrypted frames (spec 4.3). A wrong key, counter or frame boundary shows up here."""
from .registry import CODEC, DUR, DUR_US, RATE, RATE_HZ

STEP = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107,
        118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963,
        1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894,
        6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794,
        32767]
INDEX = [-1, -1, -1, -1, 2, 4, 6, 8] * 2

# codec: (sample rate codes, frame duration codes), table of spec 4.3; None = any
ALLOWED = {
    CODEC.PCM: (None, (DUR.R10MS, DUR.R20MS)),
    CODEC.IMA_ADPCM: ((RATE.R8000, RATE.R16000), (DUR.R10MS, DUR.R20MS, DUR.R40MS, DUR.R60MS)),
    CODEC.MSBC: ((RATE.R16000,), (DUR.R7_5MS,)),
    CODEC.CVSD: ((RATE.R8000,), (DUR.R7_5MS, DUR.R10MS, DUR.R20MS)),
    CODEC.OPUS: ((RATE.R8000, RATE.R12000, RATE.R16000, RATE.R24000, RATE.R48000),
                 (DUR.R10MS, DUR.R20MS, DUR.R40MS, DUR.R60MS)),
    CODEC.SPEEX: ((RATE.R8000, RATE.R16000), (DUR.R20MS,)),
}


def allowed(codec, rate, duration):
    rates, durations = ALLOWED[codec]
    return (rates is None or rate in rates) and duration in durations


def spf(rate, duration):
    return RATE_HZ[rate] * DUR_US[duration] // 1000000


def frame_length(codec, samples):
    """Fixed length of a frame, 0 when it varies."""
    return {CODEC.PCM: 2 * samples, CODEC.IMA_ADPCM: 4 + samples // 2, CODEC.MSBC: 57, CODEC.CVSD: samples}.get(codec, 0)


def adpcm_decode(frame):
    """Samples of an IMA ADPCM frame (spec 4.3)."""
    predictor, index = int.from_bytes(frame[:2], "little", signed=True), frame[2]
    out = []
    for byte in frame[4:]:
        for code in (byte & 15, byte >> 4):
            step = STEP[index]
            diff = (step >> 3) + (step if code & 4 else 0) + (step >> 1 if code & 2 else 0) + (step >> 2 if code & 1 else 0)
            predictor = max(-32768, min(32767, predictor - diff if code & 8 else predictor + diff))
            index = max(0, min(88, index + INDEX[code]))
            out.append(predictor)
    return out


def adpcm_end_state(frame):
    predictor, index = adpcm_decode(frame)[-1], frame[2]
    for byte in frame[4:]:
        for code in (byte & 15, byte >> 4):
            index = max(0, min(88, index + INDEX[code]))
    return predictor, index


def frame_problem(codec, frame):
    """Text when a decrypted frame cannot be a frame of the codec, else None."""
    if codec == CODEC.IMA_ADPCM:
        if frame[2] > 88 or frame[3] != 0:
            return f"IMA ADPCM frame header {frame[:4].hex()}: step_index {frame[2]}, reserved byte {frame[3]}"
    elif codec == CODEC.MSBC and frame[0] != 0xAD:
        return f"mSBC frame starts with 0x{frame[0]:02x}, not with the sync word 0xad"
    elif codec == CODEC.OPUS and frame and frame[0] & 4:
        return "Opus packet with the stereo flag; tracks are mono"
    return None

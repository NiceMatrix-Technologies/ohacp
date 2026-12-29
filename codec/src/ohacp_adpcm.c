/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
#include "ohacp/ohacp_adpcm.h"

#include "ohacp/ohacp_result.h"
#include "ohacp/ohacp_wire.h"

static const int16_t step_table[89] = {
    7,     8,     9,     10,    11,    12,    13,    14,    16,    17,    19,    21,    23,
    25,    28,    31,    34,    37,    41,    45,    50,    55,    60,    66,    73,    80,
    88,    97,    107,   118,   130,   143,   157,   173,   190,   209,   230,   253,   279,
    307,   337,   371,   408,   449,   494,   544,   598,   658,   724,   796,   876,   963,
    1060,  1166,  1282,  1411,  1552,  1707,  1878,  2066,  2272,  2499,  2749,  3024,  3327,
    3660,  4026,  4428,  4871,  5358,  5894,  6484,  7132,  7845,  8630,  9493,  10442, 11487,
    12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};

static const int8_t index_table[8] = {-1, -1, -1, -1, 2, 4, 6, 8};

static int32_t clamp16(int32_t v)
{
    return v > 32767 ? 32767 : (v < -32768 ? -32768 : v);
}

static uint8_t next_index(uint8_t index, uint8_t code)
{
    int32_t i = (int32_t)index + index_table[code & 7u];
    return (uint8_t)(i < 0 ? 0 : (i > 88 ? 88 : i));
}

/* Applies one 4-bit code to the state (shared by encoder and decoder so both reconstruct alike). */
static int16_t apply(ohacp_adpcm_state_t *st, uint8_t code)
{
    int32_t step = step_table[st->step_index];
    int32_t diff = step >> 3;
    int32_t p;
    if (code & 4u) {
        diff += step;
    }
    if (code & 2u) {
        diff += step >> 1;
    }
    if (code & 1u) {
        diff += step >> 2;
    }
    p = (code & 8u) ? st->predictor - diff : st->predictor + diff;
    st->predictor = (int16_t)clamp16(p);
    st->step_index = next_index(st->step_index, code);
    return st->predictor;
}

void ohacp_adpcm_init(ohacp_adpcm_state_t *st)
{
    st->predictor = 0;
    st->step_index = 0;
}

size_t ohacp_adpcm_frame_bytes(uint16_t spf)
{
    return OHACP_ADPCM_HDR_LEN + spf / 2u;
}

static uint8_t encode_sample(ohacp_adpcm_state_t *st, int16_t sample)
{
    int32_t diff = (int32_t)sample - st->predictor;
    int32_t step = step_table[st->step_index];
    uint8_t code = 0;
    if (diff < 0) {
        code = 8u;
        diff = -diff;
    }
    if (diff >= step) {
        code |= 4u;
        diff -= step;
    }
    step >>= 1;
    if (diff >= step) {
        code |= 2u;
        diff -= step;
    }
    step >>= 1;
    if (diff >= step) {
        code |= 1u;
    }
    (void)apply(st, code);
    return code;
}

size_t ohacp_adpcm_encode(ohacp_adpcm_state_t *st, const int16_t *pcm, uint16_t spf, uint8_t *frame,
                          size_t cap)
{
    uint16_t k;
    size_t len = ohacp_adpcm_frame_bytes(spf);
    if (spf == 0u || (spf & 1u) != 0u || cap < len) {
        return 0;
    }
    ohacp_adpcm_frame_begin(st, frame);
    for (k = 0; k < spf; k++) {
        ohacp_adpcm_put_sample(st, frame, k, pcm[k]);
    }
    return len;
}

void ohacp_adpcm_frame_begin(const ohacp_adpcm_state_t *st, uint8_t *frame)
{
    ohacp_put_u16(frame, (uint16_t)st->predictor);
    frame[2] = st->step_index;
    frame[3] = 0;
}

void ohacp_adpcm_put_sample(ohacp_adpcm_state_t *st, uint8_t *frame, uint16_t k, int16_t sample)
{
    uint8_t code = encode_sample(st, sample);
    uint8_t *b = &frame[OHACP_ADPCM_HDR_LEN + k / 2u];
    *b = (k & 1u) ? (uint8_t)((*b & 0x0Fu) | ((unsigned)code << 4)) : code;
}

int ohacp_adpcm_frame_load(ohacp_adpcm_state_t *st, const uint8_t *frame)
{
    if (frame[2] > 88u) {
        return OHACP_E_MALFORMED;
    }
    st->predictor = (int16_t)ohacp_get_u16(frame);
    st->step_index = frame[2];
    return OHACP_OK;
}

int16_t ohacp_adpcm_get_sample(ohacp_adpcm_state_t *st, const uint8_t *frame, uint16_t k)
{
    uint8_t b = frame[OHACP_ADPCM_HDR_LEN + k / 2u];
    return apply(st, (uint8_t)((k & 1u) ? (b >> 4) : (b & 0x0Fu)));
}

int ohacp_adpcm_decode(const uint8_t *frame, size_t len, int16_t *pcm, size_t pcm_cap)
{
    ohacp_adpcm_state_t st;
    size_t i, n;
    if (len < OHACP_ADPCM_HDR_LEN || frame[2] > 88u) {
        return OHACP_E_MALFORMED;
    }
    n = (len - OHACP_ADPCM_HDR_LEN) * 2u;
    if (n > pcm_cap || n > 0x7FFFFFFFu) {
        return OHACP_E_NOSPACE;
    }
    st.predictor = (int16_t)ohacp_get_u16(frame);
    st.step_index = frame[2];
    for (i = 0; i < n; i++) {
        uint8_t b = frame[OHACP_ADPCM_HDR_LEN + i / 2u];
        pcm[i] = apply(&st, (uint8_t)((i & 1u) ? (b >> 4) : (b & 0x0Fu)));
    }
    return (int)n;
}

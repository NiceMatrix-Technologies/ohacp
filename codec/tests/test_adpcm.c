/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* IMA ADPCM: spec vector V9, quality on a continuous signal, frame independence, bad input. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "ohacp/ohacp_adpcm.h"
#include "ohacp/ohacp_result.h"
#include "ohacp_test.h"

static void test_v9(void)
{
    static const int16_t in[16] = {0, 3061, 5657, 7391, 8000, 7391, 5657, 3061,
                                   0, -3061, -5657, -7391, -8000, -7391, -5657, -3061};
    static const int16_t want_pcm[16] = {0, 11, 41, 104, 240, 533, 1164, 2521,
                                         -1, -3093, -6002, -7136, -8166, -7230, -5810, -2970};
    ohacp_adpcm_state_t st;
    uint8_t frame[12], want[12];
    int16_t out[16];
    ohacp_adpcm_init(&st);
    CHECK(ohacp_adpcm_encode(&st, in, 16, frame, sizeof frame) == 12);
    CHECK_MEM(frame, 12, want, ohacp_test_hex("00 00 00 00 70 77 77 77 ce 9b 19 52", want, sizeof want));
    CHECK(ohacp_adpcm_decode(frame, 12, out, 16) == 16);
    CHECK_MEM(out, sizeof out, want_pcm, sizeof want_pcm);
    CHECK(st.predictor == out[15]); /* encoder state equals the decoder reconstruction */
}

static void test_quality_and_independence(void)
{
    enum { SPF = 320, FRAMES = 50 };
    static int16_t in[SPF * FRAMES], out[SPF * FRAMES], alone[SPF];
    static uint8_t frames[FRAMES][4 + SPF / 2];
    ohacp_adpcm_state_t st;
    double sig = 0, err = 0;
    int i;
    for (i = 0; i < SPF * FRAMES; i++) {
        double t = (double)i / 16000.0;
        in[i] = (int16_t)(6000.0 * sin(2 * 3.14159265358979 * 440.0 * t) +
                          3000.0 * sin(2 * 3.14159265358979 * 1210.0 * t));
    }
    ohacp_adpcm_init(&st);
    for (i = 0; i < FRAMES; i++) {
        CHECK(ohacp_adpcm_encode(&st, in + i * SPF, SPF, frames[i], sizeof frames[i]) == 4 + SPF / 2);
        CHECK(ohacp_adpcm_decode(frames[i], sizeof frames[i], out + i * SPF, SPF) == SPF);
    }
    for (i = SPF; i < SPF * FRAMES; i++) { /* skip the start-up of the first frame */
        sig += (double)in[i] * in[i];
        err += (double)(in[i] - out[i]) * (in[i] - out[i]);
    }
    printf("adpcm two-tone SNR at 16 kHz: %.1f dB\n", 10.0 * log10(sig / err));
    CHECK(10.0 * log10(sig / err) > 25.0); /* IMA ADPCM on clean tones: roughly 30 dB or more */

    /* A frame decodes alone exactly as within the stream. */
    CHECK(ohacp_adpcm_decode(frames[17], sizeof frames[17], alone, SPF) == SPF);
    CHECK_MEM(alone, sizeof alone, out + 17 * SPF, sizeof alone);
}

static void test_bad_input(void)
{
    ohacp_adpcm_state_t st;
    uint8_t frame[8] = {0, 0, 89, 0, 0, 0, 0, 0};
    int16_t pcm[16] = {0};
    ohacp_adpcm_init(&st);
    CHECK(ohacp_adpcm_decode(frame, sizeof frame, pcm, 16) == OHACP_E_MALFORMED); /* step 89 */
    frame[2] = 88;
    CHECK(ohacp_adpcm_decode(frame, sizeof frame, pcm, 7) == OHACP_E_NOSPACE);
    CHECK(ohacp_adpcm_decode(frame, 3, pcm, 16) == OHACP_E_MALFORMED);
    CHECK(ohacp_adpcm_decode(frame, 4, pcm, 16) == 0);
    CHECK(ohacp_adpcm_encode(&st, pcm, 7, frame, sizeof frame) == 0);  /* odd spf */
    CHECK(ohacp_adpcm_encode(&st, pcm, 16, frame, sizeof frame) == 0); /* needs 12 bytes */
    {
        int16_t loud[2] = {32767, -32768};
        uint8_t f[5];
        int16_t back[2];
        int k;
        for (k = 0; k < 200; k++) { /* saturating input must stay in range */
            CHECK(ohacp_adpcm_encode(&st, loud, 2, f, sizeof f) == 5);
        }
        CHECK(ohacp_adpcm_decode(f, 5, back, 2) == 2);
    }
}

/* The streaming encoder produces the same bytes as the frame encoder. */
static void test_streaming(void)
{
    int16_t pcm[960];
    uint8_t a[164], b[164];
    ohacp_adpcm_state_t s1, s2;
    unsigned i, f, k;
    uint32_t x = 7;
    for (i = 0; i < 960; i++) {
        x = x * 1103515245u + 12345u;
        pcm[i] = (int16_t)((int32_t)(x >> 16) - 32768);
    }
    ohacp_adpcm_init(&s1);
    ohacp_adpcm_init(&s2);
    for (f = 0; f < 3; f++) {
        CHECK(ohacp_adpcm_encode(&s1, pcm + f * 320u, 320, a, sizeof a) == 164);
        memset(b, 0xAA, sizeof b);
        ohacp_adpcm_frame_begin(&s2, b);
        for (k = 0; k < 320; k++) {
            ohacp_adpcm_put_sample(&s2, b, (uint16_t)k, pcm[f * 320u + k]);
        }
        CHECK(memcmp(a, b, sizeof a) == 0);
        { /* streaming decoder = frame decoder */
            int16_t whole[320];
            ohacp_adpcm_state_t d;
            int same = 1;
            CHECK(ohacp_adpcm_decode(a, sizeof a, whole, 320) == 320);
            CHECK(ohacp_adpcm_frame_load(&d, a) == OHACP_OK);
            for (k = 0; k < 320; k++) {
                same &= ohacp_adpcm_get_sample(&d, a, (uint16_t)k) == whole[k];
            }
            CHECK(same);
        }
    }
    a[2] = 89; /* invalid step index */
    CHECK(ohacp_adpcm_frame_load(&s1, a) == OHACP_E_MALFORMED);
}

int main(void)
{
    test_v9();
    test_quality_and_independence();
    test_bad_input();
    test_streaming();
    return ohacp_test_report("adpcm");
}

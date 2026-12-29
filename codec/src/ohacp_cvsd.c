/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
#include "ohacp/ohacp_cvsd.h"

#include <string.h>

#define Q          10
#define DELTA_MIN  (10 << Q)
#define DELTA_MAX  (1280 << Q)
#define Y_MAX      (32767 << Q)
#define Y_MIN      (-32767 * (1 << Q))

/* Low-pass FIR for 64 kHz -> 8 kHz: Hamming-windowed sinc, cut-off 3.6 kHz, 32 taps, Q15,
 * unity DC gain (sum 32768). */
static const int16_t fir[OHACP_CVSD_FIR_TAPS] = {
    -39, -59, -91, -130, -162, -159, -90, 79, 370, 787, 1313, 1906, 2506, 3042, 3446, 3665,
    3665, 3446, 3042, 2506, 1906, 1313, 787, 370, 79, -90, -159, -162, -130, -91, -59, -39,
};

void ohacp_cvsd_reset(ohacp_cvsd_t *s)
{
    memset(s, 0, sizeof *s);
    s->delta = DELTA_MIN;
    s->bits = 0x5u; /* alternating: no run of equal bits yet */
}

/* One 64 kHz step for bit b; returns the reconstructed sample x^(k) (integer). */
static int16_t step(ohacp_cvsd_t *s, unsigned b)
{
    int32_t y;
    s->bits = (uint8_t)((((unsigned)s->bits << 1) | b) & 0xFu);
    if (s->bits == 0x0u || s->bits == 0xFu) { /* J = 4 equal bits: grow the step */
        s->delta += DELTA_MIN;
        if (s->delta > DELTA_MAX) {
            s->delta = DELTA_MAX;
        }
    } else { /* decay: delta * (1 - 1/1024) */
        s->delta -= s->delta >> 10;
        if (s->delta < DELTA_MIN) {
            s->delta = DELTA_MIN;
        }
    }
    y = b ? s->acc + s->delta : s->acc - s->delta;
    if (y > Y_MAX) {
        y = Y_MAX;
    } else if (y < Y_MIN) {
        y = Y_MIN;
    }
    s->acc = y - y / 32; /* h = 1 - 1/32 */
    return (int16_t)(s->acc / (1 << Q));
}

void ohacp_cvsd_decode(ohacp_cvsd_t *s, const uint8_t *in, size_t n, int16_t *pcm)
{
    size_t i;
    unsigned bit, t;
    for (i = 0; i < n; i++) {
        int32_t sum = 0;
        for (bit = 0; bit < 8u; bit++) {
            s->hist[s->pos] = step(s, (in[i] >> bit) & 1u);
            s->pos = (uint8_t)((s->pos + 1u) % OHACP_CVSD_FIR_TAPS);
        }
        /* output at the 8th input sample: oldest history first */
        for (t = 0; t < OHACP_CVSD_FIR_TAPS; t++) {
            sum += (int32_t)fir[t] * s->hist[(s->pos + t) % OHACP_CVSD_FIR_TAPS];
        }
        sum /= 32768;
        pcm[i] = (int16_t)(sum > 32767 ? 32767 : (sum < -32768 ? -32768 : sum));
    }
}

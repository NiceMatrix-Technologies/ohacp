/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Measurement sweep (ohacp_sweep.h): the formula of spec 3.13, bit by bit. */
#include "ohacp/ohacp_sweep.h"

#include "ohacp_nr_priv.h" /* the sine table */

#define STEP_MAX ((uint64_t)1 << 47) /* half the sample rate */

void ohacp_sweep_init(ohacp_sweep_t *s, const ohacp_sweep_params_t *p, uint32_t rate_hz)
{
    s->step0 = (((uint64_t)p->start_hz << 32) / rate_hz) << 16;
    s->step = s->step0;
    s->phase = 0;
    s->growth = p->growth;
    s->len = (uint32_t)((uint64_t)rate_hz * p->duration_ms / 1000u);
    s->period = s->len + (uint32_t)((uint64_t)rate_hz * p->pause_ms / 1000u);
    s->n = 0;
    s->amplitude = p->amplitude;
    s->fade = (uint16_t)(rate_hz / 100u);
}

/* floor(v / 2^bits) for |v| <= 2^30, without shifting a negative number. */
static int32_t floor_shift(int32_t v, unsigned bits)
{
    return (int32_t)(((uint32_t)v + 0x40000000u) >> bits) - (int32_t)(0x40000000u >> bits);
}

int16_t ohacp_sweep_next(ohacp_sweep_t *s)
{
    uint32_t i, left, near;
    int32_t a, b, v, amp;
    uint64_t grow;
    if (s->n >= s->len) { /* the pause */
        if (++s->n >= s->period) {
            s->n = 0;
            s->phase = 0;
            s->step = s->step0;
        }
        return 0;
    }
    i = s->phase >> 23;
    a = ohacp_dsp_sin(i);
    b = ohacp_dsp_sin(i + 1u);
    v = a + floor_shift((b - a) * (int32_t)((s->phase >> 7) & 0xFFFFu), 16);
    left = s->len - 1u - s->n;
    near = s->n < left ? s->n : left;
    amp = near >= s->fade ? (int32_t)s->amplitude : (int32_t)((uint32_t)s->amplitude * near / s->fade);
    v = floor_shift(v * amp, 15);
    s->phase += (uint32_t)(s->step >> 16);
    grow = ((s->step >> 16) * s->growth) >> 16;
    s->step = s->step + grow > STEP_MAX ? STEP_MAX : s->step + grow;
    if (++s->n >= s->period) {
        s->n = 0;
        s->phase = 0;
        s->step = s->step0;
    }
    return (int16_t)v;
}

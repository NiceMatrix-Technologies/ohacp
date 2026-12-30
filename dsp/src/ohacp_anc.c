/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* OpenANC engine (ohacp_anc.h): biquad cascades, gain ramp, output limit and protection. */
#include <string.h>

#include "ohacp/ohacp_anc.h"
#include "ohacp_nr_priv.h" /* ohacp_dsp_log2_q12 */

#define Q15_ONE      32767
#define SAMPLE_MAX   (1 << 22)  /* internal headroom of a filter path */
#define WORSE_Q12    27213      /* 20 dB of power in log2 Q12 */
#define WORSE_WINS   5u         /* 50 ms worse than at the start: unstable */
#define LOUD_SHIFT   6          /* only while the output is above its limit - 18 dB (power / 64) */
#define SAT_WINS     3u         /* 30 ms of >10 % limited samples: unstable */
#define RAIL         32767

static int32_t sat(int64_t v, int32_t lim)
{
    return v > lim ? lim : (v < -lim ? -lim : (int32_t)v);
}

/*
 * Direct form I with second-order error feedback: the samples are integers, so every stage rounds;
 * a low-frequency pole close to z = 1 (ANC filters at 48 kHz) amplifies that rounding error by
 * orders of magnitude. Feeding the last two remainders back with (2, -1) shapes the error by
 * (1 - z^-1)^2, which cancels the pole's gain at low frequency. Without it a 100 Hz design was off
 * by up to 30 dB; with it the cascade follows the double-precision response within 0.1 dB
 * (tools/openanc-designer tests).
 */
static int32_t cascade(ohacp_biquad_state_t *s, const ohacp_biquad_t *c, uint8_t n, int32_t x)
{
    uint8_t i;
    for (i = 0; i < n; i++) {
        int64_t acc = (int64_t)c[i].b0 * x + (int64_t)c[i].b1 * s[i].x1 + (int64_t)c[i].b2 * s[i].x2 -
                      (int64_t)c[i].a1 * s[i].y1 - (int64_t)c[i].a2 * s[i].y2 + 2 * (int64_t)s[i].e1 - s[i].e2;
        int64_t q = acc / (1 << 29); /* division: defined rounding (toward zero) for negatives */
        int32_t y = sat(q, SAMPLE_MAX);
        s[i].e2 = s[i].e1;
        s[i].e1 = y == q ? (int32_t)(acc - q * (1 << 29)) : 0; /* |remainder| < 2^29; none after clipping */
        if (y != q) {
            s[i].e2 = 0;
        }
        s[i].x2 = s[i].x1;
        s[i].x1 = x;
        s[i].y2 = s[i].y1;
        s[i].y1 = y;
        x = y;
    }
    return x;
}

void ohacp_anc_init(ohacp_anc_t *a, uint32_t rate_hz)
{
    memset(a, 0, sizeof *a);
    a->rate_hz = rate_hz;
    a->win = rate_hz / 100u > 0u ? rate_hz / 100u : 1u;
    a->step = (int32_t)(Q15_ONE / (rate_hz / 50u > 0u ? rate_hz / 50u : 1u));
    if (a->step < 1) {
        a->step = 1;
    }
}

void ohacp_anc_select(ohacp_anc_t *a, const ohacp_anc_params_t *p)
{
    a->next = p;
    a->change = 1u;
    if (p != NULL) {
        a->stopped = 0u; /* switched on again: try again */
    }
}

uint8_t ohacp_anc_status(const ohacp_anc_t *a)
{
    uint8_t s = a->stopped;
    if (!a->stopped && ((a->p != NULL && !a->change) || (a->change && a->next != NULL))) {
        s |= OHACP_ANC_ST_ACTIVE;
    }
    return s;
}

static void take_next(ohacp_anc_t *a)
{
    a->p = a->next;
    a->change = 0u;
    memset(a->ff, 0, sizeof a->ff);
    memset(a->fb, 0, sizeof a->fb);
    memset(a->mus, 0, sizeof a->mus);
    a->n = 0;
    a->sat = 0;
    a->e_ref = 0;
    a->e_err = 0;
    a->e_out = 0;
    a->ref_rail = 0;
    a->err_rail = 0;
    a->ratio_known = 0u;
    a->settle = 1u; /* the first window (gain still ramping up) is the baseline */
    a->worse = 0u;
    a->saturated = 0u;
}

static void stop(ohacp_anc_t *a, uint8_t reason)
{
    a->stopped = reason;
}

/* Every 10 ms while the parameters are in effect. */
static void evaluate(ohacp_anc_t *a)
{
    int32_t ratio = ohacp_dsp_log2_q12(a->e_err + 1u) - ohacp_dsp_log2_q12(a->e_ref + 1u);
    const uint64_t lim = a->p != NULL && a->p->out_limit > 0 ? (uint64_t)a->p->out_limit : 1u;
    const int loud = (a->e_out << LOUD_SHIFT) >= lim * lim * a->win;
    if (a->ref_rail > a->win / 2u || a->err_rail > a->win / 2u) {
        stop(a, OHACP_ANC_ST_MIC);
    }
    a->saturated = a->sat > a->win / 10u ? (uint8_t)(a->saturated + 1u) : 0u;
    if (a->saturated >= SAT_WINS) {
        stop(a, OHACP_ANC_ST_UNSTABLE);
    }
    if (a->settle > 0u) {
        a->settle--;
        if (a->settle == 0u) {
            a->ratio0_q12 = ratio;
            a->ratio_known = 1u;
        }
    } else if (a->ratio_known) {
        a->worse = loud && ratio > a->ratio0_q12 + WORSE_Q12 ? (uint8_t)(a->worse + 1u) : 0u;
        if (a->worse >= WORSE_WINS) {
            stop(a, OHACP_ANC_ST_UNSTABLE);
        }
    }
    a->n = 0;
    a->sat = 0;
    a->e_ref = 0;
    a->e_err = 0;
    a->e_out = 0;
    a->ref_rail = 0;
    a->err_rail = 0;
}

int16_t ohacp_anc_process(ohacp_anc_t *a, int16_t ref, int16_t err, int16_t music)
{
    const ohacp_anc_params_t *p;
    int32_t target, ff = 0, fb = 0, y, lim;
    if (a->change && a->gain_q15 == 0) {
        take_next(a);
    }
    p = a->p;
    target = (p != NULL && !a->stopped && !a->change) ? Q15_ONE : 0;
    a->gain_q15 = a->gain_q15 < target ? (a->gain_q15 + a->step > target ? target : a->gain_q15 + a->step)
                                       : (a->gain_q15 - a->step < target ? target : a->gain_q15 - a->step);
    if (p == NULL) {
        return 0;
    }
    if (p->nff > 0u) {
        ff = cascade(a->ff, p->ff, p->nff > OHACP_ANC_BIQUADS ? OHACP_ANC_BIQUADS : p->nff, ref);
    }
    if (p->nfb > 0u) {
        int32_t e = err;
        if (p->nmus > 0u) {
            e -= cascade(a->mus, p->mus, p->nmus > OHACP_ANC_BIQUADS ? OHACP_ANC_BIQUADS : p->nmus, music);
        }
        fb = cascade(a->fb, p->fb, p->nfb > OHACP_ANC_BIQUADS ? OHACP_ANC_BIQUADS : p->nfb, sat(e, SAMPLE_MAX));
    }
    y = sat(((int64_t)ff * p->ff_gain + (int64_t)fb * p->fb_gain) / (1 << 15), SAMPLE_MAX);
    y = (int32_t)(((int64_t)y * a->gain_q15) / (1 << 15));
    lim = p->out_limit > 0 ? p->out_limit : 1;
    if (y >= lim || y <= -lim) {
        y = y > 0 ? lim : -lim;
        a->sat++;
    }
    if (!a->stopped && !a->change) { /* protection runs while the parameters are in effect */
        a->e_ref += (uint64_t)((int32_t)ref * ref);
        a->e_err += (uint64_t)((int32_t)err * err);
        a->e_out += (uint64_t)((int64_t)y * y);
        a->ref_rail += (ref >= RAIL || ref <= -RAIL) ? 1u : 0u;
        a->err_rail += (err >= RAIL || err <= -RAIL) ? 1u : 0u;
        if (++a->n >= a->win) {
            evaluate(a);
        }
    }
    return (int16_t)y;
}

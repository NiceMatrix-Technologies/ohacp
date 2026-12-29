/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Quantization to the engine's Q2.29 biquads. The engine runs direct form I with integer sample
 * states and saturates every stage at 2^22 (dsp/src/ohacp_anc.c), so the sections are ordered by
 * pole radius (sharpest last) and scaled to equal peak gain: no stage clips early and no stage
 * attenuates so much that the next one amplifies rounding noise.
 */
#include <math.h>
#include <string.h>

#include "oad.h"

#define Q29 536870912.0
#define QMAX 3.999999

static double peak_gain(const oad_biquad_t *s, const oad_grid_t *g)
{
    oad_cascade_t one;
    double pk = 0.0;
    uint32_t i;
    memset(&one, 0, sizeof one);
    one.n = 1u;
    one.s[0] = *s;
    for (i = 0; i < g->n; i++) {
        double m = oad_cabs(oad_cascade_at(&one, g->f[i], g->rate_hz));
        if (m > pk) {
            pk = m;
        }
    }
    return pk;
}

static int32_t q29(double v)
{
    return (int32_t)lround(v * Q29);
}

int oad_quantize(const oad_grid_t *g, const oad_cascade_t *c, ohacp_biquad_t *out, uint8_t *n_out,
                 oad_quant_report_t *rep)
{
    oad_cascade_t w, q;
    double total = 1.0, per, cap[OAD_MAX_SECTIONS], share[OAD_MAX_SECTIONS];
    uint32_t i, j, n;
    memset(rep, 0, sizeof *rep);
    if (g == NULL || c == NULL || out == NULL || n_out == NULL || c->n < 1u || c->n > OAD_MAX_SECTIONS) {
        return -1;
    }
    n = c->n;
    w = *c;
    for (i = 1; i < n; i++) { /* insertion sort by pole radius (a2 = r^2), sharpest last */
        oad_biquad_t t = w.s[i];
        for (j = i; j > 0u && w.s[j - 1u].a2 > t.a2; j--) {
            w.s[j] = w.s[j - 1u];
        }
        w.s[j] = t;
    }
    for (i = 0; i < n; i++) { /* normalize each section to peak 1, collect the total peak gain */
        double pk = peak_gain(&w.s[i], g);
        if (!(pk > 1e-12)) {
            return -1;
        }
        w.s[i].b0 /= pk;
        w.s[i].b1 /= pk;
        w.s[i].b2 /= pk;
        total *= pk;
    }
    /* equal share of the gain per section, except that a section whose numerator would leave the
     * Q2.29 range takes only what fits and the others share the rest (water filling) */
    for (i = 0; i < n; i++) {
        double mb = fmax(fabs(w.s[i].b0), fmax(fabs(w.s[i].b1), fabs(w.s[i].b2)));
        cap[i] = QMAX / mb * (1.0 - 1e-9); /* margin against rounding at the limit */
        share[i] = 0.0;
    }
    for (j = 0; j < n; j++) {
        double rest = total;
        uint32_t free_n = 0;
        for (i = 0; i < n; i++) {
            if (share[i] > 0.0) {
                rest /= share[i];
            } else {
                free_n++;
            }
        }
        if (free_n == 0u) {
            break;
        }
        per = pow(rest, 1.0 / (double)free_n);
        for (i = 0; i < n; i++) {
            if (share[i] == 0.0 && per > cap[i]) {
                share[i] = cap[i];
                break;
            }
        }
        if (i == n) { /* every free section takes the equal share */
            for (i = 0; i < n; i++) {
                share[i] = share[i] > 0.0 ? share[i] : per;
            }
            break;
        }
    }
    per = 1.0;
    for (i = 0; i < n; i++) {
        per *= share[i] > 0.0 ? share[i] : 1.0;
    }
    rep->fits_range = fabs(per / total - 1.0) < 1e-9; /* the whole gain found a place */
    for (i = 0; i < n; i++) {
        per = share[i] > 0.0 ? share[i] : 1.0;
        w.s[i].b0 *= per; /* signs stay with the coefficients */
        w.s[i].b1 *= per;
        w.s[i].b2 *= per;
        if (fabs(w.s[i].b0) > QMAX || fabs(w.s[i].b1) > QMAX || fabs(w.s[i].b2) > QMAX ||
            fabs(w.s[i].a1) > QMAX || fabs(w.s[i].a2) > QMAX) {
            rep->fits_range = 0;
        }
    }
    if (!rep->fits_range) {
        return -1;
    }
    memset(out, 0, OAD_MAX_SECTIONS * sizeof *out);
    memset(&q, 0, sizeof q);
    q.n = n;
    for (i = 0; i < n; i++) {
        out[i].b0 = q29(w.s[i].b0);
        out[i].b1 = q29(w.s[i].b1);
        out[i].b2 = q29(w.s[i].b2);
        out[i].a1 = q29(w.s[i].a1);
        out[i].a2 = q29(w.s[i].a2);
        q.s[i].b0 = out[i].b0 / Q29;
        q.s[i].b1 = out[i].b1 / Q29;
        q.s[i].b2 = out[i].b2 / Q29;
        q.s[i].a1 = out[i].a1 / Q29;
        q.s[i].a2 = out[i].a2 / Q29;
    }
    *n_out = (uint8_t)n;
    rep->stable = oad_cascade_stable(&q);
    for (i = 0; i < g->n; i++) {
        double d = fabs(oad_db(oad_cascade_at(&q, g->f[i], g->rate_hz)) -
                        oad_db(oad_cascade_at(c, g->f[i], g->rate_hz)));
        if (d > rep->max_dev_db) {
            rep->max_dev_db = d;
        }
    }
    return rep->stable ? 0 : -1;
}

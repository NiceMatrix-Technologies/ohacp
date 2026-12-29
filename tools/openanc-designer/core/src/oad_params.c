/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Designed filters and level gains -> checked engine parameters, with predictions computed from the
 * quantized numbers themselves. */
#include <math.h>
#include <string.h>

#include "oad.h"

static void to_double(const ohacp_biquad_t *q, uint8_t n, oad_cascade_t *c)
{
    const double one = 536870912.0; /* Q2.29 */
    uint8_t i;
    memset(c, 0, sizeof *c);
    c->n = n;
    for (i = 0; i < n; i++) {
        c->s[i].b0 = q[i].b0 / one;
        c->s[i].b1 = q[i].b1 / one;
        c->s[i].b2 = q[i].b2 / one;
        c->s[i].a1 = q[i].a1 / one;
        c->s[i].a2 = q[i].a2 / one;
    }
}

static int path(const oad_grid_t *g, const oad_cascade_t *c, ohacp_biquad_t *q, uint8_t *n, double *dev)
{
    oad_quant_report_t rep;
    *n = 0;
    if (c == NULL || c->n == 0u) {
        return 0;
    }
    if (oad_quantize(g, c, q, n, &rep) != 0) {
        return -1;
    }
    *dev = rep.max_dev_db > *dev ? rep.max_dev_db : *dev;
    return 0;
}

/* The engine divides by 2^15: 1.0 is written as 32767 (-0.0003 dB). */
static int16_t q15(double v)
{
    return (int16_t)lround(v * 32767.0);
}

int oad_params_build(const oad_grid_t *g, const oad_frd_t *r, const oad_frd_t *s, uint32_t fittings,
                     const oad_cascade_t *ff, const oad_cascade_t *fb, const oad_cascade_t *mus,
                     const oad_level_t *level, int16_t out_limit, const oad_design_opts_t *o, oad_params_t *out)
{
    oad_cascade_t qff, qfb;
    double gff, gfb;
    uint32_t k;
    if (g == NULL || r == NULL || s == NULL || level == NULL || o == NULL || out == NULL || fittings < 1u ||
        fittings > OAD_MAX_FITTINGS || !(level->ff_gain >= 0.0 && level->ff_gain <= 1.0) ||
        !(level->fb_gain >= 0.0 && level->fb_gain <= 1.0)) {
        return -1;
    }
    memset(out, 0, sizeof *out);
    out->worst.phase_margin_deg = 180.0;
    out->worst.gain_margin_db = 99.0;
    out->worst.stable = 1;
    if (path(g, ff, out->p.ff, &out->p.nff, &out->max_dev_db) != 0 ||
        path(g, fb, out->p.fb, &out->p.nfb, &out->max_dev_db) != 0 ||
        (out->p.nfb > 0u && path(g, mus, out->p.mus, &out->p.nmus, &out->max_dev_db) != 0)) {
        return -1;
    }
    out->p.ff_gain = q15(level->ff_gain);
    out->p.fb_gain = q15(level->fb_gain);
    out->p.out_limit = out_limit;
    if ((out->p.nff == 0u && out->p.nfb == 0u) || !ohacp_anc_params_ok(&out->p, INT16_MAX)) {
        return -1;
    }
    to_double(out->p.ff, out->p.nff, &qff);
    to_double(out->p.fb, out->p.nfb, &qfb);
    gff = out->p.ff_gain / 32768.0;
    gfb = out->p.fb_gain / 32768.0;
    for (k = 0; k < fittings; k++) {
        oad_predict(g, &r[k], &s[k], qff.n > 0u ? &qff : NULL, gff, qfb.n > 0u ? &qfb : NULL, gfb,
                    out->pred_db[k]);
    }
    if (qfb.n > 0u && out->p.fb_gain > 0) {
        const double slack = 0.05; /* rounding of coefficients the design put exactly on the limit */
        oad_worst_margins(g, s, fittings, &qfb, gfb, &out->worst, &out->worst_fitting);
        if (!out->worst.stable || out->worst.phase_margin_deg < o->pm_min_deg - slack ||
            out->worst.gain_margin_db < o->gm_min_db - slack) {
            return -1;
        }
    }
    return 0;
}

void oad_band_stats(const oad_grid_t *g, const double *db, double lo, double hi, oad_band_stats_t *out)
{
    double sum = 0.0;
    uint32_t i, n = 0;
    memset(out, 0, sizeof *out);
    for (i = 0; i < g->n; i++) {
        if (g->f[i] >= lo && g->f[i] <= hi) {
            sum += db[i];
            n++;
        }
        if (db[i] > out->max_db) {
            out->max_db = db[i];
            out->max_hz = g->f[i];
        }
    }
    out->mean_db = n > 0u ? sum / n : 0.0;
}

/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Transparency filter. The level at the error mic changes by A = 1 + S FF / R; the wanted |A| is the
 * open ear relative to the worn earphone, its phase is free. Variable exchange: fit the filter for an
 * assumed phase, take the phase the fit really reaches, fit again; the best round is kept.
 */
#include <math.h>
#include <string.h>

#include "oad.h"

#define ROUNDS 8u

static oad_c change_at(const oad_grid_t *g, const oad_frd_t *r, const oad_frd_t *s, const oad_cascade_t *ff,
                       uint32_t i)
{
    oad_c a = oad_cdiv(oad_cmul(s->h[i], oad_cascade_at(ff, g->f[i], g->rate_hz)), r->h[i]);
    a.re += 1.0;
    return a;
}

static double rms_error_db(const oad_grid_t *g, const oad_frd_t *r, const oad_frd_t *s,
                           const double (*gain_db)[OAD_MAX_BINS], uint32_t n, double lo, double hi,
                           const oad_cascade_t *ff)
{
    double sum = 0.0;
    uint32_t i, k, cnt = 0;
    for (k = 0; k < n; k++) {
        for (i = 0; i < g->n; i++) {
            if (g->f[i] >= lo && g->f[i] <= hi) {
                double e = oad_db(change_at(g, &r[k], &s[k], ff, i)) - gain_db[k][i];
                sum += e * e;
                cnt++;
            }
        }
    }
    return cnt > 0u ? sqrt(sum / cnt) : -1.0;
}

double oad_design_transparency(const oad_grid_t *g, const oad_frd_t *r, const oad_frd_t *s,
                               const double (*gain_db)[OAD_MAX_BINS], uint32_t fittings, uint32_t sections,
                               double lo, double hi, double outside_db, oad_cascade_t *out)
{
    static oad_frd_t rm, sm, t;
    double want[OAD_MAX_BINS], ph[OAD_MAX_BINS], best = -1.0;
    oad_fit_opts_t fo = {0};
    uint32_t i, k, round;
    if (g == NULL || r == NULL || s == NULL || gain_db == NULL || out == NULL || fittings < 1u ||
        fittings > OAD_MAX_FITTINGS || sections < 1u || sections > OAD_MAX_SECTIONS || !(hi > lo) || !(lo > 0.0)) {
        return -1.0;
    }
    oad_mean_path(r, fittings, &rm);
    oad_mean_path(s, fittings, &sm);
    for (i = 0; i < g->n; i++) {
        double db = 0.0;
        for (k = 0; k < fittings; k++) {
            db += gain_db[k][i] / (double)fittings;
        }
        want[i] = pow(10.0, db / 20.0);
        ph[i] = 0.0;
    }
    fo.sections = sections;
    fo.f_lo = lo;
    fo.f_hi = hi;
    fo.out_weight = 0.05;
    fo.in_lo = lo;
    fo.in_hi = hi;
    fo.outside_db = outside_db;
    for (round = 0; round < ROUNDS; round++) {
        oad_cascade_t c;
        double e;
        memset(&t, 0, sizeof t);
        t.n = g->n;
        for (i = 0; i < g->n; i++) {
            oad_c d = {want[i] * cos(ph[i]) - 1.0, want[i] * sin(ph[i])};
            double m = oad_cabs(d) / want[i], coh = rm.coh[i] < sm.coh[i] ? rm.coh[i] : sm.coh[i];
            t.h[i] = oad_cdiv(oad_cmul(d, rm.h[i]), sm.h[i]);
            t.coh[i] = coh * m * m; /* the fit weighs relative to the filter; what counts is the ear */
        }
        if (oad_fit_capped(g, &t, &fo, &c) < 0.0) {
            break; /* the next round would start from the same phase */
        }
        e = rms_error_db(g, r, s, gain_db, fittings, lo, hi, &c);
        if (e >= 0.0 && (best < 0.0 || e < best)) {
            best = e;
            *out = c;
        }
        for (i = 0; i < g->n; i++) {
            oad_c a = change_at(g, &rm, &sm, &c, i);
            ph[i] = atan2(a.im, a.re);
        }
    }
    return best;
}

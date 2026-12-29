/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Feedback loop analysis (margins, Nyquist winding) and the predicted change at the error mic. */
#include <math.h>
#include <string.h>

#include "oad.h"

#define PI 3.14159265358979323846

void oad_loop_gain(const oad_grid_t *g, const oad_frd_t *s, const oad_cascade_t *fb, double fb_gain,
                   oad_frd_t *l)
{
    uint32_t i;
    memset(l, 0, sizeof *l);
    l->n = g->n;
    for (i = 0; i < g->n; i++) {
        oad_c c = oad_cascade_at(fb, g->f[i], g->rate_hz), v = oad_cmul(s->h[i], c);
        l->h[i].re = -v.re * fb_gain;
        l->h[i].im = -v.im * fb_gain;
        l->coh[i] = s->coh[i];
    }
}

void oad_margins(const oad_grid_t *g, const oad_frd_t *l, oad_margins_t *m)
{
    double wind = 0.0, prev_ang = 0.0;
    uint32_t i;
    m->phase_margin_deg = 180.0;
    m->gain_margin_db = 99.0;
    m->peak_sens_db = -99.0;
    for (i = 0; i < g->n; i++) {
        oad_c a = l->h[i], one = {1.0 + l->h[i].re, l->h[i].im};
        double sens = -oad_db(one), ang = atan2(one.im, one.re);
        if (sens > m->peak_sens_db) {
            m->peak_sens_db = sens;
        }
        if (i > 0u) {
            oad_c b = l->h[i - 1u];
            double ma = oad_cabs(a), mb = oad_cabs(b), d = ang - prev_ang;
            while (d > PI) {
                d -= 2.0 * PI;
            }
            while (d < -PI) {
                d += 2.0 * PI;
            }
            wind += d;
            if ((ma - 1.0) * (mb - 1.0) <= 0.0 && ma != mb) { /* gain crossover */
                double t = (1.0 - mb) / (ma - mb);
                oad_c c = {b.re + t * (a.re - b.re), b.im + t * (a.im - b.im)};
                double pm = 180.0 - fabs(atan2(c.im, c.re)) * 180.0 / PI;
                if (pm < m->phase_margin_deg) {
                    m->phase_margin_deg = pm;
                }
            }
            if (a.im * b.im <= 0.0 && a.im != b.im) { /* crossing the real axis */
                double t = b.im / (b.im - a.im), re = b.re + t * (a.re - b.re);
                if (re < 0.0) {
                    double gm = -20.0 * log10(-re > 1e-15 ? -re : 1e-15);
                    if (gm < m->gain_margin_db) {
                        m->gain_margin_db = gm;
                    }
                }
            }
        }
        prev_ang = ang;
    }
    /* winding of 1 + L over -fs/2..fs/2 is twice that over the grid (real system); the open loop is
     * stable (fitted sections and a measured path), so any net winding means closed-loop instability */
    m->stable = fabs(2.0 * wind) < PI && m->phase_margin_deg > 0.0 && m->gain_margin_db > 0.0;
}

void oad_predict(const oad_grid_t *g, const oad_frd_t *r, const oad_frd_t *s, const oad_cascade_t *ff,
                 double ff_gain, const oad_cascade_t *fb, double fb_gain, double *db_out)
{
    uint32_t i;
    for (i = 0; i < g->n; i++) {
        oad_c num = {1.0, 0.0}, den = {1.0, 0.0};
        if (ff != NULL) {
            oad_c c = oad_cascade_at(ff, g->f[i], g->rate_hz);
            oad_c t = oad_cdiv(oad_cmul(s->h[i], c), r->h[i]);
            num.re += t.re * ff_gain;
            num.im += t.im * ff_gain;
        }
        if (fb != NULL) {
            oad_c c = oad_cascade_at(fb, g->f[i], g->rate_hz), v = oad_cmul(s->h[i], c);
            den.re -= v.re * fb_gain;
            den.im -= v.im * fb_gain;
        }
        db_out[i] = oad_db(oad_cdiv(num, den));
    }
}

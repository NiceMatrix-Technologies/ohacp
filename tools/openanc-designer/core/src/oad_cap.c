/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Fit with a limit on the gain outside the band. The bass leaks out of a worn earphone, so an
 * unlimited filter compensates it with 40 dB and more at a few hertz: footsteps and wind would drive
 * the speaker into its limit and the engine's protection would switch ANC off.
 */
#include <math.h>

#include "oad.h"
#include "oad_priv.h"

#define POINTS  1000u
#define GOOD_DB 0.3 /* close enough to what o->most allows */

double oad_band_peak(const oad_grid_t *g, const oad_frd_t *h, double lo, double hi)
{
    double peak = 0.0;
    uint32_t i;
    for (i = 0; i < g->n; i++) {
        double m = oad_cabs(h->h[i]);
        if (g->f[i] >= lo && g->f[i] <= hi && m > peak) {
            peak = m;
        }
    }
    return peak;
}

double oad_outside_gain_db(const oad_grid_t *g, const oad_cascade_t *c, double lo, double hi)
{
    const double from = 0.1, to = 0.4999 * g->rate_hz; /* far below the grid, where nothing is fitted */
    double in = 1e-15, out = 1e-15;
    uint32_t i;
    for (i = 0; i < POINTS; i++) {
        double f = from * pow(to / from, (double)i / (double)(POINTS - 1u));
        double m = oad_cabs(oad_cascade_at(c, f, g->rate_hz));
        if (f >= lo && f <= hi) {
            in = m > in ? m : in;
        } else {
            out = m > out ? m : out;
        }
    }
    return 20.0 * log10(out / in);
}

/* By how much c misses o->most at the worst grid point, dB (0: nowhere). */
static double missed_db(const oad_grid_t *g, const oad_frd_t *target, const oad_fit_opts_t *o, const oad_cascade_t *c)
{
    double worst = 1.0;
    uint32_t i;
    for (i = 0; o->most != NULL && i < g->n; i++) {
        if (o->most[i] > 0.0) {
            oad_c h = oad_cascade_at(c, g->f[i], g->rate_hz), t = target->h[i];
            double m;
            h.re -= t.re;
            h.im -= t.im;
            m = oad_cabs(h) / (o->most[i] * oad_cabs(t) + 1e-300);
            worst = m > worst ? m : worst;
        }
    }
    return 20.0 * log10(worst);
}

double oad_fit_capped(const oad_grid_t *g, const oad_frd_t *target, const oad_fit_opts_t *o, oad_cascade_t *out)
{
    /* harder each time: the fit stops a little above the limit it is given */
    static const struct {
        double weight, aim_db, most_weight;
    } step[] = {{1.0, -1.0, 1.0},   {10.0, -1.0, 3.0},  {30.0, -2.0, 10.0},
                {100.0, -3.0, 10.0}, {100.0, -5.0, 10.0}, {300.0, -8.0, 10.0}};
    static oad_frd_t t;
    oad_fit_opts_t fo;
    oad_cascade_t c;
    double top, best = -1.0, best_err = -1.0;
    uint32_t i;
    if (g == NULL || target == NULL || o == NULL || target->n != g->n) {
        return -1.0;
    }
    fo = *o;
    t = *target;
    top = oad_band_peak(g, target, o->in_lo, o->in_hi) * pow(10.0, (o->outside_db - 1.0) / 20.0);
    for (i = 0; i < g->n; i++) { /* do not ask for what the limit forbids */
        double m = oad_cabs(t.h[i]);
        if ((g->f[i] < o->in_lo || g->f[i] > o->in_hi) && m > top) {
            t.h[i].re *= top / m;
            t.h[i].im *= top / m;
        }
    }
    for (i = 0; i < sizeof step / sizeof step[0]; i++) {
        double err, missed;
        fo.limit_weight = step[i].weight;
        fo.outside_db = o->outside_db + step[i].aim_db;
        fo.most_of = target;
        fo.most_weight = step[i].most_weight;
        err = oad_fit(g, &t, &fo, &c);
        if (err < 0.0) {
            return err;
        }
        if (oad_outside_gain_db(g, &c, o->in_lo, o->in_hi) > o->outside_db) { /* checked, not assumed */
            continue;
        }
        missed = missed_db(g, target, o, &c);
        if (best < 0.0 || missed < best) {
            best = missed;
            best_err = err;
            *out = c;
        }
        if (missed <= GOOD_DB) {
            break;
        }
    }
    return best_err;
}

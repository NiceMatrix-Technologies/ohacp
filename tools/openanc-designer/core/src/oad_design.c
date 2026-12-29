/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Design from measured fittings:
 *  - feedforward: fit -R/S (mean paths) in the feedforward band, after the feedback, so that together
 *    they amplify the noise nowhere by more than the goal;
 *  - feedback: fit -BP/S, where BP is a band-pass loop shape (first-order high-pass at fb_lo,
 *    second-order low-pass at fb_hi), then search the largest loop gain whose margins hold on every
 *    fitting (not only the mean);
 *  - music model: fit S, so the feedback path does not cancel the music the speaker plays.
 */
#include <math.h>
#include <string.h>

#include "oad.h"

void oad_mean_path(const oad_frd_t *p, uint32_t n, oad_frd_t *out)
{
    uint32_t i, k;
    memset(out, 0, sizeof *out);
    out->n = p[0].n;
    for (i = 0; i < out->n; i++) {
        double c = 1.0;
        for (k = 0; k < n; k++) {
            out->h[i].re += p[k].h[i].re / (double)n;
            out->h[i].im += p[k].h[i].im / (double)n;
            c = p[k].coh[i] < c ? p[k].coh[i] : c;
        }
        out->coh[i] = c;
    }
}

static oad_c loop_shape(double f, double lo, double hi)
{
    oad_c hp = {0.0, f / lo}, one = {1.0, 0.0}, lp;
    double x = f / hi;
    hp = oad_cdiv(hp, (oad_c){1.0, f / lo});
    lp = oad_cdiv(one, (oad_c){1.0 - x * x, x / 0.7071});
    return oad_cmul(hp, lp);
}

static void scale_cascade(oad_cascade_t *c, double k)
{
    c->s[0].b0 *= k;
    c->s[0].b1 *= k;
    c->s[0].b2 *= k;
}

void oad_worst_margins(const oad_grid_t *g, const oad_frd_t *s, uint32_t n, const oad_cascade_t *fb,
                       double fb_gain, oad_margins_t *w, uint32_t *which)
{
    static oad_frd_t l;
    uint32_t k;
    w->phase_margin_deg = 180.0;
    w->gain_margin_db = 99.0;
    w->peak_sens_db = -99.0;
    w->stable = 1;
    *which = 0;
    for (k = 0; k < n; k++) {
        oad_margins_t m;
        oad_loop_gain(g, &s[k], fb, fb_gain, &l);
        oad_margins(g, &l, &m);
        if (m.phase_margin_deg < w->phase_margin_deg) {
            w->phase_margin_deg = m.phase_margin_deg;
            *which = k;
        }
        w->gain_margin_db = m.gain_margin_db < w->gain_margin_db ? m.gain_margin_db : w->gain_margin_db;
        w->peak_sens_db = m.peak_sens_db > w->peak_sens_db ? m.peak_sens_db : w->peak_sens_db;
        w->stable = w->stable && m.stable;
    }
}

/* Where the feedback amplifies (above its band), the feedforward filter makes up for it: see allowed(). Alone,
 * the feedback has to keep to the goal itself. */
static int margins_ok(const oad_margins_t *m, const oad_design_opts_t *o)
{
    return m->stable && m->phase_margin_deg >= o->pm_min_deg && m->gain_margin_db >= o->gm_min_db &&
           (o->ff_sections > 0u || m->peak_sens_db <= (o->boost_db > 1.0 ? o->boost_db : 1.0));
}

/* What the feedforward filter may do to the noise at each frequency, so that with the feedback fb (NULL: none)
 * it does not get louder than o->boost_db. The mean path stands for the fittings: 1 dB is left for them, and
 * tighten() takes away more where that is not enough. */
#define MAKE_UP_DB (-3.0) /* more than this is not asked of the feedforward filter outside its band */
static void allowed(const oad_grid_t *g, const oad_frd_t *rm, const oad_frd_t *sm, const oad_cascade_t *fb,
                    const oad_design_opts_t *o, double most[OAD_MAX_BINS])
{
    uint32_t i;
    if (fb != NULL) {
        oad_predict(g, rm, sm, NULL, 0.0, fb, 1.0, most);
    }
    for (i = 0; i < g->n; i++) {
        double db = o->boost_db - 1.0 - (fb != NULL ? most[i] : 0.0);
        most[i] = g->f[i] >= 40.0 && g->f[i] <= 10000.0 ? pow(10.0, (db > MAKE_UP_DB ? db : MAKE_UP_DB) / 20.0) : 0.0;
    }
}

/* Fits the feedback shape and scales it to the largest gain that keeps the margins. */
static int design_fb(const oad_grid_t *g, const oad_frd_t *sm, const oad_frd_t *s, uint32_t n,
                     const oad_design_opts_t *o, oad_design_t *d)
{
    static oad_frd_t t;
    oad_fit_opts_t fo = {0};
    oad_cascade_t unit;
    double lo = 0.0, hi, peak = 0.0;
    uint32_t i, it, which;
    memset(&t, 0, sizeof t);
    t.n = g->n;
    for (i = 0; i < g->n; i++) {
        oad_c v = oad_cdiv(loop_shape(g->f[i], o->fb_lo, o->fb_hi), sm->h[i]);
        t.h[i].re = -v.re;
        t.h[i].im = -v.im;
        t.coh[i] = sm->coh[i];
    }
    fo.sections = o->fb_sections;
    fo.f_lo = o->fb_lo / 4.0;
    fo.f_hi = o->fb_hi * 4.0 < 0.45 * g->rate_hz ? o->fb_hi * 4.0 : 0.45 * g->rate_hz;
    fo.out_weight = 0.3;
    fo.in_lo = o->fb_lo;
    fo.in_hi = o->fb_hi;
    fo.outside_db = o->outside_db;
    d->fb_fit_err = oad_fit_capped(g, &t, &fo, &unit);
    if (d->fb_fit_err < 0.0) {
        return -1;
    }
    for (i = 0; i < g->n; i++) { /* in-band loop gain of the unit design on the mean path */
        double m = oad_cabs(oad_cmul(sm->h[i], oad_cascade_at(&unit, g->f[i], g->rate_hz)));
        if (g->f[i] >= o->fb_lo && g->f[i] <= o->fb_hi && m > peak) {
            peak = m;
        }
    }
    if (!(peak > 0.0)) {
        return -1;
    }
    hi = pow(10.0, o->fb_peak_db / 20.0) / peak;
    for (it = 0; it < 40u; it++) { /* bisection on the gain: margins shrink as the gain grows */
        double mid = it == 0u ? hi : 0.5 * (lo + hi);
        oad_cascade_t c = unit;
        oad_margins_t m;
        scale_cascade(&c, mid);
        oad_worst_margins(g, s, n, &c, 1.0, &m, &which);
        if (margins_ok(&m, o)) {
            lo = mid;
            if (it == 0u) {
                break; /* the largest gain asked for already keeps the margins */
            }
        } else {
            hi = mid;
        }
    }
    if (!(lo > 0.0)) {
        memset(&d->fb, 0, sizeof d->fb);
        return -1;
    }
    d->fb = unit;
    scale_cascade(&d->fb, lo);
    oad_worst_margins(g, s, n, &d->fb, 1.0, &d->worst, &d->worst_fitting);
    d->fb_loop_peak_db = 20.0 * log10(peak * lo);
    return 0;
}

/* Allows less at the frequencies where a fitting gets louder than the goal. Returns by how much the worst one
 * does, dB; *change = mean change of all fittings from 100 Hz to 1 kHz. */
static double tighten(const oad_grid_t *g, const oad_frd_t *r, const oad_frd_t *s, uint32_t n,
                      const oad_design_opts_t *o, const oad_cascade_t *ff, const oad_cascade_t *fb,
                      double most[OAD_MAX_BINS], double *change)
{
    double worst = 0.0, db[OAD_MAX_BINS], over[OAD_MAX_BINS] = {0};
    uint32_t i, k;
    *change = 0.0;
    for (k = 0; k < n; k++) {
        oad_band_stats_t b;
        oad_predict(g, &r[k], &s[k], ff, 1.0, fb, 1.0, db);
        oad_band_stats(g, db, 100.0, 1000.0, &b);
        *change += b.mean_db / (double)n;
        for (i = 0; i < g->n; i++) {
            over[i] = most[i] > 0.0 && db[i] - o->boost_db > over[i] ? db[i] - o->boost_db : over[i];
        }
    }
    for (i = 0; i < g->n; i++) {
        worst = over[i] > worst ? over[i] : worst;
        most[i] *= pow(10.0, -over[i] / 20.0);
    }
    return worst;
}

/* The feedforward filter; a second time with tighter limits when a fitting misses the goal. The better of the
 * two: one dB of missing the goal counts as much as 2 dB of reduction. */
static int design_ff(const oad_grid_t *g, const oad_frd_t *r, const oad_frd_t *s, uint32_t n, const oad_frd_t *rm,
                     const oad_frd_t *sm, const oad_design_opts_t *o, oad_design_t *d)
{
    static oad_frd_t t;
    static double most[OAD_MAX_BINS];
    const oad_cascade_t *fb = d->fb.n > 0u ? &d->fb : NULL;
    oad_fit_opts_t fo = {0};
    double best = 0.0;
    uint32_t i, round;
    int rc = -1;
    memset(&t, 0, sizeof t);
    t.n = g->n;
    for (i = 0; i < g->n; i++) {
        oad_c v = oad_cdiv(rm->h[i], sm->h[i]);
        t.h[i].re = -v.re;
        t.h[i].im = -v.im;
        t.coh[i] = rm->coh[i] < sm->coh[i] ? rm->coh[i] : sm->coh[i];
    }
    fo.sections = o->ff_sections;
    fo.f_lo = o->ff_lo;
    fo.f_hi = o->ff_hi;
    fo.out_weight = 0.05;
    fo.in_lo = o->ff_lo;
    fo.in_hi = o->ff_hi;
    fo.outside_db = o->outside_db;
    fo.most = most;
    allowed(g, rm, sm, fb, o, most);
    for (round = 0; round < 2u; round++) {
        oad_cascade_t c;
        double over, change, err = oad_fit_capped(g, &t, &fo, &c);
        if (err < 0.0) {
            break;
        }
        over = tighten(g, r, s, n, o, &c, fb, most, &change);
        if (rc != 0 || 2.0 * over + change < best) {
            best = 2.0 * over + change;
            rc = 0;
            d->ff = c;
            d->ff_fit_err = err;
        }
        if (over <= 0.3) {
            break;
        }
    }
    return rc;
}

int oad_design(const oad_grid_t *g, const oad_frd_t *r, const oad_frd_t *s, uint32_t fittings,
               const oad_design_opts_t *o, oad_design_t *out)
{
    static oad_frd_t rm, sm;
    oad_fit_opts_t fo = {0};
    uint32_t k;
    int rc = 0;
    if (g == NULL || r == NULL || s == NULL || o == NULL || out == NULL || fittings < 1u ||
        fittings > OAD_MAX_FITTINGS || o->ff_sections > OAD_MAX_SECTIONS || o->fb_sections > OAD_MAX_SECTIONS ||
        o->mus_sections > OAD_MAX_SECTIONS || (o->ff_sections == 0u && o->fb_sections == 0u)) {
        return -1;
    }
    memset(out, 0, sizeof *out);
    out->fittings = fittings;
    out->worst.phase_margin_deg = 180.0;
    out->worst.gain_margin_db = 99.0;
    out->worst.stable = 1;
    oad_mean_path(r, fittings, &rm);
    oad_mean_path(s, fittings, &sm);
    if (o->fb_sections > 0u) {
        rc = design_fb(g, &sm, s, fittings, o, out);
        if (rc == 0 && o->mus_sections > 0u) {
            fo.sections = o->mus_sections;
            fo.f_lo = o->fb_lo / 2.0;
            fo.f_hi = o->fb_hi * 2.0 < 0.45 * g->rate_hz ? o->fb_hi * 2.0 : 0.45 * g->rate_hz;
            fo.out_weight = 0.05; /* a model of the speaker path: no limits */
            out->mus_fit_err = oad_fit(g, &sm, &fo, &out->mus);
        }
    }
    if (o->ff_sections > 0u && design_ff(g, r, s, fittings, &rm, &sm, o, out) != 0) {
        return -1;
    }
    for (k = 0; k < fittings; k++) {
        oad_predict(g, &r[k], &s[k], o->ff_sections > 0u ? &out->ff : NULL, 1.0,
                    (o->fb_sections > 0u && rc == 0) ? &out->fb : NULL, 1.0, out->pred_db[k]);
    }
    return rc;
}

/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Parameters of the fit. Each section is a conjugate zero pair and a conjugate pole pair in polar
 * form. Pole radius = exp(-(sigma_min + exp(rho))): every candidate is stable by construction and no
 * pole is sharper than about f_lo / 10 in bandwidth (a pole on the unit circle would be an integrator
 * in the engine). Zero radius = 2 sigmoid(p) in (0, 2): zeros may leave the unit circle (non-minimum
 * phase is fine for a filter) but stay within Q2.29 reach. Angles use a logistic map (close to log
 * frequency at low frequencies). The overall real gain is solved in closed form at every step
 * (variable projection).
 */
#include <math.h>
#include <string.h>

#include "oad_priv.h"
#include "oad_prob.h"

#define PI 3.14159265358979323846

static double sig(double v)
{
    return 1.0 / (1.0 + exp(-v));
}

double oad_logit(double p)
{
    return log(p / (1.0 - p));
}

/* p[4i..4i+3]: zero radius logit, zero angle logit, pole damping log, pole angle logit. */
static void section_of(const double *p, double sigma_min, oad_biquad_t *s)
{
    double rz = 2.0 * sig(p[0]), tz = PI * sig(p[1]);
    double rp = exp(-(sigma_min + exp(p[2]))), tp = PI * sig(p[3]);
    s->b0 = 1.0;
    s->b1 = -2.0 * rz * cos(tz);
    s->b2 = rz * rz;
    s->a1 = -2.0 * rp * cos(tp);
    s->a2 = rp * rp;
}

void oad_prob_cascade(const oad_prob_t *pr, const double *p, oad_cascade_t *c)
{
    uint32_t i;
    memset(c, 0, sizeof *c);
    c->n = pr->sections;
    for (i = 0; i < pr->sections; i++) {
        section_of(p + NP * i, pr->sigma_min, &c->s[i]);
    }
}

void oad_prob_add_frequency(oad_prob_t *pr, uint32_t i, double f_hz)
{
    double w = 2.0 * PI * f_hz / pr->g->rate_hz;
    pr->z1[i].re = cos(w);
    pr->z1[i].im = -sin(w);
    pr->z2[i].re = cos(2.0 * w);
    pr->z2[i].im = -sin(2.0 * w);
}

/* h[] *= response of the section with parameters p[0..3], at every frequency. */
static void times_section(const oad_prob_t *pr, const double *p, oad_c *h)
{
    oad_biquad_t s;
    uint32_t i, n = pr->g->n + pr->nlim;
    section_of(p, pr->sigma_min, &s);
    for (i = 0; i < n; i++) {
        oad_c num, den;
        num.re = s.b0 + s.b1 * pr->z1[i].re + s.b2 * pr->z2[i].re;
        num.im = s.b1 * pr->z1[i].im + s.b2 * pr->z2[i].im;
        den.re = 1.0 + s.a1 * pr->z1[i].re + s.a2 * pr->z2[i].re;
        den.im = s.a1 * pr->z1[i].im + s.a2 * pr->z2[i].im;
        h[i] = oad_cmul(h[i], oad_cdiv(num, den));
    }
}

/* Response without section `skip` (none: pr->sections). */
static void response(const oad_prob_t *pr, const double *p, uint32_t skip, oad_c *h)
{
    uint32_t i;
    for (i = 0; i < pr->g->n + pr->nlim; i++) {
        h[i].re = 1.0;
        h[i].im = 0.0;
    }
    for (i = 0; i < pr->sections; i++) {
        if (i != skip) {
            times_section(pr, p + NP * i, h);
        }
    }
}

/* Residuals of the response hs with the best real gain, which is returned. */
static double weigh(const oad_prob_t *pr, const oad_c *hs, double *r)
{
    double num = 0.0, den = 0.0, k;
    uint32_t i, n = pr->g->n;
    for (i = 0; i < n; i++) {
        double w2 = pr->w[i] * pr->w[i];
        num += w2 * (hs[i].re * pr->t->h[i].re + hs[i].im * pr->t->h[i].im);
        den += w2 * (hs[i].re * hs[i].re + hs[i].im * hs[i].im);
    }
    k = den > 1e-300 ? num / den : 0.0;
    for (i = 0; i < n; i++) {
        r[2u * i] = pr->w[i] * (k * hs[i].re - pr->t->h[i].re);
        r[2u * i + 1u] = pr->w[i] * (k * hs[i].im - pr->t->h[i].im);
    }
    for (i = 0; i < pr->nlim; i++) { /* one-sided: only what exceeds the limit counts */
        double over = log(fabs(k) * oad_cabs(hs[n + i]) / pr->lim + 1e-300);
        r[2u * n + i] = over > 0.0 ? pr->wlim * over : 0.0;
    }
    for (i = 0; pr->most != NULL && i < n; i++) {
        double over = 0.0;
        if (pr->most[i] > 0.0) {
            oad_c t = pr->most_of->h[i];
            double re = k * hs[i].re - t.re, im = k * hs[i].im - t.im, m2 = pr->most[i] * pr->most[i];
            over = 0.5 * log((re * re + im * im) / (m2 * (t.re * t.re + t.im * t.im) + 1e-300) + 1e-300);
        }
        r[2u * n + pr->nlim + i] = over > 0.0 ? pr->wmost * over : 0.0;
    }
    return k;
}

double oad_prob_residuals(const oad_prob_t *pr, const double *p, double *r)
{
    static oad_c hs[MAXF];
    response(pr, p, pr->sections, hs);
    return weigh(pr, hs, r);
}

/* A parameter changes only its own section. */
void oad_prob_jacobian(const oad_prob_t *pr, const double *p, const double *r, double (*jac)[MAXR])
{
    static oad_c rest[MAXF], hs[MAXF];
    static double rt[MAXR];
    uint32_t n = pr->g->n + pr->nlim, nr = oad_prob_count(pr), s, q, i;
    for (s = 0; s < pr->sections; s++) {
        response(pr, p, s, rest);
        for (q = 0; q < NP; q++) {
            double one[NP], h = 1e-6 * (fabs(p[NP * s + q]) + 1.0);
            memcpy(one, p + NP * s, sizeof one);
            one[q] += h;
            memcpy(hs, rest, n * sizeof hs[0]);
            times_section(pr, one, hs);
            (void)weigh(pr, hs, rt);
            for (i = 0; i < nr; i++) {
                jac[NP * s + q][i] = (rt[i] - r[i]) / h;
            }
        }
    }
}

void oad_prob_set_limit(oad_prob_t *pr, const oad_fit_opts_t *o)
{
    uint32_t i;
    pr->lim = oad_band_peak(pr->g, pr->t, o->in_lo, o->in_hi) * pow(10.0, o->outside_db / 20.0);
    pr->wlim = o->limit_weight;
    for (i = 0; i < NLIM && pr->lim > 0.0; i++) {
        double f = 0.1 * pow(4.99 * pr->g->rate_hz, (double)i / (double)(NLIM - 1u));
        if (f < o->in_lo || f > o->in_hi) {
            oad_prob_add_frequency(pr, pr->g->n + pr->nlim++, f);
        }
    }
}

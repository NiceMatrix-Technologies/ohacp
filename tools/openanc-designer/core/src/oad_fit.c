/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Fits a biquad cascade to a complex target response (parameters: oad_prob.c). Sections are added one
 * at a time at the worst-fitting frequency, then all parameters are refined by Levenberg-Marquardt on
 * the weighted relative complex error.
 */
#include <math.h>
#include <string.h>

#include "oad.h"
#include "oad_priv.h"
#include "oad_prob.h"

#define PI 3.14159265358979323846
#define SEEDS 6u                   /* seed frequencies tried per added section */

static double sumsq(const double *r, uint32_t n)
{
    double s = 0.0;
    uint32_t i;
    for (i = 0; i < n; i++) {
        s += r[i] * r[i];
    }
    return s;
}

static void lm(const oad_prob_t *pr, double *p, uint32_t iters)
{
    static double r[MAXR], rt[MAXR], jac[MAXP][MAXR];
    double jtj[MAXP * MAXP], jtr[MAXP], a[MAXP * MAXP], b[MAXP], pt[MAXP], lambda = 1e-3, cost;
    uint32_t np = NP * pr->sections, nr = oad_prob_count(pr), it, i, j, q;
    (void)oad_prob_residuals(pr, p, r);
    cost = sumsq(r, nr);
    for (it = 0; it < iters; it++) {
        oad_prob_jacobian(pr, p, r, jac);
        for (j = 0; j < np; j++) {
            for (q = 0; q <= j; q++) {
                double s = 0.0;
                for (i = 0; i < nr; i++) {
                    s += jac[j][i] * jac[q][i];
                }
                jtj[j * np + q] = s;
                jtj[q * np + j] = s;
            }
            jtr[j] = 0.0;
            for (i = 0; i < nr; i++) {
                jtr[j] -= jac[j][i] * r[i];
            }
        }
        for (;;) { /* more damping until the step helps */
            double c2 = -1.0;
            memcpy(a, jtj, np * np * sizeof *a);
            memcpy(b, jtr, np * sizeof *b);
            for (j = 0; j < np; j++) {
                a[j * np + j] = a[j * np + j] * (1.0 + lambda) + 1e-12;
            }
            if (oad_cholesky_solve(a, b, np) == 0) {
                for (j = 0; j < np; j++) {
                    pt[j] = p[j] + b[j];
                }
                (void)oad_prob_residuals(pr, pt, rt);
                c2 = sumsq(rt, nr);
            }
            if (c2 >= 0.0 && c2 < cost) {
                double gained = cost - c2;
                memcpy(p, pt, np * sizeof *p);
                memcpy(r, rt, nr * sizeof *r);
                lambda = lambda * 0.3 > 1e-9 ? lambda * 0.3 : 1e-9;
                if (gained < 1e-6 * cost) {
                    return;
                }
                cost = c2;
                break;
            }
            lambda *= 10.0;
            if (lambda > 1e12) {
                return;
            }
        }
    }
}

/* A near-identity section at f: zero and pole at the same angle, slightly different damping. */
static void seed(double *p, double f, double rate, double sigma_min)
{
    double th = 2.0 * PI * f / rate;
    double damp = th / 1.4; /* Q about 0.7 */
    p[0] = oad_logit(exp(-damp * 1.2) / 2.0);
    p[1] = oad_logit(th / PI);
    p[2] = log(damp > 2.0 * sigma_min ? damp - sigma_min : sigma_min);
    p[3] = oad_logit(th / PI);
}

double oad_fit(const oad_grid_t *g, const oad_frd_t *target, const oad_fit_opts_t *o, oad_cascade_t *out)
{
    static oad_prob_t pr;
    double p[MAXP], r[MAXR], k = 0.0, err = 0.0, wsum = 0.0;
    uint32_t i, m;
    if (g == NULL || target == NULL || o == NULL || out == NULL || o->sections < 1u ||
        o->sections > OAD_MAX_SECTIONS || target->n != g->n || !(o->f_hi > o->f_lo)) {
        return -1.0;
    }
    memset(&pr, 0, sizeof pr);
    pr.g = g;
    pr.t = target;
    pr.sigma_min = PI * (o->f_lo / 10.0) / g->rate_hz;
    for (i = 0; i < g->n; i++) {
        double mag = oad_cabs(target->h[i]);
        double bw = (g->f[i] >= o->f_lo && g->f[i] <= o->f_hi) ? 1.0 : o->out_weight;
        pr.w[i] = bw * sqrt(target->coh[i]) / (mag > 1e-12 ? mag : 1e-12);
    }
    for (i = 0; i < g->n; i++) {
        oad_prob_add_frequency(&pr, i, g->f[i]);
    }
    if (o->limit_weight > 0.0) {
        oad_prob_set_limit(&pr, o);
    }
    if (o->most != NULL && o->most_weight > 0.0) {
        pr.most = o->most;
        pr.most_of = o->most_of != NULL ? o->most_of : target;
        pr.wmost = o->most_weight;
    }
    memset(p, 0, sizeof p);
    for (m = 1; m <= o->sections; m++) {
        /* candidate seeds for the new section: the worst-fitting frequency and a log-spaced spread;
         * each is refined briefly, the best one is kept */
        double seeds[SEEDS], best = -1.0, bp[MAXP];
        uint32_t s;
        seeds[0] = sqrt(o->f_lo * o->f_hi);
        if (m > 1u) {
            double worst = -1.0;
            pr.sections = m - 1u;
            k = oad_prob_residuals(&pr, p, r);
            for (i = 0; i < g->n; i++) {
                double e = r[2u * i] * r[2u * i] + r[2u * i + 1u] * r[2u * i + 1u];
                if (g->f[i] >= o->f_lo && g->f[i] <= o->f_hi && e > worst) {
                    worst = e;
                    seeds[0] = g->f[i];
                }
            }
        }
        for (s = 1; s < SEEDS; s++) {
            seeds[s] = o->f_lo * pow(o->f_hi / o->f_lo, (double)(s - 1u) / (double)(SEEDS - 2u));
        }
        pr.sections = m;
        for (s = 0; s < SEEDS; s++) {
            double c;
            memcpy(bp, p, sizeof bp);
            seed(bp + NP * (m - 1u), seeds[s], g->rate_hz, pr.sigma_min);
            lm(&pr, bp, 40u);
            (void)oad_prob_residuals(&pr, bp, r);
            c = sumsq(r, oad_prob_count(&pr));
            if (best < 0.0 || c < best) {
                best = c;
                memcpy(p + NP * (m - 1u), bp + NP * (m - 1u), NP * sizeof *p);
                memcpy(p, bp, NP * (m - 1u) * sizeof *p);
            }
        }
        lm(&pr, p, 300u);
    }
    k = oad_prob_residuals(&pr, p, r);
    oad_prob_cascade(&pr, p, out);
    out->s[0].b0 *= k;
    out->s[0].b1 *= k;
    out->s[0].b2 *= k;
    for (i = 0; i < g->n; i++) {
        if (g->f[i] >= o->f_lo && g->f[i] <= o->f_hi) {
            /* r = w * (k H - T) with w = sqrt(coh) / |T| in the band: back to |kH - T| / |T| */
            double mag = oad_cabs(target->h[i]) > 1e-12 ? oad_cabs(target->h[i]) : 1e-12;
            double w = pr.w[i] * mag;
            if (w > 1e-6) {
                err += (r[2u * i] * r[2u * i] + r[2u * i + 1u] * r[2u * i + 1u]) / (w * w);
                wsum += 1.0;
            }
        }
    }
    return wsum > 0.0 ? sqrt(err / wsum) : 0.0;
}

/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* The fitting problem: parameters -> weighted residuals and their derivatives. Internal (oad_prob.c,
 * oad_fit.c). */
#ifndef OAD_PROB_H
#define OAD_PROB_H

#include "oad.h"

#define NP 4u                      /* parameters per section */
#define MAXP (NP * OAD_MAX_SECTIONS)
#define NLIM 96u                   /* frequencies where the gain outside the band is limited */
#define MAXR (3u * OAD_MAX_BINS + NLIM)
#define MAXF (OAD_MAX_BINS + NLIM) /* all frequencies: the grid, then the limit points */

typedef struct {
    double sigma_min; /* smallest pole damping */
    const oad_grid_t *g;
    const oad_frd_t *t;
    double w[OAD_MAX_BINS]; /* weight / |target| */
    uint32_t sections;
    uint32_t nlim;
    double lim, wlim; /* limit of |k H| at the limit points, and its weight */
    const double *most; /* limit of |k H - T| / |T| per grid point (0: none), NULL: no such residuals */
    const oad_frd_t *most_of; /* its T */
    double wmost;
    oad_c z1[MAXF], z2[MAXF]; /* z^-1 and z^-2 at every frequency */
} oad_prob_t;

/* Two residuals per grid point, one per limit point, and one more per grid point with `most`. */
static inline uint32_t oad_prob_count(const oad_prob_t *pr)
{
    return (pr->most != NULL ? 3u : 2u) * pr->g->n + pr->nlim;
}

double oad_logit(double p);
/* The cascade with the parameters p, overall gain 1. */
void oad_prob_cascade(const oad_prob_t *pr, const double *p, oad_cascade_t *c);
void oad_prob_add_frequency(oad_prob_t *pr, uint32_t i, double f_hz);
/* Limit points from 0.1 Hz to the Nyquist frequency, outside the band of o. The grid ends far above
 * 0.1 Hz; without them the fit hides its error there with an unbounded gain. */
void oad_prob_set_limit(oad_prob_t *pr, const oad_fit_opts_t *o);
/* Residuals r[] at p with the best real gain, which is returned. */
double oad_prob_residuals(const oad_prob_t *pr, const double *p, double *r);
/* Forward differences; r = residuals at p. */
void oad_prob_jacobian(const oad_prob_t *pr, const double *p, const double *r, double (*jac)[MAXR]);

#endif /* OAD_PROB_H */

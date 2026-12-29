/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Biquad cascades in double precision: response and stability. */
#include <math.h>
#include <string.h>

#include "oad.h"

#define PI 3.14159265358979323846

oad_c oad_cascade_at(const oad_cascade_t *c, double f_hz, double rate_hz)
{
    double w = 2.0 * PI * f_hz / rate_hz;
    oad_c z1, z2, r = {1.0, 0.0};
    uint32_t i;
    z1.re = cos(w);
    z1.im = -sin(w);
    z2.re = cos(2.0 * w);
    z2.im = -sin(2.0 * w);
    for (i = 0; i < c->n && i < OAD_MAX_SECTIONS; i++) {
        const oad_biquad_t *s = &c->s[i];
        oad_c num, den;
        num.re = s->b0 + s->b1 * z1.re + s->b2 * z2.re;
        num.im = s->b1 * z1.im + s->b2 * z2.im;
        den.re = 1.0 + s->a1 * z1.re + s->a2 * z2.re;
        den.im = s->a1 * z1.im + s->a2 * z2.im;
        r = oad_cmul(r, oad_cdiv(num, den));
    }
    return r;
}

void oad_cascade_frd(const oad_cascade_t *c, const oad_grid_t *g, oad_frd_t *out)
{
    uint32_t i;
    memset(out, 0, sizeof *out);
    out->n = g->n;
    for (i = 0; i < g->n; i++) {
        out->h[i] = oad_cascade_at(c, g->f[i], g->rate_hz);
        out->coh[i] = 1.0;
    }
}

int oad_cascade_stable(const oad_cascade_t *c)
{
    uint32_t i;
    for (i = 0; i < c->n && i < OAD_MAX_SECTIONS; i++) {
        double a1 = c->s[i].a1, a2 = c->s[i].a2;
        if (!(fabs(a2) < 1.0 && fabs(a1) < 1.0 + a2)) {
            return 0;
        }
    }
    return 1;
}

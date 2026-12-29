/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Synthetic earphone paths for the Designer tests (plant.h). */
#include <math.h>
#include <string.h>

#include "plant.h"

#define PI 3.14159265358979323846

/* RBJ cookbook biquads, normalized to a0 = 1. */
static oad_biquad_t norm(double b0, double b1, double b2, double a0, double a1, double a2)
{
    oad_biquad_t s;
    s.b0 = b0 / a0;
    s.b1 = b1 / a0;
    s.b2 = b2 / a0;
    s.a1 = a1 / a0;
    s.a2 = a2 / a0;
    return s;
}

oad_biquad_t plant_lp(double f, double q)
{
    double w = 2.0 * PI * f / PLANT_RATE, al = sin(w) / (2.0 * q), c = cos(w);
    return norm((1.0 - c) / 2.0, 1.0 - c, (1.0 - c) / 2.0, 1.0 + al, -2.0 * c, 1.0 - al);
}

oad_biquad_t plant_hp(double f, double q)
{
    double w = 2.0 * PI * f / PLANT_RATE, al = sin(w) / (2.0 * q), c = cos(w);
    return norm((1.0 + c) / 2.0, -(1.0 + c), (1.0 + c) / 2.0, 1.0 + al, -2.0 * c, 1.0 - al);
}

oad_biquad_t plant_peak(double f, double q, double db)
{
    double w = 2.0 * PI * f / PLANT_RATE, al = sin(w) / (2.0 * q), c = cos(w), a = pow(10.0, db / 40.0);
    return norm(1.0 + al * a, -2.0 * c, 1.0 - al * a, 1.0 + al / a, -2.0 * c, 1.0 - al / a);
}

void plant_frd(const path_t *p, const oad_grid_t *g, oad_frd_t *out)
{
    uint32_t i;
    memset(out, 0, sizeof *out);
    out->n = g->n;
    for (i = 0; i < g->n; i++) {
        double w = 2.0 * PI * g->f[i] / g->rate_hz * (double)p->delay;
        oad_c d = {cos(w), -sin(w)};
        out->h[i] = oad_cmul(d, oad_cascade_at(&p->c, g->f[i], g->rate_hz));
        out->coh[i] = 1.0;
    }
}

double plant_step(const path_t *p, path_state_t *st, double in)
{
    double v;
    uint32_t i;
    st->x[st->pos] = in;
    v = st->x[(st->pos + 64u - p->delay) % 64u];
    st->pos = (st->pos + 1u) % 64u;
    for (i = 0; i < p->c.n; i++) {
        const oad_biquad_t *b = &p->c.s[i];
        double *s = st->s[i];
        double y = b->b0 * v + b->b1 * s[0] + b->b2 * s[1] - b->a1 * s[2] - b->a2 * s[3];
        s[1] = s[0];
        s[0] = v;
        s[3] = s[2];
        s[2] = y;
        v = y;
    }
    return v;
}

void plant_fitting(uint32_t k, path_t *pref, path_t *perr, path_t *s)
{
    static const double leak_hz[PLANT_FITTINGS] = {60.0, 80.0, 130.0, 260.0, 70.0};
    static const double gain[PLANT_FITTINGS] = {0.8, 0.75, 0.7, 0.6, 0.78};
    memset(pref, 0, sizeof *pref);
    memset(perr, 0, sizeof *perr);
    memset(s, 0, sizeof *s);
    /* outside noise: reference mic 1 sample, error mic 6 samples later through passive isolation */
    pref->delay = 1u;
    pref->c.n = 1u;
    pref->c.s[0] = plant_lp(12000.0, 0.7071);
    perr->delay = 7u;
    perr->c.n = 2u;
    perr->c.s[0] = plant_lp(1500.0, 0.6);
    perr->c.s[0].b0 *= 0.5;
    perr->c.s[0].b1 *= 0.5;
    perr->c.s[0].b2 *= 0.5;
    perr->c.s[1] = plant_peak(400.0, 1.0, 3.0);
    /* speaker to error mic: 2 samples, bass lost through the leak, driver resonance */
    s->delay = 2u;
    s->c.n = 3u;
    s->c.s[0] = plant_hp(leak_hz[k % PLANT_FITTINGS], 0.7071);
    s->c.s[1] = plant_peak(3000.0, 2.0, 6.0);
    s->c.s[2] = plant_lp(9000.0, 0.7071);
    s->c.s[2].b0 *= gain[k % PLANT_FITTINGS];
    s->c.s[2].b1 *= gain[k % PLANT_FITTINGS];
    s->c.s[2].b2 *= gain[k % PLANT_FITTINGS];
}

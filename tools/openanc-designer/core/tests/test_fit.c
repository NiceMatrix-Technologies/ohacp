/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Designer core building blocks: transfer function estimate, CSV round trip, fit, quantization. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ohacp_test.h"
#include "plant.h"

static oad_grid_t g;

static double max_db_diff(const oad_frd_t *a, const oad_frd_t *b, double lo, double hi)
{
    double m = 0.0;
    uint32_t i;
    for (i = 0; i < g.n; i++) {
        if (g.f[i] >= lo && g.f[i] <= hi) {
            double d = fabs(oad_db(a->h[i]) - oad_db(b->h[i]));
            m = d > m ? d : m;
        }
    }
    return m;
}

static void test_tf_and_csv(void)
{
    static oad_frd_t est, truth, back;
    path_t pr, pe, s;
    path_state_t st = {{0}, 0, {{0}}};
    size_t n = 48000u * 4u, i;
    double *x = (double *)malloc(n * sizeof *x), *y = (double *)malloc(n * sizeof *y), mincoh = 1.0;
    uint32_t lcg = 7u, k;
    CHECK(x != NULL && y != NULL);
    plant_fitting(1u, &pr, &pe, &s);
    for (i = 0; i < n; i++) {
        lcg = lcg * 1664525u + 1013904223u;
        x[i] = (double)(lcg >> 8) / 8388608.0 - 1.0;
        y[i] = plant_step(&s, &st, x[i]);
    }
    CHECK(oad_tf_estimate(&g, x, y, n, 8192u, &est) == 0);
    plant_frd(&s, &g, &truth);
    CHECK(max_db_diff(&est, &truth, 50.0, 15000.0) < 0.5);
    for (k = 0; k < g.n; k++) {
        if (g.f[k] >= 50.0 && g.f[k] <= 15000.0 && est.coh[k] < mincoh) {
            mincoh = est.coh[k];
        }
    }
    CHECK(mincoh > 0.95);
    CHECK(oad_tf_estimate(&g, x, y, 100u, 8192u, &est) != 0); /* shorter than one segment */
    CHECK(oad_frd_save_csv("oad_test_s.csv", &g, &truth) == 0);
    CHECK(oad_frd_load_csv("oad_test_s.csv", &g, &back) == 0);
    CHECK(max_db_diff(&back, &truth, 20.0, 20000.0) < 1e-6);
    remove("oad_test_s.csv");
    free(x);
    free(y);
}

static void test_fit_known_cascade(void)
{
    static oad_frd_t t, f;
    oad_cascade_t c, fit;
    oad_fit_opts_t o = {3u, 50.0, 8000.0, 0.05, 0.0, 0.0, 0.0, 0.0, NULL, NULL, 0.0};
    double err;
    c.n = 3u;
    c.s[0] = plant_peak(200.0, 1.5, 8.0);
    c.s[1] = plant_lp(3000.0, 0.8);
    c.s[2] = plant_peak(900.0, 3.0, -6.0);
    c.s[0].b0 *= -2.0; /* negative gain: the sign must be found too */
    c.s[0].b1 *= -2.0;
    c.s[0].b2 *= -2.0;
    oad_cascade_frd(&c, &g, &t);
    err = oad_fit(&g, &t, &o, &fit);
    printf("fit of a known 3-section cascade: RMS relative error %.4f\n", err);
    CHECK(err >= 0.0 && err < 0.03);
    CHECK(oad_cascade_stable(&fit));
    oad_cascade_frd(&fit, &g, &f);
    CHECK(max_db_diff(&f, &t, 50.0, 8000.0) < 0.5);
    o.sections = 0u;
    CHECK(oad_fit(&g, &t, &o, &fit) < 0.0);
}

/* The inverse of a leaky speaker path rises without bound towards 0 Hz: the limit must hold where the
 * grid has no points. */
static void test_limit(void)
{
    static oad_frd_t t;
    oad_cascade_t c, fit;
    oad_fit_opts_t o = {4u, 100.0, 1500.0, 0.05, 100.0, 1500.0, 6.0, 0.0, NULL, NULL, 0.0};
    uint32_t i;
    double err;
    memset(&c, 0, sizeof c);
    c.n = 1u;
    c.s[0] = plant_hp(130.0, 0.7071);
    oad_cascade_frd(&c, &g, &t);
    for (i = 0; i < g.n; i++) {
        oad_c one = {1.0, 0.0};
        t.h[i] = oad_cdiv(one, t.h[i]);
    }
    CHECK(oad_fit(&g, &t, &o, &fit) >= 0.0);
    CHECK(oad_outside_gain_db(&g, &fit, 100.0, 1500.0) > 20.0); /* what happens without it */
    err = oad_fit_capped(&g, &t, &o, &fit);
    printf("limited fit: error %.3f, outside gain %.1f dB\n", err, oad_outside_gain_db(&g, &fit, 100.0, 1500.0));
    CHECK(err >= 0.0 && err < 0.25);
    CHECK(oad_outside_gain_db(&g, &fit, 100.0, 1500.0) <= 6.0);
}

static void test_quantize(void)
{
    oad_cascade_t c;
    ohacp_biquad_t q[OAD_MAX_SECTIONS];
    oad_quant_report_t rep;
    uint8_t n = 0;
    c.n = 3u;
    c.s[0] = plant_peak(60.0, 2.0, 12.0); /* sharp, low frequency: poles close to z = 1 */
    c.s[1] = plant_hp(30.0, 0.7071);
    c.s[2] = plant_lp(2000.0, 0.7071);
    c.s[2].b0 *= 6.0; /* needs spreading over the sections to fit Q2.29 */
    c.s[2].b1 *= 6.0;
    c.s[2].b2 *= 6.0;
    CHECK(oad_quantize(&g, &c, q, &n, &rep) == 0);
    printf("quantization: max deviation %.5f dB\n", rep.max_dev_db);
    CHECK(n == 3u && rep.stable && rep.fits_range && rep.max_dev_db < 0.05);
    CHECK(q[2].a2 >= q[0].a2); /* sharpest section last */
    c.s[0].b0 *= 1e6;           /* impossible gain */
    c.s[0].b1 *= 1e6;
    c.s[0].b2 *= 1e6;
    CHECK(oad_quantize(&g, &c, q, &n, &rep) != 0 && !rep.fits_range);
}

int main(void)
{
    CHECK(oad_grid_init(&g, PLANT_RATE, 20.0, 20000.0, 256u) == 0);
    CHECK(oad_grid_init(&g, PLANT_RATE, 20.0, 24000.0, 256u) != 0); /* above 0.49 fs */
    CHECK(oad_grid_init(&g, PLANT_RATE, 20.0, 20000.0, 256u) == 0);
    test_tf_and_csv();
    test_fit_known_cascade();
    test_limit();
    test_quantize();
    return ohacp_test_report("openanc-designer fit");
}

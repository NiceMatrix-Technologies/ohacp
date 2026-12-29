/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Closed loop of the real engine with the synthetic earphone (loop.h). */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "loop.h"
#include "ohacp_test.h"
#include "plant.h"

#define SECONDS 8u
#define SEG     32768u /* 1.5 Hz: the residual has notches a few hertz wide */

/* Runs the closed loop on fitting k with noise and a strong 8 Hz rumble (footsteps, wind); returns the
 * engine status, the error mic signal (ANC on or off) and the noise. */
static uint8_t closed_loop(uint32_t k, const ohacp_anc_params_t *p, double *noise, double *err, size_t n)
{
    path_t pr, pe, ps;
    static path_state_t sr, se, ss;
    static ohacp_anc_t anc;
    double lp = 0.0, y = 0.0;
    uint32_t lcg = 11u;
    size_t t;
    plant_fitting(k, &pr, &pe, &ps);
    ps.delay -= 1u; /* the loop below feeds the previous output: that is one sample of the path */
    memset(&sr, 0, sizeof sr);
    memset(&se, 0, sizeof se);
    memset(&ss, 0, sizeof ss);
    ohacp_anc_init(&anc, (uint32_t)PLANT_RATE);
    ohacp_anc_select(&anc, p);
    for (t = 0; t < n; t++) {
        double w, ref, e;
        lcg = lcg * 1664525u + 1013904223u;
        w = ((double)(lcg >> 8) / 8388608.0 - 1.0) * 2500.0;
        lp = 0.9 * lp + 0.1 * w; /* mostly low-frequency noise */
        noise[t] = lp + 1500.0 * sin(2.0 * 3.14159265358979 * 8.0 * (double)t / PLANT_RATE);
        ref = plant_step(&pr, &sr, noise[t]);
        e = plant_step(&pe, &se, noise[t]) + plant_step(&ps, &ss, y);
        err[t] = e;
        y = ohacp_anc_process(&anc, (int16_t)lrint(ref), (int16_t)lrint(e), 0);
    }
    return ohacp_anc_status(&anc);
}

void loop_check(const oad_grid_t *g, const ohacp_anc_params_t *p, uint32_t k, const double *pred_db,
                const char *what)
{
    size_t n = 48000u * SECONDS, skip = 48000u / 2u;
    double *x = (double *)malloc(n * sizeof *x), *e = (double *)malloc(n * sizeof *e);
    static oad_frd_t on, off;
    double worst = 0.0, meas[OAD_MAX_BINS];
    oad_band_stats_t bp, bm;
    uint32_t i;
    CHECK(x != NULL && e != NULL);
    (void)closed_loop(k, NULL, x, e, n);
    CHECK(oad_tf_estimate(g, x + skip, e + skip, n - skip, SEG, &off) == 0);
    CHECK((closed_loop(k, p, x, e, n) & (OHACP_ANC_ST_UNSTABLE | OHACP_ANC_ST_MIC)) == 0u);
    CHECK(oad_tf_estimate(g, x + skip, e + skip, n - skip, SEG, &on) == 0);
    for (i = 0; i < g->n; i++) {
        meas[i] = oad_db(on.h[i]) - oad_db(off.h[i]);
        if (g->f[i] >= 100.0 && g->f[i] <= 1000.0 && fabs(meas[i] - pred_db[i]) > worst) {
            worst = fabs(meas[i] - pred_db[i]);
        }
    }
    oad_band_stats(g, pred_db, 100.0, 1000.0, &bp);
    oad_band_stats(g, meas, 100.0, 1000.0, &bm);
    printf("%s, fitting %u: predicted %.1f dB, engine %.1f dB (100 Hz-1 kHz mean), worst difference %.2f dB\n",
           what, (unsigned)k, bp.mean_db, bm.mean_db, worst);
    CHECK(worst < 2.0);
    free(x);
    free(e);
}

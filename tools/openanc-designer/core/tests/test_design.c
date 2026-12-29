/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * End to end on the synthetic earphone: design from three fittings, quantize, load the parameters
 * into the real OpenANC engine (dsp/) and run it in closed loop with the simulated paths. The
 * measured change at the error mic must match the Designer's prediction: this ties the tool's sign
 * and loop conventions to the engine. Synthetic paths: mechanics only, not acoustic performance.
 */
#include <stdio.h>
#include <string.h>

#include "ohacp/ohacp_anc.h"
#include "ohacp_test.h"
#include "loop.h"
#include "plant.h"

#define N_FIT 3u

static oad_grid_t g;
static oad_frd_t r[N_FIT], s[N_FIT];
static oad_design_t d;

static double mean(uint32_t k)
{
    oad_band_stats_t b;
    oad_band_stats(&g, d.pred_db[k], 100.0, 1000.0, &b);
    return b.mean_db;
}

static void make_params(ohacp_anc_params_t *p, int with_fb)
{
    oad_quant_report_t rep;
    memset(p, 0, sizeof *p);
    CHECK(oad_quantize(&g, &d.ff, p->ff, &p->nff, &rep) == 0);
    printf("ff quantization: max deviation %.4f dB\n", rep.max_dev_db);
    CHECK(rep.max_dev_db < 0.1);
    if (with_fb) {
        CHECK(oad_quantize(&g, &d.fb, p->fb, &p->nfb, &rep) == 0);
        printf("fb quantization: max deviation %.4f dB\n", rep.max_dev_db);
        CHECK(rep.max_dev_db < 0.1);
    }
    p->ff_gain = 32767;
    p->fb_gain = 32767;
    p->out_limit = 32767;
}

/* Largest predicted amplification on fitting k where it can be heard, dB. */
static double boost(uint32_t k)
{
    double most = 0.0;
    uint32_t i;
    for (i = 0; i < g.n; i++) {
        most = g.f[i] >= 40.0 && g.f[i] <= 10000.0 && d.pred_db[k][i] > most ? d.pred_db[k][i] : most;
    }
    return most;
}

int main(void)
{
    oad_design_opts_t o = {6u, 0u, 0u, 100.0, 1500.0, 80.0, 800.0, 30.0, 6.0, 20.0, 6.0, 3.0};
    ohacp_anc_params_t p;
    uint32_t k;
    CHECK(oad_grid_init(&g, PLANT_RATE, 20.0, 20000.0, 384u) == 0);
    for (k = 0; k < N_FIT; k++) {
        path_t pr, pe, ps;
        static oad_frd_t fr, fe;
        uint32_t i;
        plant_fitting(k, &pr, &pe, &ps);
        plant_frd(&pr, &g, &fr);
        plant_frd(&pe, &g, &fe);
        plant_frd(&ps, &g, &s[k]);
        r[k] = fe;
        for (i = 0; i < g.n; i++) {
            r[k].h[i] = oad_cdiv(fe.h[i], fr.h[i]);
        }
    }

    CHECK(oad_design(&g, r, s, N_FIT, &o, &d) == 0); /* feedforward only */
    printf("ff fit error %.4f; predicted 100 Hz-1 kHz: %.1f / %.1f / %.1f dB\n", d.ff_fit_err,
           mean(0u), mean(1u),
           mean(2u));
    CHECK(mean(1u) < -15.0);
    make_params(&p, 0);
    loop_check(&g, &p, 1u, d.pred_db[1], "feedforward");

    o.fb_sections = 4u;
    CHECK(oad_design(&g, r, s, N_FIT, &o, &d) == 0); /* feedforward + feedback */
    printf("fb: loop peak %.1f dB, worst PM %.1f deg, GM %.1f dB, peak sensitivity %.1f dB (fitting %u)\n",
           d.fb_loop_peak_db, d.worst.phase_margin_deg, d.worst.gain_margin_db, d.worst.peak_sens_db,
           (unsigned)d.worst_fitting);
    CHECK(d.worst.stable && d.worst.phase_margin_deg >= 30.0 && d.worst.gain_margin_db >= 6.0);
    CHECK(d.fb_loop_peak_db > 6.0);
    printf("largest amplification 40 Hz-10 kHz: %.1f / %.1f / %.1f dB\n", boost(0u), boost(1u), boost(2u));
    for (k = 0; k < N_FIT; k++) { /* the feedforward filter makes up for the feedback; one fitting may miss the goal */
        CHECK(boost(k) < o.boost_db + 1.0);
        CHECK(mean(k) < -15.0);
    }
    make_params(&p, 1);
    for (k = 0; k < N_FIT; k++) {
        loop_check(&g, &p, k, d.pred_db[k], "feedforward + feedback");
    }

    o.ff_sections = 0u;
    o.fb_sections = 0u;
    CHECK(oad_design(&g, r, s, N_FIT, &o, &d) != 0); /* nothing to design */
    return ohacp_test_report("openanc-designer design");
}

/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * The whole way of the command line: measurement files -> openanc-designer design -> exported header,
 * compiled here (the build runs the tool, see CMakeLists.txt) -> the real engine in closed loop. What
 * comes out of the header must behave as predicted.
 */
#include <stdio.h>
#include <string.h>

#include "loop.h"
#include "oad_io.h"
#include "ohacp_test.h"
#include "plant.h"

#include "anc_test_earphone.h"

/* Gain of an exported filter outside lo..hi against inside. */
static double outside(const oad_grid_t *g, const ohacp_biquad_t *q, uint8_t n, double lo, double hi)
{
    oad_cascade_t c;
    uint8_t i;
    memset(&c, 0, sizeof c);
    c.n = n;
    for (i = 0; i < n; i++) {
        c.s[i].b0 = q[i].b0 / 536870912.0;
        c.s[i].b1 = q[i].b1 / 536870912.0;
        c.s[i].b2 = q[i].b2 / 536870912.0;
        c.s[i].a1 = q[i].a1 / 536870912.0;
        c.s[i].a2 = q[i].a2 / 536870912.0;
    }
    return oad_outside_gain_db(g, &c, lo, hi);
}

/* S1 estimated from a recording by the command line against the path it was made with. */
static void check_recorded_path(const char *dir, const oad_project_t *p)
{
    static oad_frd_t h;
    char path[1024];
    uint32_t i;
    double worst = 0.0;
    (void)snprintf(path, sizeof path, "%s/S1-recorded.csv", dir);
    CHECK(oad_frd_load_csv(path, &p->grid, &h) == 0);
    for (i = 0; i < p->grid.n; i++) {
        if (p->grid.f[i] >= 50.0 && p->grid.f[i] <= 15000.0) { /* relative error, magnitude and phase */
            oad_c q = oad_cdiv(h.h[i], p->s[0].h[i]);
            q.re -= 1.0;
            worst = oad_cabs(q) > worst ? oad_cabs(q) : worst;
        }
    }
    printf("path from a recording: worst relative error %.3f\n", worst);
    CHECK(worst < 0.05);
}

int main(int argc, char **argv)
{
    static oad_project_t p;
    static oad_result_t r;
    char err[OAD_ERR_MAX];
    uint32_t l, k;
    CHECK(argc == 2);
    if (argc != 2) {
        return 1;
    }
    CHECK(oad_project_load(argv[1], &p, err) == 0);
    CHECK(oad_project_measurements(argv[1], &p, err) == 0);
    check_recorded_path(argv[1], &p);
    CHECK(oad_run(&p, &r, err) == 0);
    CHECK(OHACP_ANC_TEST_EARPHONE_DESIGN == 1u && OHACP_ANC_TEST_EARPHONE_RATE_HZ == 48000u);
    CHECK(OHACP_ANC_TEST_EARPHONE_LEVELS == p.levels && p.levels == 3u);
    for (l = 0; l < p.levels; l++) {
        /* the header holds exactly the numbers the prediction was made with */
        CHECK(memcmp(&ohacp_anc_test_earphone_levels[l], &r.level[l].p, sizeof r.level[l].p) == 0);
        for (k = 0; k < p.fittings; k++) {
            loop_check(&p.grid, &ohacp_anc_test_earphone_levels[l], k, r.level[l].pred_db[k], p.level[l].name);
        }
    }
    CHECK(memcmp(ohacp_anc_test_earphone_transparency, &r.transparency.p, sizeof r.transparency.p) == 0);
    printf("transparency: level error %.2f dB RMS\n", r.tr_err_db);
    CHECK(r.tr_err_db < 1.0); /* 1.4 without choosing the phase */
    CHECK(outside(&p.grid, ohacp_anc_test_earphone_levels[0].ff, 6u, 100.0, 1500.0) < 6.1);
    CHECK(outside(&p.grid, ohacp_anc_test_earphone_levels[0].fb, 4u, 80.0, 800.0) < 6.1);
    CHECK(outside(&p.grid, ohacp_anc_test_earphone_transparency[0].ff, 5u, 100.0, 6000.0) < 6.1);
    for (k = 0; k < p.fittings; k++) {
        loop_check(&p.grid, ohacp_anc_test_earphone_transparency, k, r.transparency.pred_db[k], "transparency");
    }
    return ohacp_test_report("openanc-designer export");
}

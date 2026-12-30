/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* The microphone of an ear simulator: levels in bands, silence, calibration, the change by noise cancellation. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "oad_app.h"
#include "oad_io.h"
#include "ohacp_test.h"
#include "write_wav.h"

#define N       480000u /* 10 s */
#define LOUD    "oad_test_ear_loud.wav"
#define QUIET   "oad_test_ear_quiet.wav"
#define CSV     "oad_test_ear.csv"
#define PI      3.14159265358979323846

static double x[N];
static char err[OAD_ERR_MAX];

/* The level in the file at the line next to f. */
static double level_at(double f)
{
    FILE *fp = fopen(CSV, "r");
    char line[128];
    double at, re, best = 1e9, out = NAN;
    while (fp != NULL && fgets(line, sizeof line, fp) != NULL) {
        if (sscanf(line, "%lf,%lf", &at, &re) == 2 && fabs(log(at / f)) < best) {
            best = fabs(log(at / f));
            out = 20.0 * log10(re);
        }
    }
    if (fp != NULL) {
        fclose(fp);
    }
    return out;
}

static void test_level(void)
{
    static oad_grid_t g;
    static oad_frd_t h;
    static const double at[] = {50.0, 200.0, 1000.0, 5000.0, 15000.0};
    oad_ear_t e;
    unsigned i;
    test_noise(x, N, 0.01, 1u);
    test_write_wav(LOUD, x, NULL, N);
    test_noise(x, 96000u, 0.0001, 2u);
    test_write_wav(QUIET, x, NULL, 96000u);
    remove(CSV);
    CHECK(oad_ear_level(LOUD, QUIET, 0.0, CSV, &e, err) == 0);
    CHECK(fabs(e.peak - sqrt(0.03)) < 0.001);
    CHECK(fabs(e.level_db - (-20.0 + 10.0 * log10(20.0 / 24.0))) < 0.1); /* 20 Hz to 20 kHz of 0 to 24 kHz */
    CHECK(fabs(e.margin_db - 20.0) < 1.5);
    for (i = 0; i < sizeof at / sizeof at[0]; i++) { /* white noise: the power of a band is its width */
        double width = at[i] * (pow(2.0, 1.0 / 12.0) - pow(2.0, -1.0 / 12.0));
        CHECK(fabs(level_at(at[i]) - 10.0 * log10(0.01 * width / 24000.0)) < (at[i] < 100.0 ? 2.0 : 0.8));
    }
    /* a design reads it, and a second one does not replace it */
    CHECK(oad_grid_init(&g, 48000.0, 20.0, 20000.0, 384u) == 0 && oad_frd_load_csv(CSV, &g, &h) == 0);
    CHECK(oad_ear_level(LOUD, NULL, 0.0, CSV, &e, err) != 0);
    /* calibrated: 0 dB full scale is 1 Pa, 94 dB SPL */
    remove(CSV);
    CHECK(oad_ear_level(LOUD, NULL, 1.0, CSV, &e, err) == 0);
    CHECK(fabs(e.level_db - (94.0 - 20.8)) < 0.15 && e.margin_db == 99.0);
    remove(CSV);
    CHECK(oad_ear_level("oad_test_none.wav", NULL, 0.0, CSV, &e, err) != 0);
    CHECK(oad_ear_level(LOUD, "oad_test_none.wav", 0.0, CSV, &e, err) != 0);
}

/* A hum of the room at 125 Hz drowns the noise there and nowhere else. */
static void test_margin(void)
{
    oad_ear_t e;
    unsigned i;
    test_noise(x, 96000u, 1e-6, 3u);
    for (i = 0; i < 96000u; i++) {
        x[i] += 0.02 * sin(2.0 * PI * 120.0 * i / 48000.0);
    }
    test_write_wav(QUIET, x, NULL, 96000u);
    remove(CSV);
    CHECK(oad_ear_level(LOUD, QUIET, 0.0, CSV, &e, err) == 0 && e.margin_db < 0.0);
}

static void test_change(void)
{
    static double y[N];
    oad_ear_change_t c;
    double low = 0.0;
    char *t;
    unsigned i;
    /* on: what is below about 500 Hz gets 12 dB quieter, the rest 2 dB louder */
    test_noise(x, N, 0.01, 4u);
    for (i = 0; i < N; i++) {
        low += (x[i] - low) * (1.0 - exp(-2.0 * PI * 5.0 / 48000.0));
        y[i] = 1.2589 * x[i];
    }
    test_write_wav(LOUD, x, NULL, N);
    test_write_wav(QUIET, y, NULL, N);
    CHECK(oad_ear_change(LOUD, QUIET, &c, err) == 0);
    CHECK(c.n == OAD_EAR_BANDS && c.f[0] == 50.0 && fabs(c.f[c.n - 1u] - 10159.4) < 1.0);
    CHECK(fabs(c.mean_db - 2.0) < 0.01 && fabs(c.boost_db - 2.0) < 0.01);
    for (i = 0; i < N; i++) {
        y[i] = 0.1 * x[i];
    }
    test_write_wav(QUIET, y, NULL, N);
    CHECK(oad_ear_change(LOUD, QUIET, &c, err) == 0);
    CHECK(fabs(c.mean_db + 20.0) < 0.01 && c.boost_db == 0.0);
    t = oad_app_ear_change(LOUD, QUIET);
    CHECK(t != NULL && strstr(t, "\"ok\":true,\"curve\":[[50,") != NULL && strstr(t, "\"boost_db\":0") != NULL);
    oad_app_free(t);
    (void)low;
}

static void test_tone(void)
{
    double rms = 0.0;
    unsigned i;
    test_noise(x, 144000u, 1e-8, 5u);
    for (i = 0; i < 144000u; i++) {
        x[i] += 0.05 * sin(2.0 * PI * 1002.0 * i / 48000.0) + 0.02 * sin(2.0 * PI * 50.0 * i / 48000.0);
    }
    test_write_wav(LOUD, x, NULL, 144000u); /* calibrators are not exact, and mains hum is allowed */
    CHECK(oad_ear_tone(LOUD, &rms, err) == 0 && fabs(rms - 0.05 / sqrt(2.0)) < 0.0003);
    test_noise(x, 144000u, 0.001, 6u);
    test_write_wav(LOUD, x, NULL, 144000u);
    CHECK(oad_ear_tone(LOUD, &rms, err) != 0);
    memset(x, 0, sizeof x);
    test_write_wav(LOUD, x, NULL, 144000u);
    CHECK(oad_ear_tone(LOUD, &rms, err) != 0);
}

int main(void)
{
    test_level();
    test_margin();
    test_change();
    test_tone();
    remove(LOUD);
    remove(QUIET);
    remove(CSV);
    return ohacp_test_report("openanc-designer ear simulator");
}

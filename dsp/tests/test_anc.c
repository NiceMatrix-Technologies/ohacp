/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * OpenANC engine in closed loop with a simulated ear (48 kHz): noise reaches the ear 3 samples
 * after the outer microphone (gain 0.9); the speaker reaches the inner microphone after 1 sample
 * (gain 0.8). The plant is ideal and known, so this checks the mechanics and the protection
 * rules, not real acoustic performance (that needs an ear simulator and the target earphone).
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ohacp/ohacp_anc.h"
#include "ohacp_test.h"

#define RATE 48000u
#define Q29(x) ((int32_t)lrint((x) * 536870912.0))

static ohacp_anc_t anc;
static uint32_t lcg = 3u;
static double lp, nbuf[4], ybuf, mbuf;

typedef struct {
    double e_err, e_d;
    int max_out, max_step, stopped_at;
} run_t;

static void plant_reset(void)
{
    lp = 0;
    memset(nbuf, 0, sizeof nbuf);
    ybuf = 0;
    mbuf = 0;
}

/* Runs n samples: noise amplitude, music tone amplitude, optional stuck reference mic. */
static run_t run(unsigned n, double noise, double music_amp, int ref_stuck, unsigned measure_from)
{
    run_t r = {1e-9, 1e-9, 0, 0, -1};
    int prev = 0;
    unsigned t;
    static unsigned clock;
    for (t = 0; t < n; t++, clock++) {
        double w, d, err, music;
        int16_t ref, e, m, y;
        lcg = lcg * 1664525u + 1013904223u;
        w = ((double)(lcg >> 8) / 8388608.0 - 1.0) * noise;
        lp = 0.95 * lp + 0.05 * w * 4.0; /* low-frequency noise, where ANC works */
        memmove(nbuf + 1, nbuf, 3 * sizeof nbuf[0]);
        nbuf[0] = lp;
        music = music_amp * sin(2.0 * 3.14159265358979 * 1000.0 * clock / RATE);
        d = 0.9 * nbuf[3];
        err = d + 0.8 * ybuf + 0.8 * mbuf;
        ref = ref_stuck ? 32767 : (int16_t)lrint(nbuf[0]);
        e = (int16_t)lrint(err > 32767 ? 32767 : (err < -32768 ? -32768 : err));
        m = (int16_t)lrint(music);
        y = ohacp_anc_process(&anc, ref, e, m);
        ybuf = y;
        mbuf = music;
        if (t >= measure_from) {
            r.e_err += err * err;
            r.e_d += (d + 0.8 * mbuf) * (d + 0.8 * mbuf);
        }
        if (abs(y) > r.max_out) {
            r.max_out = abs(y);
        }
        if (abs(y - prev) > r.max_step) {
            r.max_step = abs(y - prev);
        }
        prev = y;
        if (r.stopped_at < 0 && (ohacp_anc_status(&anc) & (OHACP_ANC_ST_UNSTABLE | OHACP_ANC_ST_MIC)) != 0u) {
            r.stopped_at = (int)t;
        }
    }
    return r;
}

static double db(double a, double b)
{
    return 10.0 * log10(a / b);
}

static ohacp_anc_params_t ff_params(double gain)
{
    ohacp_anc_params_t p;
    memset(&p, 0, sizeof p);
    p.nff = 1; /* ideal feedforward for this plant: -(0.9 / 0.8) z^-2 */
    p.ff[0].b2 = Q29(-1.125 * gain);
    p.ff_gain = 32767;
    p.out_limit = 30000;
    return p;
}

static ohacp_anc_params_t fb_params(double k, int music_model)
{
    ohacp_anc_params_t p;
    memset(&p, 0, sizeof p);
    p.nfb = 1;
    p.fb[0].b0 = Q29(-k);
    p.fb_gain = 32767;
    p.out_limit = 20000;
    if (music_model) { /* the speaker-to-error-mic path: 0.8 z^-1 */
        p.nmus = 1;
        p.mus[0].b1 = Q29(0.8);
    }
    return p;
}

static void test_feedforward(void)
{
    ohacp_anc_params_t p = ff_params(1.0);
    run_t off, on;
    ohacp_anc_init(&anc, RATE);
    plant_reset();
    off = run(RATE / 2u, 8000, 0, 0, 0);
    CHECK(off.max_out == 0); /* off: no output at all */
    ohacp_anc_select(&anc, &p);
    on = run(RATE, 8000, 0, 0, RATE / 10u);
    printf("feedforward: error mic %.1f dB vs the noise at the ear, largest step %d\n", db(on.e_err, on.e_d), on.max_step);
    CHECK(db(on.e_err, on.e_d) < -30.0);
    CHECK((ohacp_anc_status(&anc) & OHACP_ANC_ST_ACTIVE) != 0u);
    CHECK(on.stopped_at < 0);
    /* switched off: fades to nothing */
    ohacp_anc_select(&anc, NULL);
    on = run(RATE / 10u, 8000, 0, 0, RATE / 20u);
    CHECK(fabs(db(on.e_err, on.e_d)) < 0.5);
    CHECK((ohacp_anc_status(&anc) & OHACP_ANC_ST_ACTIVE) == 0u);
}

static void test_ramp_and_switch(void)
{
    ohacp_anc_params_t p1 = ff_params(1.0), p2 = ff_params(0.5);
    run_t r, steady;
    int lim;
    ohacp_anc_init(&anc, RATE);
    plant_reset();
    (void)run(RATE / 10u, 8000, 0, 0, 0);
    ohacp_anc_select(&anc, &p1);
    r = run(RATE / 10u, 8000, 0, 0, 0);
    steady = run(RATE / 2u, 8000, 0, 0, 0);
    lim = steady.max_step + steady.max_step / 10; /* the anti-noise moves this much by itself */
    CHECK(r.max_step <= lim); /* ramped in: no click beyond the signal's own steps */
    ohacp_anc_select(&anc, &p2);
    r = run(RATE / 10u, 8000, 0, 0, 0);
    CHECK(r.max_step <= lim); /* through zero gain to the new parameters */
    r = run(RATE / 2u, 8000, 0, 0, RATE / 10u);
    printf("half-strength parameters: %.1f dB\n", db(r.e_err, r.e_d));
    CHECK(db(r.e_err, r.e_d) < -4.0 && db(r.e_err, r.e_d) > -8.0); /* 1 - 0.5: about -6 dB */
}

static void test_feedback_and_music(void)
{
    ohacp_anc_params_t p = fb_params(0.5, 1), nomodel = fb_params(0.5, 0);
    run_t off, on;
    /* stable feedback: some attenuation at low frequencies, never stopped */
    ohacp_anc_init(&anc, RATE);
    plant_reset();
    ohacp_anc_select(&anc, &p);
    on = run(RATE, 8000, 0, 0, RATE / 10u);
    printf("feedback k=0.5: %.1f dB\n", db(on.e_err, on.e_d));
    CHECK(db(on.e_err, on.e_d) < -1.5);
    CHECK(on.stopped_at < 0);
    /* music only: with the speaker model the loop leaves the music alone */
    ohacp_anc_init(&anc, RATE);
    plant_reset();
    off = run(RATE / 2u, 0, 6000, 0, RATE / 10u);
    ohacp_anc_select(&anc, &p);
    on = run(RATE / 2u, 0, 6000, 0, RATE / 10u);
    printf("music with model: %.2f dB\n", db(on.e_err, off.e_err));
    CHECK(fabs(db(on.e_err, off.e_err)) < 0.5);
    ohacp_anc_init(&anc, RATE);
    plant_reset();
    ohacp_anc_select(&anc, &nomodel);
    on = run(RATE / 2u, 0, 6000, 0, RATE / 10u);
    printf("music without model: %.2f dB\n", db(on.e_err, off.e_err));
    CHECK(db(on.e_err, off.e_err) < -1.0); /* would eat the music: why the model exists */
}

static void test_protection(void)
{
    ohacp_anc_params_t bad = fb_params(1.5, 0), p = ff_params(1.0);
    run_t r;
    /* an unstable loop is stopped and fades out */
    ohacp_anc_init(&anc, RATE);
    plant_reset();
    ohacp_anc_select(&anc, &bad);
    r = run(RATE / 2u, 8000, 0, 0, RATE / 4u);
    printf("unstable loop stopped after %d ms; afterwards %.1f dB\n", r.stopped_at * 1000 / (int)RATE,
           db(r.e_err, r.e_d));
    CHECK(r.stopped_at >= 0 && r.stopped_at < (int)(RATE / 5u)); /* within 200 ms */
    CHECK((ohacp_anc_status(&anc) & OHACP_ANC_ST_UNSTABLE) != 0u);
    CHECK(fabs(db(r.e_err, r.e_d)) < 0.5); /* back to the plain noise: nothing added */
    CHECK(r.max_out <= 20000);              /* the limit held throughout */
    /* switching on again tries again */
    ohacp_anc_select(&anc, &p);
    CHECK((ohacp_anc_status(&anc) & OHACP_ANC_ST_UNSTABLE) == 0u);
    r = run(RATE / 2u, 8000, 0, 0, RATE / 10u);
    CHECK(db(r.e_err, r.e_d) < -30.0);
    /* a reference microphone stuck at full scale */
    r = run(RATE / 5u, 8000, 0, 1, 0);
    CHECK(r.stopped_at >= 0 && (ohacp_anc_status(&anc) & OHACP_ANC_ST_MIC) != 0u);
    CHECK(r.max_out <= 30000);
}

/* Switched on in loud noise that the earphone keeps out well; then the place gets quiet and only the noise of the
 * microphones is left, and then the wearer speaks: the inner microphone is much louder relative to the outer one
 * than at the start, without the loop having a part in it. */
static void test_quiet_place(void)
{
    ohacp_anc_params_t p = ff_params(0.05);
    unsigned seed;
    for (seed = 1; seed <= 20u; seed++) {
        uint32_t v = seed, t;
        ohacp_anc_init(&anc, RATE);
        ohacp_anc_select(&anc, &p);
        for (t = 0; t < 3u * RATE; t++) {
            int32_t w, own;
            v = v * 1664525u + 1013904223u;
            w = (int32_t)(v >> 16) - 32768; /* white, full scale */
            own = (int32_t)(v >> 8 & 0xFFu) / 32 - 4;
            if (t < RATE) {
                (void)ohacp_anc_process(&anc, (int16_t)(w / 4), (int16_t)(w / 100), 0);
            } else if (t < 2u * RATE) {
                (void)ohacp_anc_process(&anc, (int16_t)own, (int16_t)-own, 0);
            } else {
                (void)ohacp_anc_process(&anc, (int16_t)(w / 100), (int16_t)(w / 8), 0);
            }
        }
        CHECK(ohacp_anc_status(&anc) == OHACP_ANC_ST_ACTIVE);
    }
}

static void test_transparency(void)
{
    ohacp_anc_params_t p;
    int16_t y = 0;
    unsigned t;
    memset(&p, 0, sizeof p);
    p.nff = 1;
    p.ff[0].b0 = Q29(0.5); /* hear-through: half of the outside sound */
    p.ff_gain = 32767;
    p.out_limit = 30000;
    ohacp_anc_init(&anc, RATE);
    ohacp_anc_select(&anc, &p);
    for (t = 0; t < RATE / 10u; t++) {
        y = ohacp_anc_process(&anc, 10000, 0, 0);
    }
    CHECK(y >= 4990 && y <= 5000);
}

static void test_params_check(void)
{
    const int32_t one = 536870912; /* 1.0 in Q2.29 */
    ohacp_anc_params_t ok, p;
    memset(&ok, 0, sizeof ok);
    ok.nff = 1u;
    ok.ff[0].b0 = one;
    ok.ff_gain = 32767;
    ok.out_limit = 16422;
    CHECK(ohacp_anc_params_ok(&ok, 32767) && ohacp_anc_params_ok(&ok, 16422));
    CHECK(!ohacp_anc_params_ok(&ok, 16421)); /* louder than this device allows */
    CHECK(!ohacp_anc_params_ok(NULL, 32767));
    p = ok;
    p.out_limit = 0;
    CHECK(!ohacp_anc_params_ok(&p, 32767));
    p = ok;
    p.ff_gain = -1;
    CHECK(!ohacp_anc_params_ok(&p, 32767));
    p = ok;
    p.fb_gain = -1;
    CHECK(!ohacp_anc_params_ok(&p, 32767));
    p = ok;
    p.nff = OHACP_ANC_BIQUADS + 1u;
    CHECK(!ohacp_anc_params_ok(&p, 32767));
    p = ok;
    p.nfb = OHACP_ANC_BIQUADS + 1u;
    CHECK(!ohacp_anc_params_ok(&p, 32767));
    p = ok;
    p.nmus = OHACP_ANC_BIQUADS + 1u;
    CHECK(!ohacp_anc_params_ok(&p, 32767));
    p = ok;
    p.ff[0].a2 = one; /* on the unit circle */
    CHECK(!ohacp_anc_params_ok(&p, 32767));
    p.ff[0].a2 = one - 1;
    p.ff[0].a1 = -(2 * (one - 1)); /* two real poles just inside */
    CHECK(ohacp_anc_params_ok(&p, 32767));
    p.ff[0].a1 = INT32_MIN; /* -4.0 */
    CHECK(!ohacp_anc_params_ok(&p, 32767));
    p.ff[0].a1 = one; /* |a1| = 1 + a2 with a2 = 0 */
    p.ff[0].a2 = 0;
    CHECK(!ohacp_anc_params_ok(&p, 32767));
    p = ok;
    p.nfb = OHACP_ANC_BIQUADS; /* the last section of another path counts too */
    p.fb[OHACP_ANC_BIQUADS - 1u].a2 = -one;
    CHECK(!ohacp_anc_params_ok(&p, 32767));
    p.nfb = OHACP_ANC_BIQUADS - 1u; /* not used: not checked */
    CHECK(ohacp_anc_params_ok(&p, 32767));
    p = ok;
    p.nmus = 1u;
    p.mus[0].a1 = -one;
    CHECK(!ohacp_anc_params_ok(&p, 32767));
}

int main(void)
{
    test_params_check();
    test_feedforward();
    test_ramp_and_switch();
    test_feedback_and_music();
    test_protection();
    test_quiet_place();
    test_transparency();
    return ohacp_test_report("dsp_anc");
}

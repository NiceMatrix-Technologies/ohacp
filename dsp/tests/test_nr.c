/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Noise suppressor on synthetic signals (a harmonic "voice" with syllable-rate gating, white and
 * pink noise). These check the mechanics and the guard rules; they are not listening tests.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/ohacp_nr_priv.h"
#include "ohacp/ohacp_nr.h"
#include "ohacp_test.h"

#define PI 3.14159265358979
#define MAXN (16000 * 8)

static int16_t clean[MAXN], noisy[MAXN], out[MAXN], noise_only[MAXN];
static uint32_t lcg = 12345u;

static double urand(void) /* -1 .. 1 */
{
    lcg = lcg * 1664525u + 1013904223u;
    return (double)(lcg >> 8) / 8388608.0 - 1.0;
}

/* Voice: 140 Hz harmonics up to 3.5 kHz falling 6 dB per octave, on 60 % of each 250 ms. */
static int voice_on(size_t i, unsigned rate)
{
    return (i % (rate / 4u)) < (rate / 4u) * 6u / 10u;
}

static void make(unsigned rate, size_t n, double voice_dbfs, double noise_dbfs, int pink)
{
    double amp = 32767.0 * pow(10.0, voice_dbfs / 20.0), na = 32767.0 * pow(10.0, noise_dbfs / 20.0) * sqrt(3.0);
    double p1 = 0, p2 = 0;
    size_t i;
    for (i = 0; i < n; i++) {
        double t = (double)i / rate, v = 0, w, x;
        unsigned h;
        if (voice_on(i, rate)) {
            for (h = 1; 140.0 * h < 3500.0 && 140.0 * h < rate / 2.0; h++) {
                v += sin(2 * PI * 140.0 * h * t + h) / h;
            }
            v *= amp * 0.5 * (1.0 - cos(2 * PI * (double)(i % (rate / 4u)) / (rate / 4u * 0.6)));
        }
        w = urand() * na;
        if (pink) { /* two one-pole low-passes: roughly pink-ish */
            p1 = 0.95 * p1 + 0.3 * w;
            p2 = 0.6 * p2 + 0.5 * w;
            w = p1 + p2;
        }
        x = v + w;
        clean[i] = (int16_t)lrint(v);
        noise_only[i] = (int16_t)lrint(w);
        noisy[i] = (int16_t)(x > 32767 ? 32767 : (x < -32768 ? -32768 : lrint(x)));
    }
}

/* Energy ratio in dB of a vs b over [from, to), b shifted by lag (a[i] vs b[i - lag]). */
static double energy_db(const int16_t *a, size_t from, size_t to)
{
    double e = 1e-9;
    size_t i;
    for (i = from; i < to; i++) {
        e += (double)a[i] * a[i];
    }
    return 10.0 * log10(e);
}

/* SNR of y against the reference x delayed by lag, over samples where mask says so. */
static double snr_db(const int16_t *y, const int16_t *x, size_t lag, size_t from, size_t to, unsigned rate, int mask)
{
    double s = 1e-9, e = 1e-9;
    size_t i;
    for (i = from; i < to; i++) {
        double d;
        if (mask >= 0 && voice_on(i - lag, rate) != mask) {
            continue;
        }
        d = (double)y[i] - x[i - lag];
        s += (double)x[i - lag] * x[i - lag];
        e += d * d;
    }
    return 10.0 * log10(s / e);
}

static ohacp_nr_t nr;

static void run(unsigned rate, size_t n, size_t block)
{
    size_t i;
    CHECK(ohacp_nr_init(&nr, rate, 12) == 0);
    for (i = 0; i < n; i += block) {
        size_t m = n - i < block ? n - i : block;
        ohacp_nr_process(&nr, noisy + i, out + i, m);
    }
}

static void test_tables(void)
{
    unsigned i;
    for (i = 0; i <= 128u; i++) {
        CHECK(abs(ohacp_dsp_sine_q15[i] - (int)lrint(32767.0 * sin(2 * PI * i / 512.0))) <= 1);
    }
    for (i = 0; i < 512u; i += 7u) {
        CHECK(abs(ohacp_dsp_sin(i) - (int)lrint(32767.0 * sin(2 * PI * i / 512.0))) <= 1);
        CHECK(abs(ohacp_dsp_cos(i) - (int)lrint(32767.0 * cos(2 * PI * i / 512.0))) <= 1);
    }
    for (i = 0; i < OHACP_NR_GAIN_STEPS; i++) {
        double snr = pow(2.0, i / 16.0), g = 1.0 - 1.5 / snr;
        CHECK(abs(ohacp_nr_gain_q15[i] - (int)lrint(32767.0 * sqrt(g > 0 ? g : 0))) <= 1);
    }
    for (i = 1; i < 2000000u; i = i * 3u + 1u) {
        CHECK(fabs(ohacp_dsp_log2_q12(i) / 4096.0 - log2((double)i)) < 0.01);
    }
}

static void test_fft(void)
{
    static int32_t re[256], im[256];
    double x[256], err = 0, sig = 0;
    unsigned k, j, shifts;
    for (k = 0; k < 256u; k++) {
        x[k] = urand() * 20000.0;
        re[k] = (int32_t)lrint(x[k]);
        im[k] = 0;
    }
    shifts = ohacp_dsp_fft(re, im, 8);
    for (k = 0; k < 256u; k++) {
        double sr = 0, si = 0;
        for (j = 0; j < 256u; j++) {
            sr += (double)re[0] * 0 + x[j] * cos(2 * PI * j * k / 256.0);
            si -= x[j] * sin(2 * PI * j * k / 256.0);
        }
        sr -= re[k] * pow(2.0, shifts);
        si -= im[k] * pow(2.0, shifts);
        err += sr * sr + si * si;
    }
    for (k = 0; k < 256u; k++) {
        sig += x[k] * x[k] * 256.0;
    }
    printf("fft: %u halvings, SNR %.1f dB\n", shifts, 10 * log10(sig / err));
    CHECK(10 * log10(sig / err) > 60.0);
}

static void test_passthrough(unsigned rate)
{
    size_t n = rate * 2u, lag;
    static int16_t ref[MAXN];
    make(rate, n, -20, -40, 0);
    CHECK(ohacp_nr_init(&nr, rate, 0) == 0);
    ohacp_nr_set_enabled(&nr, 0);
    ohacp_nr_process(&nr, noisy, out, n);
    lag = ohacp_nr_latency(&nr);
    printf("passthrough %u Hz: latency %zu, SNR %.1f dB\n", rate, lag, snr_db(out, noisy, lag, rate / 2u, n, rate, -1));
    CHECK(snr_db(out, noisy, lag, rate / 2u, n, rate, -1) > 50.0);
    CHECK((ohacp_nr_status(&nr) & OHACP_NR_ST_DISABLED) != 0u);
    /* any block size gives the same output */
    memcpy(ref, out, n * sizeof out[0]);
    ohacp_nr_set_enabled(&nr, 1);
    run(rate, n, 37);
    memcpy(noise_only, out, n * sizeof out[0]);
    run(rate, n, 1);
    CHECK(memcmp(noise_only, out, n * sizeof out[0]) == 0);
    run(rate, n, n);
    CHECK(memcmp(noise_only, out, n * sizeof out[0]) == 0);
}

static void test_noisy(unsigned rate, int pink, double noise_dbfs)
{
    size_t n = rate * 6u, lag, from = rate * 2u;
    double in_snr, out_snr, speech_loss, noise_gain, voice_level;
    make(rate, n, -20, noise_dbfs, pink);
    run(rate, n, 160);
    lag = ohacp_nr_latency(&nr);
    in_snr = snr_db(noisy, clean, 0, from, n, rate, 1);
    out_snr = snr_db(out, clean, lag, from, n, rate, 1);
    speech_loss = energy_db(out, from + lag, n) - energy_db(noisy, from, n - lag);
    /* noise alone through the gains: compare output and input in the pauses */
    {
        double e_in = 1e-9, e_out = 1e-9;
        size_t i;
        for (i = from; i < n - lag; i++) {
            if (!voice_on(i, rate) && !voice_on(i + rate / 40u, rate) && i > rate / 40u && !voice_on(i - rate / 40u, rate)) {
                e_in += (double)noisy[i] * noisy[i];
                e_out += (double)out[i + lag] * out[i + lag];
            }
        }
        noise_gain = 10 * log10(e_out / e_in);
    }
    /* the voice itself must not be crushed: level in voiced parts vs the clean voice */
    {
        double e_clean = 1e-9, e_out = 1e-9;
        size_t i;
        for (i = from; i < n - lag; i++) {
            if (voice_on(i, rate)) {
                e_clean += (double)clean[i] * clean[i];
                e_out += (double)out[i + lag] * out[i + lag];
            }
        }
        voice_level = 10 * log10(e_out / e_clean);
    }
    printf("%u Hz %s noise %.0f dBFS: voice SNR %.1f -> %.1f dB, pauses %.1f dB, voice level %+.1f dB, total %.1f dB, "
           "status %02x\n", rate, pink ? "pink" : "white", noise_dbfs, in_snr, out_snr, noise_gain, voice_level, speech_loss,
           ohacp_nr_status(&nr));
    CHECK((ohacp_nr_status(&nr) & OHACP_NR_ST_ACTIVE) != 0u);
    CHECK(noise_gain < -6.0);        /* noise in the pauses goes down */
    CHECK(noise_gain > -12.5);       /* never below the configured floor */
    CHECK(out_snr > in_snr + 1.0);   /* the voice comes out cleaner */
    CHECK(voice_level > -3.0);       /* and keeps its level */
}

static void test_clean_bypass(void)
{
    size_t n = 16000u * 5u, lag;
    make(16000, n, -20, -75, 0);
    run(16000, n, 160);
    lag = ohacp_nr_latency(&nr);
    printf("clean input: status %02x, SNR vs input %.1f dB\n", ohacp_nr_status(&nr), snr_db(out, noisy, lag, 16000u * 2u, n, 16000, -1));
    CHECK((ohacp_nr_status(&nr) & OHACP_NR_ST_CLEAN) != 0u);
    CHECK(snr_db(out, noisy, lag, 16000u * 2u, n, 16000, -1) > 45.0); /* untouched */
}

static void test_overrun_and_clip(void)
{
    size_t n = 16000u * 4u, half = 16000u * 2u, lag;
    make(16000, n, -20, -35, 0);
    CHECK(ohacp_nr_init(&nr, 16000, 12) == 0);
    ohacp_nr_process(&nr, noisy, out, half);
    CHECK((ohacp_nr_status(&nr) & OHACP_NR_ST_ACTIVE) != 0u);
    ohacp_nr_overrun(&nr);
    ohacp_nr_process(&nr, noisy + half, out + half, n - half);
    lag = ohacp_nr_latency(&nr);
    CHECK((ohacp_nr_status(&nr) & OHACP_NR_ST_OVERRUN) != 0u);
    CHECK(snr_db(out, noisy, lag, half + 16000u / 4u, n, 16000, -1) > 45.0); /* back to the input */

    make(16000, n, -20, -35, 0);
    CHECK(ohacp_nr_init(&nr, 16000, 12) == 0);
    ohacp_nr_process(&nr, noisy, out, half);
    noisy[half + 10] = 32767;
    noisy[half + 11] = 32767;
    noisy[half + 12] = -32768;
    ohacp_nr_process(&nr, noisy + half, out + half, 16000u / 10u);
    CHECK((ohacp_nr_status(&nr) & OHACP_NR_ST_CLIP) != 0u);
}

static void test_extremes(void)
{
    size_t i, n = 16000u;
    memset(noisy, 0, n * sizeof noisy[0]);
    run(16000, n, 160);
    for (i = 0; i < n; i++) {
        CHECK(out[i] == 0);
        if (out[i] != 0) {
            break;
        }
    }
    for (i = 0; i < n; i++) {
        noisy[i] = (i / 20u) % 2u ? 32767 : -32768; /* full-scale square wave */
    }
    run(16000, n, 160);
    CHECK(energy_db(out, 8000, n) <= energy_db(noisy, 0, n - 8000) + 0.5);
}

int main(void)
{
    test_tables();
    test_fft();
    test_passthrough(16000);
    test_passthrough(8000);
    test_noisy(16000, 0, -30);
    test_noisy(16000, 1, -30);
    test_noisy(8000, 0, -30);
    test_noisy(16000, 0, -40);
    test_clean_bypass();
    test_overrun_and_clip();
    test_extremes();
    return ohacp_test_report("dsp_nr");
}

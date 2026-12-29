/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* CVSD decoder: a tone encoded with the Core Specification encoder equations (written here,
 * independently of the decoder) comes back at 8 kHz; idle pattern; frame continuity. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "ohacp/ohacp_cvsd.h"
#include "ohacp_test.h"

#define PI 3.14159265358979

/* Reference encoder in floating point: b(k) = sgn(x(k) - x^(k-1)), same step-size rules. */
static void encode(const double *x, size_t n_bits, uint8_t *out)
{
    double delta = 10.0, acc = 0.0;
    unsigned hist = 0x5u;
    size_t k;
    memset(out, 0, n_bits / 8u);
    for (k = 0; k < n_bits; k++) {
        unsigned b = x[k] >= acc ? 1u : 0u;
        double y;
        hist = ((hist << 1) | b) & 0xFu;
        if (hist == 0u || hist == 0xFu) {
            delta = delta + 10.0 > 1280.0 ? 1280.0 : delta + 10.0;
        } else {
            delta = delta * (1.0 - 1.0 / 1024.0) < 10.0 ? 10.0 : delta * (1.0 - 1.0 / 1024.0);
        }
        y = b ? acc + delta : acc - delta;
        y = y > 32767.0 ? 32767.0 : (y < -32767.0 ? -32767.0 : y);
        acc = y * (1.0 - 1.0 / 32.0);
        out[k / 8u] = (uint8_t)(out[k / 8u] | (b << (k % 8u))); /* earliest bit in bit 0 */
    }
}

static void test_tone(void)
{
    enum { N = 8040, BITS = N * 8 }; /* 134 frames of 7.5 ms at 8 kHz */
    static double x[BITS];
    static uint8_t stream[N];
    static int16_t out[N];
    ohacp_cvsd_t s;
    double sig = 0, err = 0, snr;
    int i;
    for (i = 0; i < BITS; i++) {
        x[i] = 8000.0 * sin(2 * PI * 700.0 * i / 64000.0);
    }
    encode(x, BITS, stream);
    ohacp_cvsd_reset(&s);
    for (i = 0; i < N; i += 60) { /* 7.5 ms frames */
        ohacp_cvsd_decode(&s, stream + i, 60, out + i);
    }
    /* Output i is the FIR over 64 kHz samples up to 8i + 7, centred 15.5 samples earlier. */
    for (i = 800; i < N; i++) {
        double ref = 8000.0 * sin(2 * PI * 700.0 * (8.0 * i - 8.5) / 64000.0);
        sig += ref * ref;
        err += (ref - out[i]) * (ref - out[i]);
    }
    snr = 10.0 * log10(sig / err);
    printf("cvsd 700 Hz tone SNR at 8 kHz: %.1f dB\n", snr);
    CHECK(snr > 15.0);
}

static void test_idle_pattern(void)
{
    uint8_t idle[80];
    int16_t out[80];
    ohacp_cvsd_t s;
    int i, peak = 0;
    memset(idle, 0x55, sizeof idle); /* alternating bits: no signal */
    ohacp_cvsd_reset(&s);
    ohacp_cvsd_decode(&s, idle, sizeof idle, out);
    for (i = 0; i < 80; i++) {
        int v = out[i] < 0 ? -out[i] : out[i];
        peak = v > peak ? v : peak;
    }
    CHECK(peak < 32);
}

static void test_split_equals_whole(void)
{
    uint8_t in[120];
    int16_t whole[120], split[120];
    ohacp_cvsd_t a, b;
    unsigned i;
    for (i = 0; i < 120u; i++) {
        in[i] = (uint8_t)(i * 37u + 11u);
    }
    ohacp_cvsd_reset(&a);
    ohacp_cvsd_decode(&a, in, 120, whole);
    ohacp_cvsd_reset(&b);
    ohacp_cvsd_decode(&b, in, 50, split);
    ohacp_cvsd_decode(&b, in + 50, 70, split + 50);
    CHECK_MEM(split, sizeof split, whole, sizeof whole);
}

int main(void)
{
    test_tone();
    test_idle_pattern();
    test_split_equals_whole();
    return ohacp_test_report("codec_cvsd");
}

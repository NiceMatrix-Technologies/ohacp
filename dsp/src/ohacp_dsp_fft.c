/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Radix-2 decimation-in-time FFT with block floating point. Data stay within 16 bits so every
 * product with a Q15 twiddle fits in 32 bits: no 64-bit multiply (Cortex-M0 has none).
 */
#include "ohacp_nr_priv.h"

int16_t ohacp_dsp_sin(uint32_t i)
{
    uint32_t q = OHACP_DSP_SINE_PERIOD / 4u;
    i &= OHACP_DSP_SINE_PERIOD - 1u;
    if (i <= q) {
        return ohacp_dsp_sine_q15[i];
    }
    if (i <= 2u * q) {
        return ohacp_dsp_sine_q15[2u * q - i];
    }
    if (i <= 3u * q) {
        return (int16_t)-ohacp_dsp_sine_q15[i - 2u * q];
    }
    return (int16_t)-ohacp_dsp_sine_q15[4u * q - i];
}

int16_t ohacp_dsp_cos(uint32_t i)
{
    return ohacp_dsp_sin(i + OHACP_DSP_SINE_PERIOD / 4u);
}

int32_t ohacp_dsp_peak(const int32_t *re, const int32_t *im, unsigned n)
{
    int32_t m = 0;
    unsigned k;
    for (k = 0; k < n; k++) {
        int32_t a = re[k] < 0 ? -re[k] : re[k];
        int32_t b = im[k] < 0 ? -im[k] : im[k];
        if (a > m) {
            m = a;
        }
        if (b > m) {
            m = b;
        }
    }
    return m;
}

static void bit_reverse(int32_t *re, int32_t *im, unsigned n, unsigned log2n)
{
    unsigned i;
    for (i = 0; i < n; i++) {
        unsigned j = 0, b;
        for (b = 0; b < log2n; b++) {
            j |= ((i >> b) & 1u) << (log2n - 1u - b);
        }
        if (j > i) {
            int32_t t = re[i];
            re[i] = re[j];
            re[j] = t;
            t = im[i];
            im[i] = im[j];
            im[j] = t;
        }
    }
}

static void halve(int32_t *re, int32_t *im, unsigned n)
{
    unsigned k;
    for (k = 0; k < n; k++) {
        re[k] >>= 1;
        im[k] >>= 1;
    }
}

unsigned ohacp_dsp_fft(int32_t *re, int32_t *im, unsigned log2n)
{
    unsigned n = 1u << log2n, shifts = 0, len;
    uint32_t step = OHACP_DSP_SINE_PERIOD >> log2n; /* twiddle index step for len == n */
    bit_reverse(re, im, n, log2n);
    for (len = 2; len <= n; len <<= 1) {
        unsigned half = len >> 1, start, k;
        uint32_t tstep = step * (n / len);
        /* A butterfly can grow a value by 1 + sqrt(2): keep inputs below 32767 / 2.42. */
        while (ohacp_dsp_peak(re, im, n) > 13500) {
            halve(re, im, n);
            shifts++;
        }
        for (start = 0; start < n; start += len) {
            for (k = 0; k < half; k++) {
                int32_t wr = ohacp_dsp_cos(k * tstep);
                int32_t wi = -(int32_t)ohacp_dsp_sin(k * tstep);
                unsigned a = start + k, b = a + half;
                int32_t tr = (re[b] * wr - im[b] * wi) >> 15;
                int32_t ti = (re[b] * wi + im[b] * wr) >> 15;
                re[b] = re[a] - tr;
                im[b] = im[a] - ti;
                re[a] += tr;
                im[a] += ti;
            }
        }
    }
    return shifts;
}

int32_t ohacp_dsp_log2_q12(uint64_t x)
{
    int32_t e = 63;
    uint32_t f;
    int32_t t;
    if (x == 0u) {
        return 0;
    }
    while ((x >> 63) == 0u) {
        x <<= 1;
        e--;
    }
    f = (uint32_t)(x >> 48) & 0x7FFFu; /* fraction of the mantissa, Q15 */
    /* log2(1 + f) ~ f * (1.3466 - 0.3466 f): Q15 coefficients 44126 and 11358 */
    t = (int32_t)(((uint32_t)44126u * f) >> 15) - (int32_t)((((uint32_t)11358u * f) >> 15) * f >> 15);
    return e * 4096 + (t >> 3);
}

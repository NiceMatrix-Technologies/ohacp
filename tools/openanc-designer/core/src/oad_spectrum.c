/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Power spectrum of one signal: Welch averaging, Hann window, half overlap. */
#include <math.h>
#include <stdlib.h>

#include "oad_priv.h"

int oad_spectrum_make(oad_spectrum_t *s, const double *x, size_t n, double rate_hz, uint32_t seg)
{
    oad_c *b = (oad_c *)malloc(seg * sizeof *b);
    double scale;
    size_t start;
    uint32_t k, count = 0;
    s->bins = seg / 2u;
    s->width_hz = rate_hz / seg;
    s->power = (double *)calloc(s->bins, sizeof *s->power);
    if (b == NULL || s->power == NULL || n < seg) {
        free(b);
        oad_spectrum_free(s);
        return -1;
    }
    for (start = 0; start + seg <= n; start += seg / 2u, count++) {
        for (k = 0; k < seg; k++) {
            b[k].re = x[start + k] * (0.5 - 0.5 * cos(6.283185307179586 * k / seg));
            b[k].im = 0.0;
        }
        oad_fft(b, seg);
        for (k = 1; k < s->bins; k++) {
            s->power[k] += b[k].re * b[k].re + b[k].im * b[k].im;
        }
    }
    scale = 2.0 / (0.375 * (double)seg * (double)seg * count); /* 0.375: power of the window */
    for (k = 0; k < s->bins; k++) {
        s->power[k] *= scale;
    }
    free(b);
    return 0;
}

double oad_spectrum_band(const oad_spectrum_t *s, double lo, double hi)
{
    /* bin k holds what is from k - 1/2 to k + 1/2 */
    double a = lo / s->width_hz + 0.5, b = hi / s->width_hz + 0.5, sum = 0.0;
    uint32_t k;
    for (k = (uint32_t)a; k < s->bins && (double)k < b; k++) {
        double from = a > (double)k ? a : (double)k, to = b < k + 1.0 ? b : k + 1.0;
        sum += s->power[k] * (to - from);
    }
    return sum;
}

void oad_spectrum_free(oad_spectrum_t *s)
{
    free(s->power);
    s->power = NULL;
}

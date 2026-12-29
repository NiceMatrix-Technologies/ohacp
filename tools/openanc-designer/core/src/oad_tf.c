/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Transfer function estimation: Welch-averaged H1 = Sxy / Sxx with coherence. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "oad_priv.h"

#define PI 3.14159265358979323846

void oad_fft(oad_c *a, uint32_t n)
{
    uint32_t i, j = 0, len;
    for (i = 1; i < n; i++) {
        uint32_t bit = n >> 1;
        for (; j & bit; bit >>= 1) {
            j ^= bit;
        }
        j ^= bit;
        if (i < j) {
            oad_c t = a[i];
            a[i] = a[j];
            a[j] = t;
        }
    }
    for (len = 2; len <= n; len <<= 1) {
        double ang = -2.0 * PI / (double)len;
        oad_c wl;
        wl.re = cos(ang);
        wl.im = sin(ang);
        for (i = 0; i < n; i += len) {
            oad_c w = {1.0, 0.0};
            uint32_t k;
            for (k = 0; k < len / 2u; k++) {
                oad_c u = a[i + k], v = oad_cmul(a[i + k + len / 2u], w);
                a[i + k].re = u.re + v.re;
                a[i + k].im = u.im + v.im;
                a[i + k + len / 2u].re = u.re - v.re;
                a[i + k + len / 2u].im = u.im - v.im;
                w = oad_cmul(w, wl);
            }
        }
    }
}

int oad_tf_estimate(const oad_grid_t *g, const double *x, const double *y, size_t n, uint32_t seg_len,
                    oad_frd_t *out)
{
    uint32_t L = seg_len, half, k, segs = 0;
    size_t start;
    oad_c *bx, *by, *sxy, *h;
    double *sxx, *syy, *win, *f, *coh;
    int rc = -1;
    if (g == NULL || x == NULL || y == NULL || out == NULL || L < 256u || L > 65536u || (L & (L - 1u)) != 0u ||
        n < L) {
        return -1;
    }
    half = L / 2u;
    bx = (oad_c *)calloc(L, sizeof *bx);
    by = (oad_c *)calloc(L, sizeof *by);
    sxy = (oad_c *)calloc(half + 1u, sizeof *sxy);
    h = (oad_c *)calloc(half, sizeof *h);
    sxx = (double *)calloc(half + 1u, sizeof *sxx);
    syy = (double *)calloc(half + 1u, sizeof *syy);
    win = (double *)calloc(L, sizeof *win);
    f = (double *)calloc(half, sizeof *f);
    coh = (double *)calloc(half, sizeof *coh);
    if (!bx || !by || !sxy || !h || !sxx || !syy || !win || !f || !coh) {
        goto done;
    }
    for (k = 0; k < L; k++) {
        win[k] = 0.5 - 0.5 * cos(2.0 * PI * (double)k / (double)L);
    }
    for (start = 0; start + L <= n; start += half) {
        for (k = 0; k < L; k++) {
            bx[k].re = x[start + k] * win[k];
            bx[k].im = 0.0;
            by[k].re = y[start + k] * win[k];
            by[k].im = 0.0;
        }
        oad_fft(bx, L);
        oad_fft(by, L);
        for (k = 0; k <= half; k++) {
            sxx[k] += bx[k].re * bx[k].re + bx[k].im * bx[k].im;
            syy[k] += by[k].re * by[k].re + by[k].im * by[k].im;
            sxy[k].re += bx[k].re * by[k].re + bx[k].im * by[k].im; /* conj(X) * Y */
            sxy[k].im += bx[k].re * by[k].im - bx[k].im * by[k].re;
        }
        segs++;
    }
    /* bins 1..half (DC dropped: the grid starts above it) */
    for (k = 1; k <= half; k++) {
        double d = sxx[k] > 1e-300 ? sxx[k] : 1e-300;
        double m2 = sxy[k].re * sxy[k].re + sxy[k].im * sxy[k].im;
        double den = sxx[k] * syy[k];
        f[k - 1u] = (double)k * g->rate_hz / (double)L;
        h[k - 1u].re = sxy[k].re / d;
        h[k - 1u].im = sxy[k].im / d;
        coh[k - 1u] = (segs > 1u && den > 1e-300) ? m2 / den : (den > 1e-300 ? 1.0 : 0.0);
    }
    rc = oad_frd_from_points(g, f, h, coh, half, out);
done:
    free(bx);
    free(by);
    free(sxy);
    free(h);
    free(sxx);
    free(syy);
    free(win);
    free(f);
    free(coh);
    return rc;
}

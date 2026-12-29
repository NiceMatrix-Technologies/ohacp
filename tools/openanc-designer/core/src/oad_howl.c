/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Howling in the recording of a protection test: a tone at the inner microphone that the outer one hardly
 * hears. Rumble and handling noise lie lower than LOWEST_HZ, and are never a single tone above it. */
#include <math.h>
#include <stdlib.h>

#include "oad_io.h"
#include "oad_priv.h"

#define PI        3.14159265358979323846
#define LOWEST_HZ 200.0
#define TONE      0.5   /* part of the power above LOWEST_HZ that one tone holds */
#define LOUDER    10.0  /* the tone at the inner microphone, power relative to the outer one */
#define FAINT     1e-5  /* mean square, -50 dBFS: nobody hears it */
#define STEP_MS   5u
#define BRIDGE    2u    /* so many windows without the tone do not end a howl */

/* Power of bin k. */
static double bin(const oad_c *a, uint32_t k)
{
    return a[k].re * a[k].re + a[k].im * a[k].im;
}

/* Takes away what lies below LOWEST_HZ, in place: two second-order high-passes (bilinear, Q 0.71). */
static void high_pass(double *x, size_t n, double rate)
{
    const double w = 2.0 * PI * 0.75 * LOWEST_HZ / rate, c = cos(w), al = sin(w) * 0.7071, a0 = 1.0 + al;
    const double b = (1.0 + c) / (2.0 * a0), a1 = -2.0 * c / a0, a2 = (1.0 - al) / a0;
    int pass;
    for (pass = 0; pass < 2; pass++) {
        double x1 = 0.0, x2 = 0.0, y1 = 0.0, y2 = 0.0;
        size_t i;
        for (i = 0; i < n; i++) {
            double y = b * (x[i] - 2.0 * x1 + x2) - a1 * y1 - a2 * y2;
            x2 = x1;
            x1 = x[i];
            y2 = y1;
            y1 = y;
            x[i] = y;
        }
    }
}

/* 1 if the n samples from x (outer) and y (inner) hold a howl; a is work space. */
static int howls(const double *x, const double *y, const double *win, uint32_t n, double rate, oad_c *a, oad_c *b)
{
    const uint32_t lo = (uint32_t)ceil(LOWEST_HZ * n / rate), hi = n / 2u - 2u;
    double all = 0.0, tone = 0.0, outer = 0.0, square = 0.0;
    uint32_t i, top = lo;
    for (i = 0; i < n; i++) {
        a[i].re = y[i] * win[i];
        b[i].re = x[i] * win[i];
        a[i].im = b[i].im = 0.0;
        square += a[i].re * a[i].re;
    }
    if (square / (0.375 * n) < FAINT) {
        return 0;
    }
    oad_fft(a, n);
    for (i = lo; i <= hi; i++) {
        all += bin(a, i);
        top = bin(a, i) > bin(a, top) ? i : top;
    }
    for (i = top > lo + 2u ? top - 2u : lo; i <= top + 2u && i <= hi; i++) {
        tone += bin(a, i);
    }
    if (tone < TONE * all || tone * 2.0 / (0.375 * n * n) < FAINT) {
        return 0;
    }
    oad_fft(b, n);
    for (i = top > lo + 2u ? top - 2u : lo; i <= top + 2u && i <= hi; i++) {
        outer += bin(b, i);
    }
    return tone > LOUDER * outer;
}

/* The howl between two samples, by the level of 1 ms stretches: how long it stays within 20 dB of its
 * loudest, and when it begins to fall (the last stretch within 3 dB). */
static void envelope(const double *y, size_t from, size_t to, uint32_t rate, oad_howl_t *out)
{
    const size_t w = rate / 1000u;
    double most = 0.0, e;
    size_t i, k, first = to, last = from, loud = from;
    int pass;
    for (pass = 0; pass < 2; pass++) {
        for (i = from; i + w <= to; i += w) {
            for (k = 0, e = 0.0; k < w; k++) {
                e += y[i + k] * y[i + k];
            }
            if (pass == 0) {
                most = e > most ? e : most;
                continue;
            }
            if (e >= 0.01 * most) {
                first = first == to ? i : first;
                last = i + w;
            }
            loud = e >= 0.5 * most ? i + w : loud;
        }
    }
    out->longest_ms = last > first ? (double)(last - first) * 1000.0 / rate : 0.0;
    out->falls_ms = loud > first ? (double)(loud - first) * 1000.0 / rate : 0.0;
}

int oad_howl_from_wav(const char *wav, oad_howl_t *out, char err[OAD_ERR_MAX])
{
    double *x, *y, *win;
    oad_c *a, *b;
    size_t n, i, step, from = 0, to = 0, best_from = 0, best_to = 0;
    uint32_t rate, len = 256u, k;
    char why[OAD_ERR_MAX];
    unsigned missed = BRIDGE + 1u; /* windows since the last with the tone */
    int rc = 0;
    if (oad_wav_load(wav, &x, &y, &n, &rate, why) != 0) {
        return oad_fail(err, "%.120s: %.120s", wav, why);
    }
    while (len * 1000u < 15u * rate) { /* 15 to 30 ms: short enough for a short howl, long enough for a tone */
        len *= 2u;
    }
    step = rate * STEP_MS / 1000u;
    win = (double *)malloc(len * sizeof *win);
    a = (oad_c *)malloc(len * sizeof *a);
    b = (oad_c *)malloc(len * sizeof *b);
    out->longest_ms = 0.0;
    out->falls_ms = 0.0;
    if (n < len) {
        rc = oad_fail(err, "%.160s: too short", wav);
    } else if (win == NULL || a == NULL || b == NULL) {
        rc = oad_fail(err, "out of memory");
    } else {
        for (k = 0; k < len; k++) {
            win[k] = 0.5 - 0.5 * cos(2.0 * PI * k / len);
        }
        high_pass(x, n, rate);
        high_pass(y, n, rate);
        for (i = 0; i + len <= n; i += step) {
            if (!howls(x + i, y + i, win, len, rate, a, b)) {
                missed += missed <= BRIDGE ? 1u : 0u;
                continue;
            }
            from = missed > BRIDGE ? i : from;
            to = i + len;
            missed = 0;
            if (to - from > best_to - best_from) {
                best_from = from;
                best_to = to;
            }
        }
        if (best_to > best_from) {
            envelope(y, best_from, best_to, rate, out);
        }
    }
    free(win);
    free(a);
    free(b);
    free(x);
    free(y);
    return rc;
}

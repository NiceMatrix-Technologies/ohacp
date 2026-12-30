/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
#include "write_wav.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ohacp_test.h"

static void put(FILE *fp, uint32_t v, unsigned bytes)
{
    for (; bytes > 0u; bytes--, v >>= 8) {
        (void)fputc((int)(v & 0xFFu), fp);
    }
}

static void put_float(FILE *fp, double x)
{
    float f = (float)x;
    uint32_t v;
    memcpy(&v, &f, sizeof v);
    put(fp, v, 4u);
}

void test_write_wav(const char *path, const double *x, const double *y, size_t n)
{
    const uint32_t channels = y != NULL ? 2u : 1u, data = (uint32_t)n * channels * 4u;
    FILE *fp = fopen(path, "wb");
    size_t i;
    CHECK(fp != NULL);
    if (fp == NULL) {
        return;
    }
    (void)fputs("RIFF", fp);
    put(fp, 36u + data, 4u);
    (void)fputs("WAVEfmt ", fp);
    put(fp, 16u, 4u);
    put(fp, 3u, 2u);
    put(fp, channels, 2u);
    put(fp, 48000u, 4u);
    put(fp, 48000u * channels * 4u, 4u);
    put(fp, channels * 4u, 2u);
    put(fp, 32u, 2u);
    (void)fputs("data", fp);
    put(fp, data, 4u);
    for (i = 0; i < n; i++) {
        put_float(fp, x[i]);
        if (y != NULL) {
            put_float(fp, y[i]);
        }
    }
    CHECK(fclose(fp) == 0);
}

void test_noise(double *x, size_t n, double power, unsigned seed)
{
    uint32_t v = seed;
    size_t i;
    for (i = 0; i < n; i++) {
        v = v * 1664525u + 1013904223u;
        x[i] = ((double)(v >> 8) / 8388608.0 - 1.0) * sqrt(3.0 * power);
    }
}

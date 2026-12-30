/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Measurements made with other software: what a file means, and its conversion to a measurement file. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "oad_os.h"
#include "oad_priv.h"
#include "oad_table.h"

#define PI 3.14159265358979323846

static int is_wav(const char *file)
{
    char head[4] = {0};
    FILE *fp = oad_fopen(file, "rb");
    size_t n = fp != NULL ? fread(head, 1u, 4u, fp) : 0u;
    if (fp != NULL) {
        fclose(fp);
    }
    return n == 4u && memcmp(head, "RIFF", 4u) == 0;
}

static oad_columns_t guess(const oad_table_t *t)
{
    double most = 0.0;
    size_t i;
    if (t->columns < 3u) {
        return OAD_COLUMNS_LEVEL;
    }
    if (strstr(t->heading, "phase") != NULL || strstr(t->heading, "deg") != NULL) {
        return OAD_COLUMNS_POLAR;
    }
    if (strstr(t->heading, "imag") != NULL || strstr(t->heading, "re,im") != NULL || strstr(t->heading, "re im") != NULL) {
        return OAD_COLUMNS_COMPLEX;
    }
    for (i = 0; i < t->n; i++) { /* degrees soon exceed what an imaginary part reaches */
        most = fabs(t->v[4u * i + 2u]) > most ? fabs(t->v[4u * i + 2u]) : most;
    }
    return most > 20.0 ? OAD_COLUMNS_POLAR : OAD_COLUMNS_COMPLEX;
}

static oad_c point(const double *v, oad_columns_t meaning)
{
    oad_c h;
    if (meaning == OAD_COLUMNS_COMPLEX) {
        h.re = v[1];
        h.im = v[2];
    } else {
        double m = pow(10.0, v[1] / 20.0), a = meaning == OAD_COLUMNS_POLAR ? v[2] * PI / 180.0 : 0.0;
        h.re = m * cos(a);
        h.im = m * sin(a);
    }
    return h;
}

/* Fits a line to the unwrapped phase from 200 Hz to 5 kHz. */
static double delay_us(const oad_table_t *t, oad_columns_t meaning)
{
    double sw = 0.0, sp = 0.0, sww = 0.0, swp = 0.0, last = 0.0, phase = 0.0;
    unsigned n = 0;
    size_t i;
    for (i = 0; i < t->n; i++) {
        const double *v = t->v + 4u * i, w = 2.0 * PI * v[0];
        oad_c h = point(v, meaning);
        double a = atan2(h.im, h.re);
        if (v[0] < 200.0 || v[0] > 5000.0) {
            continue;
        }
        phase = n == 0u ? a : phase + remainder(a - last, 2.0 * PI);
        last = a;
        sw += w;
        sp += phase;
        sww += w * w;
        swp += w * phase;
        n++;
    }
    return n < 8u ? 0.0 : -1e6 * (n * swp - sw * sp) / (n * sww - sw * sw);
}

/* The coherence of the fourth column, when it can be one. */
static int has_coherence(const oad_table_t *t)
{
    size_t i;
    for (i = 0; i < t->n; i++) {
        if (t->v[4u * i + 3u] < 0.0 || t->v[4u * i + 3u] > 1.0) {
            return 0;
        }
    }
    return t->columns == 4u;
}

static int check(const oad_table_t *t, oad_columns_t *meaning, char err[OAD_ERR_MAX])
{
    if (*meaning == OAD_COLUMNS_GUESS) {
        *meaning = guess(t);
    }
    return *meaning == OAD_COLUMNS_LEVEL || t->columns >= 3u ? 0 : oad_fail(err, "the table has no phase");
}

int oad_import_look(const char *file, oad_columns_t meaning, oad_import_t *out, char err[OAD_ERR_MAX])
{
    static oad_grid_t g;
    static oad_frd_t h;
    oad_table_t t;
    int rc;
    memset(out, 0, sizeof *out);
    if (is_wav(file)) {
        if (oad_path_estimate(file, &g, &h, &out->seconds, err) != 0) {
            return -1;
        }
        out->recording = 1;
        out->rate_hz = (uint32_t)g.rate_hz;
        out->coherence = oad_lowest_coherence(&g, &h);
        out->lo_hz = g.f[0];
        out->hi_hz = g.f[g.n - 1u];
        return 0;
    }
    if (oad_table_load(file, &t, err) != 0) {
        return -1;
    }
    rc = check(&t, &meaning, err);
    out->columns = t.columns;
    out->meaning = meaning;
    out->lo_hz = t.v[0];
    out->hi_hz = t.v[4u * (t.n - 1u)];
    out->delay_us = rc == 0 && meaning != OAD_COLUMNS_LEVEL ? delay_us(&t, meaning) : 0.0;
    oad_table_free(&t);
    return rc;
}

static int write(const oad_table_t *t, oad_columns_t meaning, const char *csv)
{
    FILE *fp = oad_fopen(csv, "w");
    const int coherence = has_coherence(t);
    size_t i;
    if (fp == NULL) {
        return -1;
    }
    fprintf(fp, "freq_hz,re,im,coherence\n");
    for (i = 0; i < t->n; i++) {
        oad_c h = point(t->v + 4u * i, meaning);
        fprintf(fp, "%.6f,%.12g,%.12g,%.6f\n", t->v[4u * i], h.re, h.im, coherence ? t->v[4u * i + 3u] : 1.0);
    }
    return fclose(fp) == 0 ? 0 : -1;
}

int oad_import(const char *file, oad_columns_t meaning, const char *csv, char err[OAD_ERR_MAX])
{
    oad_table_t t;
    double low;
    int rc;
    if (is_wav(file)) {
        return oad_path_from_wav(file, csv, &low, err);
    }
    if (oad_new_file(csv, err) != 0 || oad_table_load(file, &t, err) != 0) {
        return -1;
    }
    rc = check(&t, &meaning, err);
    if (rc == 0 && write(&t, meaning, csv) != 0) {
        rc = oad_fail(err, "%.200s cannot be written", csv);
    }
    oad_table_free(&t);
    return rc;
}

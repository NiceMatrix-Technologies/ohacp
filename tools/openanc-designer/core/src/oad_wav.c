/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* WAV files: two channels on one clock (both microphones, or speaker drive and error mic), or one. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "oad_io.h"
#include "oad_os.h"

static uint32_t le(const uint8_t *p, unsigned n)
{
    uint32_t v = 0;
    while (n-- > 0u) {
        v = v << 8 | p[n];
    }
    return v;
}

static int fail(char err[OAD_ERR_MAX], const char *what)
{
    (void)snprintf(err, OAD_ERR_MAX, "%s", what);
    return -1;
}

typedef struct {
    uint32_t rate, data_len;
    unsigned channels, bytes; /* bytes per sample */
    int is_float;
} format_t;

/* Finds "fmt " and the start of "data" (which it leaves the file at). */
static int read_header(FILE *fp, format_t *w, char err[OAD_ERR_MAX])
{
    uint8_t h[40];
    int have_fmt = 0;
    if (fread(h, 1u, 12u, fp) != 12u || memcmp(h, "RIFF", 4) != 0 || memcmp(h + 8, "WAVE", 4) != 0) {
        return fail(err, "not a WAV file");
    }
    while (fread(h, 1u, 8u, fp) == 8u) {
        uint32_t len = le(h + 4, 4u), skip = len;
        if (memcmp(h, "data", 4) == 0) {
            w->data_len = len;
            return have_fmt ? 0 : fail(err, "WAV file without format");
        }
        if (memcmp(h, "fmt ", 4) == 0) {
            uint32_t take = len < sizeof h ? len : (uint32_t)sizeof h, tag, bits;
            if (len < 16u || fread(h, 1u, take, fp) != take) {
                return fail(err, "WAV format chunk too short");
            }
            skip = len - take;
            tag = le(h, 2u);
            bits = le(h + 14, 2u);
            if (tag == 0xFFFEu && take >= 26u) { /* extensible: the real format is in the sub-format */
                tag = le(h + 24, 2u);
            }
            w->is_float = tag == 3u && bits == 32u;
            if (!w->is_float && (tag != 1u || (bits != 16u && bits != 24u && bits != 32u))) {
                return fail(err, "only 16, 24 or 32 bit PCM and 32 bit float are supported");
            }
            w->channels = (unsigned)le(h + 2, 2u);
            w->rate = le(h + 4, 4u);
            w->bytes = (unsigned)(bits / 8u);
            if (w->channels == 0u || w->rate == 0u || le(h + 12, 2u) != w->channels * w->bytes) {
                return fail(err, "damaged WAV format");
            }
            have_fmt = 1;
        }
        if (skip > 0x7FFFFFFEu || fseek(fp, (long)(skip + (len & 1u)), SEEK_CUR) != 0) {
            break;
        }
    }
    return fail(err, "WAV file without audio data");
}

static double sample(const uint8_t *p, const format_t *w)
{
    uint32_t v = le(p, w->bytes) << (32u - 8u * w->bytes);
    if (w->is_float) {
        float f;
        memcpy(&f, &v, sizeof f);
        return isfinite(f) ? (double)f : 0.0;
    }
    return (v & 0x80000000u) != 0u ? (double)v / 2147483648.0 - 2.0 : (double)v / 2147483648.0;
}

/* Reads the whole file, or nothing: never measure with part of one. */
static int load(const char *path, unsigned channels, double *out[2], size_t *n, uint32_t *rate_hz,
                char err[OAD_ERR_MAX])
{
    FILE *fp = oad_fopen(path, "rb");
    format_t w = {0};
    size_t i = 0, frames = 0;
    unsigned c;
    uint8_t f[8];
    int rc = 0;
    *n = 0;
    if (fp == NULL) {
        return fail(err, "cannot open the file");
    }
    rc = read_header(fp, &w, err);
    if (rc == 0 && w.channels != channels) {
        rc = fail(err, channels == 2u ? "the recording must have exactly two channels" : "the recording must have one channel");
    }
    for (c = 0; rc == 0 && c < channels; c++) {
        frames = w.data_len / (channels * w.bytes);
        out[c] = (double *)malloc((frames + 1u) * sizeof *out[c]);
        rc = out[c] != NULL ? 0 : fail(err, "out of memory");
    }
    for (i = 0; rc == 0 && i < frames; i++) {
        if (fread(f, 1u, channels * w.bytes, fp) != channels * w.bytes) {
            break;
        }
        for (c = 0; c < channels; c++) {
            out[c][i] = sample(f + c * w.bytes, &w);
        }
    }
    fclose(fp);
    if (rc == 0 && (i < frames || frames == 0u)) {
        rc = fail(err, "the file is shorter than its header says");
    }
    for (c = 0; rc != 0 && c < channels; c++) {
        free(out[c]);
        out[c] = NULL;
    }
    if (rc == 0) {
        *n = frames;
        *rate_hz = w.rate;
    }
    return rc;
}

int oad_wav_load(const char *path, double **x, double **y, size_t *n, uint32_t *rate_hz, char err[OAD_ERR_MAX])
{
    double *both[2] = {NULL, NULL};
    int rc = load(path, 2u, both, n, rate_hz, err);
    *x = both[0];
    *y = both[1];
    return rc;
}

int oad_wav_load_mono(const char *path, double **x, size_t *n, uint32_t *rate_hz, char err[OAD_ERR_MAX])
{
    double *one[2] = {NULL, NULL};
    int rc = load(path, 1u, one, n, rate_hz, err);
    *x = one[0];
    return rc;
}

/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Two-channel PCM WAV files: both microphones, or speaker drive and error mic, on one clock. */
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

/* Finds "fmt " and the start of "data" (which it leaves the file at). */
static int read_header(FILE *fp, uint32_t *rate, unsigned *bytes, uint32_t *data_len, char err[OAD_ERR_MAX])
{
    uint8_t h[40];
    int have_fmt = 0;
    if (fread(h, 1u, 12u, fp) != 12u || memcmp(h, "RIFF", 4) != 0 || memcmp(h + 8, "WAVE", 4) != 0) {
        return fail(err, "not a WAV file");
    }
    while (fread(h, 1u, 8u, fp) == 8u) {
        uint32_t len = le(h + 4, 4u), skip = len;
        if (memcmp(h, "data", 4) == 0) {
            *data_len = len;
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
            if (tag != 1u || (bits != 16u && bits != 24u && bits != 32u)) {
                return fail(err, "only 16, 24 or 32 bit PCM is supported");
            }
            if (le(h + 2, 2u) != 2u || le(h + 12, 2u) != 2u * bits / 8u) {
                return fail(err, "the recording must have exactly two channels");
            }
            *rate = le(h + 4, 4u);
            *bytes = (unsigned)(bits / 8u);
            have_fmt = 1;
        }
        if (skip > 0x7FFFFFFEu || fseek(fp, (long)(skip + (len & 1u)), SEEK_CUR) != 0) {
            break;
        }
    }
    return fail(err, "WAV file without audio data");
}

static double sample(const uint8_t *p, unsigned bytes)
{
    uint32_t v = le(p, bytes) << (32u - 8u * bytes);
    return (v & 0x80000000u) != 0u ? (double)v / 2147483648.0 - 2.0 : (double)v / 2147483648.0;
}

int oad_wav_load(const char *path, double **x, double **y, size_t *n, uint32_t *rate_hz, char err[OAD_ERR_MAX])
{
    FILE *fp = oad_fopen(path, "rb");
    uint32_t len = 0;
    unsigned bytes = 0;
    size_t i, frames;
    uint8_t f[8];
    *x = NULL;
    *y = NULL;
    *n = 0;
    if (fp == NULL) {
        return fail(err, "cannot open the file");
    }
    if (read_header(fp, rate_hz, &bytes, &len, err) != 0) {
        fclose(fp);
        return -1;
    }
    frames = len / (2u * bytes);
    *x = (double *)malloc((frames + 1u) * sizeof **x);
    *y = (double *)malloc((frames + 1u) * sizeof **y);
    for (i = 0; *x != NULL && *y != NULL && i < frames; i++) {
        if (fread(f, 1u, 2u * bytes, fp) != 2u * bytes) {
            break;
        }
        (*x)[i] = sample(f, bytes);
        (*y)[i] = sample(f + bytes, bytes);
    }
    fclose(fp);
    if (*x == NULL || *y == NULL || i < frames || frames == 0u) { /* never measure with part of a file */
        int no_mem = *x == NULL || *y == NULL;
        free(*x);
        free(*y);
        *x = NULL;
        *y = NULL;
        return fail(err, no_mem ? "out of memory" : "the file is shorter than its header says");
    }
    *n = frames;
    return 0;
}

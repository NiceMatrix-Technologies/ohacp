/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Writes a project folder with the paths of the synthetic earphone (plant.h), for the tests of the
 * command line. Usage: oad_make_project DIR [FITTINGS], 3 if not given */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "plant.h"

static int save(const char *dir, const char *name, const oad_grid_t *g, const oad_frd_t *h)
{
    char path[1024];
    (void)snprintf(path, sizeof path, "%s/measurements/%s", dir, name);
    return oad_frd_save_csv(path, g, h);
}

static void le(FILE *fp, uint32_t v, unsigned bytes)
{
    while (bytes-- > 0u) {
        fputc((int)(v & 0xFFu), fp);
        v >>= 8;
    }
}

/* 12 s of speaker signal (channel 1) and inner mic (channel 2) of fitting 0, 24 bit. */
static int save_recording(const char *path)
{
    const uint32_t n = 48000u * 12u;
    static path_state_t st;
    path_t pr, pe, ps;
    uint32_t i, lcg = 5u;
    FILE *fp = fopen(path, "wb");
    if (fp == NULL) {
        return -1;
    }
    plant_fitting(0u, &pr, &pe, &ps);
    fputs("RIFF", fp);
    le(fp, 36u + 6u * n, 4u);
    fputs("WAVEfmt ", fp);
    le(fp, 16u, 4u);
    le(fp, 1u, 2u);
    le(fp, 2u, 2u);
    le(fp, 48000u, 4u);
    le(fp, 48000u * 6u, 4u);
    le(fp, 6u, 2u);
    le(fp, 24u, 2u);
    fputs("data", fp);
    le(fp, 6u * n, 4u);
    for (i = 0; i < n; i++) {
        double x, y;
        lcg = lcg * 1664525u + 1013904223u;
        x = 0.25 * ((double)(lcg >> 8) / 8388608.0 - 1.0);
        y = plant_step(&ps, &st, x);
        le(fp, (uint32_t)(int32_t)(x * 8388607.0), 3u);
        le(fp, (uint32_t)(int32_t)(y * 8388607.0), 3u);
    }
    return fclose(fp);
}

int main(int argc, char **argv)
{
    static oad_grid_t g;
    static oad_frd_t fr, fe, fs, ear;
    oad_cascade_t canal;
    char path[1024], name[16];
    uint32_t k, i, fittings = argc == 3 ? (uint32_t)atoi(argv[2]) : 3u;
    int bad = 0;
    FILE *fp;
    if (argc < 2 || argc > 3 || fittings < 1u || fittings > PLANT_FITTINGS || mkdir(argv[1], 0777) != 0) {
        fprintf(stderr, "usage: oad_make_project NEW_FOLDER [FITTINGS]\n");
        return 2;
    }
    (void)snprintf(path, sizeof path, "%s/measurements", argv[1]);
    bad |= mkdir(path, 0777);
    bad |= oad_grid_init(&g, PLANT_RATE, 15.0, 22000.0, 500u); /* not the grid of the project */
    for (k = 0; k < fittings && !bad; k++) {
        path_t pr, pe, ps;
        plant_fitting(k, &pr, &pe, &ps);
        plant_frd(&pr, &g, &fr);
        plant_frd(&pe, &g, &fe);
        plant_frd(&ps, &g, &fs);
        ear = fe; /* eardrum level with the earphone worn: follows the inner mic */
        for (i = 0; i < g.n; i++) {
            fe.h[i] = oad_cdiv(fe.h[i], fr.h[i]);
        }
        (void)snprintf(name, sizeof name, "R%u.csv", (unsigned)k + 1u);
        bad |= save(argv[1], name, &g, &fe);
        (void)snprintf(name, sizeof name, "S%u.csv", (unsigned)k + 1u);
        bad |= save(argv[1], name, &g, &fs);
        (void)snprintf(name, sizeof name, "P%u.csv", (unsigned)k + 1u);
        bad |= save(argv[1], name, &g, &ear);
    }
    canal.n = 1u; /* open ear: flat except for the resonance of the ear canal */
    canal.s[0] = plant_peak(2800.0, 1.5, 12.0);
    oad_cascade_frd(&canal, &g, &ear);
    bad |= save(argv[1], "O.csv", &g, &ear);
    (void)snprintf(path, sizeof path, "%s/speaker-inner.wav", argv[1]);
    bad |= save_recording(path);
    (void)snprintf(path, sizeof path, "%s/project.ini", argv[1]);
    if (bad || (fp = fopen(path, "w")) == NULL) {
        fprintf(stderr, "cannot write %s\n", argv[1]);
        return 1;
    }
    fputs("# synthetic earphone of the tests\n"
          "name = Test Earphone\n"
          "side = right\nchip = none\nmics = outer, inner\n"
          "rate_hz = 48000\n"
          "ff_sections = 6\nff_band_hz = 100 1500\n"
          "fb_sections = 4\nfb_band_hz = 80 800\nmusic_sections = 4\n"
          "transparency_sections = 5\ntransparency_band_hz = 100 6000\n"
          "out_limit_dbfs = -1\n"
          "level = strong 1.0 1.0\n"
          "level = medium 0.6 0.6\n"
          "level = wind 0.3 1.0\n", fp);
    return fclose(fp) == 0 ? 0 : 1;
}

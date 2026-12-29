/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* openanc-designer: command line of the OpenANC Designer (README.md). */
#include <stdio.h>
#include <string.h>

#include "oad_io.h"

static const char USAGE[] =
    "usage: openanc-designer path RECORDING.wav OUT.csv\n"
    "         estimates the path from channel 1 to channel 2 of a two-channel recording\n"
    "         (outer mic and inner mic: R<k>.csv; speaker signal and inner mic: S<k>.csv)\n"
    "       openanc-designer howl RECORDING.wav\n"
    "         looks for howling in a recording of the outer and the inner mic\n"
    "       openanc-designer check PROJECT\n"
    "         reads the project folder and its measurements, writes nothing\n"
    "       openanc-designer design PROJECT\n"
    "         designs the filters and writes PROJECT/designs/<n>/: C header, report, prediction\n"
    "       openanc-designer key PROJECT\n"
    "         makes the key for loading designs into an earphone for a listening test (once per project)\n";

static int cmd_path(const char *in, const char *out)
{
    char err[OAD_ERR_MAX];
    double low;
    if (oad_path_from_wav(in, out, &low, err) != 0) {
        fprintf(stderr, "%s\n", err);
        return 1;
    }
    printf("%s written, lowest coherence between 100 Hz and 1 kHz: %.2f\n", out, low);
    return 0;
}

static int cmd_howl(const char *in)
{
    char err[OAD_ERR_MAX];
    oad_howl_t h;
    if (oad_howl_from_wav(in, &h, err) != 0) {
        fprintf(stderr, "%s\n", err);
        return 1;
    }
    printf("longest howl %.0f ms, quieter after %.0f ms\n", h.longest_ms, h.falls_ms);
    return 0;
}

static int cmd_project(const char *dir, int design)
{
    static oad_project_t p;
    static oad_result_t r;
    char err[OAD_ERR_MAX];
    uint32_t l, k;
    int n;
    if (oad_project_load(dir, &p, err) != 0 || oad_project_measurements(dir, &p, err) != 0) {
        fprintf(stderr, "%s\n", err);
        return 1;
    }
    printf("%s: %u fitting(s), %u level(s), measurements %s\n", p.name, (unsigned)p.fittings, (unsigned)p.levels,
           p.data_sha256);
    if (!design) {
        return 0;
    }
    if (oad_run(&p, &r, err) != 0 || (n = oad_export(dir, &p, &r, err)) < 0) {
        fprintf(stderr, "%s\n", err);
        return 1;
    }
    for (l = 0; l < p.levels; l++) {
        double worst = -999.0;
        for (k = 0; k < p.fittings; k++) {
            oad_band_stats_t b;
            oad_band_stats(&p.grid, r.level[l].pred_db[k], 100.0, 1000.0, &b);
            worst = b.mean_db > worst ? b.mean_db : worst;
        }
        printf("level %u %s: predicted %.1f dB between 100 Hz and 1 kHz on the worst fitting\n", (unsigned)l + 1u,
               p.level[l].name, worst);
    }
    printf("design %d written to %s/designs/%d (prediction, not measured on the earphone)\n", n, dir, n);
    return 0;
}

static int run(int argc, char **argv)
{
    if (argc == 4 && strcmp(argv[1], "path") == 0) {
        return cmd_path(argv[2], argv[3]);
    }
    if (argc == 3 && strcmp(argv[1], "howl") == 0) {
        return cmd_howl(argv[2]);
    }
    if (argc == 3 && strcmp(argv[1], "check") == 0) {
        return cmd_project(argv[2], 0);
    }
    if (argc == 3 && strcmp(argv[1], "design") == 0) {
        return cmd_project(argv[2], 1);
    }
    if (argc == 3 && strcmp(argv[1], "key") == 0) {
        char err[OAD_ERR_MAX];
        if (oad_key_create(argv[2], err) != 0) {
            fprintf(stderr, "%s\n", err);
            return 1;
        }
        printf("%s/design.key and design_key.h written: build design_key.h into the development firmware, keep both "
               "private\n", argv[2]);
        return 0;
    }
    fputs(USAGE, argc > 1 && (strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0) ? stdout : stderr);
    return argc > 1 && (strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0) ? 0 : 2;
}

#ifdef _WIN32
#include <wchar.h>
#include <windows.h>

/* Arguments as UTF-8, whatever the code page of the system. */
int wmain(int argc, wchar_t **wide)
{
    static char *argv[8];
    static char text[8][OAD_PATH_MAX];
    int i;
    for (i = 0; i < argc && i < 7; i++) {
        if (WideCharToMultiByte(CP_UTF8, 0, wide[i], -1, text[i], OAD_PATH_MAX, NULL, NULL) == 0) {
            fputs("an argument is too long\n", stderr);
            return 2;
        }
        argv[i] = text[i];
    }
    return run(i, argv);
}
#else
int main(int argc, char **argv)
{
    return run(argc, argv);
}
#endif

/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* From a two-channel recording to a measurement file. */
#include <stdlib.h>

#include "oad_io.h"
#include "oad_os.h"
#include "oad_priv.h"

/* Bins of 6 Hz or finer; finer still with a long recording. */
static uint32_t segment(uint32_t rate, size_t n, size_t *least)
{
    uint32_t seg = 256u;
    while (seg < 65536u && rate / seg >= 6u) {
        seg *= 2u;
    }
    *least = 8u * (size_t)seg;
    while (seg < 65536u && n >= 16u * (size_t)seg) {
        seg *= 2u;
    }
    return seg;
}

int oad_path_from_wav(const char *wav, const char *csv, double *low, char err[OAD_ERR_MAX])
{
    static oad_grid_t g;
    static oad_frd_t h;
    double *x, *y, hi;
    size_t n, least;
    uint32_t rate, seg, i;
    char why[OAD_ERR_MAX];
    int rc = 0;
    FILE *fp = oad_fopen(csv, "rb");
    if (fp != NULL) { /* measurements are never overwritten */
        fclose(fp);
        return oad_fail(err, "%.200s exists already", csv);
    }
    if (oad_wav_load(wav, &x, &y, &n, &rate, why) != 0) {
        return oad_fail(err, "%.120s: %.120s", wav, why);
    }
    seg = segment(rate, n, &least);
    hi = 0.49 * rate < 20000.0 ? 0.49 * rate : 20000.0;
    if (n < least) {
        rc = oad_fail(err, "%.160s: too short, at least %.1f s are needed", wav, (double)least / rate);
    } else if (oad_grid_init(&g, rate, 20.0, hi, 384u) != 0 || oad_tf_estimate(&g, x, y, n, seg, &h) != 0) {
        rc = oad_fail(err, "%.160s: the path cannot be estimated", wav);
    } else if (oad_frd_save_csv(csv, &g, &h) != 0) {
        rc = oad_fail(err, "%.200s cannot be written", csv);
    }
    *low = 1.0;
    for (i = 0; rc == 0 && i < g.n; i++) {
        *low = g.f[i] >= 100.0 && g.f[i] <= 1000.0 && h.coh[i] < *low ? h.coh[i] : *low;
    }
    free(x);
    free(y);
    return rc;
}

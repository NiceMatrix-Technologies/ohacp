/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Complex helpers, the design grid, interpolation onto it and the CSV response format. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "oad.h"
#include "oad_os.h"

#define PI 3.14159265358979323846

oad_c oad_cmul(oad_c a, oad_c b)
{
    oad_c r;
    r.re = a.re * b.re - a.im * b.im;
    r.im = a.re * b.im + a.im * b.re;
    return r;
}

oad_c oad_cdiv(oad_c a, oad_c b)
{
    double d = b.re * b.re + b.im * b.im;
    oad_c r;
    if (d < 1e-300) {
        d = 1e-300;
    }
    r.re = (a.re * b.re + a.im * b.im) / d;
    r.im = (a.im * b.re - a.re * b.im) / d;
    return r;
}

double oad_cabs(oad_c a)
{
    return sqrt(a.re * a.re + a.im * a.im);
}

double oad_db(oad_c a)
{
    double m = oad_cabs(a);
    return 20.0 * log10(m > 1e-15 ? m : 1e-15);
}

int oad_grid_init(oad_grid_t *g, double rate_hz, double f_lo, double f_hi, uint32_t n)
{
    uint32_t i;
    if (g == NULL || n < 8u || n > OAD_MAX_BINS || rate_hz <= 0.0 || f_lo <= 0.0 || f_hi <= f_lo ||
        f_hi > 0.49 * rate_hz) {
        return -1;
    }
    memset(g, 0, sizeof *g);
    g->n = n;
    g->rate_hz = rate_hz;
    for (i = 0; i < n; i++) {
        g->f[i] = f_lo * pow(f_hi / f_lo, (double)i / (double)(n - 1u));
    }
    return 0;
}

int oad_frd_from_points(const oad_grid_t *g, const double *f, const oad_c *h, const double *coh, size_t n,
                        oad_frd_t *out)
{
    double *ph;
    size_t j = 0, k;
    uint32_t i;
    if (g == NULL || f == NULL || h == NULL || out == NULL || n < 2u) {
        return -1;
    }
    for (k = 1; k < n; k++) {
        if (!(f[k] > f[k - 1]) || !(f[0] > 0.0)) {
            return -1;
        }
    }
    ph = (double *)malloc(n * sizeof *ph);
    if (ph == NULL) {
        return -1;
    }
    for (k = 0; k < n; k++) { /* unwrapped phase */
        ph[k] = atan2(h[k].im, h[k].re);
        if (k > 0) {
            while (ph[k] - ph[k - 1] > PI) {
                ph[k] -= 2.0 * PI;
            }
            while (ph[k] - ph[k - 1] < -PI) {
                ph[k] += 2.0 * PI;
            }
        }
    }
    memset(out, 0, sizeof *out);
    out->n = g->n;
    for (i = 0; i < g->n; i++) {
        double t, lm, p, c, fi = g->f[i];
        while (j + 2u < n && f[j + 1u] < fi) {
            j++;
        }
        if (fi <= f[0]) {
            t = 0.0;
        } else if (fi >= f[n - 1u]) {
            j = n - 2u;
            t = 1.0;
        } else {
            t = log(fi / f[j]) / log(f[j + 1u] / f[j]);
        }
        lm = (1.0 - t) * log(oad_cabs(h[j]) + 1e-300) + t * log(oad_cabs(h[j + 1u]) + 1e-300);
        p = (1.0 - t) * ph[j] + t * ph[j + 1u];
        c = coh != NULL ? (1.0 - t) * coh[j] + t * coh[j + 1u] : 1.0;
        out->h[i].re = exp(lm) * cos(p);
        out->h[i].im = exp(lm) * sin(p);
        out->coh[i] = c < 0.0 ? 0.0 : (c > 1.0 ? 1.0 : c);
    }
    free(ph);
    return 0;
}

int oad_frd_load_csv(const char *path, const oad_grid_t *g, oad_frd_t *out)
{
    FILE *fp = oad_fopen(path, "r");
    char line[256];
    size_t n = 0, cap = 0;
    double *f = NULL, *coh = NULL;
    oad_c *h = NULL;
    int rc = -1, header = 0;
    if (fp == NULL) {
        return -1;
    }
    while (fgets(line, sizeof line, fp) != NULL) {
        double v[4] = {0.0, 0.0, 0.0, 1.0};
        int got;
        if (line[0] == '#' || line[0] == '\n' || line[0] == '\r') {
            continue;
        }
        got = sscanf(line, "%lf,%lf,%lf,%lf", &v[0], &v[1], &v[2], &v[3]);
        if (got < 3) {
            if (n == 0u && line[strspn(line, " \t\r\n")] != '\0' && header++ == 0) {
                continue; /* one header line */
            }
            if (line[strspn(line, " \t\r\n")] == '\0') {
                continue;
            }
            goto done; /* damaged: never design from the part that can be read */
        }
        if (!isfinite(v[0]) || !isfinite(v[1]) || !isfinite(v[2]) || !isfinite(v[3])) {
            goto done;
        }
        if (n == cap) {
            size_t nc = cap ? cap * 2u : 1024u;
            double *nf = (double *)realloc(f, nc * sizeof *f), *ncoh;
            oad_c *nh;
            if (nf == NULL) {
                goto done;
            }
            f = nf;
            nh = (oad_c *)realloc(h, nc * sizeof *h);
            if (nh == NULL) {
                goto done;
            }
            h = nh;
            ncoh = (double *)realloc(coh, nc * sizeof *coh);
            if (ncoh == NULL) {
                goto done;
            }
            coh = ncoh;
            cap = nc;
        }
        f[n] = v[0];
        h[n].re = v[1];
        h[n].im = v[2];
        coh[n] = v[3];
        n++;
    }
    if (n >= 2u && f[0] <= g->f[0] * 1.01 && f[n - 1u] >= g->f[g->n - 1u] * 0.99) { /* covers the grid */
        rc = oad_frd_from_points(g, f, h, coh, n, out);
    }
done:
    fclose(fp);
    free(f);
    free(h);
    free(coh);
    return rc;
}

int oad_frd_save_csv(const char *path, const oad_grid_t *g, const oad_frd_t *r)
{
    FILE *fp = oad_fopen(path, "w");
    uint32_t i;
    if (fp == NULL) {
        return -1;
    }
    fprintf(fp, "freq_hz,re,im,coherence\n");
    for (i = 0; i < g->n && i < r->n; i++) {
        fprintf(fp, "%.6f,%.12g,%.12g,%.6f\n", g->f[i], r->h[i].re, r->h[i].im, r->coh[i]);
    }
    return fclose(fp) == 0 ? 0 : -1;
}

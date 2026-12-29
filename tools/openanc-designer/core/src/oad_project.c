/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* project.ini as a whole: defaults, and what has to fit together. */
#include <ctype.h>
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "oad_io.h"
#include "oad_os.h"
#include "oad_priv.h"

int oad_fail(char err[OAD_ERR_MAX], const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    (void)vsnprintf(err, OAD_ERR_MAX, fmt, ap);
    va_end(ap);
    return -1;
}

/* "NM-Buds L" -> "nm_buds_l" */
static void id_from_name(oad_project_t *p)
{
    size_t n = 0;
    const char *c;
    for (c = p->name; *c != '\0' && n + 1u < sizeof p->id; c++) {
        if (isalnum((unsigned char)*c) && (unsigned char)*c < 0x80u) {
            p->id[n++] = (char)tolower((unsigned char)*c);
        } else if (n > 0u && p->id[n - 1u] != '_') {
            p->id[n++] = '_';
        }
    }
    while (n > 0u && p->id[n - 1u] == '_') {
        n--;
    }
    p->id[n] = '\0';
}

static int band_ok(const double b[2], const oad_grid_t *g)
{
    return b[0] >= g->f[0] && b[1] <= g->f[g->n - 1u] && b[0] < b[1];
}

static int finish(oad_project_t *p, const oad_project_raw_t *r, char err[OAD_ERR_MAX])
{
    oad_design_opts_t *o = &p->opts;
    if (p->name[0] == '\0') {
        return oad_fail(err, "project.ini: name is missing");
    }
    if (p->id[0] == '\0') {
        id_from_name(p);
    }
    if (p->id[0] == '\0') {
        return oad_fail(err, "project.ini: the name has no latin letters or digits, add id = ...");
    }
    if (r->rate <= 0.0) {
        return oad_fail(err, "project.ini: rate_hz is missing");
    }
    if (oad_grid_init(&p->grid, r->rate, r->grid_lo, r->grid_hi, (uint32_t)r->grid_n) != 0) {
        return oad_fail(err, "project.ini: grid_lo_hz to grid_hi_hz must stay below 0.49 x rate_hz");
    }
    if (r->ff_n + r->fb_n <= 0.0) {
        return oad_fail(err, "project.ini: ff_sections and fb_sections are both 0");
    }
    if (r->mus_n > 0.0 && r->fb_n <= 0.0) {
        return oad_fail(err, "project.ini: music_sections needs fb_sections");
    }
    if ((r->ff_n > 0.0 && !band_ok(r->ff, &p->grid)) || (r->fb_n > 0.0 && !band_ok(r->fb, &p->grid)) ||
        (r->tr_n > 0.0 && !band_ok(r->tr, &p->grid))) {
        return oad_fail(err, "project.ini: a band is empty or outside the grid");
    }
    if (p->levels == 0u) {
        (void)snprintf(p->level[0].name, sizeof p->level[0].name, "full");
        p->level[0].ff_gain = 1.0;
        p->level[0].fb_gain = 1.0;
        p->levels = 1u;
    }
    o->ff_sections = (uint32_t)r->ff_n;
    o->fb_sections = (uint32_t)r->fb_n;
    o->mus_sections = (uint32_t)r->mus_n;
    o->ff_lo = r->ff[0];
    o->ff_hi = r->ff[1];
    o->fb_lo = r->fb[0];
    o->fb_hi = r->fb[1];
    o->pm_min_deg = r->pm;
    o->gm_min_db = r->gm;
    o->fb_peak_db = r->peak;
    o->outside_db = r->outside;
    p->out_limit_dbfs = r->limit;
    p->tr_sections = (uint32_t)r->tr_n;
    p->tr_lo = r->tr[0];
    p->tr_hi = r->tr[1];
    p->pass_reduction_db = r->pass_reduction;
    p->pass_boost_db = r->pass_boost;
    o->boost_db = r->pass_boost;
    p->pass_noise_dba = r->pass_noise;
    return 0;
}

int oad_project_load(const char *dir, oad_project_t *p, char err[OAD_ERR_MAX])
{
    oad_project_raw_t r = {0.0, 20.0, 20000.0, 384.0, 6.0, 0.0, 0.0, 0.0, {80.0, 2000.0}, {80.0, 800.0},
                           {100.0, 6000.0},
                           30.0, 6.0, 20.0, 6.0, -6.0, 15.0, 3.0, 2.0};
    char path[OAD_PATH_MAX];
    FILE *fp;
    int rc;
    memset(p, 0, sizeof *p);
    err[0] = '\0';
    if ((size_t)snprintf(path, sizeof path, "%s/project.ini", dir) >= sizeof path) {
        return oad_fail(err, "the folder name is too long");
    }
    fp = oad_fopen(path, "r");
    if (fp == NULL) {
        return oad_fail(err, "project.ini cannot be opened: %s", strerror(errno));
    }
    rc = oad_project_read(fp, p, &r, err);
    fclose(fp);
    return rc != 0 ? rc : finish(p, &r, err);
}

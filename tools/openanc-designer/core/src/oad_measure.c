/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* The measurement files of a project, with their SHA-256. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "oad_io.h"
#include "oad_os.h"

static int exists(const char *path)
{
    FILE *fp = oad_fopen(path, "rb");
    if (fp == NULL) {
        return 0;
    }
    fclose(fp);
    return 1;
}

static int file_path(char out[OAD_PATH_MAX], const char *dir, const char *name)
{
    return (size_t)snprintf(out, OAD_PATH_MAX, "%s/measurements/%s", dir, name) < OAD_PATH_MAX ? 0 : -1;
}

/* Reads one file and adds it to the list of what the design was made from. */
static int take(const char *dir, oad_project_t *p, const char *name, oad_frd_t *out, char err[OAD_ERR_MAX])
{
    char path[OAD_PATH_MAX];
    if (file_path(path, dir, name) != 0 || oad_sha256_file(path, p->file[p->files].sha256) != 0) {
        (void)snprintf(err, OAD_ERR_MAX, "measurements/%s is missing", name);
        return -1;
    }
    if (oad_frd_load_csv(path, &p->grid, out) != 0) {
        (void)snprintf(err, OAD_ERR_MAX,
                       "measurements/%s: needs lines freq_hz,re,im[,coherence] with ascending frequency, "
                       "covering %g to %g Hz", name, p->grid.f[0], p->grid.f[p->grid.n - 1u]);
        return -1;
    }
    (void)snprintf(p->file[p->files].name, sizeof p->file[0].name, "%s", name);
    p->files++;
    return 0;
}

/* What the levels of an ear measurement are relative to: "Pa" or "FS" from the line "# unit ..." at the top
 * (oad_ear.c), "" for files of other software. */
static void unit(const char *dir, const char *name, char out[8])
{
    char path[OAD_PATH_MAX], line[32] = "";
    FILE *fp = file_path(path, dir, name) == 0 ? oad_fopen(path, "r") : NULL;
    out[0] = '\0';
    if (fp != NULL) {
        if (fgets(line, sizeof line, fp) == NULL || sscanf(line, "# unit %7s", out) != 1) {
            out[0] = '\0';
        }
        fclose(fp);
    }
}

/* Fittings are numbered from 1 without gaps, R and S in pairs: a file left out by mistake must not
 * go unnoticed. */
static int count_fittings(const char *dir, oad_project_t *p, char err[OAD_ERR_MAX])
{
    uint32_t k, last = 0;
    for (k = 1; k <= OAD_MAX_FITTINGS + 1u; k++) {
        char name[16], path[OAD_PATH_MAX];
        int r, s;
        (void)snprintf(name, sizeof name, "R%u.csv", (unsigned)k);
        r = file_path(path, dir, name) == 0 && exists(path);
        (void)snprintf(name, sizeof name, "S%u.csv", (unsigned)k);
        s = file_path(path, dir, name) == 0 && exists(path);
        if (r != s) {
            (void)snprintf(err, OAD_ERR_MAX, "fitting %u has only one of R%u.csv and S%u.csv", (unsigned)k,
                           (unsigned)k, (unsigned)k);
            return -1;
        }
        if (r) {
            if (k != last + 1u) {
                (void)snprintf(err, OAD_ERR_MAX, "fitting %u is missing (fitting %u is there)", (unsigned)last + 1u,
                               (unsigned)k);
                return -1;
            }
            last = k;
        }
    }
    if (last == 0u || last > OAD_MAX_FITTINGS) {
        (void)snprintf(err, OAD_ERR_MAX, "measurements/ must hold R1.csv, S1.csv ... for 1 to %u fittings",
                       (unsigned)OAD_MAX_FITTINGS);
        return -1;
    }
    p->fittings = last;
    return 0;
}

int oad_project_measurements(const char *dir, oad_project_t *p, char err[OAD_ERR_MAX])
{
    static oad_frd_t open_ear, worn;
    oad_sha256_t all;
    char name[16], open_unit[8], worn_unit[8];
    uint32_t k, i;
    p->files = 0;
    if (count_fittings(dir, p, err) != 0) {
        return -1;
    }
    for (k = 0; k < p->fittings; k++) {
        (void)snprintf(name, sizeof name, "R%u.csv", (unsigned)k + 1u);
        if (take(dir, p, name, &p->r[k], err) != 0) {
            return -1;
        }
        (void)snprintf(name, sizeof name, "S%u.csv", (unsigned)k + 1u);
        if (take(dir, p, name, &p->s[k], err) != 0) {
            return -1;
        }
    }
    if (p->tr_sections > 0u) {
        if (take(dir, p, "O.csv", &open_ear, err) != 0) {
            return -1;
        }
        unit(dir, "O.csv", open_unit);
        for (k = 0; k < p->fittings; k++) {
            (void)snprintf(name, sizeof name, "P%u.csv", (unsigned)k + 1u);
            if (take(dir, p, name, &worn, err) != 0) {
                return -1;
            }
            unit(dir, name, worn_unit);
            if (strcmp(open_unit, worn_unit) != 0) {
                (void)snprintf(err, OAD_ERR_MAX, "O.csv and %s cannot be compared: only one of them was calibrated, or "
                               "they come from different software", name);
                return -1;
            }
            for (i = 0; i < p->grid.n; i++) {
                p->tr_gain_db[k][i] = oad_db(open_ear.h[i]) - oad_db(worn.h[i]);
            }
        }
    }
    oad_sha256_init(&all);
    for (i = 0; i < p->files; i++) {
        oad_sha256_add(&all, p->file[i].sha256, 64u);
        oad_sha256_add(&all, "  ", 2u);
        oad_sha256_add(&all, p->file[i].name, strlen(p->file[i].name));
        oad_sha256_add(&all, "\n", 1u);
    }
    oad_sha256_hex(&all, p->data_sha256);
    return 0;
}

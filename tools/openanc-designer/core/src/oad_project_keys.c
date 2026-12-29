/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* The lines of project.ini: "key = value"; a comment starts with '#' at the beginning or after a space. */
#include <ctype.h>
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "oad_io.h"
#include "oad_priv.h"

/* Numeric keys: where the value goes, how many numbers, allowed range. */
typedef struct {
    const char *key;
    size_t at;
    unsigned count;
    double lo, hi;
    int whole;
} num_key_t;

#define AT(f) offsetof(oad_project_raw_t, f)
static const num_key_t KEYS[] = {
    {"rate_hz", AT(rate), 1u, 8000.0, 384000.0, 1},
    {"grid_lo_hz", AT(grid_lo), 1u, 1.0, 1000.0, 0},
    {"grid_hi_hz", AT(grid_hi), 1u, 1000.0, 188000.0, 0},
    {"grid_points", AT(grid_n), 1u, 32.0, OAD_MAX_BINS, 1},
    {"ff_sections", AT(ff_n), 1u, 0.0, OAD_MAX_SECTIONS, 1},
    {"ff_band_hz", AT(ff), 2u, 1.0, 188000.0, 0},
    {"fb_sections", AT(fb_n), 1u, 0.0, OAD_MAX_SECTIONS, 1},
    {"fb_band_hz", AT(fb), 2u, 1.0, 188000.0, 0},
    {"music_sections", AT(mus_n), 1u, 0.0, OAD_MAX_SECTIONS, 1},
    {"transparency_sections", AT(tr_n), 1u, 0.0, OAD_MAX_SECTIONS, 1},
    {"transparency_band_hz", AT(tr), 2u, 1.0, 188000.0, 0},
    {"phase_margin_deg", AT(pm), 1u, 30.0, 90.0, 0},
    {"gain_margin_db", AT(gm), 1u, 6.0, 40.0, 0},
    {"feedback_peak_db", AT(peak), 1u, 0.0, 40.0, 0},
    {"outside_gain_db", AT(outside), 1u, 0.0, 20.0, 0},
    {"out_limit_dbfs", AT(limit), 1u, -40.0, 0.0, 0},
    {"pass_reduction_db", AT(pass_reduction), 1u, 0.0, 60.0, 0},
    {"pass_boost_db", AT(pass_boost), 1u, 0.0, 20.0, 0},
    {"pass_noise_dba", AT(pass_noise), 1u, 0.0, 20.0, 0},
};
#define N_KEYS (sizeof KEYS / sizeof KEYS[0])

static int set_number(oad_project_raw_t *r, const num_key_t *k, const char *val, unsigned line, char err[OAD_ERR_MAX])
{
    double v[2];
    unsigned i;
    if (oad_ini_numbers(val, v, k->count) != 0) {
        return oad_fail(err, "project.ini line %u: %s needs %u number(s)", line, k->key, k->count);
    }
    for (i = 0; i < k->count; i++) {
        if (v[i] < k->lo || v[i] > k->hi || (k->whole && v[i] != floor(v[i]))) {
            return oad_fail(err, "project.ini line %u: %s must be%s %g to %g", line, k->key,
                        k->whole ? " a whole number," : "", k->lo, k->hi);
        }
    }
    memcpy((char *)r + k->at, v, k->count * sizeof v[0]);
    return 0;
}

/* Free text; it ends up in comments of the exported C header and in the tables of the report. */
static int set_text(char *out, size_t size, const char *key, const char *val, unsigned line, char err[OAD_ERR_MAX])
{
    const char *c;
    if (strlen(val) >= size) {
        return oad_fail(err, "project.ini line %u: %s must have at most %u bytes", line, key, (unsigned)size - 1u);
    }
    for (c = val; *c != '\0'; c++) {
        if (iscntrl((unsigned char)*c) || strchr("*/\\\"|", *c) != NULL) {
            return oad_fail(err, "project.ini line %u: %s must not contain * / \\ \" |", line, key);
        }
    }
    (void)snprintf(out, size, "%s", val);
    return 0;
}

static int set_id(oad_project_t *p, const char *val, unsigned line, char err[OAD_ERR_MAX])
{
    const char *c;
    int ok = *val != '\0' && strlen(val) < sizeof p->id;
    for (c = val; *c != '\0'; c++) {
        ok = ok && ((*c >= 'a' && *c <= 'z') || (*c >= '0' && *c <= '9') || *c == '_');
    }
    if (!ok) {
        return oad_fail(err, "project.ini line %u: id must have 1 to %u of a-z, 0-9, _", line,
                    (unsigned)sizeof p->id - 1u);
    }
    (void)snprintf(p->id, sizeof p->id, "%s", val);
    return 0;
}

/* level = <name> <feedforward 0..1> <feedback 0..1>, the default level first */
static int add_level(oad_project_t *p, char *val, unsigned line, char err[OAD_ERR_MAX])
{
    oad_level_t *l;
    double v[2];
    char *sp = val;
    if (p->levels >= OAD_MAX_LEVELS) {
        return oad_fail(err, "project.ini line %u: at most %u levels", line, OAD_MAX_LEVELS);
    }
    l = &p->level[p->levels];
    while (isalnum((unsigned char)*sp) || *sp == '_' || *sp == '-') {
        sp++;
    }
    if (sp == val || !isspace((unsigned char)*sp) || (size_t)(sp - val) >= sizeof l->name) {
        return oad_fail(err, "project.ini line %u: level = <name> <feedforward> <feedback>", line);
    }
    *sp++ = '\0';
    if (oad_ini_numbers(sp, v, 2u) != 0 || v[0] < 0.0 || v[0] > 1.0 || v[1] < 0.0 || v[1] > 1.0 || v[0] + v[1] <= 0.0) {
        return oad_fail(err, "project.ini line %u: level gains must be 0 to 1, not both 0", line);
    }
    (void)snprintf(l->name, sizeof l->name, "%s", val);
    l->ff_gain = v[0];
    l->fb_gain = v[1];
    p->levels++;
    return 0;
}

/* Keys with text: name, chip and mics are free text, side is left or right. */
static int set_word(oad_project_t *p, const char *key, const char *val, unsigned line, char err[OAD_ERR_MAX])
{
    if (strcmp(key, "id") == 0) {
        return set_id(p, val, line, err);
    }
    if (strcmp(key, "side") == 0) {
        if (strcmp(val, "left") != 0 && strcmp(val, "right") != 0) {
            return oad_fail(err, "project.ini line %u: side must be left or right", line);
        }
        return set_text(p->side, sizeof p->side, key, val, line, err);
    }
    if (strcmp(key, "chip") == 0) {
        return set_text(p->chip, sizeof p->chip, key, val, line, err);
    }
    if (strcmp(key, "mics") == 0) {
        return set_text(p->mics, sizeof p->mics, key, val, line, err);
    }
    if (*val == '\0') {
        return oad_fail(err, "project.ini line %u: name is empty", line);
    }
    return set_text(p->name, sizeof p->name, key, val, line, err);
}

static const char *const WORDS[] = {"name", "id", "side", "chip", "mics"};
#define N_WORDS (sizeof WORDS / sizeof WORDS[0])

int oad_project_read(FILE *fp, oad_project_t *p, oad_project_raw_t *r, char err[OAD_ERR_MAX])
{
    char buf[256];
    unsigned line = 0, i, w;
    int seen[N_KEYS] = {0}, seen_word[N_WORDS] = {0};
    while (fgets(buf, sizeof buf, fp) != NULL) {
        char *key, *val;
        int dup = 0, rc;
        line++;
        oad_ini_cut_comment(buf);
        key = oad_ini_trim(buf);
        if (*key == '\0') {
            continue;
        }
        if ((val = strchr(key, '=')) == NULL) {
            return oad_fail(err, "project.ini line %u: expected key = value", line);
        }
        *val++ = '\0';
        key = oad_ini_trim(key);
        val = oad_ini_trim(val);
        for (i = 0; i < N_KEYS && strcmp(key, KEYS[i].key) != 0; i++) {
        }
        for (w = 0; w < N_WORDS && strcmp(key, WORDS[w]) != 0; w++) {
        }
        if (i < N_KEYS) {
            dup = seen[i]++;
            rc = set_number(r, &KEYS[i], val, line, err);
        } else if (w < N_WORDS) {
            dup = seen_word[w]++;
            rc = set_word(p, key, val, line, err);
        } else if (strcmp(key, "level") == 0) {
            rc = add_level(p, val, line, err);
        } else {
            return oad_fail(err, "project.ini line %u: unknown key \"%.40s\"", line, key);
        }
        if (rc != 0) {
            return -1;
        }
        if (dup) {
            return oad_fail(err, "project.ini line %u: %s given twice", line, key);
        }
    }
    return ferror(fp) ? oad_fail(err, "project.ini cannot be read") : 0;
}

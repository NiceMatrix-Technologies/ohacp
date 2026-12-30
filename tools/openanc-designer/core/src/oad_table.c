/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Reads the tables other measuring software writes: frequency and up to three more columns. */
#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "oad_os.h"
#include "oad_priv.h"
#include "oad_table.h"

/* Puts the columns of a line apart with spaces and writes decimal points: "20,5;-3,1" to "20.5 -3.1". A comma
 * is a decimal comma when something else separates the columns. */
static void normalize(char *s)
{
    const int semicolon = strchr(s, ';') != NULL, tab = strchr(s, '\t') != NULL;
    int inner = 0, list = strstr(s, ", ") != NULL;
    char *c;
    for (c = s; *c != '\0'; c++) {
        inner |= *c == ' ';
    }
    list |= !inner;
    for (c = s; *c != '\0'; c++) {
        if (*c == ',') {
            *c = semicolon || tab || !list ? '.' : ' ';
        } else if (*c == ';' || *c == '\t' || *c == '"') {
            *c = ' ';
        }
    }
}

/* Reads the numbers at the start of a line, at most four. */
static unsigned numbers(const char *s, double v[4])
{
    unsigned n = 0;
    while (n < 4u) {
        char *end;
        v[n] = strtod(s, &end);
        if (end == s || (*end != '\0' && !isspace((unsigned char)*end)) || !isfinite(v[n])) {
            break;
        }
        n++;
        s = end;
    }
    return n;
}

static int grow(oad_table_t *t, size_t *size)
{
    size_t next = *size != 0u ? 2u * *size : 1024u;
    double *v = (double *)realloc(t->v, next * sizeof *t->v * 4u);
    if (v == NULL) {
        return -1;
    }
    t->v = v;
    *size = next;
    return 0;
}

static void remember(oad_table_t *t, const char *line)
{
    size_t have = strlen(t->heading), i;
    for (i = 0; line[i] != '\0' && have + 1u < sizeof t->heading; i++) {
        t->heading[have++] = (char)tolower((unsigned char)line[i]);
    }
    t->heading[have] = '\0';
}

static int bad(oad_table_t *t, char err[OAD_ERR_MAX], unsigned line, const char *why)
{
    oad_table_free(t);
    return oad_fail(err, "line %u: %s", line, why);
}

int oad_table_load(const char *file, oad_table_t *t, char err[OAD_ERR_MAX])
{
    FILE *fp = oad_fopen(file, "r");
    char text[1024];
    size_t size = 0;
    unsigned line = 0;
    memset(t, 0, sizeof *t);
    if (fp == NULL) {
        return oad_fail(err, "cannot open the file");
    }
    while (fgets(text, sizeof text, fp) != NULL) {
        char *s = text;
        double v[4] = {0.0, 0.0, 0.0, 1.0};
        unsigned n;
        line++;
        if (strlen(text) + 1u == sizeof text) {
            fclose(fp);
            return bad(t, err, line, "too long, this is no table of numbers");
        }
        s += line == 1u && strncmp(s, "\xef\xbb\xbf", 3u) == 0 ? 3 : 0;
        s = oad_ini_trim(s);
        if (*s == '\0' || strchr("#*%;/!", *s) != NULL) {
            if (t->n == 0u) {
                remember(t, s);
            }
            continue;
        }
        normalize(s);
        n = numbers(s, v);
        if (n < 2u) {
            if (t->n == 0u) {
                remember(t, s);
                continue;
            }
            fclose(fp);
            return bad(t, err, line, "no numbers"); /* never go on with the part that can be read */
        }
        if (v[0] <= 0.0) {
            continue; /* 0 Hz has no place on a logarithmic scale */
        }
        if (t->n > 0u && (n != t->columns || v[0] <= t->v[4u * (t->n - 1u)])) {
            fclose(fp);
            return bad(t, err, line, n != t->columns ? "another number of columns" : "the frequency does not rise");
        }
        if (t->n == size && grow(t, &size) != 0) {
            fclose(fp);
            return bad(t, err, line, "out of memory");
        }
        t->columns = n;
        memcpy(t->v + 4u * t->n++, v, sizeof v);
    }
    fclose(fp);
    if (t->n < 8u) {
        return bad(t, err, line, "no table with a frequency and its values");
    }
    if (strstr(t->heading, "khz") != NULL) {
        size_t i;
        for (i = 0; i < t->n; i++) {
            t->v[4u * i] *= 1000.0;
        }
    }
    return 0;
}

void oad_table_free(oad_table_t *t)
{
    free(t->v);
    t->v = NULL;
    t->n = 0;
}

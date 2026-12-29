/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Pieces of a "key = value" line. */
#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "oad_priv.h"

void oad_ini_cut_comment(char *s)
{
    size_t i;
    for (i = 0; s[i] != '\0'; i++) {
        if (s[i] == '#' && (i == 0u || isspace((unsigned char)s[i - 1u]))) {
            s[i] = '\0';
            return;
        }
    }
}

char *oad_ini_trim(char *s)
{
    size_t n;
    while (isspace((unsigned char)*s)) {
        s++;
    }
    n = strlen(s);
    while (n > 0u && isspace((unsigned char)s[n - 1u])) {
        s[--n] = '\0';
    }
    return s;
}

int oad_ini_numbers(const char *s, double *v, unsigned count)
{
    unsigned i;
    for (i = 0; i < count; i++) {
        char *end;
        v[i] = strtod(s, &end);
        if (end == s || !isfinite(v[i])) {
            return -1;
        }
        s = end;
    }
    while (isspace((unsigned char)*s)) {
        s++;
    }
    return *s == '\0' ? 0 : -1;
}

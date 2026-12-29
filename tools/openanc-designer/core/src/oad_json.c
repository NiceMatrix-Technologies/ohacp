/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "oad_json.h"

static void put(oad_json_t *j, const char *s, size_t n)
{
    if (j->failed) {
        return;
    }
    if (j->len + n + 1u > j->size) {
        size_t size = 2u * (j->size + n) + 1024u;
        char *t = realloc(j->text, size);
        if (t == NULL) {
            j->failed = 1;
            return;
        }
        j->text = t;
        j->size = size;
    }
    memcpy(j->text + j->len, s, n);
    j->len += n;
    j->text[j->len] = '\0';
}

static void quoted(oad_json_t *j, const char *s)
{
    put(j, "\"", 1u);
    for (; *s != '\0'; s++) {
        char hex[8];
        if (*s == '"' || *s == '\\') {
            put(j, "\\", 1u);
            put(j, s, 1u);
        } else if ((unsigned char)*s < 0x20u) {
            put(j, hex, (size_t)snprintf(hex, sizeof hex, "\\u%04x", (unsigned)(unsigned char)*s));
        } else {
            put(j, s, 1u);
        }
    }
    put(j, "\"", 1u);
}

static void begin(oad_json_t *j, const char *key)
{
    if (j->separate) {
        put(j, ",", 1u);
    }
    if (key != NULL) {
        quoted(j, key);
        put(j, ":", 1u);
    }
    j->separate = 1;
}

void oad_json_open(oad_json_t *j, const char *key, char bracket)
{
    begin(j, key);
    put(j, &bracket, 1u);
    j->separate = 0;
}

void oad_json_close(oad_json_t *j, char bracket)
{
    put(j, &bracket, 1u);
    j->separate = 1;
}

void oad_json_word(oad_json_t *j, const char *key, const char *word)
{
    begin(j, key);
    put(j, word, strlen(word));
}

void oad_json_num(oad_json_t *j, const char *key, double v)
{
    char t[40];
    if (!isfinite(v)) {
        oad_json_word(j, key, "null");
        return;
    }
    (void)snprintf(t, sizeof t, "%.6g", v);
    oad_json_word(j, key, t);
}

void oad_json_nums(oad_json_t *j, const char *key, const double *v, uint32_t n)
{
    uint32_t i;
    oad_json_open(j, key, '[');
    for (i = 0; i < n; i++) {
        oad_json_num(j, NULL, v[i]);
    }
    oad_json_close(j, ']');
}

void oad_json_str(oad_json_t *j, const char *key, const char *s)
{
    begin(j, key);
    quoted(j, s);
}

char *oad_json_done(oad_json_t *j)
{
    if (j->failed) {
        free(j->text);
        return NULL;
    }
    return j->text;
}
